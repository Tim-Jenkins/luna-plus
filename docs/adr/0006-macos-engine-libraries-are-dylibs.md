# 6. On macOS the engine's libraries are dylibs, loaded by name

Date: 2026-12-28
Status: Accepted

## Context

On Windows the client loads `Executive.dll` with `LoadLibrary` and creates it through its one export, `DllCreateInstance`. The executive does the same for `Renderer.dll`, `Geometry.dll` and `FileStorage.dll`, by names read from its own code (`executive.cpp`). The DLLs also register COM classes, but nothing in the game creates them through COM: every caller uses `LoadLibrary` and `DllCreateInstance`.

The macOS client (#89) needed the same parts put together. There were two ways (#83):
- **Shared libraries, loaded by name:** each engine DLL builds as a dylib with the same `DllCreateInstance`, and the platform layer gives `LoadLibrary`, `GetProcAddress` and `FreeLibrary` on `dlopen`. The engine's code stays as it is.
- **One program, statically linked:** the libraries become static, and the places that load them call their `DllCreateInstance` functions directly. Each one is named `DllCreateInstance`, so they would need renaming, and the loading code in the client and the executive would differ between Windows and macOS.

SDL3 must be one copy in the process: the client makes the window and the renderer draws into it. vcpkg's `arm64-osx` triplet builds everything static, which would put one SDL3 in the client and another in the renderer.

## Decision

**The engine's libraries are dylibs on macOS, loaded by name through the platform layer** (`platform/src/module.cpp`):

- `LoadLibrary("X.dll")`, for a name with no folder, opens `libX.dylib` from the program's folder (`.so` on Linux), so the Windows names in the code need no change. A name with a folder, or another extension, is opened as given. A library that doesn't load sets `ERROR_MOD_NOT_FOUND` and prints `dlerror()` to stderr.
- `GetProcAddress` is `dlsym`, `FreeLibrary` is `dlclose`, and `GetModuleFileName` gives the program's own path (only for the program, `NULL`).
- `STDAPI` functions (`DllCreateInstance`) are exported with default visibility. `CoCreateInstance` returns `REGDB_E_CLASSNOTREG`: there is no COM registry, and nothing in the game needs one.
- `DllMain`, `DllRegisterServer` and the other COM entry points stay Windows-only (`#ifdef _WIN32` in each `dllmain.cpp`).
- The client and the libraries look for each other in the program's folder (`@loader_path`).
- vcpkg builds with an overlay triplet, `arm64-osx-luna` (`cmake/triplets`): everything static, as `arm64-osx`, but SDL3 a dylib, so the client and the renderer share one.

## Consequences

- The engine's loading code is the same on every platform. Adding another library the executive loads needs nothing new in the platform layer.
- The macOS build makes `libExecutive.dylib`, `libRenderer.dylib`, `libGeometry.dylib`, `libFileStorage.dylib` (and `libSoundLib.dylib`, `libNetwork.dylib`, which the client links) next to `LUNAClient`. An app bundle (a later part of #89) puts them in its `Frameworks` or `MacOS` folder and keeps `@loader_path` pointing there.
- Each dylib links its own copy of the static libraries it uses (`4DyuchiGXGFunc`), as each DLL does on Windows. Two functions of the same name in one library are an error on macOS, where MSVC's x86 build gave them different decorated names: the renderer's font-hash `CreateKey` is now `FontHashKey`.
- A missing library shows up as the client's own error for `LoadLibrary`, with `dlerror()`'s message on stderr.
