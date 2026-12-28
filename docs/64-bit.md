# 64-bit builds (#10, #84)

The Windows build is 64-bit (x64) only. The servers were ported first (#10), then the client and the engine (#84). Once the 64-bit client played on the test VM, the 32-bit build was removed from CMake and CI: configuring with a 32-bit toolchain fails.

## Building

```
cmake --preset win64
cmake --build --preset win64-release
```

CI builds it on every push, as Release and Debug (`windows-win64`), and uploads the Release build as `luna-win64-release` (the servers, the client and every DLL they load) with its PDBs in `luna-win64-release-pdb`.

When the 32-bit build was removed (#84):
- **Ported:** `[Monitoring]Server` builds as 64-bit. Its own code had no pointer casts, and the server code it shares was ported with the servers. It still creates `INetwork` through COM, as it always did, so it needs `INetwork.dll` registered; nothing here runs it (there's no monitoring server in [running-locally.md](running-locally.md)).
- **Ported:** `tools/wire-sizes` (`WireSizeDump`) builds as 64-bit. It's still how `[CC]Header/WireSizes.h` is made when a message changes ([wire-format.md](wire-format.md)), and CI checks that it prints the header as it is.
- **Dropped:** `[Client]LogReporter` (`LunaExecuter.exe`), an MFC helper the launcher ran, which picks a `SS3DGFunc` DLL by testing for SSE with inline assembly. Like the launchers, patcher and crash reporter, it's out of scope (#83), so it's no longer built; its sources are left as they are.
- **Dropped:** the Miles version of `SoundLib` (see "Engine libraries"). `SoundLib` is now on miniaudio (#86).

| Project | 64-bit | Notes |
|---|---|---|
| `[Lib]YHLibrary` | Yes | `CIndexGenerator` is now source (see below); `CFileIO` keeps its handle in a `UINT_PTR`. |
| `4DyuchiGXGFunc` (`SS3DGFunc.dll`) | Yes | See "Inline assembly" and "4DyuchiGXGFunc". |
| `4DyuchiNET_Latest` (`INetwork.dll`) | Yes | See "Inline assembly" and "4DyuchiNET". |
| `[Lib]DBThread` (`DBThread.dll`) | Yes | See "DBThread". |
| `[Server]Agent`, `[Server]Distribute`, `[Server]Map` | Yes | See "Servers". CI uploads them as `luna-win64-release`. |
| `[Monitoring]Server` | Yes | Compiles; not run (see above). |
| `4DyuchiFileStorage` (`FileStorage.dll`), `[Lib]BaseNetwork` (`Network.dll`) | Yes | See "Engine libraries" (#84). |
| `SoundLib` | Yes | On miniaudio (#86). See "Engine libraries". |
| `4DyuchiGXGeometry` (`Geometry.dll`), `4DYUCHIGXEXECUTIVE` (`Executive.dll`) | Yes | See "Engine libraries" and "Data files" (#84). |
| `4DYUCHIGX_RENDER` (`Renderer.dll`) | Yes | On SDL3's GPU API since #88 ([ADR 5](adr/0005-directx-9-removed.md)); `SDL3.dll` ships next to it. See "Engine libraries" (#84). |
| `[Client]LUNA` (`LUNAClient.exe`) | Yes | See "Client" (#84). CI uploads it with the engine DLLs in `luna-win64-release`. |
| `tools/wire-sizes`, `tools/asm-compare` | Yes | Not built by default; CI builds and runs them. |
| `[Client]LogReporter` | No | Not built: out of scope (#83). See above. |

## Network messages

Messages go over the wire as raw structs. `[CC]Header/WireSizes.h` asserts that every message has the size the original 32-bit build sent, so a build whose messages differ fails to compile (see [wire-format.md](wire-format.md)). `time_t` is in no message, so the builds use the 64-bit `time_t`; the 32-bit build defined `_USE_32BIT_TIME_T`, as VS2003 had it.

## Inline assembly

64-bit MSVC has no inline assembler. `4DyuchiGRX_common/InlineAsm.h` defines `LUNA_INLINE_ASM`:
- **1 in 32-bit builds:** the assembly is used, unchanged.
- **0 in 64-bit builds:** a C version next to each block is used instead.

Every build is 64-bit now, so only the C versions are compiled. The assembly is still in the sources, next to each C version, as a record of what the C has to do; removing it is a separate cleanup.

`tools/asm-compare` has a test for each ported library (`GXGFuncCompare`, `GXGFuncContainerCompare`, `NetCompare`, `GeometryCompare`, `RenderCompare`, `ExecutiveCompare`, `StorageCompare`, `BaseNetworkCompare`, and `PackFileCompare`, which checks pack files the same way), listed once in `ASM_COMPARE_TESTS` in `.github/workflows/build.yml`. Each runs the functions on the same input and prints what they do, with pointers as offsets. While the 32-bit build existed, CI checked that three builds printed the same: `_asm` (32-bit, with the assembly), `_c` (32-bit, with the C versions, `LUNA_NO_INLINE_ASM`) and `_c` in the 64-bit build.

**The references.** The 32-bit assembly's output is now kept in `tools/asm-compare/reference/<Test>-asm.txt`, and CI's `asm-compare` job checks that each test's `_c` build on Windows x64, Linux and macOS prints the same (line endings aside: the references end lines with CRLF, as Windows wrote them, and `.gitattributes` keeps git from changing them). Each reference is the `asm-compare-win32` artifact of CI run [52069241989](https://github.com/Tim-Jenkins/luna-plus/actions/runs/52069241989) (`master` at commit `ba33be0`), byte for byte. The runs before and after it on `master` printed the same, up to run [52071902064](https://github.com/Tim-Jenkins/luna-plus/actions/runs/52071902064) (commit `f42dcfd`), the last `master` build with the 32-bit job. There is no 32-bit build to make them again, so they're **frozen**: if a test prints something else, the code no longer does what the assembly did. Fix the code, not the reference. Don't change what a test runs or prints: nothing can make its reference again.

Tests that need nothing from Windows (`LINUX_COMPARE_TESTS` in the workflow; so far `GXGFuncContainerCompare`) are also built on Linux, and must print the same there. The tests that build through the platform layer on macOS (`MACOS_COMPARE_TESTS`; all but the network ones) are built there too, on arm64, and must print the same ([macos.md](macos.md)).

In `4DyuchiGXGFunc`, every block is ported to C:
- the index creator (`IC*`) and the memory pool (`LAL*`, `*StaticMemoryPool`);
- the frame counters (`BeginAnalyze`, `EndAnalyze`), `IsValidFloat`, `IsValidVector3`, `GetEIP` and `CharToSmallASCII*`;
- (#84) the quick sorts (`QSort*`), the lookups and inserts of the two hash tables (`VBH*`, `QBH*`), `DPCQ`'s two process functions and the 2-bit image functions.

The C versions size blocks with `sizeof`, where the assembly assumed 4-byte pointers, and keep the assembly's behaviour where it isn't what the code looks meant to do:
- `IsValidVector3` checks every float; the assembly only ever checked the first.
- `VBH`'s key ORs the first odd byte, the next `WORD` and only one `DWORD` after them: the assembly's loop never moved on. A key of size 0 never matches (the assembly compares memory until it finds a difference).
- `DPCQProcessWithAscSort` writes 0 to each return address, not the function's result.
- `Convert2BitTo8BitImage` puts a byte's four pixels out in the opposite order to `Convert8BitTo2BitImage`'s. The 2-bit pixel functions take the bit position from x alone, not from y*width + x.
- With a size of 0 (no rows, fewer than 4 pixels in a row), the assembly's loops run 2^32 times; the C versions do nothing.

The vector and matrix math was already C: CMake builds never define `_USE_SSE`, so they always used the C versions of those functions. `GXGFuncContainerCompare` runs the containers and the functions from #84 with values above 4 GB in 64-bit builds (see "4DyuchiGXGFunc").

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
- `FontHashKey` (`CreateKey` until #89, when the GDI font cache that used it was removed), the font hash's key. It ORs together an odd byte, a `WORD` and then one `DWORD`: its loop over the rest never moves along, so only the first `DWORD` of the rest counts. The C version does the same.
- `CopyTextImage`, from `CFontCache`: copies a text image into a texture upside down, setting the top bit of every pixel but 0. The assembly never stops for a width or height of 0; the C version copies nothing.
- `QSortCacheItems`, the quick sort that `CIBCache` and `CVBCache` each had a copy of (`QSortIntASC`), now one function given the offset of the `int` to sort by. The assembly keeps the ranges left to sort on the machine stack; the C version keeps them in an array and takes them in the same order, so items with equal values end in the same order too.
- `__asm int 3` and `__asm nop`, as in `4DyuchiGXGFunc`.

None of it is floating-point, so the outputs match exactly. The SSE normal calculation in `VLMeshObject.cpp` and the other blocks inside comments are left as they are.

The rest of the client's inline assembly (#84) is ported to C too:
- **`4DYUCHIGXEXECUTIVE`:** `CreateGXObject`, `CreateGXLight` and `CreateGXDecal` take their objects from memory pools, not `new`, and each copied the vtable pointer of a dummy made with `new` into the object with `movsd`. That's now `CopyVTable` in `executive_asm.cpp`, which copies one pointer (8 bytes in a 64-bit build, where `movsd` copied 4).
- **`4DyuchiFileStorage`:** `IsSpace`, `SScanf` (sscanf for a file in a pack file) and the call in `CoStorage::FSScanf` that passed its own arguments on to `SScanf` or `fscanf`, now `ScanWithArgs`, which uses `vfscanf` in C. They're in `storage_asm.cpp` with the `Search*` functions `SScanf` uses, whose pointer comparisons and offsets no longer go through `int`. `SScanf` returns how many bytes it read. If a field is left once it's at the end, the assembly's release build moved on by the field's address, which `FSScanf` then clamped to the end of the file; the C version stays at the end, so `FSScanf` ends in the same place. `StorageCompare` doesn't run that case, since the address differs from build to build.
- **`[Lib]BaseNetwork`:** the index creator (`ICAllocIndex`, `ICFreeIndex`, `InitializeIndexDesc`, in `create_index.cpp`) and the spin lock around switching the message queue (`SwitchQueEnter`, `SwitchQueLeave`, now in `basenetwork_asm.cpp`), which uses `InterlockedCompareExchange`. The index table had one entry too few, so the last index was written past its end; it now has `dwMaxNum+1`, as `4DyuchiNET_Latest`'s copy already did.
- **`__asm int 3` and `__asm nop`** in those libraries, `SoundLib`, `[Client]LUNA` and the rest of the `4DyuchiGRX_myself97` files the executive compiles, as in `4DyuchiGXGFunc`.

None of it is floating-point except `SScanf`'s `%f`, which calls `atof` in both versions, so the outputs match exactly. Left alone: blocks inside comments; `RDTSC_BEGIN` and `RDTSC_END` in `4DyuchiGXGFunc/global.h`, which nothing uses; `MSSBreakPoint` in the Miles header (`SoundLib/mss/mss.h`, since removed with Miles, #86); and the launchers, patcher and crash reporter (`[Client]LogReporter`), which are out of scope (#83).

## Engine libraries

The libraries the client loads are being ported for the 64-bit client (#84). Each ported one is
built with `luna_pointer_checks` (`cmake/LunaLegacy.cmake`): in 64-bit builds a cast that cuts a
pointer to 32 bits, or widens a 32-bit value into a pointer, fails the build (C4311, C4302, C4312).

- **`4DyuchiFileStorage`:** pack files keep their layout: `PACK_FILE_HEADER` (92 bytes) and
  `FSFILE_HEADER` (32 bytes up to the name) have static asserts on their sizes.
  `tools/asm-compare/PackFileCompare` writes a pack from made-up files, changes it, and prints its
  bytes and what reads of it return; the 32-bit and 64-bit builds must print the same. An unused
  function that subtracted a pointer from a character (`BuildFileItemHeader`) is removed.
- **`[Lib]BaseNetwork`:** an accepted socket goes through the message queue as a `DWORD`
  connection index. Sockets are kernel handles, which keep only 32 significant bits in 64-bit
  Windows, so the cast is explicit and loses nothing. The client only connects.
- **`SoundLib`:** the repo had only Miles' 32-bit import library (`mss32.lib`), and the game ships
  only the 32-bit `mss32.dll`, so the 64-bit `SoundLib.dll` first had no sound. #86 rewrote it on
  miniaudio, behind the same interface (`SoundLib/SoundLib.h`), and removed Miles; see
  `SoundLib/SoundLib.cpp` for what it keeps from the Miles version.

- **`4DyuchiGXGeometry`, `4DYUCHIGXEXECUTIVE`:**
  - Offsets between pointers are taken as `char*` differences, not `DWORD` differences: the
    collision mesh offsets in `CMeshObject` and `CoModel`, the height field object from its tile
    object (`CHFieldObject`, `CTileObject`, where the offset can be negative), and the part of
    `SET_FRAME_ARGS` that `CoModel` compares.
  - Constructors that cleared everything but the vtable pointer with
    `memset((char*)this+4,0,sizeof(X)-4)` skip `sizeof(void*)` bytes, so a 64-bit build doesn't
    clear half the vtable pointer.
  - `CMotion`'s object name hash takes `DWORD_PTR` items (missed in #130).
  - `GXSchedulePROC`'s `arg1` is `INT_PTR`: the collision code passes pointers in it
    (`GXSCHEDULE_PROC_MSG_COLLISION`, `GXSCHEDULE_PROC_MSG_MEET_EVENT_TRIGGER`). So is the light,
    map object and decal procs' `arg1`, since the engine assigns the procs to each other. `INT_PTR` is
    `int` in 32-bit builds, so the client's procs, written with `int arg1`, still match there;
    a 64-bit client's must take `INT_PTR`.
  - The engine's error callback takes the code address as a `void*`; `GetEIP` still gives it as a
    `DWORD` (cut to 32 bits in 64-bit builds), now widened explicitly.
- **`4DYUCHIGX_RENDER`:**
  - `CTexture` and `CRenderTexture` picked a texture by masking pointers as `DWORD`s; they branch
    now.
  - The vertex and index buffer heap (`CD3DResourceBufferHeap`) works out offsets as `char*`
    differences.
  - The vertex buffer cache hashes and compares its keys (`VBCACHE_KEY`: a frame number and two
    pointers) as `DWORD`s, so the 4 bytes of padding a 64-bit build puts before the pointers are
    named (`dwReserved`) and every key is cleared before it's filled in. `CHashSearch` rounds its
    containers up to a multiple of the pointer size, so their pointers stay aligned.
  - The `.dds` loader read the file header into a `DDSURFACEDESC2`, which has a pointer; it now
    reads a 124-byte `DDS_FILE_HEADER`. The TIF headers get `static_assert`s.
  - The constructors that skipped the vtable pointer with `+4` skip `sizeof(void*)`, as in
    Geometry, and the one `__asm int 3` left (TIF) is `__debugbreak()`.

## Client

`[Client]LUNA` builds as 64-bit with `luna_pointer_checks` (#84), so the whole client (the exe and
every DLL it loads) is 64-bit. It passed the game test on the test VM (log in, map 19 and a field
map, combat, the UI) against the servers before the 32-bit client was removed.

- **Network messages:** the client compiles `[CC]Header/WireSizes.cpp` too, so every message is
  checked against its 32-bit size as the client sees it. The asserts for the
  messages between the servers (`ServerGameStruct.h`, which the client doesn't include) are inside
  `#ifndef _CLIENT_`. The 64-bit client built with every size unchanged.
- **Schedule procs:** the client's `GXSchedulePROC`s (`MHPlayerPROC`, `MHEffectPROC`, `MHLightPROC`,
  `MHCloudPROC`) take `INT_PTR arg1`, as the engine's typedefs do.
- **IDs kept in pointer containers:** the rider seats of a vehicle (`CVehicle`), the effect handles
  of an object's state effects (`CObject`), the open window IDs (`cWindowManager`), the farm image
  indices and the item an equip action uses go through `DWORD_PTR`/`INT_PTR` explicitly, as the
  servers' do.
- **Pointers kept as `DWORD`s:** the message box parameter (`cMsgBox`), an object ID or, for one
  message box, a friend's name, is a `DWORD_PTR`. The sounds playing (`CMHAudioManager`) were a
  hash table keyed by their own address cut to a `DWORD`; they're a `std::set<CSound*>`, and a sound
  effect unit keeps its `CSound*`.
- **Other:** the single-instance check's `CreateFileMapping((HANDLE)0xFFFFFFFF, ...)` uses
  `INVALID_HANDLE_VALUE`, which isn't `0xFFFFFFFF` in a 64-bit build. The Thai word break code
  (`ftwbrk.cpp`) compares pointers as pointers. The last inline assembly the client compiled
  (`MouseLib.cpp` and `MToolMouseStatus.cpp` in `4DyuchiGRX_myself97_util`) is `__nop()` and
  `__debugbreak()`. `4DyuchiGXGFunc`'s `_DEBUG` heap checks compare pointers, not `DWORD`s.
- **Its own files:** the client reads and writes a few files as raw structs: the options
  (`GameOption.opt`, `sGAMEOPTION` 192 bytes), the key settings (`MacroUserSet.mcr`, `sMACRO` 16),
  the user info files (`sUSERINFO_USERSTATE` 4, `sUSERINFO_QUESTQUICKVIEW` 40,
  `sUSERINFO_ERR_GIVEITEM` 44), the map tile files (`TILE_ATTR` 2) and the headers of the `.bin`
  scripts (`MHFILE_HEADER`, `AESFILE_HEADER`, 12 each). They hold only fixed-size fields, and now have
  `static_assert`s on their 32-bit sizes. The scripts themselves are text, parsed field by field.
  The Thai dictionary format (`ftwbrk.cpp`, `TRIE`) has pointers, but only Thai builds
  (`_TL_LOCAL_`) use it.
- **FreeImage** was a prebuilt 32-bit DLL; the client uses stb_image instead (`ImageFile.cpp`).
- **Sound:** `SoundLib.dll` is on miniaudio (#86; see "Engine libraries"). With no sound device
  it plays to miniaudio's null device, so the client runs the same with or without one.

`Renderer.dll` draws with SDL3's GPU API (#88) and needs `SDL3.dll` next to it, which the build puts
in `bin/`. The DirectX End-User Runtime and its `d3dx9_41.dll` are no longer needed.

## Data files

The engine reads its data files (models `.mod`, motions `.anm`, static models `.stm`, height
fields `.ttb`, materials `.mtl`, collision files, alpha maps, effect palettes, pack files) by
reading structs straight from them. The files were written by the 32-bit tools, so every struct
read from or written to a file must have the size and layout it has in a 32-bit build (#84):

- **Fixed-size structs** (only `DWORD`, `float`, `char` and the like) are read as before, with a
  `static_assert` on their 32-bit size next to each.
- **Structs with pointers** have a file layout struct with a 32-bit `DWORD` where the pointer is,
  also with a `static_assert`, and are read and written through it:
  - `HFIELD_DESC` (height fields): `FILE_HFIELD_DESC`, 108 bytes, with `HFieldDescFromFile` and
    `HFieldDescToFile`. Its three list pointers come from the file as whatever they were when it
    was written; they're now left `NULL` until the lists are allocated.
  - `BONE`, `BONE_OLD`, `PHYSIQUE_VERTEX` (skinned models): `FILE_BONE` (44 bytes),
    `FILE_BONE_OLD` (32) and `FILE_PHYSIQUE_VERTEX` (5), with the bone index and the index of the
    vertex's first bone, which `CPhysique::Initialize` turns into pointers as before.
  - `TEXTURE_PLANE` (light textures): `FILE_TEXTURE_PLANE`, 100 bytes. The engine always set
    `pPatch` to `NULL` after reading.
  - `ANIMATED_MESH_KEY` (motions): `FILE_ANIMATED_MESH_KEY`, 24 bytes. The exporter wrote its two
    list pointers as `NULL` for empty lists, and the engine now sets them `NULL` itself before
    reading the lists.
  - `FILE_MOTION_HEADER` had a `CMotionObject*` the engine never read; it's now a `DWORD`.
- **Headers read into an object's members:** some `ReadFile`s read a header straight into a run of
  members (`CBaseObject`, `CFaceGroup`, `CLightObject`, `CCameraObject`, `CCollisionMeshObject`,
  `CLightTexture`, `CPhysique`). Those runs hold only `DWORD`s, floats and names, so they keep their
  layout. `CMeshObject`'s ran on into a `SORT_LINK` of pointers, so it now reads a
  `FILE_MESH_HEADER` and copies its fields, and no longer fills the sort link from the file.

## 4DyuchiGXGFunc

The engine's containers kept pointers in `DWORD`s. Now (#84):
- **`ItemQueue`** (`4DyuchiGXGeometry`'s render queue) keeps where each item is as a `char*`. Each item's type ID is in a slot the size of a pointer, so items holding pointers stay 8-byte aligned in 64-bit builds.
- **The hash tables:** `VBH*` items and `QBH*` keys and items are `DWORD_PTR`: callers keep pointers in them, and `D3DResourceManager` keys on resource pointers, which would collide if cut to 32 bits. `VBHSelect`, `VBHGetAllItem`, `QBHSelect` and `QBHGetAllItem` write `DWORD_PTR`s, so callers that keep indices in them read them into a `DWORD_PTR` too.
- **`DPCQ`** arguments are `DWORD_PTR`s. A 64-bit item is twice the size, so the buffer is twice the size given, and holds as many.
- **`StaticResourcePool`** handles are `DWORD_PTR`s. Nothing calls it.

The callers in the engine and the client (`4DyuchiGXGeometry`, `4DYUCHIGX_RENDER`, `4DYUCHIGXEXECUTIVE`, `4DyuchiFileStorage`, `SoundLib`, `[Client]LUNA`) pass and read `DWORD_PTR`s. In 32-bit builds `DWORD_PTR` is the same type as `DWORD`, so nothing changes there.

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
