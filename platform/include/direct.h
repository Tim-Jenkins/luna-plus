// direct.h for the macOS client (#89): MSVC's directory calls. Paths are Windows paths, as for
// the file calls in windows.h (see luna_resolve_path in platform/src/files.cpp).
#pragma once
#include <windows.h>
#include <unistd.h>

static inline int _mkdir(const char* path) { return CreateDirectoryA(path, NULL) ? 0 : -1; }
static inline char* _getcwd(char* buffer, int size) { return GetCurrentDirectoryA((DWORD)size, buffer) ? buffer : NULL; }
static inline int _chdir(const char* path) { return SetCurrentDirectoryA(path) ? 0 : -1; }
#define mkdir _mkdir
#define getcwd _getcwd
#define chdir _chdir
