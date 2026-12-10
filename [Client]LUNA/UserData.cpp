#include "stdafx.h"
#include "UserData.h"
#include <shlobj.h>

namespace
{
	// %LOCALAPPDATA%\LunaPlus, or "" if it can't be found.
	const char* GetRoot()
	{
		static char root[MAX_PATH] = {0};
		static bool found = false;

		if(! found)
		{
			char appData[MAX_PATH] = {0};

			if(SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, appData)))
			{
				_snprintf(root, _countof(root) - 1, "%s\\LunaPlus", appData);
			}

			found = true;
		}

		return root;
	}

	// relativePath without a leading ".\" and with '\' separators.
	void Normalize(char* out, size_t outSize, const char* relativePath)
	{
		if(('.' == relativePath[0]) && ('/' == relativePath[1] || '\\' == relativePath[1]))
		{
			relativePath += 2;
		}

		lstrcpynA(out, relativePath, int(outSize));

		for(char* c = out; *c; ++c)
		{
			if('/' == *c)
			{
				*c = '\\';
			}
		}
	}

	// root\relativePath, or false if there is no root or the path doesn't fit.
	bool MakeUserPath(char* out, size_t outSize, const char* relativePath)
	{
		const char* const root = GetRoot();

		if(0 == *root)
		{
			return false;
		}

		char relative[MAX_PATH] = {0};
		Normalize(relative, _countof(relative), relativePath);

		const int length = _snprintf(out, outSize, "%s\\%s", root, relative);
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

	if(char* const slash = strrchr(folder, '\\'))
	{
		*slash = 0;
		SHCreateDirectoryExA(NULL, folder, NULL);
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
		_snprintf(out, outSize - 1, "%s\\%s", installFolder, relativePath);
		out[outSize - 1] = 0;
		return;
	}

	lstrcpynA(out, relativePath, int(outSize));
}
