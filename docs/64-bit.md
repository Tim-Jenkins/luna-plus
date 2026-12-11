# 64-bit builds (#10)

64-bit builds are in progress. The aim is 64-bit servers that work with the 32-bit client, then possibly a 64-bit client. The 32-bit build doesn't change along the way.

## Building

```
cmake --preset win64
cmake --build --preset win64-release
```

This builds only the projects ported so far: the top-level `CMakeLists.txt` stops after them in a 64-bit build. CI builds them on every push (`windows-win64`), so they keep compiling.

| Project | 64-bit | Notes |
|---|---|---|
| `[Lib]YHLibrary` | Yes | `CIndexGenerator` is now source (see below); `CFileIO` keeps its handle in a `UINT_PTR`. |
| `4DyuchiGXGFunc` (`SS3DGFunc.dll`) | What the servers use | See "Inline assembly". |
| `4DyuchiNET_Latest`, `[Lib]DBThread` | Not yet | Next. |
| The servers | Not yet | After their libraries. |
| The client and the engine | No | Later, if at all. |

## Network messages

Messages go over the wire as raw structs. `[CC]Header/WireSizes.h` asserts that every message has the size the 32-bit build sends, so a 64-bit build whose messages differ fails to compile (see [wire-format.md](wire-format.md)). `time_t` is in no message, so 64-bit builds use the 64-bit `time_t`; only 32-bit builds still define `_USE_32BIT_TIME_T`.

## Inline assembly

64-bit MSVC has no inline assembler. `4DyuchiGRX_common/InlineAsm.h` defines `LUNA_INLINE_ASM`:
- **1 in 32-bit builds:** the assembly is used, unchanged.
- **0 in 64-bit builds:** a C version next to each block is used instead.

Defining `LUNA_NO_INLINE_ASM` forces the C versions in a 32-bit build too, so the two can be compared. `tools/asm-compare` does this for `4DyuchiGXGFunc`. CI builds its test both ways (`GXGFuncCompare_asm` and `GXGFuncCompare_c`), runs them, and fails if their output differs.

In `4DyuchiGXGFunc`:
- **Ported to C:**
  - the index creator (`IC*`) and the memory pool (`LAL*`, `*StaticMemoryPool`);
  - the frame counters (`BeginAnalyze`, `EndAnalyze`), `IsValidFloat`, `IsValidVector3`, `GetEIP` and `CharToSmallASCII*`.

  The C versions size blocks with `sizeof`, where the assembly assumed 4-byte pointers. `IsValidVector3` checks every float; the assembly only ever checked the first.
- **Already C:** the vector and matrix math. CMake builds never define `_USE_SSE`, so they always used the C versions of those functions.
- **32-bit only, for now:**
  - the quick sorts, the two hash tables (`VBH*`, `QBH*`), `DPCQ` and the 2-bit image functions;
  - `ItemQueue` and `StaticResourcePool`.

  The first group is assembly. Only the client and its tools use it, and some of it keeps pointers in `DWORD`s. The last two pass pointers as `DWORD` handles, and nothing calls them. A 64-bit program that calls any of these fails to link, rather than running wrong.

`__asm int 3` and `__asm nop` are now `__debugbreak()` and `__nop()`: the same instructions on x86, and available on x64.

## CIndexGenerator

`CIndexGenerator` used to exist only as a prebuilt 32-bit VS2003 library (`IndexGenerator.lib`), which a 64-bit build can't link. `[Lib]YHLibrary/IndexGenerator.cpp` was written from that library's disassembly and is used in every build. Before the library was removed, a test ran the same calls through both, in 32-bit and 64-bit builds, and their output matched.
