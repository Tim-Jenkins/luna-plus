# Converted from I4DyuchiNET.vcproj (Release|Win32). INetwork.dll. The servers link its import
# library and call Create4DyuchiNET; the COM registration exports remain but aren't needed.
set(NETWORK_SOURCES
  "dynamic_memory.cpp"
  "memory_object.cpp"
  "read_memory_handle.cpp"
  "write_memory_handle.cpp"
  "mainthread.cpp"
  "que.cpp"
  "quemanager.cpp"
  "switch_que.cpp"
  "timer.cpp"
  "log.cpp"
  "conetwork.cpp"
  "factory.cpp"
  "accept.cpp"
  "connect.cpp"
  "connect_que.cpp"
  "connection.cpp"
  "network.cpp"
  "overlapped.cpp"
  "overlapped_recv.cpp"
  "overlapped_send.cpp"
  "pre_connect.cpp"
  "cpio.cpp"
  "collect_confirm_packet.cpp"
  "confirm.cpp"
  "create_index.cpp"
  "net_global.cpp"
)
if(WIN32)
  add_library(4DyuchiNET SHARED ${NETWORK_SOURCES} "dllmain.cpp" "I4DyuchiNET.def" "ver.rc"
    "exception.cpp" "overlapped_udp.cpp")
else()
  # Linux (#12) and macOS (#87): libINetwork.so or libINetwork.dylib, exporting only
  # Create4DyuchiNET. The COM registration code (dllmain.cpp), the exception dump (exception.cpp,
  # unused) and UDP (overlapped_udp.cpp, unused) are Windows-only. The completion port and
  # overlapped socket calls it uses come from platform/ (src/iocp.cpp: epoll on Linux, kqueue on
  # macOS).
  add_library(4DyuchiNET SHARED ${NETWORK_SOURCES})
endif()
set_target_properties(4DyuchiNET PROPERTIES OUTPUT_NAME INetwork)
luna_legacy_target(4DyuchiNET)
target_compile_definitions(4DyuchiNET PRIVATE _WIN32_WINNT=0x0500 _USE_WINSOCK)
if(WIN32)
  target_link_libraries(4DyuchiNET PRIVATE ws2_32)
endif()

if(NOT WIN32)
  # A test of the library through its interface: an echo server and plain TCP clients.
  add_executable(network_test "test/network_test.cpp")
  luna_legacy_target(network_test)
  target_link_libraries(network_test PRIVATE 4DyuchiNET)
  if(APPLE)
    set_target_properties(network_test PROPERTIES BUILD_RPATH "@loader_path")
  else()
    set_target_properties(network_test PROPERTIES BUILD_RPATH "$ORIGIN")
  endif()
endif()
