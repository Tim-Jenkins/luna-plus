// Files for the Linux server build (#12).
#include <windows.h>
#include "objects.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>
#include <vector>
#include <algorithm>
#include <dirent.h>
#include <strings.h>

#undef fopen	// luna_compat.h points these here
#undef stat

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

int luna_stat(const char* path, struct stat* status)
{
	return path ? stat(luna_resolve_path(path).c_str(), status) : stat(path, status);
}

DWORD GetFileAttributesA(LPCSTR path)
{
	struct stat status;
	if (!path || stat(luna_resolve_path(path).c_str(), &status) != 0)
	{
		SetLastError(ERROR_FILE_NOT_FOUND);
		return INVALID_FILE_ATTRIBUTES;
	}
	DWORD attributes = S_ISDIR(status.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
	if (!(status.st_mode & S_IWUSR))
		attributes |= FILE_ATTRIBUTE_READONLY;
	return attributes;
}

namespace
{
	// An open file behind a HANDLE; CloseHandle closes it.
	struct File : luna_platform::Object
	{
		int descriptor;
		explicit File(int fd) : descriptor(fd) {}
		~File() override { close(descriptor); }
		bool IsSignaled() const override { return false; }
	};

	File* ToFile(HANDLE handle)
	{
		File* file = dynamic_cast<File*>(luna_platform::FindHandle(handle));
		if (!file)
			SetLastError(ERROR_INVALID_HANDLE);
		return file;
	}

	DWORD ErrorFrom(int error)
	{
		switch (error)
		{
		case ENOENT: return ERROR_FILE_NOT_FOUND;
		case EEXIST: return ERROR_FILE_EXISTS;
		case EACCES: case EISDIR: return ERROR_ACCESS_DENIED;
		default: return DWORD(error);
		}
	}
}

HANDLE CreateFileA(LPCSTR path, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE)
{
	int flags = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
	switch (disposition)
	{
	case CREATE_NEW: flags |= O_CREAT | O_EXCL; break;
	case CREATE_ALWAYS: flags |= O_CREAT | O_TRUNC; break;
	case OPEN_ALWAYS: flags |= O_CREAT; break;
	case TRUNCATE_EXISTING: flags |= O_TRUNC; break;
	}
	const int fd = path ? open(luna_resolve_path(path).c_str(), flags | O_CLOEXEC, 0666) : -1;
	if (fd < 0)
	{
		SetLastError(path ? ErrorFrom(errno) : ERROR_FILE_NOT_FOUND);
		return INVALID_HANDLE_VALUE;
	}
	struct stat status;
	if (fstat(fd, &status) == 0 && S_ISDIR(status.st_mode))	// Windows opens no folder here
	{
		close(fd);
		SetLastError(ERROR_ACCESS_DENIED);
		return INVALID_HANDLE_VALUE;
	}
	return luna_platform::OpenHandle(new File(fd));
}

BOOL ReadFile(HANDLE handle, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED)
{
	if (read)
		*read = 0;
	File* file = ToFile(handle);
	if (!file)
		return FALSE;
	DWORD total = 0;
	while (total < size)	// to the end of the file, which is still success
	{
		const ssize_t got = ::read(file->descriptor, static_cast<char*>(buffer) + total, size - total);
		if (got < 0 && errno == EINTR)
			continue;
		if (got < 0)
		{
			SetLastError(ErrorFrom(errno));
			return FALSE;
		}
		if (got == 0)
			break;
		total += DWORD(got);
	}
	if (read)
		*read = total;
	return TRUE;
}

BOOL WriteFile(HANDLE handle, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED)
{
	if (written)
		*written = 0;
	File* file = ToFile(handle);
	if (!file)
		return FALSE;
	DWORD total = 0;
	while (total < size)
	{
		const ssize_t put = write(file->descriptor, static_cast<const char*>(buffer) + total, size - total);
		if (put < 0 && errno == EINTR)
			continue;
		if (put < 0)
		{
			SetLastError(ErrorFrom(errno));
			return FALSE;
		}
		total += DWORD(put);
	}
	if (written)
		*written = total;
	return TRUE;
}

DWORD GetFileSize(HANDLE handle, LPDWORD sizeHigh)
{
	File* file = ToFile(handle);
	struct stat status;
	if (!file || fstat(file->descriptor, &status) != 0)
		return INVALID_FILE_SIZE;
	if (sizeHigh)
		*sizeHigh = DWORD(uint64_t(status.st_size) >> 32);
	return DWORD(status.st_size);
}

BOOL DeleteFileA(LPCSTR path)
{
	if (unlink(luna_resolve_path(path).c_str()) == 0)
		return TRUE;
	SetLastError(ErrorFrom(errno));
	return FALSE;
}

DWORD SetFilePointer(HANDLE handle, LONG distance, PLONG distanceHigh, DWORD method)
{
	File* file = ToFile(handle);
	if (!file)
		return INVALID_SET_FILE_POINTER;
	// Without distanceHigh the distance is a signed 32-bit number; with it, the low half of a
	// 64-bit one.
	const int64_t offset = distanceHigh ? int64_t((uint64_t(uint32_t(*distanceHigh)) << 32) | uint32_t(distance)) : int64_t(distance);
	const int whence = method == FILE_BEGIN ? SEEK_SET : method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : -1;
	if (whence < 0)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return INVALID_SET_FILE_POINTER;
	}
	const off_t position = lseek(file->descriptor, off_t(offset), whence);
	if (position < 0)
	{
		SetLastError(errno == EINVAL ? ERROR_NEGATIVE_SEEK : ErrorFrom(errno));
		return INVALID_SET_FILE_POINTER;
	}
	if (distanceHigh)
		*distanceHigh = LONG(uint64_t(position) >> 32);
	SetLastError(ERROR_SUCCESS);	// a position whose low half is 0xFFFFFFFF is told apart this way
	return DWORD(position);
}

BOOL MoveFileA(LPCSTR existing, LPCSTR newName)
{
	const std::string from = luna_resolve_path(existing);
	const std::string to = luna_resolve_path(newName);
	if (access(from.c_str(), F_OK) != 0)
	{
		SetLastError(ErrorFrom(errno));
		return FALSE;
	}
	if (access(to.c_str(), F_OK) == 0)	// rename would replace it; Windows doesn't
	{
		SetLastError(ERROR_ALREADY_EXISTS);
		return FALSE;
	}
	if (rename(from.c_str(), to.c_str()) == 0)
		return TRUE;
	SetLastError(ErrorFrom(errno));
	return FALSE;
}

BOOL RemoveDirectoryA(LPCSTR path)
{
	if (rmdir(luna_resolve_path(path).c_str()) == 0)
		return TRUE;
	SetLastError(errno == ENOTEMPTY ? ERROR_DIR_NOT_EMPTY : ErrorFrom(errno));
	return FALSE;
}

DWORD GetTempPathA(DWORD size, LPSTR buffer)
{
	const char* directory = getenv("TMPDIR");
	std::string path = directory && *directory ? directory : "/tmp";
	if (path.back() != '/')
		path += '/';
	// As on Windows: the length without the terminator, or the size needed with it.
	if (!buffer || path.size() + 1 > size)
		return DWORD(path.size() + 1);
	memcpy(buffer, path.c_str(), path.size() + 1);
	return DWORD(path.size());
}

DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer)
{
	char directory[4096];
	if (!getcwd(directory, sizeof(directory)))
	{
		SetLastError(ErrorFrom(errno));
		return 0;
	}
	const size_t length = strlen(directory);
	if (!buffer || length + 1 > size)
		return DWORD(length + 1);	// the size needed, as on Windows
	memcpy(buffer, directory, length + 1);
	return DWORD(length);
}

BOOL SetCurrentDirectoryA(LPCSTR path)
{
	if (chdir(luna_resolve_path(path).c_str()) == 0)
		return TRUE;
	SetLastError(ErrorFrom(errno));
	return FALSE;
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
