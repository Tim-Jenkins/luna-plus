#pragma once

// The folder the client starts in: the folder with the game data, since every data path is
// relative (StartFolder.cpp). On Windows that is the install folder. On macOS it is the data
// folder (docs/macos.md, docs/adr/0008-macos-game-data-outside-the-app.md).
namespace StartFolder
{
#ifndef _WIN32
	// Called first in main. In the app bundle (LunaPlus.app), puts the launcher's start token in
	// front of the arguments if it isn't there. (Before main, the app has switched to the data
	// folder, or told the player it found no game data and quit, and sent stdout and stderr to the
	// log folder if nobody reads them.)
	void Prepare( int& argc, char**& argv );

	// TRUE when the client runs from inside an app bundle (.../X.app/Contents/MacOS/).
	BOOL InAppBundle();
#endif
}
