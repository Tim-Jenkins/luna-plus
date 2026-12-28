cmake_minimum_required(VERSION 3.21)

project(LunaPlus LANGUAGES C CXX)

set(LUNA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
list(APPEND CMAKE_MODULE_PATH "${LUNA_ROOT}/cmake")

# Linux builds the servers, a piece at a time (#12; docs/linux.md), and the client's network (#87).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  include(LunaPosix)
  add_subdirectory("[Lib]YHLibrary")
  add_subdirectory("4DyuchiGXGFunc")
  add_subdirectory("4DyuchiNET_Latest")
  add_subdirectory("[Lib]BaseNetwork")
  add_subdirectory("[Lib]DBThread")
  add_subdirectory("[Server]Distribute")
  add_subdirectory("[Server]Agent")
  add_subdirectory("[Server]Map")
  add_subdirectory("tools/asm-compare")
  return()
endif()

# macOS builds the client and the engine libraries it loads (#89; docs/macos.md).
if(APPLE)
  include(LunaPosix)
  add_subdirectory("[Lib]YHLibrary")
  add_subdirectory("4DyuchiGXGFunc")
  add_subdirectory("4DyuchiNET_Latest")
  add_subdirectory("[Lib]BaseNetwork")
  add_subdirectory("4DyuchiFileStorage")
  add_subdirectory("4DyuchiGXGeometry")
  add_subdirectory("SoundLib")
  add_subdirectory("4DYUCHIGXEXECUTIVE")
  add_subdirectory("4DYUCHIGX_RENDER")
  add_subdirectory("[Client]LUNA")
  add_subdirectory("tools/asm-compare")
  return()
endif()

if(NOT MSVC)
  message(FATAL_ERROR "LUNA builds with MSVC, or on Linux with clang (docs/adr/0001, docs/linux.md).")
endif()
enable_language(RC)
# Windows builds are 64-bit only (#84; docs/64-bit.md). The 32-bit build is gone.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "LUNA builds as 64-bit only (docs/64-bit.md): use the win64 preset, or an x64 toolchain (-A x64).")
endif()

include(LunaLegacy)

# Static CRT everywhere; see docs/adr/0001.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Release builds also write PDBs, so crash dumps from the test machines can be read.
# /DEBUG would otherwise turn off /OPT:REF and /OPT:ICF, so set them again to keep the
# release code the same as without debug info.
add_compile_options("$<$<CONFIG:Release>:/Zi>" "$<$<CONFIG:Release>:/FS>")
add_link_options("$<$<CONFIG:Release>:/DEBUG:FULL>" "$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")

# Use the STL's plain loops instead of its SSE/AVX2 versions (std::string::find and others).
# Their AVX2 tail reads the last bytes with a masked load (VPMASKMOVD). A real CPU ignores the
# masked-out bytes, but QEMU's x86 emulation (TCG) reads all 32, so a string that ends just
# before an unmapped page crashed the client under emulation (#42). The game doesn't need the
# speed, and running under emulation (UTM, Windows on ARM) is a supported setup.
add_compile_definitions(_USE_STD_VECTOR_ALGORITHMS=0)

# Put all binaries in one place so the servers can find the COM DLLs next to them.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# Libraries
add_subdirectory("[Lib]YHLibrary")
add_subdirectory("4DyuchiGXGFunc")
add_subdirectory("4DyuchiNET_Latest")
add_subdirectory("[Lib]DBThread")
# The engine libraries the client loads (#84).
add_subdirectory("[Lib]BaseNetwork")
add_subdirectory("4DyuchiFileStorage")
add_subdirectory("SoundLib")
add_subdirectory("4DyuchiGXGeometry")
add_subdirectory("4DYUCHIGXEXECUTIVE")
add_subdirectory("4DYUCHIGX_RENDER")
add_subdirectory("tools/asm-compare")
add_subdirectory("tools/wire-sizes")

# Servers. MapServer compiles [CC]Header/WireSizes.cpp, so every build checks the size of every
# network message.
add_subdirectory("[Server]Agent")
add_subdirectory("[Server]Distribute")
add_subdirectory("[Server]Map")
add_subdirectory("[Monitoring]Server")

# Client (#84). It compiles [CC]Header/WireSizes.cpp too, so the messages are checked as the
# client sees them.
add_subdirectory("[Client]LUNA")

# Not built: [Client]LogReporter (LunaExecuter.exe, an MFC helper the launcher ran), which was
# 32-bit only (inline assembly) and, like the launchers, is out of scope (#83); see docs/64-bit.md.
