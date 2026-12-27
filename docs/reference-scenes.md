# Reference scenes and capture mode (#88)

DirectX 9 (`4DYUCHIGX_RENDER`) is replaced by a renderer on SDL3's GPU API ([ADR 2](adr/0002-sdl3-gpu-renderer.md)). Before it is removed, the maintainer compares the two side by side on a fixed set of views of the game, the **reference scenes**. The client's **capture mode** visits each scene and saves its frame as a PNG; `tools/reference-scenes/compare.py` puts two sets of captures side by side with a difference image and a score. The scores are a guide for the sign-off, not a test that passes or fails.

## Running capture mode

```
LUNAClient.exe anrgideoqkr --capture <scenes file> [--capture-out <folder>]
```

or the environment variables `LUNA_CAPTURE=<scenes file>` and `LUNA_CAPTURE_OUT=<folder>`. Without them the client runs as always. The images and `capture.log` go to the out folder, by default `%LOCALAPPDATA%\LunaPlus\capture`. The client logs in by itself, visits the scenes in order, writes `<scene>.png` for each, and quits. While it runs it takes no mouse or keyboard input, the mouse counts as outside the window (nothing is hovered), and it stays active without the focus (the inactive game sleeps 10 ms a frame).

`capture.log` has a line for each step: each view reached, each scene captured (with the map, the hero's position, and the frames and time it settled for), the frame times, and a last line `done: N of M scenes captured, K failed`. A scene that can't be set up (the hero on another map, a move that doesn't arrive in 15 s) is logged as FAILED and skipped; if the game itself can't be reached in 2 minutes, the run ends.

The capture is `I4DyuchiGXRenderer::CaptureScreen` (a TGA of the back buffer, taken after the frame is drawn and before it is presented, as the F12 screenshot is) turned into a PNG with stb_image_write, so a new renderer only has to implement `CaptureScreen`.

### What it needs

- **Servers** with map 19 (The Gate of Alker), and the client set to **1024x768, windowed** (`system\launcher.sav`), the size the references were captured at.
- **An account with UserLevel 2 or 3.** The hero is placed with the GM move command (`MP_CHEAT_MOVE_SYN`, as the GM tool's), which the Agent server takes only from UserLevel 2 (programmer), 3 (developer) or 4 (GM, which also needs a GM login and `tb_OperIp`). `db/seed/local-test.sql` adds `capture`/`capture` at level 3. Its character is made once with the procedure the Agent server calls (a Human Fighter named Capture on map 19, next to Rien):

  ```sh
  sqlcmd -S localhost -U sa -C -d LUNA_GAMEDB -Q "EXEC MP_CHARACTER_CreateCharacter 3, 80, 50, 70, 30, 35, 'Capture', 0, 0, 19, 0, 0, 1, 2018, 1, '127.0.0.1', 11000001, 12000063"
  ```

  A new character's tutorial window is closed by capture mode. The account and password in the scenes file can be overridden with `LUNA_CAPTURE_ID` and `LUNA_CAPTURE_PASSWORD`.
- Map changes aren't supported: every game scene is on the character's own map. The GM map change (`MP_CHEAT_CHANGEMAP_ACK`) is only handled by clients built with `_CHEATENABLE_` (the GM tool).

## The scenes file

`tools/reference-scenes/scenes.txt` is the list for #88. One setting per line, `#` starts a comment. Before the first scene:

| Key | Meaning |
|---|---|
| `login <id> <password>` | the account |
| `server <n>` | the entry in the server list (0 is the first) |
| `character <n>` | the character select slot (0 is the first) |
| `shadow off\|circle\|detail` | the kind of shadows, as `GameDesc.bin`'s `*SHADOW` (default circle) |

`scene <name>` starts a scene; the keys after it belong to it:

| Key | Meaning |
|---|---|
| `view title\|login\|charselect\|game` | where the scene is (default `game`). The title, login and character select scenes come first, in that order: the client goes through them to reach the game. |
| `map <n>` | the map the scene is on; the scene fails if the hero is elsewhere |
| `position <x> <z>` | where the hero is moved to, in the map's units (cm; the minimap shows them divided by 100) |
| `face <degrees>` | the way the hero faces |
| `camera <pitch> <yaw> <distance>` | the camera: degrees down from level, degrees around the hero, distance in cm. The game keeps the pitch within 0 to 89 and the distance within 200 to 1000 (`GameDesc.bin`'s defaults). |
| `shadows on\|off` | the shadow options (hero, monsters and NPCs, other characters) |
| `windows <name> ...` | windows opened for the scene and closed after: `character`, `inventory`, `skills`, `quests`, `options`, `bigmap`, `worldmap`, `friends`, `guild`, `family`, `help`, `hideui` |
| `action attack` | Tab and 1: select the nearest monster and attack it |
| `wait <ms>` | how long the scene settles before it is captured (default 3000) |
| `frames <n>` | and at least this many frames (default 60) |
| `perf <seconds>` | after the capture, measure frame times for this long (see "Frame times") |

In the game capture mode also fixes the graphics options that change the picture, without saving them: sight distance 155, LOD 0, effects 0, automatic graphics adjustment off, chat tips off, the camera in free mode (it doesn't swing behind the hero).

### The scenes

All on map 19 except the first three. Positions are map units.

| Scene | What it shows |
|---|---|
| `title` | the server list over the title image |
| `login` | the login box, with the account filled in and the password hidden |
| `charselect` | character select, Capture selected, the room's fire |
| `alker-gate-day` | The Gate of Alker by day, next to Rien (14700, 11900): the town, sky and fog. The client has no time of day: each map's light, sky and fog are fixed in `Data/Script/Mapset/MAP<n>.bmhm`. |
| `shadows-on`, `shadows-off` | the same close view of the hero with shadows on and off |
| `field-fog-monsters` | the Slime field east of the gate (26000, 9900), the camera near the ground so the fog in the distance shows |
| `combat` | attacking the nearest Slime (26600, 9900): the hit effects and the monster's gauge |
| `ui-character-inventory-skills`, `ui-quests-options`, `ui-bigmap` | the main windows, with text |

## Comparing

```sh
pip install Pillow
python3 tools/reference-scenes/compare.py <base folder> <new folder> <out folder> --labels DX9 SDL3
```

For each scene in either folder, the out folder gets `<scene>.png` (base, new and their difference side by side), and `index.html` and `index.md` with each scene's scores, most different first:

- **mean:** the mean absolute difference over all pixels and channels, 0 to 255;
- **over:** the percentage of pixels whose largest channel difference is above `--threshold` (default 16);
- **max:** the largest channel difference anywhere.

The difference image is each pixel's largest channel difference times `--gain` (default 4), from black through red and yellow to white.

## What isn't deterministic

Two captures of the same scene with the same renderer differ (see "The DirectX 9 references" for how much). What moves:

- **Animation:** the hero's, monsters' and NPCs' idle motions, the character select fire, the portal crystal and other effects, water and sky. The engine advances them by `GetTickCount` (`CoExecutive::Process`), and there is no fixed time step or pause in the client to hold them, so where in an animation the frame falls changes from run to run.
- **Monsters:** the server places and moves them, at random within their spawn areas. The field and combat scenes show different Slimes in different places each time.
- **Combat:** how far into the attack and its effects the frame is.
- **Loading:** objects near the hero arrive from the server after the move; the scenes wait a fixed time and number of frames (`wait`, `frames`), which is enough on the test VM, but not a signal that everything has loaded.
- **The chat window** shows what the server has sent (the channel message, any notices).

Still: the title, login and the windows are the same in every run, and the background of the game scenes changes only where something moves. Read the scores with the baseline next to them.

## The DirectX 9 references

The references are rendered from the 2008 game data and client art, which can't be in the repository, so they aren't committed. They are kept on the maintainer's Mac in `~/luna-data/reference-scenes/dx9/<date>/`:

- `run1/`, `run2/`: two capture runs one after the other, each with its `capture.log`;
- `compare/`: `compare.py run1 run2` (`index.html`, `index.md`), the baseline noise.

RESULTS

## Frame times

`perf <seconds>` in a scene logs, after its capture, the frame times over that many seconds:

- **frame:** the time from one presented frame to the next, average and percentiles (p50, p95, p99, max), and the frames per second it makes;
- **work:** the time from the start of `CMainGame::Process` (after its sleeps) to the frame being presented: the game's update, drawing and presenting, without the main loop's `Sleep(1)`, the window's events and the network.

The renderer must hold DirectX 9's frame rate in a crowded scene (#88). `field-fog-monsters` (the Slimes, with the field and its trees in sight) and `alker-gate-day` (the town by Rien, with its NPCs) are measured, 30 seconds each. Vertical sync is off (the client turns it off), so nothing caps the frame rate but the `Sleep(1)`.

PERF
