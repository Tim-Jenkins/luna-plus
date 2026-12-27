# Wire format

The client and servers send network messages as raw C structs: the bytes of a struct such as `MSG_DWORD` go onto the socket as they are. Both ends must agree on every message's size and layout, or they read each other's fields at the wrong offsets.

## Where messages are defined

- **Base:** every message derives, directly or indirectly, from `MSGROOT` (`[CC]Header/CommonStruct.h`).
- **Main headers:** most messages are in `[CC]Header/CommonStruct.h` and `[CC]Header/ServerGameStruct.h`. Both are packed to 1 byte (`#pragma pack(push,1)`).
- **hseos managers:** a few are nested in the shared managers, for example `CSHFamilyManager::PACKET_FAMILY`. These use default packing.
- **Not covered:** `[CC]Header/CommonStructMS.h` holds the monitoring tools' protocol, not the game's, and isn't checked.

Because of the packing, a message changes size only if one of its fields does. The fields that do between 32- and 64-bit builds are pointers, `size_t`, `time_t` and the `*_PTR` types. Windows keeps `long` and `DWORD` at 4 bytes in both.

## Size checks

`[CC]Header/WireSizes.h` asserts the size of every message (340 of them) as the original 32-bit build sends it. It's compiled into the Map server and the client through `[CC]Header/WireSizes.cpp`. The client doesn't include `ServerGameStruct.h`, so the asserts for its messages (between the servers) are inside `#ifndef _CLIENT_`.

If a change makes a message a different size, the build fails with `<name> changed size: the wire format would break`. Often this means the message has a field that is 8 bytes in a 64-bit build. Use a fixed-size type there instead (`DWORD`, not `size_t`).

The layouts don't depend on which program includes them: the client and all three servers define `_CRYPTCHECK_`, which adds a byte to `MSGROOT`, and none defines `_TW_LOCAL_`. So checking them in one program per build is enough.

## Changing a message on purpose

There is no 32-bit build any more (#84), so the 64-bit build makes the sizes. Every message it has already matches the 32-bit size (the asserts check that), so regenerating changes only the messages you touched. When you add or change a message:

1. `python3 tools/gen_wire_sizes.py dump tools/wire-sizes/WireSizeDump.cpp` lists every message struct in a small program. (`python3 tools/gen_wire_sizes.py list` just prints them.)
2. Build it: `cmake --build --preset win64-release --target WireSizeDump`.
3. Run it from a Command Prompt and save its output as `[CC]Header/WireSizes.h`. (PowerShell's `>` writes UTF-16, which won't compile.)
   `build\win64\bin\Release\WireSizeDump.exe > "[CC]Header\WireSizes.h"`
4. Check the diff: only the messages you meant to change should differ. A new message has no 32-bit size to check against, so make sure it holds only fixed-size fields.

CI builds `WireSizeDump` and checks that it prints `WireSizes.h` as it is, so a header left behind after step 1 fails there.

A changed message also needs a client and servers built from the same source, as it always did.
