#include "stdafx.h"
#include "StartFolder.h"

#ifdef _WIN32
// Every data path the client uses is relative to its install folder, and some global objects
// load files in their constructors, before WinMain. Switch to the exe's folder first, so the
// game also starts from another folder or from a shortcut whose "Start in" is elsewhere (#7).
// init_seg(lib) runs this before the program's own (user) global constructors.
#pragma warning(disable: 4073)
#pragma init_seg(lib)

namespace
{
	struct StartInInstallFolder
	{
		StartInInstallFolder()
		{
			char exePath[MAX_PATH] = {0,};

			if(GetModuleFileName(NULL, exePath, MAX_PATH))
			{
				if(char* const slash = strrchr(exePath, '\\'))
				{
					*slash = 0;
					SetCurrentDirectory(exePath);
				}
			}
		}
	};

	StartInInstallFolder startInInstallFolder;
}
#else
// On macOS the game data is not in the app (#89, docs/adr/0008-macos-game-data-outside-the-app.md).
// The client starts in the data folder, the first of:
//  1. $LUNA_DATA_DIR
//  2. the DataFolder setting (defaults write io.github.tim-jenkins.lunaplus DataFolder <folder>)
//  3. in the app bundle, ~/Library/Application Support/LunaPlus/GameData
// Otherwise (the plain program, build/macos/bin/LUNAClient) it stays in the current folder, as
// before. This file is first in the client's sources: macOS runs a program's global constructors
// in link order, and some of them load files.
#include <unistd.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <mach-o/dyld.h>
#include <CoreFoundation/CoreFoundation.h>
#include "UserData.h"

namespace
{
	const char* const kStartToken = "anrgideoqkr";
	const char* const kBundleIdentifier = "io.github.tim-jenkins.lunaplus";

	std::string gDataFolder;	// where the client started, "" for the current folder
	std::string gWhereFrom;		// how gDataFolder was chosen, for the message if it has no data

	std::string ExpandHome( const std::string& path )
	{
		if( 0 == path.compare( 0, 2, "~/" ) )
		{
			if( const char* const home = getenv( "HOME" ) )
				return std::string( home ) + path.substr( 1 );
		}
		return path;
	}

	// The DataFolder setting, or "".
	std::string DataFolderSetting()
	{
		std::string folder;
		const CFStringRef application = CFStringCreateWithCString( 0, kBundleIdentifier, kCFStringEncodingUTF8 );
		if( const CFPropertyListRef value = CFPreferencesCopyAppValue( CFSTR( "DataFolder" ), application ) )
		{
			char path[PATH_MAX] = { 0 };
			if( CFGetTypeID( value ) == CFStringGetTypeID() &&
				CFStringGetFileSystemRepresentation( (CFStringRef)value, path, sizeof( path ) ) )
			{
				folder = path;
			}
			CFRelease( value );
		}
		CFRelease( application );
		return folder;
	}

	BOOL IsFolder( const std::string& path )
	{
		struct stat info;
		return 0 == stat( path.c_str(), &info ) && S_ISDIR( info.st_mode );
	}

	// A client folder has Data and System (the file system usually ignores case).
	BOOL HasGameData( const std::string& folder )
	{
		return IsFolder( folder + "/Data" ) && IsFolder( folder + "/System" );
	}

	// stdout and stderr to the log folder when nobody reads them (the app started from Finder).
	void RedirectOutput()
	{
		if( isatty( STDERR_FILENO ) )
			return;

		char path[MAX_PATH] = { 0 };
		UserData::GetWritePath( path, sizeof( path ), "Log\\LunaPlus.log" );
		if( freopen( path, "w", stderr ) )
		{
			setvbuf( stderr, 0, _IONBF, 0 );
			dup2( STDERR_FILENO, STDOUT_FILENO );
			setvbuf( stdout, 0, _IOLBF, 0 );
		}
	}

	// Says the data folder has no game data, and quits.
	void ReportNoGameData()
	{
		const std::string message =
			"LunaPlus needs the LUNA Online game data, which it doesn't include. It looked in\n\n" + gDataFolder +
			"\n\n(" + gWhereFrom + ") and found no Data and System folders there.\n\n"
			"Put a copy of the game's client folder there, or choose another folder with\n"
			"  defaults write " + kBundleIdentifier + " DataFolder /path/to/folder\n"
			"See docs/macos.md in the luna-plus repository.";
		fprintf( stderr, "%s\n", message.c_str() );
		if( StartFolder::InAppBundle() )
			SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_ERROR, "LunaPlus: no game data", message.c_str(), 0 );
		exit( 1 );
	}

	struct StartInDataFolder
	{
		StartInDataFolder()
		{
			if( const char* const environment = getenv( "LUNA_DATA_DIR" ) )
			{
				if( *environment )
				{
					gDataFolder = ExpandHome( environment );
					gWhereFrom = "LUNA_DATA_DIR";
				}
			}

			if( gDataFolder.empty() )
			{
				const std::string setting = DataFolderSetting();
				if( ! setting.empty() )
				{
					gDataFolder = ExpandHome( setting );
					gWhereFrom = std::string( "the DataFolder setting of " ) + kBundleIdentifier;
				}
			}

			if( gDataFolder.empty() && StartFolder::InAppBundle() )
			{
				if( char* const prefPath = SDL_GetPrefPath( NULL, "LunaPlus" ) )
				{
					gDataFolder = std::string( prefPath ) + "GameData";
					gWhereFrom = "the default folder";
					SDL_free( prefPath );
				}
			}

			if( StartFolder::InAppBundle() )
				RedirectOutput();

			// Before the other global constructors, some of which read the data.
			if( ! gDataFolder.empty() )
			{
				if( ! HasGameData( gDataFolder ) )
					ReportNoGameData();
				chdir( gDataFolder.c_str() );
			}
		}
	};

	StartInDataFolder startInDataFolder;
}

BOOL StartFolder::InAppBundle()
{
	char path[PATH_MAX] = { 0 };
	uint32_t size = sizeof( path );
	if( 0 != _NSGetExecutablePath( path, &size ) )
		return FALSE;
	return 0 != strstr( path, ".app/Contents/MacOS/" );
}

void StartFolder::Prepare( int& argc, char**& argv )
{
	// The launcher started the client with the token first; the app is its own launcher (#83).
	if( InAppBundle() && ( argc < 2 || 0 != strcmp( argv[1], kStartToken ) ) )
	{
		static std::vector< char* > arguments;
		arguments.assign( argv, argv + argc );
		arguments.insert( arguments.begin() + ( argc ? 1 : 0 ), const_cast< char* >( kStartToken ) );
		arguments.push_back( 0 );
		argv = &arguments[0];
		argc = int( arguments.size() ) - 1;
	}
}
#endif
