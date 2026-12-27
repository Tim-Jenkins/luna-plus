# Converted from BaseNetwork.vcproj (Release|Win32). The client's network layer, Network.dll. The
# client links its import library and calls CreateBaseNetwork ([Client]LUNA/MHNetwork.cpp); the
# COM exports remain but aren't needed. Its .def names it Network, as the file is called: the
# import library takes the DLL's name from there, and the original name (BASENETWORK) made the
# client look for BASENETWORK.dll.
set(BASENETWORK_SOURCES
  "accept.cpp"
  "BaseNetwork.cpp"
  "BaseNetworkFactory.cpp"
  "basenetwork_asm.cpp"
  "connection.cpp"
  "create_index.cpp"
  "main_msg_que.cpp"
  "msgproc.cpp"
  "network.cpp"
  "overlapped.cpp"
  "overlapped_recv.cpp"
  "overlapped_send.cpp"
  "worker.cpp"
)
if(WIN32)
  add_library(BaseNetwork SHARED ${BASENETWORK_SOURCES} "BaseNetworkDll.cpp" "BaseNetworkdll.def")
else()
  # Linux and macOS (#87): libNetwork.so or libNetwork.dylib, exporting only CreateBaseNetwork.
  # The COM registration code (BaseNetworkDll.cpp) is Windows-only. The completion port and
  # overlapped socket calls come from platform/ (src/iocp.cpp: epoll on Linux, kqueue on macOS).
  add_library(BaseNetwork SHARED ${BASENETWORK_SOURCES})
endif()
set_target_properties(BaseNetwork PROPERTIES OUTPUT_NAME "Network")
luna_legacy_target(BaseNetwork)
if(WIN32)
  target_link_libraries(BaseNetwork PRIVATE ws2_32)
endif()
luna_pointer_checks(BaseNetwork)

if(NOT WIN32)
  # A test of the library through its interface, as the client uses it: connections to itself
  # and to plain TCP sockets, with events taken by polling.
  add_executable(basenetwork_test "test/basenetwork_test.cpp")
  luna_legacy_target(basenetwork_test)
  target_link_libraries(basenetwork_test PRIVATE BaseNetwork)
  if(APPLE)
    set_target_properties(basenetwork_test PROPERTIES BUILD_RPATH "@loader_path")
  else()
    set_target_properties(basenetwork_test PROPERTIES BUILD_RPATH "$ORIGIN")
  endif()
endif()
