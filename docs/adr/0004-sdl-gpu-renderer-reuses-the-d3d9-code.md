# 4. The SDL GPU renderer reuses the DirectX 9 renderer's code

Date: 2026-12-28
Status: Accepted. *Update:* the real DirectX 9 build is gone ([ADR 5](0005-directx-9-removed.md)): the target is `4DyuchiGX_Render` again, it makes `Renderer.dll`, and there is no `--renderer` switch. The rest stands.

## Context

[ADR 2](0002-sdl3-gpu-renderer.md) decided that a renderer on SDL3's GPU API replaces DirectX 9 (`4DYUCHIGX_RENDER`) behind the renderer interface (`I4DyuchiGXRenderer`). The DirectX 9 renderer is about 23,000 lines: mesh, sprite, terrain, decal and shadow code, vertex and index buffer heaps, a texture manager, render queues and text. Almost all of it is engine logic; what it asks of Direct3D 9 is a small part of the API: fixed-function state (transforms, lights, material, texture stages, fog, alpha test), textures in a handful of formats, vertex and index buffers, render targets for the shadow maps, `Clear`, `Draw*`, `Present`, a read-back for screenshots, and D3DX's font and sprite for text. The programmable shaders in the code are commented out.

Writing the interface's 83 methods again on SDL GPU would mean rewriting all of that logic, and every difference would show in the reference scenes.

## Decision

**The new renderer is the DirectX 9 renderer's code compiled a second time, against our own Direct3D 9 headers, implemented on SDL GPU.** `4DYUCHIGX_RENDER/sdlgpu/include` has `d3d9.h`, `d3d9types.h` and `d3dx9.h` with the types, constants and interfaces the renderer uses, as plain C++ classes; `4DYUCHIGX_RENDER/sdlgpu/*.cpp` implement them. The build makes `RendererGPU.dll` (target `4DyuchiGX_RenderGPU`) from the same sources as `Renderer.dll`.

- **Fixed-function state becomes shaders.** One vertex and one fragment shader (`sdlgpu/shaders/FixedFunction.hlsl`) do what Direct3D 9's fixed-function pipeline did with the state in two uniform blocks. They are compiled at build time with SDL_shadercross (a vcpkg host tool) to DXIL, DXBC, SPIR-V and MSL and embedded in the DLL; only the HLSL is in the repository. State that SDL GPU bakes into a pipeline (vertex format, blending, depth, culling, primitive type, depth bias) picks a pipeline from a cache.
- **Common texture stage set-ups get their own fragment shader.** The general fragment shader reads each stage's operation and arguments from its uniforms and switches on them for every pixel; on a software rasterizer (WARP, the test VM's Direct3D 12) that made frames three times slower than DirectX 9. `sdlgpu/shaders/Cascades.txt` lists the set-ups the game uses most; each is compiled with them as constants, and a draw whose set-up is listed uses that shader. Others use the general one.
- **Draws are recorded, then executed per render target.** A copy pass uploads the textures and buffers written since, a render pass draws. Vertex and index buffers live in memory with a copy on the GPU, like Direct3D 9's managed pool; buffers written every frame are copied per draw. A texture's levels are one allocation, as Direct3D 9's are: the renderer's DDS loader writes the rows of small DXT levels past their end, into the next level.
- **Text uses FreeType** with the game's font (`2002_EYA.ttf`), rasterized as GDI does for TrueType (hinting, the font's gasp table, its embedded bitmaps, GDI's synthetic bold), and drawn with an ID3DXSprite of our own.
- **The client and the renderer share one SDL.** The Windows triplet is `x64-windows-luna` (`cmake/triplets`): static libraries and CRT as before, but SDL3 as a DLL, so `RendererGPU.dll` finds the client's SDL window from its HWND and draws into it.
- **The client picks the renderer at start-up**: `--renderer sdlgpu` or `LUNA_RENDERER=sdlgpu` loads `RendererGPU.dll`; DirectX 9 stays the default until the maintainer signs the new one off.

Alternatives considered:
- **A new implementation of the renderer interface on SDL GPU:** no Direct3D 9 vocabulary left, but a rewrite of the engine logic, with every difference to find and explain again.
- **A Direct3D 9 translation layer (DXVK, Wine's d3d9, MoltenVK):** complete, but a large foreign dependency, Vulkan-only, and none of it is ours to change.

## Consequences

- The renderer's code is shared, so a fix in it fixes both renderers while both exist. When DirectX 9 is removed, `sdlgpu/include` becomes the renderer's only Direct3D vocabulary; it can be renamed or narrowed later without touching the engine logic.
- Only the subset of Direct3D 9 the renderer uses is implemented: one vertex stream, fixed-function only, up to 4 texture stages, 8 lights. New code in the renderer that needs more has to add it to `sdlgpu`.
- Text is drawn by FreeType, not GDI: close, but not pixel-identical to DirectX 9's D3DX font (docs/reference-scenes.md).
- The client links SDL3 as a DLL on Windows: `SDL3.dll` ships next to `LUNAClient.exe`.
- The renderer's sources are still Win32 (GDI in its own font cache, MBCS strings), so `RendererGPU.dll` builds on Windows only for now. The macOS client (#89) builds it once those are ported; the SDL GPU device itself has nothing Windows-specific but the HWND it is given. (Since #89 it builds on macOS too: the GDI font cache is gone, every font is FreeType's, and the HWND is the client's SDL window there; see [ADR 6](0006-macos-engine-libraries-are-dylibs.md) and [ADR 7](0007-macos-shaders-glslang-then-shadercross.md).)
