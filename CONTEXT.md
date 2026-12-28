# luna-plus

LUNA Online, an MMORPG from 2008, brought to modern systems: a game client and the servers it plays on, built from the original source.

## Language

### Programs

**Client**:
The game program a player runs. There is one client, built for Windows x64 and macOS arm64 from the same code.
_Avoid_: game, LUNAClient (the Windows file name), Mac client, Windows client (as separate things)

**Data folder**:
The folder with the game data (`Data`, `System`) that the client reads by relative paths: its install folder on Windows; a folder outside `LunaPlus.app` on macOS (ADR 8). The client's own files (settings, screenshots, logs) are elsewhere, in the user's folder.
_Avoid_: game folder, install folder (on macOS)

**Servers**:
Distribute, Agent and Map, which together run one server set. They run on Windows, Linux and in Docker.
_Avoid_: backend, game server (for the set as a whole)

### The game world

**Map**:
A place a player can be, identified by its number and named in the game code's `MapName` list. Its terrain comes from the client; its monsters, NPCs, quests and portals from the server data.
_Avoid_: zone, level, field (for maps in general)

**Gap**:
Something a map lacks or gets wrong, found at one of three levels: missing (the data isn't there), inconsistent (the data refers to something that doesn't exist or doesn't fit), or failing (the map server doesn't load it as the data says).
_Avoid_: bug, missing content (for all three at once)

**Map audit**:
The scripted check of every map for gaps, which writes a detailed report locally and a summary of counts and IDs to the repo.
_Avoid_: map review, content check

### Portability

**Platform layer**:
The library that stands in for the Win32 calls the client and servers make, so that the same game code builds on Windows, Linux and macOS.
_Avoid_: compat layer, shim, emulation

**Renderer interface**:
The one seam through which the engine and client draw: meshes, sprites, text, terrain, lights, shadows and fog. A renderer is an implementation of it.
_Avoid_: graphics API, D3D device

**SDL GPU renderer**:
The client's renderer, on SDL3's GPU API (`Renderer.dll`), which replaced the DirectX 9 one: the DirectX 9 renderer's code compiled against Direct3D 9 headers of our own that draw with SDL GPU. Since #88 it is the only renderer.
_Avoid_: new renderer, Vulkan renderer, D3D12 renderer (it runs on whatever backend SDL picks)

**Engine library**:
One of the parts of the engine the client loads by name at run time, through `LoadLibrary` and its one export, `DllCreateInstance`: the executive, which loads the renderer, geometry and file storage in turn. A DLL on Windows, a dylib in the program's folder on macOS (`Renderer.dll` is `libRenderer.dylib`, ADR 6).
_Avoid_: plugin, module, COM component (nothing creates them through COM)

**Cascade**:
One set-up of the texture stages (each stage's operation and arguments, for colour and alpha), the part of Direct3D 9's fixed-function state the SDL GPU renderer's fragment shader computes. The common ones get a fragment shader of their own.
_Avoid_: combiner, material (the engine's materials are something else)

### Testing the client

**Reference scene**:
A fixed view of the game (place, camera, time of day, open windows) whose captured image is the standard a renderer is judged against.
_Avoid_: test screenshot, golden image

**Capture mode**:
A way of starting the client that visits each reference scene in turn and saves its image.
_Avoid_: benchmark mode, screenshot mode
