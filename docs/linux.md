# Linux build

The servers are being ported to Linux, a piece at a time (#12). The plan, with each step, is in [#12](https://github.com/Tim-Jenkins/luna-plus/issues/12). So far the Linux build compiles:

- `platform/`: stand-ins for the Windows headers and calls the servers use, with a test.
- `[Lib]YHLibrary`: the parts the servers use. `connection.cpp`, `MemoryPool.cpp`, `Strclass.cpp`, `Fileio.cpp` and `Encryptor.cpp` are left out; no server uses them.

Nothing runs yet. CI builds it on Ubuntu 24.04 (the `linux` job) and runs `platform_test`.

## Building

On Linux with clang, CMake and Ninja:

```sh
cmake --preset linux
cmake --build --preset linux-release
build/linux/platform/platform_test
```

From macOS, the same commands run in a Docker container, for example an `ubuntu:24.04` image with `clang lld cmake ninja-build` installed, with the repo mounted.

## How it works

The code stays as written for MSVC, and the build makes clang accept it:

- **Compiler:** clang with `-fms-compatibility -fms-extensions`. It accepts backslashes in include paths and the MSVC language extensions the code uses. `-fgnuc-version=4.2.1` puts back the `__GNUC__` that MS-compatibility mode drops, which glibc's headers need. `luna_legacy_target()` sets these on Linux (`cmake/LunaLinux.cmake`).
- **Windows headers:** `platform/include` has its own `windows.h`, `winsock2.h`, `process.h` and so on. They declare only what the servers use, and `platform/src` implements it (the `luna_platform` library). The types keep their Windows sizes: `DWORD` and `LONG` are 32-bit, although `long` is 64-bit on Linux, so structures sent over the network keep their layout. `static_assert`s check this.
- **CRT names:** `luna_compat.h` is force-included in every file. It provides the MSVC runtime's names (`stricmp`, `_itoa`, `_countof`, the `_tcs*` functions and so on), which the code uses without including `windows.h`.
- **`min` and `max`:** they're functions in the global namespace, not macros, so the C++ library's `std::min` and `std::max` still work.
- **Case in file names:** Linux file names are case-sensitive, so every `#include` must name its file with the right case. `tools/check_include_case.py` checks this and CI runs it. Windows SDK headers are included in lowercase (`windows.h`, `winsock2.h`).
- **Shared libraries:** `4DyuchiNET` and `DBThread` will be shared libraries with hidden symbols, as DLLs are on Windows, because they define classes with the same names as the server code.

## Adding to it

When a source file needs a Win32 call that `platform/` doesn't have yet:
- **Declaring it:** declare it in the matching header in `platform/include`, under the name the Windows SDK uses.
- **Implementing it:** implement it in `platform/src`, and add a check to `platform/test/platform_test.cpp` if the behaviour matters, for example a return value.
