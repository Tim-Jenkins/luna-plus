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
| `4DyuchiNET_Latest` (`INetwork.dll`) | Yes | See "Inline assembly" and "4DyuchiNET". |
| `[Lib]DBThread` (`DBThread.dll`) | Yes | See "DBThread". |
| `[Server]Agent`, `[Server]Distribute`, `[Server]Map` | Yes | See "Servers". CI uploads them as `luna-win64-release`. They work with the 32-bit client. |
| The client and the engine | No | Later, if at all. |

## Network messages

Messages go over the wire as raw structs. `[CC]Header/WireSizes.h` asserts that every message has the size the 32-bit build sends, so a 64-bit build whose messages differ fails to compile (see [wire-format.md](wire-format.md)). `time_t` is in no message, so 64-bit builds use the 64-bit `time_t`; only 32-bit builds still define `_USE_32BIT_TIME_T`.

## Inline assembly

64-bit MSVC has no inline assembler. `4DyuchiGRX_common/InlineAsm.h` defines `LUNA_INLINE_ASM`:
- **1 in 32-bit builds:** the assembly is used, unchanged.
- **0 in 64-bit builds:** a C version next to each block is used instead.

Defining `LUNA_NO_INLINE_ASM` forces the C versions in a 32-bit build too, so the two can be compared. `tools/asm-compare` has a test for each ported library (`GXGFuncCompare`, `NetCompare`, `GeometryCompare`, `RenderCompare`, `ExecutiveCompare`, `StorageCompare`, `BaseNetworkCompare`), listed once in `ASM_COMPARE_TESTS` in `.github/workflows/build.yml`. Each runs the functions on the same input and prints what they do, with pointers as offsets. CI checks that three builds print the same:
- `_asm`: 32-bit, with the assembly;
- `_c`: 32-bit, with the C versions;
- `_c` in the 64-bit build.

In `4DyuchiGXGFunc`:
- **Ported to C:**
  - the index creator (`IC*`) and the memory pool (`LAL*`, `*StaticMemoryPool`);
  - the frame counters (`BeginAnalyze`, `EndAnalyze`), `IsValidFloat`, `IsValidVector3`, `GetEIP` and `CharToSmallASCII*`.

  The C versions size blocks with `sizeof`, where the assembly assumed 4-byte pointers. `IsValidVector3` checks every float; the assembly only ever checked the first.
- **Already C:** the vector and matrix math. CMake builds never define `_USE_SSE`, so they always used the C versions of those functions.
- **32-bit only, for now:**
  - the quick sorts, the two hash tables (`VBH*`, `QBH*`), `DPCQ` and the 2-bit image functions;
  - `ItemQueue` and `StaticResourcePool`.

  The first group is assembly. Only the client and its tools use it, and some of it keeps pointers in `DWORD`s. The last two keep pointers in `DWORD`s. Nothing calls `StaticResourcePool`; `ItemQueue` is `4DyuchiGXGeometry`'s render queue, so it needs porting before that library builds as 64-bit. A 64-bit program that calls any of these fails to link, rather than running wrong.

`__asm int 3` and `__asm nop` are now `__debugbreak()` and `__nop()`: the same instructions on x86, and available on x64.

In `4DyuchiNET_Latest`, every block is ported to C:
- the message queue (`PushMsg`, `GetMsgContainer`) and the thread that switches its two halves (`SwitchQueThread`);
- the receive buffer (`CReadMemoryHandle::OnRead`) and the send buffer (`CWriteMemoryHandle::Push`, `OnWrite`, `InitializeMemoryObjectChain`);
- `COverlappedSend::SendBuffer` and the index creator (`IC*`).

The C versions keep the assembly's behaviour where it differs from the comments or the old C++ versions. For example, `PushMsg` refuses a message that would exactly fill the queue, and `OnWrite(0)` on an empty buffer moves its first block to the end. `SendBuffer` and `SwitchQueThread` need sockets and threads, so `NetCompare` doesn't run them; the game test does.

In `4DyuchiGXGeometry` (#84), and the `4DyuchiGRX_myself97` files it compiles, every block is ported to C:
- `MultipyColor` and the call to each render queue item's function in `CoGeometry::EndRender`, both now in `geometry_asm.cpp` so `GeometryCompare` can build them alone. `MultipyColor` ANDs the two colours byte by byte (its multiply was commented out), so the C version ANDs them whole.
- `GetLowClock` (`CheckClock.cpp`), the low 32 bits of `__rdtsc()`. It varies, so `GeometryCompare` only checks that it advances.
- `__asm int 3` and `__asm nop`, as in `4DyuchiGXGFunc`.

None of it is floating-point, so the outputs match exactly.

In `4DYUCHIGX_RENDER` (#84), every block is ported to C. The three real functions are in `render_asm.cpp`, for `RenderCompare`:
- `CreateKey`, the font hash's key. It ORs together an odd byte, a `WORD` and then one `DWORD`: its loop over the rest never moves along, so only the first `DWORD` of the rest counts. The C version does the same.
- `CopyTextImage`, from `CFontCache`: copies a text image into a texture upside down, setting the top bit of every pixel but 0. The assembly never stops for a width or height of 0; the C version copies nothing.
- `QSortCacheItems`, the quick sort that `CIBCache` and `CVBCache` each had a copy of (`QSortIntASC`), now one function given the offset of the `int` to sort by. The assembly keeps the ranges left to sort on the machine stack; the C version keeps them in an array and takes them in the same order, so items with equal values end in the same order too.
- `__asm int 3` and `__asm nop`, as in `4DyuchiGXGFunc`.

None of it is floating-point, so the outputs match exactly. The SSE normal calculation in `VLMeshObject.cpp` and the other blocks inside comments are left as they are.

The rest of the client's inline assembly (#84) is ported to C too:
- **`4DYUCHIGXEXECUTIVE`:** `CreateGXObject`, `CreateGXLight` and `CreateGXDecal` take their objects from memory pools, not `new`, and each copied the vtable pointer of a dummy made with `new` into the object with `movsd`. That's now `CopyVTable` in `executive_asm.cpp`, which copies one pointer (8 bytes in a 64-bit build, where `movsd` copied 4).
- **`4DyuchiFileStorage`:** `IsSpace`, `SScanf` (sscanf for a file in a pack file) and the call in `CoStorage::FSScanf` that passed its own arguments on to `SScanf` or `fscanf`, now `ScanWithArgs`, which uses `vfscanf` in C. They're in `storage_asm.cpp` with the `Search*` functions `SScanf` uses, whose pointer comparisons and offsets no longer go through `int`. `SScanf` returns how many bytes it read. If a field is left once it's at the end, the assembly's release build moved on by the field's address, which `FSScanf` then clamped to the end of the file; the C version stays at the end, so `FSScanf` ends in the same place. `StorageCompare` doesn't run that case, since the address differs from build to build.
- **`[Lib]BaseNetwork`:** the index creator (`ICAllocIndex`, `ICFreeIndex`, `InitializeIndexDesc`, in `create_index.cpp`) and the spin lock around switching the message queue (`SwitchQueEnter`, `SwitchQueLeave`, now in `basenetwork_asm.cpp`), which uses `InterlockedCompareExchange`. The index table had one entry too few, so the last index was written past its end; it now has `dwMaxNum+1`, as `4DyuchiNET_Latest`'s copy already did.
- **`__asm int 3` and `__asm nop`** in those libraries, `SoundLib`, `[Client]LUNA` and the rest of the `4DyuchiGRX_myself97` files the executive compiles, as in `4DyuchiGXGFunc`.

None of it is floating-point except `SScanf`'s `%f`, which calls `atof` in both versions, so the outputs match exactly. Left alone: blocks inside comments; `RDTSC_BEGIN` and `RDTSC_END` in `4DyuchiGXGFunc/global.h`, which nothing uses; `MSSBreakPoint` in the Miles header (`SoundLib/mss/mss.h`); and the launchers, patcher and crash reporter (`[Client]LogReporter`), which are out of scope (#83).

## 4DyuchiNET

Other changes for 64-bit:
- **Completion key:** a completion port's key is pointer-sized. The network only stores a DWORD connection handle in it, so `GetQueuedHeader` (`cpio.cpp`) reads it into one.
- **Thread handles:** `_beginthreadex` results were compared with `0xffffffff` through a `DWORD` cast; they're now compared with `INVALID_HANDLE_VALUE`, the same test without the cast.
- **Exception dump:** `exception.cpp` writes the 64-bit registers in 64-bit builds.

- **Connect requests:** `CONNECT_ATOM_SIZE`, the bytes of a connect request copied into the pre-connect pool, was the literal 20: five pointer-sized fields in 32-bit builds. In a 64-bit build that left the callbacks out, and the first outgoing connection called a NULL pointer. It's now `offsetof(CONNECT_ITEM, addr)`, asserted to be 20 in 32-bit builds.

A 64-bit server needs the 64-bit `INetwork.dll` and `DBThread.dll` beside it. The servers call each DLL's factory export, so neither is registered (see [running-locally.md](running-locally.md)).

## DBThread

`DBThread.dll` runs the servers' database queries through ODBC. Its structs are compiled into the servers too, from their own copy of the header (`[CC]ServerModule/DB.h`), so both copies changed:
- **Query results:** the DLL hands each result back as a pointer in `DBRESULTMESSAGE::Ret` and the `ReadDBResult` callback's `ret`. Both were `DWORD`, which would cut a 64-bit pointer in half; they're now `DWORD_PTR`.
- **ODBC lengths:** ODBC writes column lengths as `SQLLEN`, which is 8 bytes in 64-bit builds. The query structs and locals declared them as 4-byte `SDWORD` or `long`, so ODBC would have written past them; they're now `SQLLEN`.

In 32-bit builds `DWORD_PTR` and `SQLLEN` are the same types as before, so nothing changes there. A 64-bit server also needs 64-bit ODBC data sources: the 32-bit and 64-bit ODBC administrators keep separate lists.

## Servers

Fixes in the servers and the code they share:
- **Query callbacks:** some queries carry a callback function pointer in `dwMessageID` (`DBMESSAGE`, `DBQUERY`), and `DeletePointer` hands a result pointer back to DBThread to free. Both were `DWORD`s; they're now `DWORD_PTR`.
- **`MAXMONEY`:** money (`MONEYTYPE`) is a 32-bit `DWORD`, but `MAXMONEY` was `MAXULONG_PTR`, which is 2^64-1 in 64-bit builds. It's now `0xffffffff`, as before.
- **Shared memory:** `CreateFileMapping((HANDLE)0xFFFFFFFF, ...)` is now `INVALID_HANDLE_VALUE`. In a 64-bit build `0xFFFFFFFF` isn't `INVALID_HANDLE_VALUE`, so the call would have failed.
- **Format strings:** `size_t` values passed to `%d` are cast to `int`. The build fails on a format mismatch (`/we4477`).
- **Explicit casts:** IDs that are kept in pointer lists (`GuildWarehouse`, `PackedData`), and `OpenFile`'s `HFILE`.

`[CC]Header/GameResourceManager.cpp` reads one field of the enchant level bonus table as the `strtok` pointer, not its number. That's an original bug in every build; it's kept as it was, with a comment.

The narrowing warnings left are `size_t` lengths (`strlen`, container sizes) going into `int` or `DWORD`, all far below 4 GB.

## CIndexGenerator

`CIndexGenerator` used to exist only as a prebuilt 32-bit VS2003 library (`IndexGenerator.lib`), which a 64-bit build can't link. `[Lib]YHLibrary/IndexGenerator.cpp` was written from that library's disassembly and is used in every build. Before the library was removed, a test ran the same calls through both, in 32-bit and 64-bit builds, and their output matched.
