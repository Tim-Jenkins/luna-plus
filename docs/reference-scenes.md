# Reference scenes and capture mode (#88)

DirectX 9 (`4DYUCHIGX_RENDER`) was replaced by a renderer on SDL3's GPU API ([ADR 2](adr/0002-sdl3-gpu-renderer.md)). Before it was removed ([ADR 5](adr/0005-directx-9-removed.md)), the maintainer compared the two side by side on a fixed set of views of the game, the **reference scenes**, and the DirectX 9 captures are kept as the standard. No build can render with DirectX 9 any more, so **every later comparison is against the stored DirectX 9 references in `~/luna-data/reference-scenes/dx9/2026-12-28/`** (see "The DirectX 9 references"): capture the new build, and compare it with `run1` (and, for the noise, look at `run1` against `run2`). The client's **capture mode** visits each scene and saves its frame as a PNG; `tools/reference-scenes/compare.py` puts two sets of captures side by side with a difference image and a score. The scores are a guide for the sign-off, not a test that passes or fails.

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

In the game capture mode also fixes the graphics options that change the picture, without saving them: sight distance 155, LOD 0, effects 0, automatic graphics adjustment off, chat tips off, no tutorial, the camera in free mode (it doesn't swing behind the hero), and the windows at their default places: the player's saved layout (`system\UiSetting.txt`) is neither applied nor saved. A saved layout could also hide a window: a position saved as `-nan(ind)` put the hero's gauge nowhere in some runs, which loading now treats as 0.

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

The current set is `2026-12-28`: the x64 client of this branch with DirectX 9, on the ARM test VM (Windows 11 on Arm in UTM, Direct3D 9 on its virtual GPU), against the 64-bit servers with the 2008 data, 1024x768 windowed. DirectX 9 against itself, two runs back to back:

| Scene | Mean | Over 16 | Max | What moved |
|---|---:|---:|---:|---|
| `combat` | 3.42 | 5.07% | 222 | the Slimes, the attack and its effects |
| `field-fog-monsters` | 1.80 | 2.24% | 217 | the Slimes, the hero's idle motion |
| `ui-bigmap` | 0.55 | 1.48% | 255 | the hero, the portal crystal |
| `ui-character-inventory-skills` | 0.38 | 1.15% | 255 | the same |
| `ui-quests-options` | 0.29 | 0.46% | 255 | the same |
| `alker-gate-day` | 0.19 | 0.42% | 211 | the hero, the crystal |
| `charselect` | 0.03 | 0.08% | 154 | the fire |
| `shadows-on` | 0.07 | 0.06% | 255 | the hero |
| `shadows-off` | 0.05 | 0.04% | 220 | the hero |
| `login` | 0.00 | 0.00% | 0 | nothing |
| `title` | 0.00 | 0.00% | 0 | nothing |

So with DirectX 9 against DirectX 9, everything above about 0.5% of pixels comes from monsters and combat; in the other scenes it is the hero's and the crystal's animation, and the static parts (the title, the login box, the windows and their text, the terrain) are the same to the pixel. A new renderer's difference beyond these numbers, outside what moves, is the renderer.

**Shadows.** `shadows-on` and `shadows-off` are the same picture with DirectX 9 on the test VM: no shadow is drawn, with the default circle shadows (`sh.mod` under each object) or with `shadow detail` (the hero's from a shadow map). Screenshots from the 32-bit client on the same VM (December 2026) show none either, so it isn't the 64-bit port or capture mode. Until that is understood (the VM's Direct3D 9, or the client), the two scenes can't show the new renderer's shadows against DirectX 9's.

## Frame times

`perf <seconds>` in a scene logs, after its capture, the frame times over that many seconds:

- **frame:** the time from one presented frame to the next, average and percentiles (p50, p95, p99, max), and the frames per second it makes;
- **work:** the time from the start of `CMainGame::Process` (after its sleeps) to the frame being presented: the game's update, drawing and presenting, without the main loop's `Sleep(1)`, the window's events and the network.

The renderer must hold DirectX 9's frame rate in a crowded scene (#88). `field-fog-monsters` (the Slimes, with the field and its trees in sight) and `alker-gate-day` (the town by Rien, with its NPCs) are measured, 30 seconds each. Vertical sync is off (the client turns it off), so nothing caps the frame rate but the `Sleep(1)`.

DirectX 9 on the ARM test VM, `2026-12-28`, two runs (ms):

| Scene | Run | Frames in 30 s | Frame avg (fps) | p50 | p95 | p99 | max | Work avg |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| `alker-gate-day` | 1 | 491 | 61.5 (16.3) | 60.1 | 66.9 | 95.1 | 200.3 | 60.0 |
| `alker-gate-day` | 2 | 484 | 62.3 (16.1) | 60.7 | 70.0 | 95.0 | 203.6 | 60.8 |
| `field-fog-monsters` | 1 | 449 | 67.3 (14.9) | 64.2 | 95.7 | 99.6 | 200.7 | 65.8 |
| `field-fog-monsters` | 2 | 446 | 67.7 (14.8) | 63.7 | 98.5 | 101.6 | 206.3 | 66.3 |

The VM draws Direct3D 9 slowly, and its speed depends on the Mac: the first capture run of the day, on the same build and VM, measured `alker-gate-day` at 27.0 ms (37 fps) and `field-fog-monsters` at 32.8 ms (30.5 fps); every run after it, for two hours, at the numbers above. So compare renderers in runs one after the other on the same machine, not with numbers from another day. The frame rate on a real Windows PC and on a real Mac is still to be measured by hand (#83).

## The SDL GPU renderer

`Renderer.dll` is the renderer on SDL3's GPU API ([ADR 4](adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md)), and since DirectX 9 was removed ([ADR 5](adr/0005-directx-9-removed.md)) the only one. During the comparison below it was a second DLL, `RendererGPU.dll`, chosen with `--renderer sdlgpu`; that switch is gone. It needs `SDL3.dll` next to `LUNAClient.exe` (the build puts it in `bin/`), and no `d3dx9_41.dll`.

Switches for finding problems (environment variables):

| Variable | Effect |
|---|---|
| `LUNA_GPU_LOG=<file>` | The renderer's and SDL's messages to a file, with SDL's GPU messages at debug level; every 120 frames, what a frame sent to the GPU (render passes, draws, pipeline binds, uploads), and every 1200 frames the number of draws per texture stage set-up. |
| `LUNA_GPU_TRACE=1` | With `LUNA_GPU_LOG`: every draw, upload and render pass, and the GPU waited for after each pass (slow). |
| `LUNA_GPU_DEBUG=1` | SDL GPU's debug mode: Direct3D 12's debug layer (Windows' Graphics Tools) or Vulkan's validation layers. |
| `LUNA_GPU_DRIVER=<name>` | SDL GPU's backend: `direct3d12`, `vulkan` or `metal`. |
| `LUNA_GPU_SHADER=dxbc` | On Direct3D 12, the shaders as DXBC (Shader Model 5.1) instead of DXIL. |
| `LUNA_GPU_NO_CASCADES=1` | Only the general fragment shader, none of the ones for `sdlgpu/shaders/Cascades.txt`. |
| `LUNA_GPU_NO_BC=1` | DXT textures decoded to 32-bit on upload, not kept compressed. |
| `LUNA_GPU_NULL_TEXTURE=black` | A stage without a texture reads black (default: white). |
| `LUNA_GPU_FONT_AA=gray\|mono`, `LUNA_GPU_FONT_NO_BITMAPS=1`, `LUNA_GPU_FONT_GAMMA=<g>` | Text: anti-aliasing on or off whatever the font asks, the font's embedded bitmaps unused, the gamma on glyph edges (default 2.3, as GDI's; 1 for none). |
| `LUNA_FONT_DIR=<folder>` | Where to look first for the fonts' `.ttf` files. |

### Against DirectX 9

The sign-off comparison (PR #154). `2026-12-28`, on the ARM test VM (where Direct3D 12 is WARP, Windows' software rasterizer), the same client build, four capture runs one after the other: DirectX 9, SDL GPU, SDL GPU, DirectX 9. Kept in `~/luna-data/reference-scenes/sdlgpu/2026-12-28/` (`run1`, `run2`, `dx9-run1`, `dx9-run2` and their `compare-*` folders), not in the repository. "Over 16" of DirectX 9's first run against SDL GPU's first, next to each renderer's two runs against each other:

| Scene | DX9 vs SDL GPU: mean | Over 16 | DX9 vs DX9 | SDL GPU vs SDL GPU | What differs beyond the noise |
|---|---:|---:|---:|---:|---|
| `combat` | 3.10 | 4.66% | 6.73% | 8.01% | nothing: the Slimes and the attack |
| `field-fog-monsters` | 2.07 | 2.64% | 4.05% | 1.66% | the text; otherwise the Slimes |
| `alker-gate-day` | 0.66 | 1.21% | 0.91% | 0.79% | the text, the hero's outline |
| `ui-bigmap` | 0.70 | 1.01% | 1.38% | 1.45% | the text |
| `ui-character-inventory-skills` | 0.57 | 0.92% | 1.31% | 1.19% | the text |
| `ui-quests-options` | 0.55 | 0.87% | 0.34% | 0.22% | the text |
| `charselect` | 0.32 | 0.61% | 0.06% | 0.64% | the fire |
| `shadows-off` | 0.55 | 0.58% | 0.12% | 0.09% | the text, the hero's outline |
| `shadows-on` | 0.36 | 0.26% | 0.03% | 0.03% | the text, the hero's outline |
| `title` | 0.06 | 0.08% | 0.00% | 0.00% | the text, the edge of the clouds |
| `login` | 0.05 | 0.08% | 0.00% | 0.00% | the same |

Against the DirectX 9 references above (`dx9/2026-12-28/run1`, from earlier that day) the numbers are about the same (`compare-ref-sdl3`).

What differs, and why:

- **Text.** The glyphs are the same shapes in the same places, but edges differ by a few levels: DirectX 9's D3DX font has GDI anti-alias them, the SDL GPU renderer has FreeType do it, with GDI's gamma on the edges (measured on these scenes). Most of the difference left in every scene is the text.
- **The hero's outline.** One-pixel steps along the hero's silhouette and faint shading differences on the model, the same in every run of each renderer: where a triangle's edge falls between pixels, and the vertex lighting, which Direct3D 9 computes in its fixed-function pipeline and the SDL GPU renderer in its shader.
- **The edge of the title's clouds:** a partly transparent, DXT-compressed layer, filtered and decoded by different code.
- **Shadows:** the SDL GPU renderer draws none in `shadows-on` either, like DirectX 9 on the VM (#152); the dark spot under each Slime is drawn by both.

### Frame times

The same four runs (ms; see "Frame times" above for what is measured):

| Scene | Renderer | Run | Frames in 30 s | Frame avg (fps) | p50 | p95 | p99 | max | Work avg |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| `alker-gate-day` | DirectX 9 | 1 | 490 | 61.6 (16.2) | 60.1 | 68.2 | 95.6 | 211.8 | 60.1 |
| `alker-gate-day` | SDL GPU | 1 | 540 | 56.2 (17.8) | 55.6 | 57.7 | 65.5 | 324.0 | 51.7 |
| `alker-gate-day` | SDL GPU | 2 | 540 | 56.2 (17.8) | 55.6 | 57.7 | 63.3 | 320.7 | 51.8 |
| `alker-gate-day` | DirectX 9 | 2 | 486 | 62.2 (16.1) | 60.3 | 67.7 | 96.4 | 220.4 | 60.7 |
| `field-fog-monsters` | DirectX 9 | 1 | 440 | 68.5 (14.6) | 64.6 | 96.9 | 106.8 | 209.9 | 67.0 |
| `field-fog-monsters` | SDL GPU | 1 | 477 | 63.5 (15.7) | 60.6 | 81.1 | 106.5 | 316.7 | 61.4 |
| `field-fog-monsters` | SDL GPU | 2 | 481 | 63.1 (15.9) | 60.6 | 79.2 | 108.5 | 324.7 | 60.9 |
| `field-fog-monsters` | DirectX 9 | 2 | 442 | 68.2 (14.7) | 65.2 | 84.4 | 100.9 | 205.6 | 66.8 |

So on the VM the SDL GPU renderer holds DirectX 9's frame rate, about 8% faster. Almost all of its frame is WARP shading pixels: with the viewport cut to one pixel, `alker-gate-day` takes 6.7 ms a frame. With only the general fragment shader (as with `LUNA_GPU_NO_CASCADES=1`) it took 193 ms, measured earlier the same day; the shaders for the texture stage set-ups in `Cascades.txt` are what brought it down. The one frame of about 320 ms in each 30 seconds is longer than DirectX 9's longest (about 210 ms); it hasn't been looked into. A real GPU, on Windows or a Mac, is still to be measured (#83).

### After DirectX 9's removal

`2026-12-28`, the build of PR #156 (`Renderer.dll` is the SDL GPU renderer, no `d3dx9_41.dll` in the client folder) on the ARM test VM, two capture runs, kept in `~/luna-data/reference-scenes/no-dx9/2026-12-28/`. "Over 16" against the DirectX 9 references (`dx9/2026-12-28/run1`), next to PR #154's SDL GPU run against the same references and the new build's two runs against each other:

| Scene | Run 1 vs DX9 ref: mean | Over 16 | Run 2 vs DX9 ref | PR #154 vs DX9 ref | Run 1 vs run 2 |
|---|---:|---:|---:|---:|---:|
| `combat` | 5.17 | 7.07% | 5.35% | 6.68% | 8.78% |
| `field-fog-monsters` | 3.15 | 3.98% | 4.26% | 2.61% | 4.02% |
| `ui-bigmap` | 0.76 | 1.50% | 0.78% | 1.67% | 0.89% |
| `ui-character-inventory-skills` | 0.60 | 1.28% | 0.89% | 1.43% | 1.15% |
| `ui-quests-options` | 0.65 | 1.10% | 1.02% | 0.88% | 0.19% |
| `alker-gate-day` | 0.59 | 1.10% | 0.58% | 1.48% | 1.03% |
| `charselect` | 0.31 | 0.44% | 0.40% | 0.36% | 0.09% |
| `shadows-on` | 0.43 | 0.36% | 0.19% | 0.32% | 0.24% |
| `shadows-off` | 0.35 | 0.24% | 0.26% | 0.30% | 0.16% |
| `title` | 0.06 | 0.08% | 0.08% | 0.08% | 0.00% |
| `login` | 0.05 | 0.08% | 0.08% | 0.08% | 0.00% |

The same as before the removal, within the noise; `title` and `login` are identical to the pixel to PR #154's SDL GPU captures. Frame times (frame average, ms): `alker-gate-day` 57.6 and 58.8, `field-fog-monsters` 59.7 and 60.3, against DirectX 9's 61.6 to 62.2 and 68.2 to 68.5 earlier the same day.
