# macOS build

The client is being made to run natively on macOS, on Apple Silicon ([#83](https://github.com/Tim-Jenkins/luna-plus/issues/83)). The macOS build compiles and links the whole client: `LUNAClient` and the engine libraries it loads, with the SDL GPU renderer drawing through Metal (#89). CI builds it (the `macos` job, on `macos-15`, arm64) and runs the tests below. It reaches the title screen; an app bundle and a full play test are later parts of #89.

It builds the way the Linux server build does ([linux.md](linux.md), "How it works"): clang in Microsoft-compatibility mode, with the platform layer (`platform/`) standing in for the Win32 headers and calls. `cmake/LunaPosix.cmake` sets both up.

## Building

With Xcode's command-line tools (Apple clang), CMake, Ninja and pkg-config (`brew install cmake ninja pkgconf`; vcpkg's freetype needs pkg-config), and vcpkg, as on Windows, with `VCPKG_ROOT` set to where it is:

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

vcpkg installs what `vcpkg.json` lists for macOS: miniaudio, SDL3, FreeType and stb, and as host tools SDL_shadercross and glslang for the shaders. It builds with the overlay triplet `arm64-osx-luna` (`cmake/triplets`): everything static except SDL3, which the client and the renderer share as one dylib ([ADR 6](adr/0006-macos-engine-libraries-are-dylibs.md)). The first configure builds them all, which takes a while; vcpkg keeps them for the next.

The tests from `tools/asm-compare` that build on macOS are not built by default; for example `cmake --build --preset macos-release --target StorageCompare_c`, then `build/macos/bin/StorageCompare_c`.

## Running

The client runs from its install folder, as on Windows: it reads the game data from the current folder, and loads its engine libraries from its own (`build/macos/bin`). Set up a client folder as for Windows ([running-locally.md](running-locally.md), step 6): a copy of the client install, the contents of `build/data/`, and `config/local/client/`. The install's Windows files (`*.dll`, `*.exe`) aren't used. On a Mac, `cp -c -R` makes the copy without taking space (APFS clones). Then, from that folder:

```sh
LUNA_SOUND_DEVICE=null /path/to/build/macos/bin/LUNAClient anrgideoqkr
```

`LUNA_SOUND_DEVICE=null` plays the sound to miniaudio's null device (nothing is heard). Leave it out to hear the game. Use `windowMode = true` in `system/launcher.sav`; see "Not on macOS" for full screen.

The client's own files (options, UI layout, screenshots, logs) go to `~/Library/Application Support/LunaPlus` (SDL's folder for them), where Windows uses `%LOCALAPPDATA%\LunaPlus` (#7).

Text is drawn with the game's font (`Data/Interface/Windows/2002_EYA.ttf`). A font the data doesn't have is looked up by name in `/Library/Fonts` and `/System/Library/Fonts` (macOS has Arial, Tahoma and the other common Windows faces), and otherwise is Arial.

`ServerList.bin` from `config/local/client` points at `127.0.0.1`. Servers on another machine (the Windows VM, or the Linux servers in Docker) need it re-encoded with their address; connecting to a machine on the local network makes macOS ask once for the Local Network permission.

## What it builds

- **`platform/`:** `libluna_platform.dylib` and `platform_test`, which CI runs. Everything the Linux build has; completion ports and overlapped sockets are on kqueue (see "Differences from Linux"). For the client, it also has `LoadLibrary`, `GetProcAddress` and `FreeLibrary` on `dlopen` ([ADR 6](adr/0006-macos-engine-libraries-are-dylibs.md)), `MultiByteToWideChar` and `WideCharToMultiByte` (the ANSI code page is single-byte, as on an English Windows; the client is English only), `GetFileAttributes`, `_mkdir`, `_filelength` and GDI's data types and rectangle functions (`wingdi.h`; GDI's drawing calls are not there).
- **`[Lib]YHLibrary`:** the same parts as on Linux.
- **`4DyuchiGXGFunc`:** a static library, as on Linux.
- **`4DyuchiNET_Latest`:** the servers' network, `libINetwork.dylib`, built as on Linux, with `network_test`, which CI runs (#87). The client doesn't use it; it is here because its test checks the completion ports on kqueue the way the servers use them on epoll.
- **`[Lib]BaseNetwork`:** the client's network (#87), `libNetwork.dylib`, exporting only `CreateBaseNetwork`, with `basenetwork_test`, which CI runs. As on Linux ([linux.md](linux.md)): it does its socket I/O through the platform layer's completion ports, and the client takes its events by polling it each frame ([ADR 3](adr/0003-client-network-on-basenetwork.md)).
- **The engine libraries:** `libExecutive.dylib`, `libRenderer.dylib`, `libGeometry.dylib` and `libFileStorage.dylib`, each exporting `DllCreateInstance`, which the client and the executive load by their Windows names ([ADR 6](adr/0006-macos-engine-libraries-are-dylibs.md)). `DllMain` and the COM registration in their `dllmain.cpp` are Windows-only.
- **The renderer:** the SDL GPU renderer ([ADR 4](adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md)), on Metal. Its shaders are compiled to MSL at build time: HLSL to SPIR-V with glslang, then SPIR-V to MSL with SDL_shadercross ([ADR 7](adr/0007-macos-shaders-glslang-then-shadercross.md)). The window handle it is given is the client's `SDL_Window`. Text is FreeType's, as on Windows.
- **`SoundLib`:** music and sound effects on miniaudio (#86), `libSoundLib.dylib`, with `soundlib_test`, which CI runs. The test plays to miniaudio's null device (`LUNA_SOUND_DEVICE=null`), so nothing is heard.
- **`[Client]LUNA`:** `LUNAClient`, which finds the libraries next to it (`@loader_path`).
- **The tests in `tools/asm-compare`:** those listed in `MACOS_COMPARE_TESTS` in `.github/workflows/build.yml`. CI runs them, and checks that each prints what the 32-bit assembly printed on Windows, kept in `tools/asm-compare/reference` ([64-bit.md](64-bit.md), "Inline assembly").

## Not on macOS

Parts of the client that are Windows' own are left out with `#ifdef _WIN32` or a CMake condition, not replaced with stand-ins that pretend to work:

| Part | On macOS | Issue |
|---|---|---|
| Web pages in the game (`cBrowser`: the item shop, the housing mini homepage), Internet Explorer's ActiveX control | The page opens in the default browser (`SDL_OpenURL`); the in-game window stays empty. The housing page's MD5 signature is CommonCrypto's. | [#158](https://github.com/Tim-Jenkins/luna-plus/issues/158) |
| The item mall and homepage buttons (`MainSystemDlg`) | `SDL_OpenURL`, as on Windows since #89 (it was `ShellExecute`). | |
| Full screen that changes the screen's mode (`windowMode = false`, `ChangeDisplaySettings`) | The screen keeps its mode; use `windowMode = true` or `borderless`. | [#159](https://github.com/Tim-Jenkins/luna-plus/issues/159) |
| Crash dumps (`MiniDumper`, `dbghelp.dll`) | None. | |
| The intro video window (`MCIWnd` in `ServerConnect`) | Left out; the client never opens it on Windows either. | |
| Text measuring for the interface (`cFont`) | The renderer's font (FreeType) measures the text; Windows still measures with GDI. | [#160](https://github.com/Tim-Jenkins/luna-plus/issues/160) |
| `[Lib]DBThread`, the servers, the GM and test tools, the launchers, the patcher, the crash reporter | Not built: server code (built on Linux), or tools that were never ported to CMake. | Not planned |

## Differences from Linux

- **Linker:** Apple's, not lld. It only warns about the Windows libraries that `#pragma comment(lib, ...)` names, so it needs no `--no-dependent-libraries`.
- **`malloc.h`:** macOS has none. `platform/include/malloc.h` passes on to the system's where there is one (Linux), and otherwise includes `<stdlib.h>` and `<alloca.h>`.
- **Random numbers:** `CoCreateGuid` uses `getentropy`, which both have (Linux's `getrandom` isn't on macOS).
- **Completion ports:** `platform/src/iocp.cpp` watches the sockets with kqueue instead of epoll (#87), the same way: one I/O thread, each socket registered for reading and writing at once, edge-triggered (`EV_CLEAR`, as `EPOLLET`). The rest of the file is shared. Where macOS lacks a Linux call: sockets get `SO_NOSIGPIPE` (a send to a closed connection fails instead of raising `SIGPIPE`), `WSAAccept` and `WSASocket` set close-on-exec with `fcntl` (no `accept4` or `SOCK_CLOEXEC`), and the keep-alive idle time is `TCP_KEEPALIVE` (Linux's `TCP_KEEPIDLE`).
- **Libraries:** `LoadLibrary("X.dll")` opens `libX.dylib` from the program's folder (on Linux it would be `libX.so`).
- **File names:** macOS file systems usually ignore case, so a build there doesn't find an `#include` with the wrong case. The Linux job does (`tools/check_include_case.py`).

## Porting notes

What the client's code needed beyond the platform layer, for the next part:

- MSVC let a `for` loop's variable live on after the loop (`/Zc:forScope-`); clang doesn't. The variable is declared before the loop, as on Linux ([linux.md](linux.md)).
- A pointer compared with `<` or `>` against 0 is `!=`; a `friend` declaration names a function that is also declared outside the class, without `extern` or default arguments there; an `enum` declared ahead says its type (`enum eEffectDescKind : int;`); arrays declared in headers are `extern`.
- `?:` between a string literal and a `char*` gives `const char*` in standard C++: the literal is cast where the result goes to a `char*`.
