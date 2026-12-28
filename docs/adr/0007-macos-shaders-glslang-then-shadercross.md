# 7. On macOS the shaders go through glslang, then shadercross

Date: 2026-12-28
Status: Accepted

## Context

The SDL GPU renderer's shaders are HLSL (`4DYUCHIGX_RENDER/sdlgpu/shaders/FixedFunction.hlsl`), compiled at build time for every backend by SDL_shadercross, a vcpkg host tool, and embedded in the renderer (`Shaders.cmake`, [ADR 4](0004-sdl-gpu-renderer-reuses-the-d3d9-code.md)). shadercross reads HLSL with DirectX's shader compiler (DXC) and translates DXC's SPIR-V to MSL with SPIRV-Cross.

vcpkg's `directx-dxc` doesn't build on macOS. At our baseline `sdl3-shadercross` didn't build there at all; port-version 1 builds it without DXC, so it can translate SPIR-V but not read HLSL.

The options for Metal shaders (#89):
- **glslang for HLSL to SPIR-V, then shadercross:** glslang is in vcpkg, builds on macOS, and reads HLSL. shadercross then makes MSL from its SPIR-V, the same way it does from DXC's.
- **Compile on Windows and commit the MSL:** generated files in the repository, which a change to the HLSL on any platform would have to regenerate on Windows.
- **DXC built outside vcpkg** (Homebrew or a download): another dependency, outside the manifest, on every Mac and in CI.
- **Hand-written MSL:** a second copy of every shader to keep in step.

## Decision

**On macOS the build compiles the HLSL to SPIR-V with glslang (`glslangValidator`, vcpkg `glslang[tools]`, a host dependency for macOS only), then translates it to MSL with shadercross.** Only MSL is built there, which is all SDL GPU uses on macOS (Metal). SDL compiles the MSL source when it creates each shader, so no Metal toolchain (`metallib`) is needed at build time.

- The macOS preset takes `sdl3-shadercross` 3.0.0-preview2 port-version 1 from an overlay port, a copy of vcpkg's in `cmake/ports` (`VCPKG_OVERLAY_PORTS`). A manifest override would need that version in vcpkg's version database on every machine, and the Windows runner's preinstalled vcpkg doesn't have it. Windows keeps the baseline's port-version 0. The overlay goes when the baseline moves past it.
- Windows builds as before: shadercross reads the HLSL with DXC and makes DXIL, DXBC, SPIR-V and MSL.
- `luna_shader_command` in `Shaders.cmake` makes the build step for one shader either way.

## Consequences

- One HLSL source still serves every backend. Its constant buffer, texture and sampler bindings come out of glslang as they do out of DXC (checked on the generated MSL: buffer 0, textures and samplers 0 to 3, the vertex attributes and the interpolants), and its `row_major` matrices translate the same.
- glslang's HLSL is not DXC's: a shader change may need checking on macOS as well as on Windows, until SPIR-V from both is compared in CI (or shadercross on macOS gets DXC).
- macOS builds take longer the first time, for glslang and SPIRV-Cross from vcpkg; CI keeps vcpkg's built packages between runs.
