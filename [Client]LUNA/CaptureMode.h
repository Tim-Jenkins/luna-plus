#pragma once

// Capture mode (#88): a way of starting the client that visits each reference scene in a scenes
// file in turn, saves its image as a PNG, and quits. The images are the standard a renderer is
// judged against: they are captured with DirectX 9, then with the new renderer, and compared
// (tools/reference-scenes, docs/reference-scenes.md).
//
// Started with the option --capture <scenes file> after the launcher's token, or the environment
// variable LUNA_CAPTURE=<scenes file>. --capture-out <folder> (or LUNA_CAPTURE_OUT) names where
// the images and capture.log go; by default the user's folder, %LOCALAPPDATA%\LunaPlus\capture.
// Without either, nothing here does anything.
//
// While it runs, the client logs in by itself (title, login, character select), takes no mouse or
// keyboard input, and stays active when it loses the focus. In the game it moves the hero with the
// GM move command, which the server takes only from accounts with UserLevel 2 or 3.
namespace CaptureMode
{
	// Reads the options and the scenes file. FALSE if capture mode was asked for and the scenes
	// file can't be read (the reason has been shown); the client should then end.
	BOOL Configure( int argc, char* argv[] );

	BOOL IsActive();

	// Called each frame by CMainGame::Process: at its start (after its sleeps), after the frame
	// has been drawn and before it is presented (where the scenes are visited and captured), and
	// after it has been presented.
	void OnFrameStart();
	void OnFrameRendered();
	void OnFramePresented();
}
