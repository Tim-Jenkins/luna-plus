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
build/macos/bin/network_test
build/macos/bin/basenetwork_test
```

vcpkg installs what `vcpkg.json` lists for macOS (triplet `arm64-osx`): only miniaudio so far. curl, SDL3 and stb are marked Windows-only there until the macOS build needs them.

The tests from `tools/asm-compare` that build on macOS are not built by default; for example `cmake --build --preset macos-release --target StorageCompare_c`, then `build/macos/bin/StorageCompare_c`.

## What it builds

- **`platform/`:** `libluna_platform.dylib` and `platform_test`, which CI runs. Everything the Linux build has; completion ports and overlapped sockets are on kqueue (see "Differences from Linux").
- **`[Lib]YHLibrary`:** the same parts as on Linux.
- **`4DyuchiGXGFunc`:** a static library, as on Linux.
- **`4DyuchiNET_Latest`:** the servers' network, `libINetwork.dylib`, built as on Linux, with `network_test`, which CI runs (#87). The client doesn't use it; it is here because its test checks the completion ports on kqueue the way the servers use them on epoll.
- **`[Lib]BaseNetwork`:** the client's network (#87), `libNetwork.dylib`, exporting only `CreateBaseNetwork`, with `basenetwork_test`, which CI runs. As on Linux ([linux.md](linux.md)): it does its socket I/O through the platform layer's completion ports, and the client takes its events by polling it each frame ([ADR 3](adr/0003-client-network-on-basenetwork.md)).
- **`4DyuchiFileStorage`:** pack files. A static library, without `dllmain.cpp` (the DLL entry points and COM registration).
- **`4DyuchiGXGeometry`:** models, motion, height fields and collision. A static library, without `dllmain.cpp`.
- **`SoundLib`:** music and sound effects on miniaudio (#86), `libSoundLib.dylib`, with `soundlib_test`, which CI runs. The test plays to miniaudio's null device (`LUNA_SOUND_DEVICE=null`), so nothing is heard.
- **The tests in `tools/asm-compare`:** `GXGFuncCompare`, `GXGFuncContainerCompare`, `NetCompare`, `GeometryCompare`, `RenderCompare`, `ExecutiveCompare`, `StorageCompare`, `BaseNetworkCompare` and `PackFileCompare`, listed in `MACOS_COMPARE_TESTS` in `.github/workflows/build.yml`. CI runs them, and checks that each prints what the 32-bit assembly printed on Windows, kept in `tools/asm-compare/reference` ([64-bit.md](64-bit.md), "Inline assembly"). `RenderCompare` and `ExecutiveCompare` check only the renderer's and the executive's C versions of the assembly, not the libraries themselves.

## What it doesn't build yet

| Code | Why | When |
|---|---|---|
| `4DYUCHIGXEXECUTIVE` | It loads the renderer, geometry and file storage as DLLs (`LoadLibrary`, `GetProcAddress`) and creates them through COM. How the engine's parts are put together on macOS isn't decided yet. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) |
| The DLL entry points of the engine libraries (`dllmain.cpp`) | The same. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) |
| `4DYUCHIGX_RENDER` | The renderer, `Renderer.dll`, on SDL3's GPU API: the old DirectX 9 renderer's sources compiled against Direct3D 9 headers of our own ([ADR 4](adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md)); DirectX 9 itself is gone ([ADR 5](adr/0005-directx-9-removed.md)). It builds on Windows only for now: the renderer's sources still use GDI (its font cache) and MBCS strings, and vcpkg's `sdl3-shadercross` brings DirectX's shader compiler, which it builds only for Windows at our baseline. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) |
| `[Client]LUNA` | The renderer (above) and the Win32 code left around the SDL3 window (#85): the GDI text, the web pages (`cBrowser`, Internet Explorer's ActiveX control) and the files, threads and time calls the platform layer will take. | [#89](https://github.com/Tim-Jenkins/luna-plus/issues/89) builds the whole client |
| `[Lib]DBThread` and the servers | Server code, not needed by the client; they build on Linux. | Not planned |

## Differences from Linux

- **Linker:** Apple's, not lld. It only warns about the Windows libraries that `#pragma comment(lib, ...)` names, so it needs no `--no-dependent-libraries`.
- **`malloc.h`:** macOS has none. `platform/include/malloc.h` passes on to the system's where there is one (Linux), and otherwise includes `<stdlib.h>` and `<alloca.h>`.
- **Random numbers:** `CoCreateGuid` uses `getentropy`, which both have (Linux's `getrandom` isn't on macOS).
- **Completion ports:** `platform/src/iocp.cpp` watches the sockets with kqueue instead of epoll (#87), the same way: one I/O thread, each socket registered for reading and writing at once, edge-triggered (`EV_CLEAR`, as `EPOLLET`). The rest of the file is shared. Where macOS lacks a Linux call: sockets get `SO_NOSIGPIPE` (a send to a closed connection fails instead of raising `SIGPIPE`), `WSAAccept` and `WSASocket` set close-on-exec with `fcntl` (no `accept4` or `SOCK_CLOEXEC`), and the keep-alive idle time is `TCP_KEEPALIVE` (Linux's `TCP_KEEPIDLE`).
- **File names:** macOS file systems usually ignore case, so a build there doesn't find an `#include` with the wrong case. The Linux job does (`tools/check_include_case.py`).
