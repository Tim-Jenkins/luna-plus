# Converted from DistributeServer.vcproj (Release|Win32).
# The prebuilt VS2003 libcurl that was in [CC]Header/curl is replaced by curl from vcpkg
# (or the system curl on Linux).
if(WIN32)
  find_package(CURL CONFIG REQUIRED)
else()
  find_package(CURL REQUIRED)
endif()

set(DISTRIBUTE_SOURCES
  "BillConnector.cpp"
  "Crypt.cpp"
  "DistributeDBMsgParser.cpp"
  "DistributeNetworkMsgParser.cpp"
  "MHTimeManager.cpp"
  "Server.cpp"
  "ServerSystem.cpp"
  "ServerTable.cpp"
  "StdAfx.cpp"
  "UserManager.cpp"
  "UserTable.cpp"
  "ChatRoomMgr.cpp"
  "../[CC]ServerModule/BootManager.cpp"
  "../[CC]ServerModule/CommonDBMsgParser.cpp"
  "../[CC]ServerModule/DataBase.cpp"
  "../[CC]ServerModule/MHFile.cpp"
  "../[CC]ServerModule/MiniDumper.cpp"
  "../[CC]ServerModule/Network.cpp"
  "../[CC]ServerModule/ServerListManager.cpp"
  "../[CC]Header/AESFile.cpp"
  "../[CC]Header/CommonCalcFunc.cpp"
  "../[CC]Header/CommonGameFunc.cpp"
  "../[CC]Header/vector.cpp"
  "../[CC]Header/TargetList/TargetData.cpp"
  "../[CC]Header/TargetList/TargetList.cpp"
  "../[CC]Header/TargetList/TargetListIterator.cpp"
  "../[CC]Header/AES/aes.cpp"
  "../hseos/Debug/SHDebug.cpp"
)
if(WIN32)
  add_executable(DistributeServer WIN32 ${DISTRIBUTE_SOURCES} "../[CC]ServerModule/Console.cpp")
else()
  # Linux (#12): the console runs in the terminal.
  add_executable(DistributeServer ${DISTRIBUTE_SOURCES} "../[CC]ServerModule/ConsoleTerminal.cpp")
endif()
target_include_directories(DistributeServer PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${LUNA_ROOT}/[Lib]YHLibrary"
  "${LUNA_ROOT}/[CC]Header"
  "${LUNA_ROOT}/[CC]ServerModule"
)
luna_legacy_target(DistributeServer MBCS)
target_compile_definitions(DistributeServer PRIVATE _DISTRIBUTESERVER_ _AES_FILE_)
if(WIN32)
  target_link_libraries(DistributeServer PRIVATE YHLibrary 4DyuchiGXGFunc 4DyuchiNET DBThread CURL::libcurl ws2_32)
else()
  target_link_libraries(DistributeServer PRIVATE YHLibrary 4DyuchiGXGFunc 4DyuchiNET DBThread CURL::libcurl luna_winmain)
  # Find libINetwork.so and libDBThread.so next to the server, as Windows finds its DLLs.
  set_target_properties(DistributeServer PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
