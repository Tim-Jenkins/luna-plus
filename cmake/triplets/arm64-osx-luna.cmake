# arm64-osx, but with SDL3 as a dylib (#89), as x64-windows-luna has it as a DLL: the client and
# the renderer it loads (libRenderer.dylib) share one SDL, so the renderer draws into the client's
# SDL window. See docs/adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)
# The oldest macOS LunaPlus.app runs on, as CMAKE_OSX_DEPLOYMENT_TARGET in the macos preset.
set(VCPKG_OSX_DEPLOYMENT_TARGET 13.0)
if(PORT STREQUAL "sdl3")
  set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
