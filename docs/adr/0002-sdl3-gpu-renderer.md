# 2. A new renderer on SDL3's GPU API

Date: 2026-12-16
Status: Accepted. Done: DirectX 9 is removed and the SDL GPU renderer is the only one ([ADR 5](0005-directx-9-removed.md)).

## Context

The client draws through DirectX 9 (`4DYUCHIGX_RENDER`), which exists only on Windows. A native macOS client (#83) needs another renderer. We decided that there is one client for both platforms: the new code replaces DirectX 9 on Windows too, and the old renderer is removed once the new one matches it.

The engine and client reach the renderer only through `I4DyuchiGXRenderer` (`4DyuchiGRX_common/IRenderer.h`): 83 high-level methods for meshes, sprites, fonts, height fields, lights, shadows and fog. Only the video capture (`[Client]LUNA/VideoCaptureManager.cpp`, removed in #84) took the DirectX 9 device behind it. So a new renderer is a second implementation of that interface, and nothing above it changes.

The client also moves its window and input to SDL3 (#83).

## Decision

**The new renderer implements `I4DyuchiGXRenderer` on SDL3's GPU API**: Metal on macOS, Direct3D 12 or Vulkan on Windows. Its shaders are written once in HLSL and compiled for each platform at build time with SDL's `shadercross`.

Alternatives considered:
- **bgfx:** mature and proven in shipped games, but a second dependency next to SDL3, with its own shader language, compiler and build system.
- **Vulkan everywhere, MoltenVK on macOS:** one API and full control, but much more code, and macOS goes through a translation layer.

SDL3 GPU covers what the renderer interface needs (textured meshes, sprites, blending, fog, simple lighting, shadow maps) with the library the client already uses for its window and input.

## Consequences

- One dependency for window, input and graphics.
- SDL3 GPU is young (2025): fewer examples, and its tools are less mature than bgfx's. If it falls short, a change of API stays inside the renderer, behind the interface.
- DirectX 9's fixed-function state (render and texture-stage states) has to be rebuilt as shaders.
- The video capture, which uses the DirectX 9 device directly, has to be reworked or dropped.
