#include "stdafx.h"
#include "MainGame.h"
#include "WindowIDEnum.h"
#include "./Interface/cWindowManager.h"
#include "./Interface/cEditBox.h"
#include "./Interface/cTextArea.h"
#include "./Interface/cFont.h"
#include "cMsgBox.h"
#include "./Input/UserInput.h"
#include "./Input/cIMEWnd.h"
#include "ChatManager.h"
#include "../[CC]Header/GameResourceManager.h"
#include "MouseCursor.h"
#include "mhFile.h"
#include "OptionManager.h"
#include "MHAudioManager.h"
#include "ObjectManager.h"
#include "MHMap.h"
#include "ExitManager.h"
#include "QuestManager.h"
#include "ServerConnect.h"
#include "cResourceManager.h"
#include "../hseos/Farm/SHFarmManageDlg.h"
#ifdef _WIN32
#include <atlbase.h>
#include <atlcom.h>
#include <atlhost.h>
#include <exdispid.h>
#endif
#include "MainTitle.h"
#include "ClientWindow.h"
#include "MHNetwork.h"
#ifndef _WIN32
#include <filesystem>
#endif
#include "CaptureMode.h"
#include "StartFolder.h"
#include <SDL3/SDL_main.h>

#ifdef _TESTCLIENT_
	#include "TSToolManager.h"
	#include "CommCtrl.h"
#endif

#ifdef _GMTOOL_
	#include "GMToolManager.h"
	#include "CommCtrl.h"
#endif

#ifdef TAIWAN_LOCAL
	#include <shellapi.h>
#endif


#ifdef _ERROR_REPORT_

#include "./ErrorReport/include/IErrorReportLib.h"

#ifdef _DEBUG
	#ifdef _WIN64
		#pragma comment( lib, "./ErrorReport/lib/ErrorReportLib_x64d.lib")
	#else
		#pragma comment( lib, "./ErrorReport/lib/ErrorReportLib_x86d.lib")
	#endif
#else
	#ifdef _WIN64
		#pragma comment( lib, "./ErrorReport/lib/ErrorReportLib_x64.lib")
	#else
		#pragma comment( lib, "./ErrorReport/lib/ErrorReportLib_x86.lib")
	#endif
#endif

#endif

#define _LOGOWINDOW_

//////////////////////////////////////////////////////////////////////////
// Version 정보
// 각 로컬별 클라이언트의 버전을 적어준다

/////////////////////////////////////////////////////////////////////////

char g_CLIENTVERSION[32] = "LPTW10062701";


/////////////////////////////////////////////////////////////////////////	

#define MAX_LOADSTRING 100

// Global Variables:
HANDLE g_hMap = NULL;
HINSTANCE g_hInst;								// current instance
HWND _g_hWnd;
char szTitle[MAX_LOADSTRING];								// The title bar text
char szWindowClass[MAX_LOADSTRING];								// The title bar text
BOOL g_bActiveApp = FALSE;
char g_AgentAddr[16];
WORD g_AgentPort;
char g_PATCHVERSION[256];
#ifdef _TW_LOCAL_
char g_szHeroIDName[21];
char g_szHeroKey[21];
#else
char g_szHeroIDName[MAX_NAME_LENGTH+1];
#endif
int	g_nServerSetNum;
ScriptCheckValue g_Check;


#ifdef _WIN32
CComModule _Module; 
BEGIN_OBJECT_MAP(ObjectMap) 
END_OBJECT_MAP() 
#endif

// Foward declarations of functions included in this code module:
BOOL				InitClient();
static void			HandleEvent( const SDL_Event& );
void LeaveClientApplication();
BOOL EnterClientApplication();

//BOOL CheckParameter(LPSTR parameter);
BOOL	GetPatchVersion();




#ifdef _WIN32
void ClearDirectory( LPCTSTR pStrName )
{
	WIN32_FIND_DATA FindFileData;
	char buf[MAX_PATH];
	wsprintf( buf, "%s\\*", pStrName );

	HANDLE hFind = FindFirstFile( buf, &FindFileData);

	if( hFind == INVALID_HANDLE_VALUE ) return;

	while( 1 )
	{
		if( FindFileData.dwFileAttributes == FILE_ATTRIBUTE_DIRECTORY )
		{
			if( strcmp( FindFileData.cFileName, "." ) != 0 &&
				strcmp( FindFileData.cFileName, ".." ) != 0 )
			{
				wsprintf( buf, "%s\\%s", pStrName, FindFileData.cFileName );
				ClearDirectory( buf );
				RemoveDirectory( buf );
			}
		}
		else
		{
			wsprintf( buf, "%s\\%s", pStrName, FindFileData.cFileName );
			DeleteFile( buf );
		}
		if( FindNextFile( hFind, &FindFileData ) == FALSE )
			break;
	}
	FindClose( hFind );	
}
#else
// A Windows path as this system's, in the case found on disk (platform/src/files.cpp).
std::string luna_resolve_path( const char* windowsPath );

// Deletes what is in the folder (not the folder itself), as the Windows version does (#89).
void ClearDirectory( LPCTSTR pStrName )
{
	std::error_code error;
	const std::filesystem::path folder( luna_resolve_path( pStrName ) );

	for( std::filesystem::directory_iterator entry( folder, error ), last; !error && entry != last; entry.increment( error ) )
	{
		std::filesystem::remove_all( entry->path(), error );
	}
}
#endif

// The entry point: SDL3's (SDL_main.h), which gives Windows its WinMain and calls main with the
// command line as UTF-8 arguments (#85).
int main( int argc, char* argv[] )
{
#ifndef _WIN32
	// The app bundle passes the start token itself (#89).
	StartFolder::Prepare( argc, argv );
#endif

#ifdef _WIN32
	// The web pages the game shows (cBrowser) are ActiveX controls in ATL's host window.
	GUID guid; 
	AtlAxWinInit(); 
	_Module.Init(ObjectMap, GetModuleHandle( NULL ), &guid); 
#endif

#ifdef _TW_LOCAL_
	if( argc > 2 )
	{
		SafeStrCpy( g_szHeroIDName, argv[1], sizeof( g_szHeroIDName ) );
		SafeStrCpy( g_szHeroKey, argv[2], sizeof( g_szHeroKey ) );
	}
#endif

	SetScriptCheckValue( g_Check );

	// The launcher starts the client with this token first.
	char commandToken[MAX_PATH]={0,};
	if( argc > 1 )
		SafeStrCpy( commandToken, argv[1], sizeof( commandToken ) );

#ifdef _KOR_WEBLAUNCHER_

#ifdef _GMTOOL_
	{
		FILE* fpLog = NULL;
		fpLog = fopen( "./ClientStartLog.txt", "a+" );
		if( fpLog )
		{
			SYSTEMTIME sysTime;
			GetLocalTime( &sysTime );

			fprintf( fpLog, "[%04d-%02d-%02d %02d:%02d:%02d] Execute Command Line :", 
				sysTime.wYear, sysTime.wMonth, sysTime.wDay, sysTime.wHour, sysTime.wMinute, sysTime.wSecond );
			for( int i = 1; i < argc; ++i )
				fprintf( fpLog, " %s", argv[i] );
			fprintf( fpLog, "\n" );

			fclose( fpLog );
		}	
	}
#endif

	if( argc < 3 )
	{
		// The home page
		ShellExecute( 0, "open", "explorer", "http://lunaplus.enpang.com/", 0, SW_SHOWNORMAL );
		return 0;
	}

	TITLE->SetLoginKey(argv[2]);
#endif

	FILE* fp = NULL;

#ifndef _TW_LOCAL_
#ifndef _GMTOOL_
	if( strcmp( commandToken, "anrgideoqkr" ) != 0)
	{
		ClientWindow::ShowMessage( "You should not execute directly this file!!", "Error!!" );
		return 0;
	}

#endif
#endif
	if(!EnterClientApplication()) return 0;



	DeleteFile("Debug.txt");
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
	//_CrtMemDumpAllObjectsSince(0);
	
	fp = fopen("_DONOTUSEENGINEPACK","r");
	if(fp)
	{
		g_bUsingEnginePack = FALSE;
		fclose(fp);
	}
 
	// Initialize global strings
	GetPatchVersion();

	GAMERESRCMNGR->LoadGameDesc();

	// --capture <scenes file>: capture mode (#88), after the token. After the game's settings,
	// which the scenes file can change.
	if( ! CaptureMode::Configure( argc, argv ) )
	{
		LeaveClientApplication();
		return 0;
	}


#ifdef _KOR_
#ifdef _TESTCLIENT_
	sprintf(szTitle,"루나플러스(TEST) %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__,g_CLIENTVERSION,g_PATCHVERSION);
	sprintf(szWindowClass,"루나플러스(TEST) %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__, g_CLIENTVERSION,g_PATCHVERSION);
#elif _GMTOOL_
	sprintf(szTitle,"루나플러스[GM_TOOL] %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__,g_CLIENTVERSION,g_PATCHVERSION);
	sprintf(szWindowClass,"루나플러스[GM_TOOL] %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__, g_CLIENTVERSION,g_PATCHVERSION);
#else
	sprintf(szTitle,"루나플러스");
	sprintf(szWindowClass,"루나플러스");
#endif
#else
#ifdef _TESTCLIENT_
	sprintf(szTitle,"LUNA Online(TEST) %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__,g_CLIENTVERSION,g_PATCHVERSION);
	sprintf(szWindowClass,"LUNA Online(TEST) %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__, g_CLIENTVERSION,g_PATCHVERSION);
#elif _GMTOOL_
	sprintf(szTitle,"LUNA Online[GM_TOOL] %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__,g_CLIENTVERSION,g_PATCHVERSION);
	sprintf(szWindowClass,"LUNA Online[GM_TOOL] %s %s ExeVer:%s PatchVer:%s",__DATE__,__TIME__, g_CLIENTVERSION,g_PATCHVERSION);
#else
	sprintf(szTitle,"LUNA Online");
	sprintf(szWindowClass,"LUNA Online");
#endif
#endif

	GAMERESRCMNGR->LoadDeveloperInfo();
	// quest data load
	QUESTMGR->LoadQuestString( "./system/Resource/QuestString.bin" );
	QUESTMGR->LoadQuestScript( "./system/Resource/QuestScript.bin" );
	//QUESTMGR->LoadNewbieGuide( "./system/Resource/NewbieGuide.bin" );
	QUESTMGR->LoadQuestNpc( "./system/Resource/QuestNpcList.bin" );

	// Perform application initialization:
	if (!InitClient()) 
	{
		ClientWindow::Destroy();
		LeaveClientApplication();
		return FALSE;
	}


#ifdef _ERROR_REPORT_
	// 요렇게 걸어놓으시면 됩니다.
	INIT_DUMP_HANDLER init;
	memset( &init, 0, sizeof(init));
	init.iBuildNum	=	1;
	init.dumpType	=	MiniDumpNormal;
	strcpy( init.szFtpServerIP, "218.234.20.167");				// 여기에 ftp 서버 ip 넣는다.
	init.iFtpServerPort	=	21;
	strcpy( init.szUserName, "lunasrv_ftp");
	strcpy( init.szPass, "fnskeksehrftp~!");
	init.hApplicationInstance = GetModuleHandle( NULL );
	init.bUseDescriptionDialog = TRUE;

	InitErrorDumpHandler(NULL);		// szFtpServerIP == NULL 일 경우 dump 만 생성.

	SetUnhandledExceptionFilter( ErrorDumpHandler);
#endif

	// The main loop: the window's events, what has arrived from the server, then a frame.
	for(;;)
	{
		SDL_Event event;
		while( SDL_PollEvent( &event ) )
		{
			HandleEvent( event );
		}

		NETWORK->Process();

		if(MAINGAME->Process() == -1)
			break;
	}

	ClientWindow::Destroy();

	LeaveClientApplication();

	return 0;
}


#if defined(_GMTOOL_) || defined(_TESTCLIENT_)
// The GM and test tools' dialogs are Win32 dialogs: they get their keys (Tab, Enter) before SDL
// takes the messages.
static bool SDLCALL ToolDialogMessageHook( void* userdata, MSG* msg )
{
#ifdef _GMTOOL_
	return ! GMTOOLMGR->IsGMDialogMessage( msg );
#else
	return ! TSTOOLMGR->IsTSDialogMessage( msg );
#endif
}
#endif

BOOL InitClient()
{
#ifdef _WIN32
	g_hInst = GetModuleHandle( NULL );
#endif

	const DISPLAY_INFO& dispInfo = GAMERESRCMNGR->GetResolution();

	ClientWindow::eMode mode = ClientWindow::eMode_Window;
	if( GAMERESRCMNGR->m_GameDesc.bBorderless )
		mode = ClientWindow::eMode_Borderless;
	else if( dispInfo.dispType != WINDOW_WITH_BLT )
		mode = ClientWindow::eMode_FullScreen;

	if( ! ClientWindow::Create( szTitle, int( dispInfo.dwWidth ), int( dispInfo.dwHeight ), mode ) )
	{
		return FALSE;
	}

	// Win32: DirectX 9, the GDI text and the web pages use the window's handle (see ClientWindow.h).
	_g_hWnd = ClientWindow::GetNativeHandle();

	// Whether the game is active from the start. WM_ACTIVATEAPP told it while the window was
	// created; SDL's focus event only comes once events are read, after MAINGAME->Init has asked
	// for the title music, which plays only in the active game (CMHAudioManager::PlayBGM, #86).
	g_bActiveApp = ( SDL_GetWindowFlags( ClientWindow::Get() ) & SDL_WINDOW_INPUT_FOCUS ) ? TRUE : FALSE;

	// Capture mode runs the same with or without the focus (the inactive game sleeps each frame).
	if( CaptureMode::IsActive() )
		g_bActiveApp = TRUE;

#if defined(_GMTOOL_) || defined(_TESTCLIENT_)
	INITCOMMONCONTROLSEX icex;
	icex.dwSize = sizeof( icex );
	icex.dwICC	= ICC_DATE_CLASSES;
	InitCommonControlsEx( &icex );
	SDL_SetWindowsMessageHook( ToolDialogMessageHook, 0 );
#endif

	CURSOR->Init();

	CoInitialize(NULL);

#ifndef _LOGOWINDOW_
	PlayCutscene("logo.avi",g_hInst);
#endif

	//////////////////////////////////////////////////////////////////////////
	// MAININIT
	MAINGAME->Init(_g_hWnd);
		
#ifndef _TESTCLIENT_
	MAINGAME->SetGameState(eGAMESTATE_CONNECT);
#else
	TSTOOLMGR->CreateTSDialog();

	int initKind = eGameInInitKind_Login;
	MAINGAME->SetGameState(eGAMESTATE_GAMEIN,&initKind,sizeof(int));
#endif                 

#ifdef _GMTOOL_
	GMTOOLMGR->CreateGMDialog();
#endif
	
	
	return TRUE;
}


// Alt+F4, and the window's close button. Was WM_SYSKEYDOWN's VK_F4: on the title screen the game
// ends, at character select and creation it asks first, and in the game nothing happens (the
// Win32 window had no close button, CS_NOCLOSE).
static void HandleCloseRequest()
{
	switch( MAINGAME->GetCurStateNum() )
	{
	case eGAMESTATE_TITLE:
		MAINGAME->SetGameState( eGAMESTATE_END );
		break;

	case eGAMESTATE_CHARSELECT:
	case eGAMESTATE_CHARMAKE:
		WINDOWMGR->MsgBox( MBI_EXIT, MBT_YESNO, RESRCMGR->GetMsg( 263 ) );
		break;
	}
}

// The keys held, for a mouse event (sMOUSEINFO::nKey).
static int GetMouseKeys()
{
	const SDL_Keymod mod = SDL_GetModState();
	int keys = 0;
	if( mod & SDL_KMOD_CTRL )	keys |= eMK_CONTROL;
	if( mod & SDL_KMOD_SHIFT )	keys |= eMK_SHIFT;
	return keys;
}

// The window's events, which were Win32 messages to WndProc until #85.
static void HandleEvent( const SDL_Event& event )
{
	// Capture mode drives the game itself: the mouse, the keyboard and the focus are ignored, so
	// nothing a person does at the machine changes the scenes (#88).
	if( CaptureMode::IsActive() )
	{
		switch( event.type )
		{
		case SDL_EVENT_WINDOW_FOCUS_LOST:
		case SDL_EVENT_MOUSE_MOTION:
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
		case SDL_EVENT_MOUSE_WHEEL:
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
		case SDL_EVENT_TEXT_INPUT:
			return;
		}
	}

	switch( event.type )
	{
	// The game asked to end (ClientWindow::RequestQuit, was WM_CLOSE), or the system did.
	case SDL_EVENT_QUIT:
		MAINGAME->SetGameState( eGAMESTATE_END );
		break;

	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		HandleCloseRequest();
		break;

	// Was WM_ACTIVATEAPP and WM_ACTIVATE.
	case SDL_EVENT_WINDOW_FOCUS_GAINED:
		g_bActiveApp = TRUE;
		AUDIOMGR->MuteBGM( FALSE );

		// What was typed while the game wasn't active doesn't count.
		g_UserInput.GetKeyboard()->ClearKeyState();
		g_UserInput.GetKeyboard()->UpdateKeyboardState();
		OBJECTMGR->SetAllNameShow( FALSE );
		break;

	case SDL_EVENT_WINDOW_FOCUS_LOST:
		g_bActiveApp = FALSE;
		AUDIOMGR->MuteBGM( TRUE );
		break;

#if defined(_GMTOOL_) || defined(_TESTCLIENT_)
	case SDL_EVENT_WINDOW_MOVED:
#ifdef _GMTOOL_
		GMTOOLMGR->SetPositionByMainWindow();
#else
		TSTOOLMGR->SetPositionByMainWindow();
		TSTOOLMGR->SetPositionByOutputWindow();
#endif
		break;
#endif

	case SDL_EVENT_MOUSE_MOTION:
		{
			int x = 0, y = 0;
			ClientWindow::ToPixels( event.motion.x, event.motion.y, x, y );
			MOUSE->OnMotion( x, y );
		}
		break;

	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		{
			int x = 0, y = 0;
			ClientWindow::ToPixels( event.button.x, event.button.y, x, y );
			MOUSE->OnButtonEvent( event.button.button, event.button.down, event.button.clicks, x, y, GetMouseKeys() );
		}
		break;

	case SDL_EVENT_MOUSE_WHEEL:
		{
			float wheel = event.wheel.y;
			if( event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED )
				wheel = -wheel;
			MOUSE->OnWheel( int( wheel * MOUSE_WHEEL_DELTA ) );
		}
		break;

	case SDL_EVENT_KEY_DOWN:
		{
			const DWORD key = KeyFromScancode( event.key.scancode );

			// Alt+F4 (was WM_SYSKEYDOWN's VK_F4).
			if( event.key.scancode == SDL_SCANCODE_F4 && ( event.key.mod & SDL_KMOD_ALT ) )
			{
				if( ! event.key.repeat )
					HandleCloseRequest();
			}

			// The game's hotkeys go by keys going down and up, without auto-repeat, as they came
			// from DirectInput.
			if( ! event.key.repeat )
				g_UserInput.GetKeyboard()->OnKeyEvent( key, TRUE );

			// The edit boxes get auto-repeat, as they did with WM_KEYDOWN. With Alt held, or F10,
			// Windows sent WM_SYSKEYDOWN instead, which they didn't get.
			if( ! ( event.key.mod & SDL_KMOD_ALT ) && event.key.scancode != SDL_SCANCODE_F10 )
			{
				CHATMGR->OnKeyDown( key );
				CIMEWND->OnKeyDown( key );
			}
		}
		break;

	case SDL_EVENT_KEY_UP:
		g_UserInput.GetKeyboard()->OnKeyEvent( KeyFromScancode( event.key.scancode ), FALSE );
		break;

	// Was WM_CHAR.
	case SDL_EVENT_TEXT_INPUT:
		CHATMGR->OnText( event.text.text );
		CIMEWND->OnText( event.text.text );
		break;
	}
}



BOOL GetPatchVersion()
{
	CMHFile file;
	if(!file.Init("LunaVerInfo.ver", "r"))
		return FALSE;
	strcpy(g_PATCHVERSION, file.GetString());

	return TRUE;
}

BOOL EnterClientApplication()
{
#ifndef _GMTOOL_
    g_hMap = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 1024, "LUNA Online Client Application");
    if(g_hMap != NULL && GetLastError() == ERROR_ALREADY_EXISTS) 
    { 
		CloseHandle(g_hMap); 
		g_hMap = NULL;
		return FALSE;
    }
#endif

	return TRUE;
}


void LeaveClientApplication()
{//taiyo
	if(g_hMap)
	{
		CloseHandle(g_hMap);
		g_hMap = NULL;
	}	
}


//pjslocal
#ifdef TAIWAN_LOCAL
int is_big5(BYTE *str)
{
	if( str[0] & 0x80 )
	{
		if ( str[0] == 0xa2)
		{
			if( str[1]>= 0xaf && str[1]<= 0xb8 )
				return 1;
			else if( str[1] >= 0xcf && str[1] <= 0xff )
				return 1;
		} 
		if ( str[0] == 0xa3)
		{
			if( str[1]>=0x43 && str[1]<=0xff )
				return 1;
		}

		if ( str[0] == 0xa4)
		{
			if( str[1] >= 0x40 && str[1] <= 0xff )
				return 1;
		}

		if ( str[0] >= 0xa5 && str[0] <= 0xc5 )
			return 1;

		if ( str[0] == 0xc6 )
		{
			if( str[1] >= 0x00 && str[1] <= 0x7e )
				return 1;
		}
	}
	else
	{
		return 1;
	}
	return 0;
}

#endif

