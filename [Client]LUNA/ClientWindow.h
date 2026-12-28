#pragma once

// The client's window, on SDL3 (#85). It replaced the Win32 window, WinMain's message loop and
// the Win32 calls the game made on its window (PostMessage, SetFocus, SetCursorPos, MessageBox).
//
// The renderer (SDL3's GPU API, #88) finds this SDL window from its handle (GetNativeHandle) and
// draws into it.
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

	// The window's handle, which the game passes to the renderer. On Windows it is the Win32 window
	// (HWND), which the GDI text measure and the web pages the game shows (cBrowser, ActiveX) use
	// too; elsewhere there is no native handle the game needs, and it is the SDL_Window itself.
	HWND GetNativeHandle();

	// The primary screen's size, in the window's units, for a borderless window that covers it.
	// Returns FALSE, leaving width and height as they are, if SDL can't tell.
	BOOL GetScreenSize( int& width, int& height );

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
