// Files for the Linux server build (#12).
#include <windows.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <vector>
#include <algorithm>
#include <dirent.h>
#include <strings.h>

#undef fopen	// luna_compat.h points it here

namespace
{
	bool Exists(const std::string& path)
	{
		struct stat status;
		return lstat(path.c_str(), &status) == 0;
	}

	// The entry of a directory named like name in any case, or "" if there is none.
	std::string FindIgnoringCase(const std::string& directory, const std::string& name)
	{
		std::string found;
		if (DIR* listing = opendir(directory.empty() ? "." : directory.c_str()))
		{
			while (dirent* entry = readdir(listing))
				if (strcasecmp(entry->d_name, name.c_str()) == 0)
				{
					found = entry->d_name;
					break;
				}
			closedir(listing);
		}
		return found;
	}
}

// A Windows path as a Linux one: backslashes become slashes, and each part of the path that
// doesn't exist as written takes the name of an entry that matches it in any case, as Windows
// would find it. From the first part that matches nothing, the rest stays as written, so a file
// to be created keeps its name.
std::string luna_resolve_path(const char* windowsPath)
{
	std::string path(windowsPath);
	std::replace(path.begin(), path.end(), '\\', '/');
	if (path.empty() || Exists(path))
		return path;

	std::string resolved = path[0] == '/' ? "/" : "";
	size_t start = path[0] == '/' ? 1 : 0;
	bool matching = true;
	while (start <= path.size())
	{
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		std::string part = path.substr(start, end - start);
		if (!part.empty())
		{
			const std::string directory = resolved.empty() ? "" : resolved;
			if (matching && part != "." && part != ".." && !Exists(directory + part))
			{
				const std::string found = FindIgnoringCase(directory.empty() ? "." : directory, part);
				if (found.empty())
					matching = false;
				else
					part = found;
			}
			resolved += part;
			if (end < path.size())
				resolved += '/';
		}
		start = end + 1;
	}
	return resolved;
}

FILE* luna_fopen(const char* path, const char* mode)
{
	return path ? fopen(luna_resolve_path(path).c_str(), mode) : fopen(path, mode);
}

int luna_access(const char* path, int mode)
{
	return path ? access(luna_resolve_path(path).c_str(), mode) : access(path, mode);
}

BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES)
{
	if (mkdir(luna_resolve_path(path).c_str(), 0777) == 0)
		return TRUE;
	SetLastError(errno == EEXIST ? ERROR_ALREADY_EXISTS : DWORD(errno));
	return FALSE;
}

char* _fullpath(char* absolutePath, const char* path, size_t size)
{
	if (!path || !absolutePath || size == 0)
		return NULL;

	std::string full;
	if (path[0] != '/' && path[0] != '\\')
	{
		char directory[4096];
		if (!getcwd(directory, sizeof(directory)))
			return NULL;
		full = directory;
		full += '/';
	}
	full += path;

	// Resolve "." and ".." one name at a time; Windows' separator is accepted too.
	std::vector<std::string> names;
	std::string name;
	for (size_t i = 0; i <= full.size(); ++i)
	{
		const char c = i < full.size() ? full[i] : '/';
		if (c != '/' && c != '\\')
		{
			name += c;
			continue;
		}
		if (name == "..")
		{
			if (!names.empty())
				names.pop_back();
		}
		else if (!name.empty() && name != ".")
			names.push_back(name);
		name.clear();
	}

	std::string result;
	for (const std::string& n : names)
		result += "/" + n;
	if (result.empty())
		result = "/";
	if (result.size() >= size)
		return NULL;
	memcpy(absolutePath, result.c_str(), result.size() + 1);
	return absolutePath;
}

void _splitpath(const char* path, char* drive, char* directory, char* fileName, char* extension)
{
	const char* nameStart = path;
	for (const char* c = path; *c; ++c)
		if (*c == '/' || *c == '\\')
			nameStart = c + 1;
	const char* dot = strrchr(nameStart, '.');
	const char* nameEnd = dot ? dot : nameStart + strlen(nameStart);

	if (drive)
		drive[0] = 0;
	if (directory)
	{
		const size_t length = std::min(size_t(nameStart - path), size_t(_MAX_DIR - 1));
		memcpy(directory, path, length);
		directory[length] = 0;
	}
	if (fileName)
	{
		const size_t length = std::min(size_t(nameEnd - nameStart), size_t(_MAX_FNAME - 1));
		memcpy(fileName, nameStart, length);
		fileName[length] = 0;
	}
	if (extension)
	{
		strncpy(extension, nameEnd, _MAX_EXT - 1);
		extension[_MAX_EXT - 1] = 0;
	}
}
