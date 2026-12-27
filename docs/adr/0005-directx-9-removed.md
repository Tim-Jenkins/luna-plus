# 5. DirectX 9 is removed

Date: 2026-12-28
Status: Accepted

## Context

[ADR 2](0002-sdl3-gpu-renderer.md) decided that a renderer on SDL3's GPU API replaces DirectX 9, which is removed once the new one matches it, with no fallback (#83). [ADR 4](0004-sdl-gpu-renderer-reuses-the-d3d9-code.md) built it from the DirectX 9 renderer's own sources, compiled a second time against Direct3D 9 headers of our own (`4DYUCHIGX_RENDER/sdlgpu/include`), as `RendererGPU.dll` next to DirectX 9's `Renderer.dll`, chosen with `--renderer sdlgpu`.

The maintainer compared the two on the reference scenes and signed the SDL GPU renderer off on 2026-12-28 (#88, PR #154): every difference is within the run-to-run noise or cosmetic (text anti-aliasing, one-pixel outline steps, the edge of the title's clouds), and it is about 8% faster on the test VM.

## Decision

**The SDL GPU renderer is the only renderer.** The real Direct3D 9 build is removed:

- the `Renderer.dll` target that linked `d3d9.lib` and `d3dx9.lib`, and the DirectX SDK (March 2009) headers and libraries bundled in `4DYUCHIGX_RENDER/d3d9/`, which nothing else used;
- the `--renderer` switch and `LUNA_RENDERER`: the client always loads the one renderer;
- the runtime need for `d3dx9_41.dll` (the DirectX End-User Runtime).

The SDL GPU build takes the old names back: the target is `4DyuchiGX_Render` and it makes `Renderer.dll` (`4DyuchiGX_Render.def`), the name the client, `Executive.dll` and the old tools load. `RendererGPU.dll` no longer exists.

The renderer's sources are unchanged: they are still the DirectX 9 renderer's, and `sdlgpu/include` is now their only Direct3D vocabulary. The legacy project file `4DyuchiGX_Render.vcproj` stays, like the other converted projects', as a record.

## Consequences

- Windows needs no DirectX runtime; the client ships `SDL3.dll` next to `LUNAClient.exe`.
- Future renderer changes are compared against the stored DirectX 9 references (`~/luna-data/reference-scenes/dx9/2026-12-28/`, see `docs/reference-scenes.md`); no build can capture DirectX 9 again.
- The tools that load `Renderer.dll` through `Executive.dll` (the model viewer, the map and regen tools; none of them built) now get the SDL GPU renderer.
- `sdlgpu/include` can be renamed or narrowed, and code that only made sense for real Direct3D 9 (device-lost handling, the commented-out shaders and their `.psh`/`.vsh` files) can go, in later changes.
