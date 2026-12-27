# macOS build

The client is being made to run natively on macOS, on Apple Silicon ([#83](https://github.com/Tim-Jenkins/luna-plus/issues/83)). Until it does, the macOS build compiles the code that is portable so far, and CI keeps it compiling (the `macos` job, on `macos-latest`, arm64). It grows as the client's phases land.

It builds the way the Linux server build does ([linux.md](linux.md), "How it works"): clang in Microsoft-compatibility mode, with the platform layer (`platform/`) standing in for the Win32 headers and calls. `cmake/LunaPosix.cmake` sets both up.

## Building

With Xcode's command-line tools (Apple clang), CMake and Ninja (`brew install cmake ninja`), and vcpkg, as on Windows, with `VCPKG_ROOT` set to where it is:

```sh
git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg

cmake --preset macos
cmake --build --preset macos-release
build/macos/bin/platform_test
build/macos/bin/soundlib_test
```

vcpkg installs what `vcpkg.json` lists for macOS (triplet `arm64-osx`): only miniaudio so far. curl, SDL3 and stb are marked Windows-only there until the macOS build needs them.

The tests from `tools/asm-compare` that build on macOS are not built by default; for example `cmake --build --preset macos-release --target StorageCompare_c`, then `build/macos/bin/StorageCompare_c`.

## What it builds

- **`platform/`:** `libluna_platform.dylib` and `platform_test`, which CI runs. Everything but completion ports and overlapped sockets (see below).
- **`[Lib]YHLibrary`:** the same parts as on Linux.
- **`4DyuchiGXGFunc`:** a static library, as on Linux.
- **`4DyuchiFileStorage`:** pack files. A static library, without `dllmain.cpp` (the DLL entry points and COM registration).
- **`4DyuchiGXGeometry`:** models, motion, height fields and collision. A static library, without `dllmain.cpp`.
- **`SoundLib`:** music and sound effects on miniaudio (#86), `libSoundLib.dylib`, with `soundlib_test`, which CI runs. The test plays to miniaudio's null device (`LUNA_SOUND_DEVICE=null`), so nothing is heard.
- **The tests in `tools/asm-compare`** but the network ones: `GXGFuncCompare`, `GXGFuncContainerCompare`, `GeometryCompare`, `RenderCompare`, `ExecutiveCompare`, `StorageCompare` and `PackFileCompare`, listed in `MACOS_COMPARE_TESTS` in `.github/workflows/build.yml`. CI runs them, and checks that each prints what the 32-bit assembly printed on Windows, kept in `tools/asm-compare/reference` ([64-bit.md](64-bit.md), "Inline assembly"). `RenderCompare` and `ExecutiveCompare` check only the renderer's and the executive's C versions of the assembly, not the libraries themselves.

## What it doesn't build yet

| Code | Why | When |
|---|---|---|
| Completion ports and overlapped sockets (`platform/src/iocp.cpp`) | They're on epoll, which macOS doesn't have. Left out of `luna_platform` on macOS. | A kqueue version with the client's networking, [#87](https://github.com/Tim-Jenkins/luna-plus/issues/87) |
| `4DyuchiNET_Latest`, `[Lib]BaseNetwork`, `NetCompare`, `BaseNetworkCompare` | Sockets, through the completion ports above. | [#87](https://github.com/Tim-Jenkins/luna-plus/issues/87) |
| `4DYUCHIGXEXECUTIVE` | It loads the renderer, geometry and file storage as DLLs (`LoadLibrary`, `GetProcAddress`) and creates them through COM. How the engine's parts are put together on macOS isn't decided yet. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) |
| The DLL entry points of the engine libraries (`dllmain.cpp`) | The same. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) |
| `4DYUCHIGX_RENDER` | DirectX 9. Replaced by a renderer on SDL3's GPU API. | [#88](https://github.com/Tim-Jenkins/luna-plus/issues/88) |
| `[Client]LUNA` | Networking (#87), the renderer (#88) and the Win32 code left around the SDL3 window (#85): the GDI text, the web pages (`cBrowser`, Internet Explorer's ActiveX control) and the files, threads and time calls the platform layer will take. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) builds the whole client |
| `[Lib]DBThread` and the servers | Server code, not needed by the client; they build on Linux. | Not planned |

## Differences from Linux

- **Linker:** Apple's, not lld. It only warns about the Windows libraries that `#pragma comment(lib, ...)` names, so it needs no `--no-dependent-libraries`.
- **`malloc.h`:** macOS has none. `platform/include/malloc.h` passes on to the system's where there is one (Linux), and otherwise includes `<stdlib.h>` and `<alloca.h>`.
- **Random numbers:** `CoCreateGuid` uses `getentropy`, which both have (Linux's `getrandom` isn't on macOS).
- **File names:** macOS file systems usually ignore case, so a build there doesn't find an `#include` with the wrong case. The Linux job does (`tools/check_include_case.py`).
