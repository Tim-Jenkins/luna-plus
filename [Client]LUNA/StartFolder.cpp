#include "stdafx.h"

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
