#pragma once

// The client's window, on SDL3 (#85). It replaced the Win32 window, WinMain's message loop and
// the Win32 calls the game made on its window (PostMessage, SetFocus, SetCursorPos, MessageBox).
//
// DirectX 9 still draws into it through its Win32 handle (GetNativeHandle) until the renderer
// moves to SDL3's GPU API (#88).
namespace ClientWindow
{
	enum eMode
	{
		eMode_Window,		// a window with a frame, its client area the game's resolution
		eMode_Borderless,	// a window without a frame, covering the screen at its resolution
		eMode_FullScreen,	// the screen switched to the game's resolution (by the renderer, see Create)
	};

	// Starts SDL's video and creates the window, shown.
	BOOL Create( const char* title, int width, int height, eMode mode );
	void Destroy();

	SDL_Window* Get();

#ifdef _WIN32
	// Win32 only: the window's handle, for DirectX 9 (until #88), the GDI text (until FreeType)
	// and the web pages the game shows (cBrowser, ActiveX).
	HWND GetNativeHandle();
#endif

	// A position in the window, as SDL gives it, in the game's pixels.
	void ToPixels( float x, float y, int& pixelX, int& pixelY );

	// Moves the cursor to a position in the window, in the game's pixels.
	void WarpMouse( int x, int y );

	// Asks the game to end: the main loop gets SDL_EVENT_QUIT. Was PostMessage( WM_CLOSE ).
	void RequestQuit();

	// Whether the keys go to the game, and taking them back from a web page it shows.
	BOOL HasKeyboardFocus();
	void TakeKeyboardFocus();

	// A message box with an OK button, over the window if there is one. The text is in the game's
	// code page (CP949), as MessageBox took it.
	void ShowMessage( const char* text, const char* caption );
}
