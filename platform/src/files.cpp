// Files for the Linux server build (#12).
#include <windows.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <vector>
#include <algorithm>

BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES)
{
	if (mkdir(path, 0777) == 0)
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
