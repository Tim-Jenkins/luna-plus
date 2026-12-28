#include "stdafx.h"
#include "ClientWindow.h"
#include "resource.h"

namespace
{
	SDL_Window* gWindow = 0;

	// Text in the game's code page as UTF-8, for SDL.
	std::string ToUtf8( const char* text )
	{
		if( ! text )
			return std::string();

#ifdef _WIN32
		// The ANSI code page, as the Win32 calls (MessageBoxA, CreateWindowA) took the text.
		const int wideLength = MultiByteToWideChar( CP_ACP, 0, text, -1, 0, 0 );
		if( wideLength <= 0 )
			return text;

		std::vector< wchar_t > wide( wideLength );
		MultiByteToWideChar( CP_ACP, 0, text, -1, &wide[0], wideLength );

		const int length = WideCharToMultiByte( CP_UTF8, 0, &wide[0], -1, 0, 0, 0, 0 );
		if( length <= 0 )
			return text;

		std::vector< char > utf8( length );
		WideCharToMultiByte( CP_UTF8, 0, &wide[0], -1, &utf8[0], length, 0, 0 );
		return &utf8[0];
#else
		// English only: the text is ASCII.
		return text;
#endif
	}
}

namespace ClientWindow
{
	BOOL Create( const char* title, int width, int height, eMode mode )
	{
#ifdef _WIN32
		// The game's icon, from the executable's resources (it was the window class's).
		char icon[16] = { 0 };
		sprintf( icon, "%d", IDI_GAMEICON );
		SDL_SetHint( SDL_HINT_WINDOWS_INTRESOURCE_ICON, icon );
		SDL_SetHint( SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, icon );
		// Alt+F4 is the game's to handle (see HandleCloseRequest in LUNAClient.cpp).
		SDL_SetHint( SDL_HINT_WINDOWS_CLOSE_ON_ALT_F4, "0" );
#endif
		// The game ends when it asks to (RequestQuit), not when its window is closed.
		SDL_SetHint( SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0" );
		// The click that activates the window counts, as it did in the Win32 window.
		SDL_SetHint( SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1" );

		if( ! SDL_Init( SDL_INIT_VIDEO ) )
		{
			ShowMessage( SDL_GetError(), "SDL_Init" );
			return FALSE;
		}

		// Full screen is drawn in a window without a frame too: the DirectX 9 renderer switches the
		// screen's resolution, and moves and sizes the window over the screen (CoD3DDevice::Create).
		SDL_WindowFlags flags = SDL_WINDOW_HIDDEN;
		if( mode != eMode_Window )
			flags |= SDL_WINDOW_BORDERLESS;

		gWindow = SDL_CreateWindow( ToUtf8( title ).c_str(), width, height, flags );
		if( ! gWindow )
		{
			ShowMessage( SDL_GetError(), "SDL_CreateWindow" );
			return FALSE;
		}

		SDL_ShowWindow( gWindow );

		if( mode == eMode_Window )
		{
			// The top of the frame at the top of the screen, so as much of the game shows as it can.
			// If the window is wider than the screen, as when the game's and the screen's resolutions
			// match, the client area lines up with the screen's left edge and the frame hangs off
			// (#7); otherwise the window is centred.
			int top = 0, left = 0, bottom = 0, right = 0;
			SDL_GetWindowBordersSize( gWindow, &top, &left, &bottom, &right );

			int x = SDL_WINDOWPOS_CENTERED;
			const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode( SDL_GetDisplayForWindow( gWindow ) );
			if( desktop && width + left + right > desktop->w )
				x = 0;

			SDL_SetWindowPosition( gWindow, x, top );
		}
		else
		{
			SDL_SetWindowPosition( gWindow, 0, 0 );
		}

		SDL_SyncWindow( gWindow );
		SDL_RaiseWindow( gWindow );

		// Text typed comes as SDL_EVENT_TEXT_INPUT the whole time: in chat mode a character typed
		// anywhere starts a chat message (CChatManager::OnText).
		SDL_StartTextInput( gWindow );
		return TRUE;
	}

	void Destroy()
	{
		if( gWindow )
		{
			SDL_StopTextInput( gWindow );
			SDL_DestroyWindow( gWindow );
			gWindow = 0;
		}

		SDL_Quit();
	}

	SDL_Window* Get()
	{
		return gWindow;
	}

	HWND GetNativeHandle()
	{
		if( ! gWindow )
			return 0;

#ifdef _WIN32
		return (HWND)SDL_GetPointerProperty( SDL_GetWindowProperties( gWindow ), SDL_PROP_WINDOW_WIN32_HWND_POINTER, 0 );
#else
		return (HWND)gWindow;
#endif
	}

	BOOL GetScreenSize( int& width, int& height )
	{
#ifdef _WIN32
		width = GetSystemMetrics( SM_CXSCREEN );
		height = GetSystemMetrics( SM_CYSCREEN );
		return TRUE;
#else
		// The game asks before it has a window (CGameResourceManager::LoadGameDesc), so SDL's video
		// may not be started yet.
		if( ! SDL_InitSubSystem( SDL_INIT_VIDEO ) )
			return FALSE;

		const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode( SDL_GetPrimaryDisplay() );
		if( mode )
		{
			width = mode->w;
			height = mode->h;
		}

		SDL_QuitSubSystem( SDL_INIT_VIDEO );
		return mode != 0;
#endif
	}

	void ToPixels( float x, float y, int& pixelX, int& pixelY )
	{
		const float density = gWindow ? SDL_GetWindowPixelDensity( gWindow ) : 1.0f;
		pixelX = int( x * density );
		pixelY = int( y * density );
	}

	void WarpMouse( int x, int y )
	{
		if( ! gWindow )
			return;

		const float density = SDL_GetWindowPixelDensity( gWindow );
		SDL_WarpMouseInWindow( gWindow, x / density, y / density );
	}

	void RequestQuit()
	{
		SDL_Event event;
		SDL_zero( event );
		event.type = SDL_EVENT_QUIT;
		SDL_PushEvent( &event );
	}

	BOOL HasKeyboardFocus()
	{
#ifdef _WIN32
		// Win32: a web page the game shows (cBrowser) is a child window, which can have the keys.
		return GetNativeHandle() && GetFocus() == GetNativeHandle();
#else
		return gWindow && SDL_GetKeyboardFocus() == gWindow;
#endif
	}

	void TakeKeyboardFocus()
	{
#ifdef _WIN32
		// Win32: from a web page the game shows (cBrowser), a child window.
		const HWND window = GetNativeHandle();
		if( window && GetFocus() != window )
		{
			SetFocus( window );
			SetActiveWindow( window );
		}
#endif
	}

	void ShowMessage( const char* text, const char* caption )
	{
		SDL_ShowSimpleMessageBox(
			0,
			ToUtf8( caption ? caption : "Error" ).c_str(),
			ToUtf8( text ).c_str(),
			gWindow );
	}
}
