# Running locally

How to run the Distribute, Agent and Map servers against a local database, and point the client at them. This gets you through login and character creation into map 19, but not everything works yet (#6), so expect gaps. Please record what you find.

The setup this was written for is a Mac running SQL Server in Docker, plus a Windows 11 ARM VM in UTM that runs the servers and client. The steps are the same on a Windows PC: just run SQL Server wherever is convenient.

On a Mac with Apple Silicon, use an ARM (aarch64) Windows VM, not an emulated x86 one. The servers and client are x64 (64-bit x86; the 32-bit build was removed in #84), and Windows on ARM runs them with its own x64 emulation, while the rest of Windows runs natively. In an emulated x86 VM (QEMU emulating the whole machine) everything is slow: the client takes about 5 minutes to show the login screen and about 6 minutes to load a map. On an ARM VM those take about 30 seconds and 1 minute. Nothing in these steps changes for ARM.

## 1. Binaries

Every push to `master` builds everything in CI. To download the latest successful build, use the [GitHub CLI](https://cli.github.com/):

```powershell
$run = gh run list -R Tim-Jenkins/luna-plus --branch master --status success --limit 1 --json databaseId --jq '.[0].databaseId'
gh run download $run -R Tim-Jenkins/luna-plus -n luna-win64-release -D C:\luna\bin
```

`luna-win64-release` has the three servers with the DLLs they load (`INetwork.dll`, `DBThread.dll`, `SS3DGFunc.dll`), and the client (`LUNAClient.exe`) with the engine DLLs it loads (`Executive.dll`, `Geometry.dll`, `Renderer.dll`, `FileStorage.dll`, `Network.dll`, `SoundLib.dll`, `SS3DGFunc.dll`, `SDL3.dll`); see [64-bit.md](64-bit.md). The C runtime is linked statically, so you don't need a Visual C++ redistributable.

## 2. Database

SQL Server only ships x86 images, so on Apple Silicon it needs Rosetta. With [Colima](https://github.com/abiosoft/colima):

```sh
colima start luna --vm-type vz --vz-rosetta --cpu 2 --memory 4
docker run -d --name luna-sql --platform linux/amd64 --restart unless-stopped \
  -e ACCEPT_EULA=Y -e MSSQL_PID=Developer -e "MSSQL_SA_PASSWORD=<a strong password>" \
  -p 1433:1433 -v luna-sql-data:/var/opt/mssql \
  mcr.microsoft.com/mssql/server:2022-latest
```

Then create the databases with the Korean collation, run the three schema scripts and the three `db/procs/` scripts (procedures missing from the export), and run `db/seed/local-test.sql`. If you set the databases up before the `db/procs/` scripts existed, just run those three. The exact commands are in `db/README.md`. The seed script creates:

| Login | Password | Purpose |
|---|---|---|
| `GameSrv` (SQL login) | `luna` | What the servers connect as; hardcoded in `[CC]ServerModule/DataBase.cpp` |
| `test` (game account) | `test` | Normal player (UserLevel 6) |
| `admin` (game account) | `admin` | GM "god" level (UserLevel 1) |

Port 1433 is published on every interface of the host, and the passwords above are weak. Don't do this on a network you don't trust.

From a UTM VM on the default "Shared Network", the Mac is the VM's default gateway, usually `192.168.64.1`; check with `ipconfig` in the VM. `Test-NetConnection 192.168.64.1 -Port 1433` checks that the VM can reach the database.

## 3. ODBC data sources (Windows)

The servers are 64-bit and connect through ODBC data source names, so use the 64-bit ODBC admin, `C:\Windows\System32\odbcad32.exe` (the 32-bit one in `C:\Windows\SysWOW64` keeps a separate list, which servers built before #84 used). On the **System DSN** tab, add three DSNs with the "SQL Server" driver, which comes with Windows:

| Name | Server | Default database |
|---|---|---|
| `LUNA_MEMBERDB` | the database host, e.g. `192.168.64.1` | `LUNA_MEMBERDB` |
| `LUNA_GAMEDB` | same | `LUNA_GAMEDB` |
| `LUNA_LOGDB` | same | `LUNA_LOGDB` |

Use SQL Server authentication with `GameSrv` / `luna`.

## 4. Server folder

Run all three servers from one folder. Each server reads its config relative to its working directory.

1. Copy everything from `C:\luna\bin` into a working folder, e.g. `C:\luna\server`.
2. Copy the contents of `config/local/server/` from this repo into that folder:
   - `serverset.txt` holds the server set number (1).
   - `serverset/1/serverlist.txt` lists every server's address and ports. The comments in the file explain the format.
   - `serverset/1/DistributeDesc.txt` raises the account level Distribute accepts from 4 (GM only) to 6, so normal accounts can log in.
   - `serverset/1/MapServerDesc.txt` holds per-map settings (DB threads, village/PK flags). It needs a `$MAPNUM` block for each map server you run.
   - `serverset/1/ChannelInfo.bin` sets the channel name. Its source is `ChannelInfo.txt`; see [Packed .bin files](#packed-bin-files).
   - `ClientVerInfo.ver` holds the client version Distribute accepts. It has to match `g_CLIENTVERSION` in `[Client]LUNA/LUNAClient.cpp` (`LPTW10062701`), or every login fails with "invalid version".
3. Add the game data, one of:
   - **Original data (recommended).** If you have an original server's `system/` folder, copy it to `data/original/<name>/system/` (git ignores `data/original/`; the data isn't ours to redistribute) and run `python3 tools/import_original_data.py --from data/original/<name>`. It converts the tables whose format changed to what this source reads, takes what's missing from `data/minimal/`, and writes `build/data/`. See [Original data](#original-data).
   - **Minimal data.** Run `python3 tools/build_minimal_data.py`. This is the hand-written set from `data/minimal/` (#21): map 20 only, a few NPCs and monsters, no items or quests.

   Copy the contents of `build/data/` into the folder. Copy `System/Map/<map>.ttb` for each map you run (`20.ttb` at least) from the client install into `System\Map\` if the data didn't include it.
4. Keep `INetwork.dll` (the `4DyuchiNET_Latest` network library) and `DBThread.dll` next to the server executables. The servers load them like any other DLL; they no longer need registering with `regsvr32` (#12). Servers built before #12 created them through COM and failed with "unregistered Component" unless both were registered with `C:\Windows\SysWOW64\regsvr32.exe`. (Servers built before #24 also needed `MHConsole.dll` from the original server package. The console window is now part of each server.)

## 5. Start the servers

The servers' console windows stay blank, but each server writes logs under `Log\`, and the Map server writes `serverStart.txt`, which lists each startup step it reached. If it stops partway, the last line tells you where.

Start them in this order. Each takes its server number (for a Map server, the map number) as its only argument, and it must match a line in `serverlist.txt`:

```powershell
cd C:\luna\server
Start-Process .\DistributeServer.exe 1
Start-Process .\AgentServer.exe 1
Start-Process .\MapServer.exe 19
Start-Process .\MapServer.exe 20
```

New characters start on map 19, The Gate of Alker, next to the NPC Rien (`CreateCharacter` in `[Server]Agent/AgentDBMsgParser.cpp`, login point 2018). Map 20 is Alker Harbor, the town it leads to. If you set up the database before this changed, re-run `db/procs/LUNA_GAMEDB.sql`: its `MP_CHARACTER_CreateCharacter` puts new characters at map 19's start position. There's no monitoring server; when the servers can't find one, they connect to each other directly using `serverlist.txt`.

To run more maps, add a `3 <map> ...` line to `serverlist.txt` and a `$MAPNUM <map>` block to `MapServerDesc.txt`, then start `MapServer.exe <map>`. Give towns `*VILLAGE 1` (players are in peace mode there): the 2008 server set's own `config/Serverset/0/MapServerDesc.txt` marks maps 20, 51 and 52.

## 6. Client

The client reads its server list from `system/ServerList.bin` in its install folder. Back up the original, then copy in `config/local/client/system/ServerList.bin`, which points at a Distribute server on `127.0.0.1:17001`. If the client runs on a different machine from the servers, edit `ServerList.txt` and the user addresses in `serverlist.txt`, then re-encode the client file. The Distribute address in `ServerList.txt` can be a host name as well as an IPv4 address. The Agent's user address in `serverlist.txt` must be numeric, because the Agent listens on it; to give clients a different address or a host name (say, a router's public address or a dynamic-DNS name), add it as a seventh field on the Agent's line.

Copy the contents of `build/data/` into the client's install folder too, so its `System/Resource` matches the servers' exactly. Distribute checksums about 50 of those files at login and refuses a client whose copies differ ("Client files have been changed"). After that error, copy `config/local/client/LunaVerInfo.ver` back (the client resets it). (Servers built before #26 was fixed also leave the account's row in `LUNA_MEMBERDB.dbo.LoginTable`; delete it, or the next login fails with "The connection to the server has been lost".) The copy also brings the data's terrain (`System/Map/*.ttb`) to the client, so the client and the Map servers agree where the walls are.

Copy `LUNAClient.exe` and the engine DLLs from `C:\luna\bin` over the ones in a copy of the client install (the original install's 32-bit `LUNAClient.exe` and DLLs don't load with them). The renderer is on SDL3's GPU API (Direct3D 12 or Vulkan, #88): the client needs `SDL3.dll` next to it, and no DirectX End-User Runtime or `d3dx9_41.dll`. Sound is on miniaudio, compiled into `SoundLib.dll` (#86): the install's Miles files (`mss32.dll`, `System\Miles`) aren't needed and can be deleted. With no sound device the client plays to miniaudio's null device and runs as usual. Two environment variables help when testing: `LUNA_SOUND_DEVICE=null` uses the null device even where there is a sound device (nothing is heard), and `LUNA_SOUND_LOG=<file>` appends a line to that file for each thing `SoundLib` does: which device it opened, music started and stopped, sound files loaded, sound effects played and stopped, and any that found no free voice.

The client exits with "You should not execute directly this file!!" unless its first argument is `anrgideoqkr`, which the launcher normally passes:

```powershell
.\LUNAClient.exe anrgideoqkr
```

Log in as `test` / `test`. A new character starts in a corner of Alker Harbor next to a wall. The NPCs and monsters are just behind it: hold the right mouse button and drag to turn the camera, and use the mouse wheel to zoom out. Click an NPC twice to talk to it. Click a monster to attack it with your fists; monsters fight back once hit. The minimap is the easiest way to get around: click on it to walk there.

The game's size and window mode are in `system/launcher.sav`. Set `resolution` to `0`, `1` or `2` for 800×600, 1024×768 or 1280×1024, or give any width and height, for example `resolution = 1600 900`. Widescreen sizes show more of the world at the sides, and the interface windows keep to the screen edges. `windowMode = true` runs in a window, `windowMode = borderless` in a borderless window that covers the screen at the screen's own resolution (the `resolution` line is then ignored), and `windowMode = false` switches the screen to the game's resolution.

The client keeps the files it changes in `%LOCALAPPDATA%\LunaPlus`, not in its install folder, so it runs from a folder you can't write to, such as Program Files: options, key settings, the interface layout, screenshots and videos (`ScreenShot`), crash dumps (`*.mhd`) and logs. A `system\launcher.sav` there is read in place of the install folder's, so you can change the resolution without administrator rights. Settings saved in the install folder by older builds are still read until the game saves its own copy.

If the client crashes it writes a minidump, `LPTW10062701.mhd`, next to `LUNAClient.exe`. Some failures exit with no dump; for those, turn on Windows Error Reporting dumps under `HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\LUNAClient.exe`. The matching PDBs are in each CI run's `luna-win64-release-pdb` artifact.

## Original data

`tools/import_original_data.py` has been checked against one source: the Taiwanese LUNA Online server data from late 2008 (Big5 text, 165 files in `system/Resource`, plus `MapChannel.bin` and the server's terrain files). This source is from 2010, and these tables changed shape in between:

| File | Change |
|---|---|
| `SkillList.bin` | Two always-zero columns between area size and unit kind were removed (56 → 54). Physical and magic attacks with unit data type 0 get type 1: the servers only calculate damage for types 1 and 2, and give every other type 1 damage (#48) |
| `Skill_Buff_List.bin` | One column was added before the mana cost (33 → 34) |
| `MonsterList.bin` | `dwMonsterTargetType` was added after the object kind (124 → 125); 2 for bosses, 1 otherwise. The importer also shows the English name column instead of the Chinese one |
| `ItemList.bin` | Point type, two point values, item type and item type detail were added at the end (60 → 65) |
| `StaticNpc.bin` | A notice dialog id was added at the end (7 → 8). The importer also adds a marker for portal 1046, map 29's exit to map 28 (`PORTAL_MARKERS`): it is the one walk-in portal the data gives no marker, so the client drew nothing where it is, though walking there still worked. A marker is a row with the portal's index, position and `chx_num` (#93) |
| `Monster_<NN>.bin` | 57 spawn points on maps 14, 16, 22, 27, 28, 53, 54 and 55 are on blocked tiles of the map's terrain. The servers since 2010 make a monster at a random open spot within its group's regen range (a fifth `#ADDCONDITION` number), but the 2008 data has no range, so the range is 1 and the monster is made on the point itself, inside a wall, where it can't move and nobody can reach it (`CRegenManager::RegenObject`). The importer moves each such point to the nearest open tile of the ground the map's other monsters stand on, up to 1500 away (`MAX_SPAWN_MOVE`; 56 points, by 75 to 1441), and drops the one point farther from it, on map 55 (#95) |
| `ConductList.bin` | `bInvalidOnVehicle` was added at the end (7 → 8). Without it the client crashes entering the world (`cConductManager::RegistConduct`) |
| `FarmRenderObj.bin`, `FarmRenderObjP.bin` | Split per farm map: `CSHFarmManager::LoadFarmInfo` (`hseos/Farm/SHFarmManager.cpp`) reads `FarmRenderObj<NN>.bin` (without the map column) and `FarmRenderObjP<NN>.bin` for farm map NN. The importer writes `FarmRenderObj02.bin` and `FarmRenderObjP02.bin` for map 2 (Alker Farm, the only farm in 2008) and keeps the single files, which Distribute checksums. Without them the map 2 server puts every farm at (0, 0), and the client never loads its farm object list, so `CLI_GetFarmRenderObjList` reads through a null pointer when a farm object shows |

Everything else is copied unchanged and loads without errors, but only the files above have been compared field by field with their loaders. The terrain files `map/01.ttb` and `map/02.ttb` are written as `1.ttb` and `2.ttb`, the names the Map server opens (`system/map/%d.ttb`); with the zero it found no file and gave the map an open grid with no walls (#97). The importer takes the Devil race lists (`*_D_*`) and `skillScript.bin` from `data/minimal/`, since the 2008 data predates them.

Known issues with this data:
- Text is translated to English from `data/translations/en/` (`tools/translate_data.py`): item, skill, buff, NPC, map, quest and quest-item text, monster speech and character-creation names. Entries are keyed by a hash of the original bytes, so the repo holds no original text. Pass `--no-translate` to keep the Chinese. Files the game never shows (`TooTipMsg`, `Tooltipinfo`, `Trade`, `Quest`, `Dealitem`) and the `FilterWord` banned-name list are left as they are.
- The client install's terrain for maps 13, 19, 51, 52, 81 and 83 (`System/Map/<n>.ttb`) differs from the 2008 data's. The client's files are later edits (2009 and 2010; its `81.ttbasli` is the data's `81.ttb`): they block more tiles, some of them under monster spawn points and NPCs in the 2008 data (one NPC on map 19), and leave maps 81 and 83 almost all blocked. On those maps every spawn point, NPC, portal and login point in the data is on open ground in the data's copy, so the servers use it, and copying `build/data/` into the client replaces the client's copy (#94).
- `MapChannel.bin` gives map 20 three channels.
- Map 29 is entered through a quest, not a portal: the quest NPC next to map 28's arrival point from map 29 ends quests 405 and 406 with a `*MAPCHANGE` to map 29. Portal 1045 (map 28 to 29) only records that arrival point. Its position is the map's corner, (0, 0), which nobody can walk to, so it has no marker; it stays because the Agent finds the way into a map by a portal's destination (`CServerSystem::GetMapChangeIndex`), as for the date-matching warps on map 20 (#93).
- Map 52, The Town of Nera Castle, has no spawn file, and needs none: it is a town (`*VILLAGE 1` in the 2008 server set's `MapServerDesc.txt`) and the siege's village (`SiegeWarMapInfo.bin`), and the 2008 server set runs it (three channels in `MapChannel.bin`) with no monsters (#96).
- `NpcRecallInfo.bin` NPC 3, on map 52, is the hidden way into the culvert (map 82): the marble-pattern NPC 130 recalls it, and clicking it moves players to map 82. It can't work yet, and nothing recalls it in play (only a GM command can), since NPC 130 isn't placed. Its NPC kind, 94, isn't in `NpcList.bin` (which stops at 90), and map 82 has no server data. Both belong to the siege rebuild (#113): the kind needs role 21 (`PORTAL_ROLE`), or the client refuses the move (`MBI_RECALLPORTAL_CHANGEMAP`, `GlobalEventFunc.cpp`), and its model is probably the portal effect `eff_maploading` (`n031.chx`, as kind 31, or its copy `n091.chx`). `NpcList.bin` can't simply gain a row for 94: the client looks a kind up by position (`m_NpcList[kind - 1]`, `CGameResourceManager::GetNpcInfo`), so kinds 91–93 must come first, and those are likely the siege NPCs #113 adds. The audit checks that every kind is on its row.
- Map 84, Advanced Dungeon, is the siege dungeon (`SiegeDungeon.bin`). A castle's owning guild enters it from the castle's teleport list (`MapMoveScroll_81.bin`, `MapMoveScroll_83.bin`), so it needs no portal. Its spawn file places 170 monsters of kinds 397, 399, 400 and 401. Those kinds aren't in `MonsterList.bin` (which stops at 351), and nothing in the data or the client says what they were, so the Map server creates none. The import leaves them out: defining them is design work (#123), and nobody can enter the dungeon until the siege works (#113). It also has no `MapChannel.bin` entry (#98).
- Map 19, where new characters start, is a field. The nearest monsters are Slimes, a walk east of the login point (147, 119), around (260, 95) to (265, 150) on the minimap. On map 20 (a town) the spawns are training dummies (Bambusoideae, Rotten Board, level 10) and Puppies (level 1) near its login point at (347, 400).

### Files the 2008 data lacks

The servers open some resource files that the 2008 data doesn't have (`tools/map_audit.py` lists them under "Across maps"). Almost every loader checks nothing: a missing file leaves its table empty (`CMHFile` reports end of file at once), and the feature it configures is off. Those are left absent on purpose, since they configure features added after 2008 and writing them would mean inventing game design:

| File | Loader | Without it |
|---|---|---|
| `Housing_Setting.bin`, `Housing_FunitureList.bin`, `Housing_BonusList.bin`, `Housing_actionGroupList.bin`, `Housing_actionList.bin` | `HousingMgr::LoadHousing_Setting`, `CGameResourceManager::LoadHousing_*` | No housing. The housing map (99, `HOUSINGMAPNUM`) isn't in the 2008 `MapChannel.bin`; other maps place no house-ranking NPCs |
| `Cooking.bin` | `cCookManager::Init` | No recipes or campfire NPCs, so nothing can be cooked. A cooking skill book raises the cooking level with no requirement, which unlocks nothing |
| `LimitDungeon.bin` | `CGameResourceManager::LoadLimitDungeonScript`, `CLimitDungeonManager::RefreshScript` | No time-limited dungeons. The schedule keeps its placeholder event, so `Process` stays safe |
| `DungeonKeyList.bin` | `CGameResourceManager::LoadDungeonKeyList` | No instanced dungeons: entering with a key is refused (`eDungeonERR_NoKeyInfo`) |
| `HideNpcList.bin` | `CGameResourceManager::LoadHideNpcList` | No NPCs are hidden |
| `ItemCompose.bin` | `CGameResourceManager::LoadComposeScript` | No item composition: requests are refused (`TypeNotExistedScript`) |
| `MoveNpc.bin` | `CMoveNPCRes` (`NPCMoveMgr.cpp`) | No NPCs that travel between maps |
| `NpcSummonItem.bin` | `CItemManager::LoadNpcSummonItemInfo` | NPC-summoning items are refused (`eItemUseErr_ForbiddenSummon`) |
| `MonsterReward.bin` | `CGameResourceManager::LoadMonsterRewardList` | Monsters drop no event items. Its `ASSERTMSG` is compiled out of release builds |
| `PCRoomInfo.bin` | `CPCRoomManager::LoadScript` | No internet-café (PC room) bonuses |
| `vehicleScript.bin` | `CGameResourceManager::LoadVehicleScript` | No vehicles: every vehicle gets an empty script with no seats |
| `trigger_<NN>.bin` | `Trigger::CParser::Update` | No map triggers (later dungeons use them). It checks the file with `stat` and loads nothing |
| `fishing_<NN>.bin` | `CFishingManager::Init` | No fishing on that map. The 2008 data has `Fishing_02.bin` for map 2 (Alker Farm); the case differs, which Windows ignores and `platform/src/files.cpp` matches on Linux |

`FarmRenderObj<NN>.bin` and `FarmRenderObjP<NN>.bin` are made from the single 2008 files (see the table above). The Map server reads only `FarmRenderObjP<NN>.bin`; `FarmRenderObj<NN>.bin` is client-only. The audit, which reads the original data and not the import, still lists them as absent.

## Packed .bin files

Files the game opens in `"rb"` mode (`CMHFile`) are encoded. `tools/mhbin.py` reads and writes the original (non-AES) encoding, which both the client and the servers still accept:

```sh
python3 tools/mhbin.py encode config/local/server/serverset/1/ChannelInfo.txt config/local/server/serverset/1/ChannelInfo.bin
python3 tools/mhbin.py decode some.bin some.txt
```

`decode` also reads the client's AES-encrypted files (the newer encoding, header version 20090506), for example the effect lists in `Data/Script/Direct/List_*.befl`, which map the effect ids used in `SkillList.bin` to effect files, and `Data/Interface/Windows/SystemMsg.bin`, the text of the client's system messages. `encode` still writes only the original encoding.

## Known gaps

- Without original data, the game data is a minimal hand-written set (`data/minimal/`): map 20 has eight NPCs and fifteen monsters, but there are no items or quests, and the only skills are the unarmed basic attack and one melee attack per monster.
- UTM gives Windows guests no 3D acceleration, so the client renders in software (Direct3D 12 on WARP). That's fine on an ARM VM but very slow on an emulated x86 one.
- UTM's default Windows desktop is 1024×768, the same size as the game window, so the window's title bar pushes the bottom edge (the chat input) off screen. Raise the resolution in Windows' display settings if you need it, or run the game smaller (see `launcher.sav` in step 6).
