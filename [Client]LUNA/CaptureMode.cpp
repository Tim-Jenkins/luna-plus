#include "stdafx.h"
#include "CaptureMode.h"
#include "MainGame.h"
#include "MainTitle.h"
#include "CharSelect.h"
#include "ChannelDialog.h"
#include "ServerListDialog.h"
#include "GameIn.h"
#include "ObjectManager.h"
#include "Hero.h"
#include "MoveManager.h"
#include "MacroManager.h"
#include "OptionManager.h"
#include "MHCamera.h"
#include "MHMap.h"
#include "MHNetwork.h"
#include "ImageFile.h"
#include "UserData.h"
#include "../[CC]Header/GameResourceManager.h"
#include "ClientWindow.h"
#include "GlobalEventFunc.h"
#include "cChatTipManager.h"
#include "TutorialManager.h"
#include "TutorialDlg.h"
#include "TutorialBtnDlg.h"
#include "WindowIDEnum.h"
#include "./Interface/cWindowManager.h"
#include "./Interface/cEditBox.h"
#include "./Input/UserInput.h"

// See CaptureMode.h, and docs/reference-scenes.md for the scenes file.
namespace CaptureMode
{
namespace
{
	// Where a scene is seen from: each needs the ones before it, in this order.
	enum eView
	{
		eView_Title,		// the server list over the title image
		eView_Login,		// the login box
		eView_CharSelect,	// character select, with the chosen character selected
		eView_Game,			// in the game, on the character's map
	};

	struct Window
	{
		const char* name;
		int macroEvent;
	};

	// The windows a scene can open, by the hotkey's macro (CMacroManager::PlayMacro).
	const Window windows[] =
	{
		{ "character",	ME_TOGGLE_CHARINFODLG },
		{ "inventory",	ME_TOGGLE_INVENTORYDLG },
		{ "skills",		ME_TOGGLE_SKILLDLG },
		{ "quests",		ME_TOGGLE_QUESTDLG },
		{ "options",	ME_TOGGLE_OPTIONDLG },
		{ "bigmap",		ME_TOGGLE_BIGMAP },
		{ "worldmap",	ME_TOGGLE_WORLDMAP },
		{ "friends",	ME_TOGGLE_FRIENDDLG },
		{ "guild",		ME_TOGGLE_GUILDDLG },
		{ "family",		ME_TOGGLE_FAMILYDLG },
		{ "help",		ME_TOGGLE_HELPDLG },
		{ "hideui",		ME_TOGGLE_ALLINTERFACE },
	};

	struct Scene
	{
		std::string name;
		eView view;
		int map;					// 0: any
		BOOL hasPosition;
		float x, z;
		BOOL hasFace;
		float face;					// degrees
		BOOL hasCamera;
		float pitch, yaw, distance;	// degrees, degrees, cm
		int shadows;				// -1: as they are, 0: off, 1: on
		std::vector< int > windows;	// macro events
		BOOL attack;
		DWORD waitMs;
		DWORD waitFrames;
		DWORD perfSeconds;

		Scene() : view( eView_Game ), map( 0 ), hasPosition( FALSE ), x( 0 ), z( 0 ),
			hasFace( FALSE ), face( 0 ), hasCamera( FALSE ), pitch( 0 ), yaw( 0 ), distance( 0 ),
			shadows( -1 ), attack( FALSE ), waitMs( 3000 ), waitFrames( 60 ), perfSeconds( 0 ) {}
	};

	// What the current scene is doing.
	enum eStep
	{
		eStep_Reach,		// getting to the scene's view
		eStep_Move,			// waiting for the hero to arrive
		eStep_Settle,		// waiting for loading and the view to settle
		eStep_Perf,			// measuring frame times
		eStep_Next,
	};

	// How long a step may take before the scene (or, before the game, the run) fails.
	const DWORD reachTimeoutMs = 120000;
	const DWORD moveTimeoutMs = 15000;
	// The hero has arrived when this close to the scene's position, in cm. The move command
	// places it exactly (whole cm), and the view follows the hero, so anything else (a hero that
	// logged in 60 cm away) moves the whole picture.
	const float arrivedDistance = 1.0f;
	// The mouse is kept outside the window, so nothing is hovered.
	const int parkedMouse = -10000;

	BOOL active = FALSE;
	std::string scenesFile;
	std::string outFolder;
	std::string loginId;
	std::string loginPassword;
	int serverIndex = 0;
	int characterSlot = 0;
	std::vector< Scene > scenes;

	size_t sceneIndex = 0;
	eStep step = eStep_Reach;
	int reached = -1;				// the last view reached
	BOOL transitionStarted = FALSE;
	BOOL gameSetUp = FALSE;
	DWORD stepStart = 0;			// SDL_GetTicks()
	DWORD stepFrames = 0;
	int captured = 0;
	int failed = 0;
	BOOL finished = FALSE;

	FILE* logFile = 0;

	// Frame times, from SDL's performance counter.
	Uint64 frameStart = 0;
	Uint64 lastPresented = 0;
	std::vector< double > frameIntervals;	// present to present, ms
	std::vector< double > frameWork;		// frame start to present, ms (without the main loop's sleeps)

	void Log( const char* format, ... )
	{
		char text[1024];
		va_list args;
		va_start( args, format );
		_vsnprintf( text, sizeof( text ) - 1, format, args );
		va_end( args );
		text[sizeof( text ) - 1] = 0;

		const Uint64 ms = SDL_GetTicks();
		if( logFile )
		{
			fprintf( logFile, "[%7llu.%03llu] %s\n", ms / 1000, ms % 1000, text );
			fflush( logFile );
		}
		SDL_Log( "capture: %s", text );
	}

	DWORD Now()
	{
		return DWORD( SDL_GetTicks() );
	}

	void StartStep( eStep newStep )
	{
		step = newStep;
		stepStart = Now();
		stepFrames = 0;
	}

	DWORD StepElapsed()
	{
		return Now() - stepStart;
	}

	BOOL ParseView( const char* text, eView& view )
	{
		if( 0 == _stricmp( text, "title" ) )			view = eView_Title;
		else if( 0 == _stricmp( text, "login" ) )		view = eView_Login;
		else if( 0 == _stricmp( text, "charselect" ) )	view = eView_CharSelect;
		else if( 0 == _stricmp( text, "game" ) )		view = eView_Game;
		else return FALSE;
		return TRUE;
	}

	const char* ViewName( int view )
	{
		switch( view )
		{
		case eView_Title:		return "title";
		case eView_Login:		return "login";
		case eView_CharSelect:	return "charselect";
		case eView_Game:		return "game";
		}
		return "none";
	}

	// The scenes file: see docs/reference-scenes.md. Lines are "key values"; "scene <name>"
	// starts a scene, and the keys after it belong to it. # starts a comment.
	BOOL LoadScenes( const char* fileName, std::string& error )
	{
		FILE* const file = fopen( fileName, "r" );
		if( 0 == file )
		{
			error = std::string( "Can't open the scenes file " ) + fileName;
			return FALSE;
		}

		char line[1024];
		int lineNumber = 0;
		Scene* scene = 0;
		BOOL ok = TRUE;

		while( ok && fgets( line, sizeof( line ), file ) )
		{
			++lineNumber;
			if( char* const comment = strchr( line, '#' ) )
				*comment = 0;

			std::vector< std::string > words;
			for( const char* token = strtok( line, " \t\r\n" ); token; token = strtok( 0, " \t\r\n" ) )
				words.push_back( token );

			if( words.empty() )
				continue;

			const std::string& key = words[0];
			const size_t count = words.size() - 1;
			char where[64];
			sprintf( where, "line %d: ", lineNumber );

			if( key == "scene" && count == 1 )
			{
				scenes.push_back( Scene() );
				scene = &scenes.back();
				scene->name = words[1];
			}
			else if( key == "login" && count == 2 )
			{
				loginId = words[1];
				loginPassword = words[2];
			}
			else if( key == "server" && count == 1 )
				serverIndex = atoi( words[1].c_str() );
			else if( key == "character" && count == 1 )
				characterSlot = atoi( words[1].c_str() );
			else if( key == "shadow" && count == 1 )
			{
				// The kind of shadows, as GameDesc.bin's *SHADOW: off, circle (a round blob under
				// each object, the default) or detail (the hero's shadow drawn from a shadow map).
				if( words[1] == "off" )				GAMERESRCMNGR->m_GameDesc.bShadow = MHSHADOW_OFF;
				else if( words[1] == "circle" )		GAMERESRCMNGR->m_GameDesc.bShadow = MHSHADOW_CIRCLE;
				else if( words[1] == "detail" )		GAMERESRCMNGR->m_GameDesc.bShadow = MHSHADOW_DETAIL;
				else
				{
					error = where + std::string( "unknown shadow " ) + words[1];
					ok = FALSE;
				}
			}
			else if( 0 == scene )
			{
				error = where + std::string( "unknown setting, or a scene's key before the first scene: " ) + key;
				ok = FALSE;
			}
			else if( key == "view" && count == 1 )
			{
				if( ! ParseView( words[1].c_str(), scene->view ) )
				{
					error = where + std::string( "unknown view " ) + words[1];
					ok = FALSE;
				}
			}
			else if( key == "map" && count == 1 )
				scene->map = atoi( words[1].c_str() );
			else if( key == "position" && count == 2 )
			{
				scene->hasPosition = TRUE;
				scene->x = float( atof( words[1].c_str() ) );
				scene->z = float( atof( words[2].c_str() ) );
			}
			else if( key == "face" && count == 1 )
			{
				scene->hasFace = TRUE;
				scene->face = float( atof( words[1].c_str() ) );
			}
			else if( key == "camera" && count == 3 )
			{
				scene->hasCamera = TRUE;
				scene->pitch = float( atof( words[1].c_str() ) );
				scene->yaw = float( atof( words[2].c_str() ) );
				scene->distance = float( atof( words[3].c_str() ) );
			}
			else if( key == "shadows" && count == 1 )
				scene->shadows = ( words[1] == "on" ) ? 1 : 0;
			else if( key == "windows" && count >= 1 )
			{
				for( size_t i = 1; ok && i < words.size(); ++i )
				{
					size_t w = 0;
					while( w < _countof( windows ) && words[i] != windows[w].name )
						++w;

					if( w == _countof( windows ) )
					{
						error = where + std::string( "unknown window " ) + words[i];
						ok = FALSE;
					}
					else
						scene->windows.push_back( windows[w].macroEvent );
				}
			}
			else if( key == "action" && count == 1 )
			{
				if( words[1] == "attack" )
					scene->attack = TRUE;
				else if( words[1] != "none" )
				{
					error = where + std::string( "unknown action " ) + words[1];
					ok = FALSE;
				}
			}
			else if( key == "wait" && count == 1 )
				scene->waitMs = DWORD( atoi( words[1].c_str() ) );
			else if( key == "frames" && count == 1 )
				scene->waitFrames = DWORD( atoi( words[1].c_str() ) );
			else if( key == "perf" && count == 1 )
				scene->perfSeconds = DWORD( atoi( words[1].c_str() ) );
			else
			{
				error = where + std::string( "unknown key, or the wrong number of values: " ) + key;
				ok = FALSE;
			}
		}

		fclose( file );

		if( ok && scenes.empty() )
		{
			error = "The scenes file has no scenes";
			ok = FALSE;
		}

		for( size_t i = 1; ok && i < scenes.size(); ++i )
		{
			if( scenes[i].view < scenes[i - 1].view )
			{
				error = "Scene " + scenes[i].name + " comes after a later view: the title, login and "
					"character select scenes must come first, in that order";
				ok = FALSE;
			}
		}

		return ok;
	}

	cDialog* ActiveWindow( LONG id )
	{
		cDialog* const dialog = WINDOWMGR->GetWindowForID( id );
		return ( dialog && dialog->IsActive() ) ? dialog : 0;
	}

	// The fixed options a capture runs with, whatever the player's saved ones are. Not saved.
	void SetUpGame()
	{
		sGAMEOPTION* const option = OPTIONMGR->GetGameOption();
		option->bAutoCtrl = FALSE;
		option->nSightDistance = 155;
		option->nLODMode = 0;
		option->nEffectMode = 0;
		option->bShadowHero = TRUE;
		option->bShadowMonster = TRUE;
		option->bShadowOthers = TRUE;
		OPTIONMGR->ApplyGraphics();

		// The chat window's tips change at random.
		CHATTIPMGR->SetActive( FALSE );

		// A new character's tutorial window would cover the hero.
		if( GAMEIN->GetTutorialDlg() )
			GAMEIN->GetTutorialDlg()->SetActive( FALSE );
		if( GAMEIN->GetTutorialBtnDlg() )
			GAMEIN->GetTutorialBtnDlg()->SetActive( FALSE );

		CAMERA->SetCameraMode( eCM_Free );
	}

	void ApplyShadows( int shadows )
	{
		if( shadows < 0 )
			return;

		sGAMEOPTION* const option = OPTIONMGR->GetGameOption();
		option->bShadowHero = shadows;
		option->bShadowMonster = shadows;
		option->bShadowOthers = shadows;
		OPTIONMGR->ApplyGraphics();
	}

	void ApplyCamera( const Scene& scene )
	{
		if( ! scene.hasCamera )
			return;

		if( CAMERA->GetCameraMode() != eCM_Free )
			CAMERA->SetCameraMode( eCM_Free );

		MHCAMERADESC* const desc = CAMERA->GetCameraDesc();
		desc->m_bCameraAngleMovingX = FALSE;
		desc->m_bCameraAngleMovingY = FALSE;
		desc->m_bCameraDistanceMoving = FALSE;
		desc->m_AngleX.SetAngleDeg( scene.pitch );
		desc->m_AngleY.SetAngleDeg( scene.yaw );
		desc->m_fDistance = scene.distance;
	}

	BOOL HeroAt( const Scene& scene )
	{
		VECTOR3 position = { 0 };
		HERO->GetPosition( &position );
		const float dx = position.x - scene.x;
		const float dz = position.z - scene.z;
		return dx * dx + dz * dz <= arrivedDistance * arrivedDistance;
	}

	// The step towards the next view: started once, then FALSE until that view is reached.
	BOOL Reach( eView target )
	{
		const int next = reached + 1;
		const eGAMESTATE state = MAINGAME->GetCurStateNum();

		switch( next )
		{
		case eView_Title:
			return state == eGAMESTATE_TITLE && TITLE->GetServerListDialog() &&
				TITLE->GetServerListDialog()->IsActive();

		case eView_Login:
			if( ! transitionStarted )
			{
				Log( "connecting to server %d", serverIndex );
				TITLE->ConnectToServer( serverIndex );
				transitionStarted = TRUE;
			}
			if( cDialog* const dialog = ActiveWindow( MT_LOGINDLG ) )
			{
				// The login box shows the account with the password hidden, and no caret.
				cEditBox* const id = (cEditBox*)dialog->GetWindowForID( MT_IDEDITBOX );
				cEditBox* const password = (cEditBox*)dialog->GetWindowForID( MT_PWDEDITBOX );
				if( id && password )
				{
					id->SetEditText( (char*)loginId.c_str() );
					password->SetEditText( (char*)loginPassword.c_str() );
					id->SetFocusEdit( FALSE );
					password->SetFocusEdit( FALSE );
				}
				return TRUE;
			}
			return FALSE;

		case eView_CharSelect:
			if( ! transitionStarted )
			{
				cDialog* const dialog = ActiveWindow( MT_LOGINDLG );
				if( 0 == dialog )
					return FALSE;

				Log( "logging in as %s", loginId.c_str() );
				MT_LogInOkBtnFunc( MT_OKBTN, dialog, WE_BTNCLICK );
				transitionStarted = TRUE;
			}
			if( state != eGAMESTATE_CHARSELECT )
				return FALSE;

			CHARSELECT->SelectPlayer( characterSlot );
			return CHARSELECT->GetCurSelectedPlayer() != 0;

		case eView_Game:
			if( ! transitionStarted )
			{
				if( state != eGAMESTATE_CHARSELECT || 0 == CHARSELECT->GetCurSelectedPlayer() )
					return FALSE;

				Log( "entering the game" );
				// No tutorial (a new character's would open over the hero). Not saved.
				TUTORIALMGR->Set_ActiveTutorial( FALSE );
				CHARSELECT->SendMsgGetChannelInfo();
				CHARSELECT->SetDisablePick( TRUE );
				transitionStarted = TRUE;
			}
			// With one channel the game goes straight in; with more, the first is taken.
			if( state == eGAMESTATE_CHARSELECT && ActiveWindow( CHA_CHANNELDLG ) )
			{
				CHARSELECT->GetChannelDialog()->OnConnect();
				CHARSELECT->GetChannelDialog()->SetActive( FALSE );
			}
			return state == eGAMESTATE_GAMEIN && GAMEIN->IsGameInAcked() && HERO;
		}

		return FALSE;
	}

	// Sets the scene up once its view is reached: moves the hero, or starts settling.
	void BeginScene( const Scene& scene )
	{
		if( scene.view != eView_Game )
		{
			StartStep( eStep_Settle );
			return;
		}

		if( ! gameSetUp )
		{
			SetUpGame();
			gameSetUp = TRUE;
		}

		if( scene.map && MAP->GetMapNum() != scene.map )
		{
			Log( "scene %s: FAILED, the hero is on map %d, the scene is on map %d", scene.name.c_str(),
				int( MAP->GetMapNum() ), scene.map );
			++failed;
			StartStep( eStep_Next );
			return;
		}

		if( scene.hasPosition && ! HeroAt( scene ) )
		{
			// The GM move command (needs UserLevel 2 or 3 on the account).
			VECTOR3 position = { scene.x, 0, scene.z };
			MOVE_POS message;
			message.Category = MP_CHEAT;
			message.Protocol = MP_CHEAT_MOVE_SYN;
			message.dwObjectID = HEROID;
			message.dwMoverID = HEROID;
			message.cpos.Compress( &position );
			NETWORK->Send( &message, sizeof( message ) );
			StartStep( eStep_Move );
			return;
		}

		StartStep( eStep_Settle );
	}

	// Once the hero is in place: shadows, windows, camera, and the action.
	void ArrangeScene( const Scene& scene )
	{
		if( scene.view != eView_Game )
			return;

		// The game's own windows (the hero's gauge, chat, quick slots, minimap), at their default
		// places: capture mode doesn't apply the player's saved layout (cUiSettingManager).
		WINDOWMGR->ShowBaseWindow();

		ApplyShadows( scene.shadows );

		if( scene.hasFace )
			MOVEMGR->SetAngle( HERO, scene.face, 0 );

		for( size_t i = 0; i < scene.windows.size(); ++i )
			MACROMGR->PlayMacro( scene.windows[i] );

		ApplyCamera( scene );

		if( scene.attack )
		{
			// Tab and 1: the nearest monster, and the basic attack in quick slot 1.
			MACROMGR->PlayMacro( ME_SELECT_NEAR_TARGET );
			MACROMGR->PlayMacro( ME_USE_QUICKITEM_1_01 );
		}
	}

	// After the capture, the windows are closed again and the fight stopped.
	void TidyScene( const Scene& scene )
	{
		if( scene.view != eView_Game )
			return;

		for( size_t i = scene.windows.size(); i-- > 0; )
			MACROMGR->PlayMacro( scene.windows[i] );

		if( scene.attack && HERO )
		{
			HERO->DisableAutoAttack();
			OBJECTMGR->SetSelectedObject( 0 );
		}
	}

	BOOL Capture( const Scene& scene )
	{
		const std::string png = outFolder + "\\" + scene.name + ".png";
		const std::string tga = outFolder + "\\" + scene.name + ".tga";

		std::vector< char > name( tga.begin(), tga.end() );
		name.push_back( 0 );
		if( ! g_pExecutive->GetRenderer()->CaptureScreen( &name[0] ) )
			return FALSE;

		const BOOL written = ConvertScreenshotToPng( tga.c_str(), png.c_str() );
		DeleteFile( tga.c_str() );
		return written;
	}

	double Percentile( std::vector< double > values, double fraction )
	{
		if( values.empty() )
			return 0;

		std::sort( values.begin(), values.end() );
		size_t index = size_t( fraction * ( values.size() - 1 ) + 0.5 );
		if( index >= values.size() )
			index = values.size() - 1;
		return values[index];
	}

	double Average( const std::vector< double >& values )
	{
		double sum = 0;
		for( size_t i = 0; i < values.size(); ++i )
			sum += values[i];
		return values.empty() ? 0 : sum / values.size();
	}

	void LogPerf( const Scene& scene )
	{
		const double average = Average( frameIntervals );
		Log( "perf %s: %u frames in %u s, frame %.2f ms average (%.1f fps), p50 %.2f, p95 %.2f, p99 %.2f, "
			"max %.2f ms; work %.2f ms average, p50 %.2f, p95 %.2f, p99 %.2f ms",
			scene.name.c_str(), unsigned( frameIntervals.size() ), unsigned( scene.perfSeconds ),
			average, average > 0 ? 1000 / average : 0,
			Percentile( frameIntervals, 0.5 ), Percentile( frameIntervals, 0.95 ),
			Percentile( frameIntervals, 0.99 ), Percentile( frameIntervals, 1.0 ),
			Average( frameWork ), Percentile( frameWork, 0.5 ), Percentile( frameWork, 0.95 ),
			Percentile( frameWork, 0.99 ) );
	}

	void Finish()
	{
		Log( "done: %d of %u scenes captured, %d failed", captured, unsigned( scenes.size() ), failed );
		finished = TRUE;
		ClientWindow::RequestQuit();
	}

	void Fail( const char* what )
	{
		const Scene& scene = scenes[sceneIndex];
		Log( "scene %s: FAILED, %s", scene.name.c_str(), what );
		++failed;

		// Without the views before the game, nothing after can be reached.
		if( step == eStep_Reach && reached < eView_Game )
		{
			failed += int( scenes.size() - sceneIndex - 1 );
			Finish();
			return;
		}
		StartStep( eStep_Next );
	}

	void Process()
	{
		if( finished )
			return;

		if( sceneIndex >= scenes.size() )
		{
			Finish();
			return;
		}

		const Scene& scene = scenes[sceneIndex];
		++stepFrames;

		switch( step )
		{
		case eStep_Reach:
			if( reached >= int( scene.view ) )
			{
				BeginScene( scene );
				if( step == eStep_Settle )
					ArrangeScene( scene );
			}
			else if( Reach( scene.view ) )
			{
				++reached;
				transitionStarted = FALSE;
				stepStart = Now();
				Log( "reached %s", ViewName( reached ) );
			}
			else if( StepElapsed() > reachTimeoutMs )
			{
				char what[128];
				sprintf( what, "timed out reaching %s", ViewName( reached + 1 ) );
				Fail( what );
			}
			break;

		case eStep_Move:
			if( HeroAt( scene ) )
			{
				StartStep( eStep_Settle );
				ArrangeScene( scene );
			}
			else if( StepElapsed() > moveTimeoutMs )
				Fail( "the hero wasn't moved (the GM move command needs UserLevel 2 or 3)" );
			break;

		case eStep_Settle:
			// The camera is held in place while the view settles.
			ApplyCamera( scene );

			if( StepElapsed() >= scene.waitMs && stepFrames >= scene.waitFrames )
			{
				if( Capture( scene ) )
				{
					++captured;
					VECTOR3 position = { 0 };
					if( scene.view == eView_Game && HERO )
						HERO->GetPosition( &position );
					Log( "scene %s: captured (%s, map %d, hero %.0f %.0f, %u frames after %u ms)",
						scene.name.c_str(), ViewName( scene.view ), int( MAP->GetMapNum() ),
						position.x, position.z, unsigned( stepFrames ), unsigned( StepElapsed() ) );
				}
				else
				{
					Log( "scene %s: FAILED, the frame couldn't be saved", scene.name.c_str() );
					++failed;
				}

				if( scene.perfSeconds )
				{
					frameIntervals.clear();
					frameWork.clear();
					StartStep( eStep_Perf );
				}
				else
					StartStep( eStep_Next );
			}
			break;

		case eStep_Perf:
			ApplyCamera( scene );
			if( StepElapsed() >= scene.perfSeconds * 1000 )
			{
				LogPerf( scene );
				StartStep( eStep_Next );
			}
			break;

		case eStep_Next:
			TidyScene( scene );
			++sceneIndex;
			StartStep( eStep_Reach );
			break;
		}
	}

	double ToMs( Uint64 ticks )
	{
		return double( ticks ) * 1000.0 / double( SDL_GetPerformanceFrequency() );
	}
}

BOOL Configure( int argc, char* argv[] )
{
	const char* file = SDL_getenv( "LUNA_CAPTURE" );
	const char* out = SDL_getenv( "LUNA_CAPTURE_OUT" );

	for( int i = 1; i + 1 < argc; ++i )
	{
		if( 0 == strcmp( argv[i], "--capture" ) )
			file = argv[++i];
		else if( 0 == strcmp( argv[i], "--capture-out" ) )
			out = argv[++i];
	}

	if( 0 == file || 0 == *file )
		return TRUE;

	scenesFile = file;

	char folder[MAX_PATH] = { 0 };
	if( out && *out )
	{
		SafeStrCpy( folder, out, sizeof( folder ) );
		CreateDirectory( folder, 0 );
	}
	else
	{
		// GetWritePath creates the folders of the path it is given.
		UserData::GetWritePath( folder, sizeof( folder ), "capture\\capture.log" );
		// The user's folder uses '/' on macOS (UserData.cpp).
		char* slash = strrchr( folder, '\\' );
		char* const forward = strrchr( folder, '/' );
		if( forward && ( ! slash || forward > slash ) )
			slash = forward;
		if( slash )
			*slash = 0;
	}
	outFolder = folder;

	const std::string logName = outFolder + "\\capture.log";
	logFile = fopen( logName.c_str(), "w" );

	std::string error;
	if( ! LoadScenes( file, error ) )
	{
		Log( "%s", error.c_str() );
		ClientWindow::ShowMessage( error.c_str(), "Capture mode" );
		return FALSE;
	}

	if( const char* const id = SDL_getenv( "LUNA_CAPTURE_ID" ) )
		loginId = id;
	if( const char* const password = SDL_getenv( "LUNA_CAPTURE_PASSWORD" ) )
		loginPassword = password;

	Log( "capture mode: %u scenes from %s, to %s", unsigned( scenes.size() ), file, outFolder.c_str() );
	active = TRUE;
	StartStep( eStep_Reach );

	// Nothing is hovered, whatever the real mouse does.
	MOUSE->OnMotion( parkedMouse, parkedMouse );
	return TRUE;
}

BOOL IsActive()
{
	return active;
}

void OnFrameStart()
{
	if( active )
		frameStart = SDL_GetPerformanceCounter();
}

void OnFrameRendered()
{
	if( active )
		Process();
}

void OnFramePresented()
{
	if( ! active )
		return;

	const Uint64 now = SDL_GetPerformanceCounter();
	if( step == eStep_Perf )
	{
		if( lastPresented )
			frameIntervals.push_back( ToMs( now - lastPresented ) );
		if( frameStart )
			frameWork.push_back( ToMs( now - frameStart ) );
	}
	lastPresented = now;
}
}
