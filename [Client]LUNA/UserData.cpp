#include "stdafx.h"
#include "UserData.h"
#ifdef _WIN32
#include <shlobj.h>
#endif

// The folder separator in the user's paths: Windows' or, elsewhere, '/' (#89).
#ifdef _WIN32
#define USER_PATH_SEPARATOR '\\'
#else
#define USER_PATH_SEPARATOR '/'
#endif

namespace
{
	// %LOCALAPPDATA%\LunaPlus, or "" if it can't be found. Elsewhere than Windows, SDL's folder for
	// the user's files: ~/Library/Application Support/LunaPlus on macOS.
	const char* GetRoot()
	{
		static char root[MAX_PATH] = {0};
		static bool found = false;

		if(! found)
		{
#ifdef _WIN32
			char appData[MAX_PATH] = {0};

			if(SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, appData)))
			{
				_snprintf(root, _countof(root) - 1, "%s\\LunaPlus", appData);
			}
#else
			if(char* const prefPath = SDL_GetPrefPath(NULL, "LunaPlus"))
			{
				lstrcpynA(root, prefPath, _countof(root));
				SDL_free(prefPath);

				// Without its trailing separator, as on Windows.
				const size_t length = strlen(root);
				if(0 < length && USER_PATH_SEPARATOR == root[length - 1])
				{
					root[length - 1] = 0;
				}
			}
#endif

			found = true;
		}

		return root;
	}

	// relativePath without a leading ".\" and with the user's separators.
	void Normalize(char* out, size_t outSize, const char* relativePath)
	{
		if(('.' == relativePath[0]) && ('/' == relativePath[1] || '\\' == relativePath[1]))
		{
			relativePath += 2;
		}

		lstrcpynA(out, relativePath, int(outSize));

		for(char* c = out; *c; ++c)
		{
			if('/' == *c || '\\' == *c)
			{
				*c = USER_PATH_SEPARATOR;
			}
		}
	}

#ifdef __APPLE__
	// ~/Library/Logs/LunaPlus, where macOS keeps programs' logs (Console shows them), or "".
	const char* GetLogRoot()
	{
		static char root[MAX_PATH] = {0};
		static bool found = false;

		if(! found)
		{
			if(const char* const home = getenv("HOME"))
			{
				_snprintf(root, _countof(root) - 1, "%s/Library/Logs/LunaPlus", home);
			}
			found = true;
		}

		return root;
	}

	// The logs: the Log folder and the error log, debug.txt (ErrorMsg.cpp). Without the folder.
	const char* LogFileName(const char* relative)
	{
		if(0 == strncasecmp(relative, "Log/", 4))
		{
			return relative + 4;
		}
		if(0 == strcasecmp(relative, "debug.txt"))
		{
			return relative;
		}
		return 0;
	}
#endif

	// root\relativePath, or false if there is no root or the path doesn't fit. On macOS the logs
	// go to ~/Library/Logs/LunaPlus instead (#89).
	bool MakeUserPath(char* out, size_t outSize, const char* relativePath)
	{
		const char* root = GetRoot();

		char relative[MAX_PATH] = {0};
		Normalize(relative, _countof(relative), relativePath);

#ifdef __APPLE__
		if(const char* const logName = LogFileName(relative))
		{
			if(*GetLogRoot())
			{
				const int length = _snprintf(out, outSize, "%s/%s", GetLogRoot(), logName);
				return 0 <= length && size_t(length) < outSize;
			}
		}
#endif

		if(0 == *root)
		{
			return false;
		}

		const int length = _snprintf(out, outSize, "%s%c%s", root, USER_PATH_SEPARATOR, relative);
		return 0 <= length && size_t(length) < outSize;
	}
}

void UserData::GetWritePath(char* out, size_t outSize, const char* relativePath)
{
	if(! MakeUserPath(out, outSize, relativePath))
	{
		lstrcpynA(out, relativePath, int(outSize));
		return;
	}

	char folder[MAX_PATH] = {0};
	lstrcpynA(folder, out, _countof(folder));

	if(char* const slash = strrchr(folder, USER_PATH_SEPARATOR))
	{
		*slash = 0;
#ifdef _WIN32
		SHCreateDirectoryExA(NULL, folder, NULL);
#else
		SDL_CreateDirectory(folder);
#endif
	}
}

void UserData::GetReadPath(char* out, size_t outSize, const char* relativePath, const char* installFolder)
{
	if(MakeUserPath(out, outSize, relativePath) &&
		INVALID_FILE_ATTRIBUTES != GetFileAttributesA(out))
	{
		return;
	}

	if(installFolder)
	{
		_snprintf(out, outSize - 1, "%s%c%s", installFolder, USER_PATH_SEPARATOR, relativePath);
		out[outSize - 1] = 0;
		return;
	}

	lstrcpynA(out, relativePath, int(outSize));
}
