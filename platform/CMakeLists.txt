# Stand-ins for the Windows headers and calls the servers use, for the Linux build (#12).
# include/ has the headers (windows.h, winsock2.h, ...); src/ implements the calls.
add_library(luna_platform STATIC
  "src/sync.cpp"
  "src/time.cpp"
  "src/process.cpp"
  "src/handles.cpp"
  "src/com.cpp"
  "src/window.cpp"
  "src/files.cpp"
  "src/memory.cpp"
  "src/iocp.cpp"
)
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
