# Converted from BaseNetwork.vcproj (Release|Win32). The client's network layer, Network.dll. The
# client links its import library and calls CreateBaseNetwork ([Client]LUNA/MHNetwork.cpp); the
# COM exports remain but aren't needed. Its .def names it Network, as the file is called: the
# import library takes the DLL's name from there, and the original name (BASENETWORK) made the
# client look for BASENETWORK.dll.
add_library(BaseNetwork SHARED
  "accept.cpp"
  "BaseNetwork.cpp"
  "BaseNetworkDll.cpp"
  "BaseNetworkdll.def"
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
set_target_properties(BaseNetwork PROPERTIES OUTPUT_NAME "Network")
luna_legacy_target(BaseNetwork)
target_link_libraries(BaseNetwork PRIVATE ws2_32)
luna_pointer_checks(BaseNetwork)
