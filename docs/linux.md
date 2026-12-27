# Linux build

The servers are being ported to Linux, a piece at a time (#12). The plan, with each step, is in [#12](https://github.com/Tim-Jenkins/luna-plus/issues/12). So far the Linux build compiles:

- `platform/`: stand-ins for the Windows headers and calls the servers use, with a test.
- `[Lib]YHLibrary`: the parts the servers use. `connection.cpp`, `MemoryPool.cpp`, `Strclass.cpp`, `Fileio.cpp` and `Encryptor.cpp` are left out; no server uses them.
- `4DyuchiGXGFunc`: a static library here (a DLL on Windows), with the C versions of its x86 assembly from the 64-bit port.
- `4DyuchiNET`: `libINetwork.so`, exporting only `Create4DyuchiNET`. Its completion port and overlapped socket calls come from `platform/src/iocp.cpp` (see below). `network_test` checks it through its interface. That test runs an echo server for many TCP clients at once, connects the network to itself, and checks timer events, messages split across reads, large messages, and disconnects from either end.
- `[Lib]BaseNetwork`: the client's network (#87), `libNetwork.so`, exporting only `CreateBaseNetwork`. The COM registration code (`BaseNetworkDll.cpp`) is Windows-only. Like 4DyuchiNET it works through completion ports (see below). The client isn't built here; `basenetwork_test` checks the library as the client uses it: connected to itself and to plain TCP sockets, with its events taken by polling, messages of many sizes both ways, messages split across reads, disconnects from either end, connecting again after the server goes away, and closing.
- `[Lib]DBThread`: `libDBThread.so`, against unixODBC with Microsoft's ODBC Driver 18 for SQL Server, exporting only `CreateDBThread`. The COM registration code (`DBThreadDll.cpp`) is Windows-only. `dbthread_test` runs queries through it against a real SQL Server.
- `[Server]Distribute`: `DistributeServer`. It starts, listens, connects to the other servers and to its databases, and closes cleanly.
- `[Server]Agent`: `AgentServer`. The same: it connects to Distribute and its databases, and closes cleanly.
- `[Server]Map`: `MapServer`. It loads its map (tiles, monsters and their AI, NPCs, quests), connects to Agent and its databases, runs the game, and closes cleanly.

The same platform layer also builds the code that is portable so far on macOS ([macos.md](macos.md)), with its completion ports on kqueue.

The servers and their libraries are built into `build/linux/bin`, where the servers find the libraries. CI builds everything on Ubuntu 24.04 for x86-64 (the `linux` job). It runs `platform_test`, `network_test` and `basenetwork_test`, and `dbthread_test` against a SQL Server it starts in Docker. Locally the build also works on 64-bit ARM.

## Building

On Linux with clang, lld, CMake, Ninja, and the unixODBC and curl headers (`unixodbc-dev`, `libcurl4-openssl-dev`):

```sh
cmake --preset linux
cmake --build --preset linux-release
build/linux/bin/platform_test
build/linux/bin/network_test
build/linux/bin/basenetwork_test
```

From macOS, the same commands run in a Docker container, for example an `ubuntu:24.04` image with `clang lld cmake ninja-build unixodbc-dev libcurl4-openssl-dev` installed, with the repo mounted.

## The database

The servers reach SQL Server through ODBC data source names, as on Windows ([running-locally.md](running-locally.md), step 3): `LUNA_MEMBERDB`, `LUNA_GAMEDB` and `LUNA_LOGDB`, with the login `GameSrv` / `luna`. On Linux:

1. Install Microsoft's ODBC Driver 18 for SQL Server (`msodbcsql18`) from Microsoft's package repository; see Microsoft's instructions for your distribution. It also installs unixODBC and its `isql`.
2. Add the data sources to `/etc/odbc.ini`, or to a file named by the `ODBCINI` environment variable:

   ```ini
   [LUNA_MEMBERDB]
   Driver = ODBC Driver 18 for SQL Server
   Server = 192.168.64.1,1433
   Database = LUNA_MEMBERDB
   Encrypt = no

   [LUNA_GAMEDB]
   Driver = ODBC Driver 18 for SQL Server
   Server = 192.168.64.1,1433
   Database = LUNA_GAMEDB
   Encrypt = no

   [LUNA_LOGDB]
   Driver = ODBC Driver 18 for SQL Server
   Server = 192.168.64.1,1433
   Database = LUNA_LOGDB
   Encrypt = no
   ```

   `Server` is the database host. Driver 18 encrypts by default, and a SQL Server in Docker has only a self-signed certificate, so `Encrypt = no` (or `TrustServerCertificate = yes`) is needed.
3. Check them: `echo "SELECT 1" | isql -b LUNA_GAMEDB GameSrv luna`, then `build/linux/bin/dbthread_test`, which uses `LUNA_GAMEDB` unless you give it a data source, user and password.

## Running the servers

Set up a server folder as on Windows ([running-locally.md](running-locally.md), step 4): the contents of `config/local/server/` and the game data (`build/data/`). Run each server from that folder with its number, as on Windows, Distribute first:

```sh
cd server-folder
path/to/build/linux/bin/DistributeServer 1 &
path/to/build/linux/bin/AgentServer 1 &
path/to/build/linux/bin/MapServer 19
```

Each takes commands on standard input (`menu`, `exit`) and closes on Ctrl+C or SIGTERM.

### In Docker

`docker/Dockerfile` builds an image with the three servers and Microsoft's ODBC driver (building it accepts the driver's licence), and `docker/compose.yaml` runs Distribute, Agent and Maps 19 and 20 from it, one container each:

```sh
LUNA_SERVER_DIR="$PWD/server-folder" docker compose -f docker/compose.yaml up -d --build
docker compose -f docker/compose.yaml logs -f
docker compose -f docker/compose.yaml down
```

- **The server folder** is set up as above, and mounted at `/luna/server`; the servers' logs go to its `Log/`. Over `serverset/1/serverlist.txt`, copy `config/docker/server/serverset/1/serverlist.txt`: Distribute and Agent listen for clients on every interface (`0.0.0.0`), where Docker's published ports arrive, and the Agent's line ends with the address the client is sent to, the machine running Docker. That is `127.0.0.1` for a client on the same machine; for one elsewhere, use the machine's address as the client reaches it, there and in the client's `system/ServerList.bin` (`*USERSERVER 1 <address> 17001 "Linux" 1`, encoded with `tools/mhbin.py`).
- **The database:** `LUNA_DB_SERVER` (default `host.docker.internal,1433`, SQL Server published on the Docker machine) names it, as `host,port`. Each container writes the three data sources to its `/etc/odbc.ini` from it, with `Encrypt = no` unless `LUNA_DB_ENCRYPT` says otherwise.
- **Ports:** the containers share one network namespace, so the servers reach each other at `127.0.0.1` as the server list says, and only Distribute's and Agent's client ports, 17001 and 17101, are published. Through the published ports the servers see every client at Docker's gateway address, not its own.
- **Order and stopping:** Agent waits 2 seconds for Distribute to start, and the Maps 4 for Agent (`LUNA_START_DELAY`). `docker compose stop` or `down` sends each server SIGTERM, Maps first, and each saves and closes.
- **More maps:** copy the `map20` service with another map number, and add its line to the server list.

## How it works

The code stays as written for MSVC, and the build makes clang accept it:

- **Compiler:** clang with `-fms-compatibility -fms-extensions`. It accepts backslashes in include paths and the MSVC language extensions the code uses. `-fgnuc-version=4.2.1` puts back the `__GNUC__` that MS-compatibility mode drops, which glibc's headers need. `-fms-compatibility-version=19.40` makes clang behave as VS2022, not as an MSVC from before `char16_t` and `char32_t`, which the C++ library's headers use. `luna_legacy_target()` sets these on Linux (`cmake/LunaPosix.cmake`).
- **Windows headers:** `platform/include` has its own `windows.h`, `winsock2.h`, `process.h` and so on. They declare only what the servers use, and `platform/src` implements it (the `luna_platform` library). The types keep their Windows sizes: `DWORD` and `LONG` are 32-bit, although `long` is 64-bit on Linux, so structures sent over the network keep their layout. `static_assert`s check this.
- **CRT names:** `luna_compat.h` is force-included in every file. It provides the MSVC runtime's names (`stricmp`, `_itoa`, `_countof`, the `_tcs*` functions and so on), which the code uses without including `windows.h`.
- **`min` and `max`:** they're functions in the global namespace, not macros, so the C++ library's `std::min` and `std::max` still work. They return a value of the type the macro's `?:` would have (`std::common_type`), never a reference: a reference to a parameter is gone when the function returns, and clang then drops the code that uses it.
- **Case in file names:** Linux file names are case-sensitive, so every `#include` must name its file with the right case. `tools/check_include_case.py` checks this and CI runs it. Windows SDK headers are included in lowercase (`windows.h`, `winsock2.h`).
- **ODBC:** `platform/include` wraps unixODBC's `sql.h`, `sqlext.h` and `sqltypes.h`. Each wrapper sets `ALREADY_HAVE_WINDOWS_TYPE` and supplies the ODBC types at Windows' sizes; otherwise unixODBC would define `DWORD` as a 64-bit `unsigned long`. `SQLLEN` is 64-bit, as in the 64-bit Windows build.
- **`stdext::hash_map` and `hash_set`:** `platform/include` has `<hash_map>` and `<hash_set>`, which make them `std::unordered_map` and `std::unordered_set`.
- **The console:** on Windows each server shows a console window (`[CC]ServerModule/Console.cpp`). On Linux, `ConsoleTerminal.cpp` takes its place:
  - **Log lines:** they go to standard output.
  - **Commands:** each line typed on standard input is a command. `menu` lists the window's menu items, and `menu N` runs one.
  - **Closing:** `exit`, Ctrl+C or SIGTERM (`docker stop`) close the server.
  - **Windows:** there are none. `GetActiveWindow()` names the console, and messages posted to it go into one queue, which the console reads. That is how a server's own `SendMessage(g_hWnd, WM_CLOSE, ...)` still closes it.
- **Starting:** the servers start at `WinMain`. The `luna_winmain` library has a `main()` that calls it with the command line.
- **One copy per server:** each server makes a named file mapping to see whether another copy is running. On Linux that is a lock on a file in `/tmp`.
- **Crash dumps:** there are no minidumps on Linux (`MiniDumper` does nothing there). A crash leaves a core dump where the system allows one.
- **File paths:** the code writes paths as Windows takes them: with backslashes, and in any case (`system\resource\filterWord.bin`, `./System/Resource/...`, `./log/` beside `./Log/`). `fopen`, `_access`, `stat`, `_tstat`, `CreateFile`, `DeleteFile` and `CreateDirectory` go through `platform/src/files.cpp`, which turns backslashes into slashes. Each part of the path that doesn't exist as written takes the name of an entry that matches it in any case. A new file keeps the name it was given, in the folder that matched. So the data needs no renaming, as long as no folder holds two names that differ only in case.
- **Files by handle:** `CreateFile` returns a handle to an open file, which `ReadFile`, `WriteFile`, `GetFileSize` and `CloseHandle` take, as the Map server reads its tile maps. They are synchronous.
- **Loop variables:** old MSVC kept a variable declared in a `for` statement in scope after the loop, and some code uses it there. Such a variable is declared before its loop instead.
- **`atoi`:** `luna_compat.h` makes it MSVC's, which gives `INT_MAX` or `INT_MIN` for a number out of range; glibc's keeps the low 32 bits.
- **Text:** `IsDBCSLeadByte` is always false. The servers handle English (single-byte) text only, as on an English Windows.
- **Libraries named in the source:** `#pragma comment(lib, ...)` names Windows libraries. The build links with lld and tells it to ignore them.
- **Network I/O:** 4DyuchiNET, and the client's BaseNetwork since #87, work through a Windows I/O completion port. `platform/src/iocp.cpp` provides the calls they use, on epoll (on macOS, kqueue; see [macos.md](macos.md)):
  - **Ports:** a completion port is a queue of completions.
  - **Sockets:** a socket attached to one becomes non-blocking and is watched by one I/O thread.
  - **Starting I/O:** `WSARecv` and `WSASend` try at once, and finish on the I/O thread if they have to wait. Either way they queue one completion, as on Windows.
  - **Closing:** `closesocket` aborts what is still pending, which then completes with `ERROR_OPERATION_ABORTED`.
- **`char` is signed,** as MSVC has it on every target: the build passes `-fsigned-char`, and `luna_compat.h` checks it. On 64-bit ARM, `char` would otherwise be unsigned, and code that widens a `char` would get other values. The checksum on network messages (HSEL) is one: the servers then dropped every login from the Windows client.
- **Evaluation order:** where the code reads and changes a variable in one statement, MSVC and clang can evaluate it in different orders. HSEL's `lpStream[--iRemainCount] ^= *(lpChar + iRemainCount)` used the new count with MSVC and the old one with clang. Login messages from the Windows client then decrypted with one wrong block. These statements are written out in MSVC's order. A scan (clang's `-Wunsequenced`, compiling as C++14, where such statements are unsequenced) finds no others in the servers.
- **Optimizer:** `-fno-delete-null-pointer-checks`, `-fno-strict-aliasing` and `-fwrapv` make clang optimize as MSVC does where the code relies on it. Some classes (`cPtrList`, `CPlex`, as in MFC) are called on null pointers and check `this` themselves.
- **Listening ports:** the networks set `SO_REUSEADDR` on their listening sockets on Linux, so a restarted server can bind its port while old connections wait out TIME_WAIT, as on Windows.
- **Shared libraries:** `4DyuchiNET` and `DBThread` are shared libraries with hidden symbols, as DLLs are on Windows, because they define classes with the same names as the server code.
- **One platform library:** `luna_platform` is a shared library too, `libluna_platform.so`, as kernel32 and ws2_32 are DLLs. The servers and those libraries pass handles to each other (a server gives DBThread and 4DyuchiNET its events), so they share one table of handles, one `GetLastError` and one table of sockets.
- **Handles:** a handle is the address of its object, and `platform/src/handles.cpp` keeps the set of open ones. A call on a closed handle fails with `ERROR_INVALID_HANDLE`, as on Windows, instead of reaching a deleted object. 4DyuchiNET's timer thread relies on that: when a server closes, it resets an event the server has already closed.
- **Ending threads:** `_endthreadex` and `_endthread` end the calling thread as returning from it would, and set its exit code.

## Adding to it

When a source file needs a Win32 call that `platform/` doesn't have yet:
- **Declaring it:** declare it in the matching header in `platform/include`, under the name the Windows SDK uses.
- **Implementing it:** implement it in `platform/src`, and add a check to `platform/test/platform_test.cpp` if the behaviour matters, for example a return value.
