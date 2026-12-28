# Stand-ins for the Windows headers and calls the servers and the client use, for the Linux (#12)
# and macOS (#84) builds.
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
  "src/iocp.cpp"  # completion ports and overlapped sockets: epoll on Linux, kqueue on macOS
  "src/module.cpp"  # LoadLibrary and GetProcAddress, on dlopen
  "src/text.cpp"  # MultiByteToWideChar and WideCharToMultiByte
)
# Exports everything, unlike the game's libraries (cmake/LunaPosix.cmake hides their symbols).
set_target_properties(luna_platform PROPERTIES CXX_VISIBILITY_PRESET default VISIBILITY_INLINES_HIDDEN OFF)
target_include_directories(luna_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(luna_platform PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(luna_platform PUBLIC pthread ${CMAKE_DL_LIBS})

# main() for programs that start at WinMain, as the servers do.
add_library(luna_winmain STATIC "src/winmain.cpp")
target_compile_options(luna_winmain PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(luna_winmain PUBLIC luna_platform)

add_executable(platform_test "test/platform_test.cpp")
target_compile_options(platform_test PRIVATE -include luna_compat.h -fms-extensions)
target_link_libraries(platform_test PRIVATE luna_platform)
