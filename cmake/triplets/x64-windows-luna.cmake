# x64-windows-static, but with SDL3 as a DLL (#88): the client and the renderer it loads
# (RendererGPU.dll) share one SDL, so the renderer draws into the client's SDL window. See
# docs/adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)
if(PORT STREQUAL "sdl3")
  set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
