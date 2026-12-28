# 8. On macOS the game data is outside the app

Date: 2026-12-28
Status: Accepted

## Context

On Windows the client runs from its install folder: the game data (`Data`, `System`, about 3.5 GB) is beside `LUNAClient.exe`, and every data path in the code is relative to it (`StartFolder.cpp` switches to the exe's folder first). The files the client writes are in the user's folder since #7 (`UserData.cpp`).

The macOS client is an app bundle, `LunaPlus.app` (#89). The 2008 game data is not ours to give away, so the app CI builds and uploads can't include it, and nothing in the repository can. The app still has to find it. Where:
- **Inside the app** (`Contents/Resources`): one file to move around, but the app CI makes can't have it, so a player would have to open the bundle and copy 3.5 GB into it, which breaks its signature. An app downloaded from the internet is also run from a random read-only copy (App Translocation) until it is moved.
- **Next to the app** (a folder beside `LunaPlus.app`): simple, but App Translocation hides the app's real folder, and `/Applications` is a poor place for game data.
- **In `~/Library/Application Support/LunaPlus`**, the folder macOS gives programs for their files, where the client's settings already are (`SDL_GetPrefPath`): always writable, found the same way however the app is started.

## Decision

**The app contains code only. It starts in a data folder outside it, the first of:**
1. `$LUNA_DATA_DIR`, if set (for testing, and for running from a terminal);
2. the `DataFolder` setting: `defaults write io.github.tim-jenkins.lunaplus DataFolder /path/to/folder`, for a player who keeps the data elsewhere, such as an external disk (an environment variable doesn't reach an app started from Finder);
3. `~/Library/Application Support/LunaPlus/GameData`.

A data folder is a Windows client install (`Data` and `System`), with the server data and the server list over it as on Windows ([running-locally.md](../running-locally.md), step 6). If the folder has no `Data` and `System`, the app says where it looked and how to choose another, and quits. `tools/macos/install-game-data.sh` makes the folder from a client install (APFS clones, so it takes no space).

The plain program, `build/macos/bin/LUNAClient`, keeps working as before: it reads the data from the current folder unless 1 or 2 is set.

`GameData` is a folder of its own, not `LunaPlus` itself, because the data and the client's own files have names in common (`system/launcher.sav`, a `Data` folder beside the user's `data/interface/log`), and `UserData::GetReadPath` reads the user's copy first.

The client's own files stay where `UserData` puts them: `~/Library/Application Support/LunaPlus` (settings, interface layout, screenshots, capture output), except the logs, which go to `~/Library/Logs/LunaPlus`, where Console finds them.

## Consequences

- The app CI uploads is the same for everyone and holds no game data; CI checks the zip's contents.
- A player sets up the data once, with the script or by hand, and later builds of the app find it.
- The data folder is read as the Windows install folder is since #7, which may be read-only (the pack files fall back to read-only access). The default folder is writable anyway.
- A `system/launcher.sav` in `~/Library/Application Support/LunaPlus` still overrides the data folder's, as on Windows.
