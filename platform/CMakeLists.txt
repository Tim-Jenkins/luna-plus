# Stand-ins for the Windows headers and calls the servers use, for the Linux build (#12).
# include/ has the headers (windows.h, winsock2.h, ...); src/ implements the calls.
# A shared library, libluna_platform.so, as kernel32 and ws2_32 are DLLs: the servers,
# libINetwork.so and libDBThread.so pass handles to each other, so they need one table of
# handles, one lock behind the waits, one GetLastError and one table of sockets.
add_library(luna_platform SHARED
  "src/sync.cpp"
  "src/time.cpp"
  "src/process.cpp"
  "src/handles.cpp"
  "src/com.cpp"
  "src/window.cpp"
  "src/files.cpp"
  "src/memory.cpp"
)
# Completion ports and overlapped sockets are on epoll, which macOS doesn't have. macOS builds
# nothing that uses them yet (4DyuchiNET, the servers); a kqueue version comes with the client's
# networking (#87). Until then the macOS build leaves them out (docs/macos.md).
if(NOT APPLE)
  target_sources(luna_platform PRIVATE "src/iocp.cpp")
endif()
# Exports everything, unlike the game's libraries (cmake/LunaPosix.cmake hides their symbols).
set_target_properties(luna_platform PROPERTIES CXX_VISIBILITY_PRESET default VISIBILITY_INLINES_HIDDEN OFF)
target_include_directories(luna_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(luna_platform PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(luna_platform PUBLIC pthread)

# main() for programs that start at WinMain, as the servers do.
add_library(luna_winmain STATIC "src/winmain.cpp")
target_compile_options(luna_winmain PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(luna_winmain PUBLIC luna_platform)

add_executable(platform_test "test/platform_test.cpp")
target_compile_options(platform_test PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(platform_test PRIVATE luna_platform)
