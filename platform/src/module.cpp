// Libraries loaded at run time, for the macOS client (#89): LoadLibraryA on dlopen.
//
// The client loads Executive.dll, and Executive loads Renderer.dll, Geometry.dll and
// FileStorage.dll, by those names. Here they are shared libraries next to the program, named the
// platform's way (libRenderer.dylib, libRenderer.so), as Windows looks for a DLL next to the
// program first; in a macOS app bundle, in its Frameworks folder.
// docs/adr/0006-macos-engine-libraries-are-dylibs.md.
#include <windows.h>
#include <dlfcn.h>
#include <string.h>
#include <string>
#include <strings.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace
{
#ifdef __APPLE__
	const char* const kPrefix = "lib";
	const char* const kExtension = ".dylib";
#else
	const char* const kPrefix = "lib";
	const char* const kExtension = ".so";
#endif

	// The program's path, or "" if it can't be found.
	std::string ProgramPath()
	{
		char path[4096];
#ifdef __APPLE__
		uint32_t size = sizeof(path);
		if (_NSGetExecutablePath(path, &size) != 0)
			return std::string();
		char resolved[PATH_MAX];
		if (realpath(path, resolved))
			return resolved;
		return path;
#else
		const ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
		if (length <= 0)
			return std::string();
		path[length] = 0;
		return path;
#endif
	}

	std::string ProgramDirectory()
	{
		const std::string path = ProgramPath();
		const size_t slash = path.rfind('/');
		return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
	}
}

HMODULE LoadLibraryA(LPCSTR name)
{
	if (!name || !*name)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return NULL;
	}

	std::string file = name;
	const size_t length = file.size();
	const bool hasFolder = file.find_first_of("/\\") != std::string::npos;
	if (!hasFolder && length > 4 && strcasecmp(file.c_str() + length - 4, ".dll") == 0)
	{
		const std::string base = kPrefix + file.substr(0, length - 4) + kExtension;
		file = ProgramDirectory() + base;
#ifdef __APPLE__
		// In an app bundle the libraries are in Contents/Frameworks, beside Contents/MacOS (#89).
		if (access(file.c_str(), F_OK) != 0)
		{
			const std::string frameworks = ProgramDirectory() + "../Frameworks/" + base;
			if (access(frameworks.c_str(), F_OK) == 0)
				file = frameworks;
		}
#endif
	}

	void* module = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (!module)
	{
		fprintf(stderr, "LoadLibrary(%s): %s\n", name, dlerror());
		SetLastError(ERROR_MOD_NOT_FOUND);
		return NULL;
	}
	return (HMODULE)module;
}

FARPROC GetProcAddress(HMODULE module, LPCSTR name)
{
	if (!module || !name)
	{
		SetLastError(ERROR_INVALID_HANDLE);
		return NULL;
	}
	void* address = dlsym(module, name);
	if (!address)
		SetLastError(ERROR_PROC_NOT_FOUND);
	return (FARPROC)address;
}

BOOL FreeLibrary(HMODULE module)
{
	if (!module)
	{
		SetLastError(ERROR_INVALID_HANDLE);
		return FALSE;
	}
	return dlclose(module) == 0;
}

DWORD GetModuleFileNameA(HMODULE module, LPSTR path, DWORD size)
{
	if (!path || size == 0)
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return 0;
	}

	// Only the program's own path: nothing asks for a library's.
	if (module)
	{
		path[0] = 0;
		SetLastError(ERROR_NOT_SUPPORTED);
		return 0;
	}
	const std::string file = ProgramPath();
	if (file.empty())
	{
		path[0] = 0;
		SetLastError(ERROR_MOD_NOT_FOUND);
		return 0;
	}

	// As Windows: truncated to size - 1 characters, and the length copied.
	const DWORD copied = DWORD(file.size() < size ? file.size() : size - 1);
	memcpy(path, file.c_str(), copied);
	path[copied] = 0;
	return copied;
}
