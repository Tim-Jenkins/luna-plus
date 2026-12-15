# Converted from AgentServer.vcproj (Release|Win32).
set(AGENT_SOURCES
  "AgentDBMsgParser.cpp"
  "AgentNetworkMsgParser.cpp"
  "../[CC]Header/FilteringTable.cpp"
  "MHTimeManager.cpp"
  "MsgTable.cpp"
  "PlustimeMgr.cpp"
  "Server.cpp"
  "ServerSystem.cpp"
  "ServerTable.cpp"
  "StdAfx.cpp"
  "TrafficLog.cpp"
  "UserTable.cpp"
  "PunishManager.cpp"
  "GiftEvent.cpp"
  "GiftManager.cpp"
  "ChatRoomMgr.cpp"
  "NpcRecallMgr.cpp"
  "../[CC]RecallInfo/NpcRecall/NpcRecallBase.cpp"
  "../[CC]RecallInfo/NpcRecall/NpcRecallMoveable.cpp"
  "../[CC]RecallInfo/NpcRecall/NpcRecallRemainTime.cpp"
  "../[CC]RecallInfo/NpcRecall/NpcRecallSelf.cpp"
  "SiegeRecallMgr.cpp"
  "../[CC]RecallInfo/SiegeRecall/Siege_AddObj.cpp"
  "../[CC]RecallInfo/SiegeRecall/Siege_RecallBase.cpp"
  "../[CC]RecallInfo/SiegeRecall/SiegeCommand.cpp"
  "../[CC]RecallInfo/SiegeRecall/SiegeMap.cpp"
  "../[CC]RecallInfo/SiegeRecall/SiegeStep.cpp"
  "../[CC]RecallInfo/SiegeRecall/SiegeTerm.cpp"
  "../[CC]RecallInfo/SiegeRecall/SiegeTheme.cpp"
  "../[CC]ServerModule/BootManager.cpp"
  "../[CC]ServerModule/CommonDBMsgParser.cpp"
  "../[CC]ServerModule/DataBase.cpp"
  "../[CC]ServerModule/MHFile.cpp"
  "../[CC]ServerModule/MiniDumper.cpp"
  "../[CC]ServerModule/Network.cpp"
  "../[CC]ServerModule/ServerListManager.cpp"
  "Crypt.cpp"
  "../[CC]Header/AESFile.cpp"
  "../[CC]Header/CommonCalcFunc.cpp"
  "../[CC]Header/CommonGameFunc.cpp"
  "../[CC]Header/vector.cpp"
  "../[CC]Header/TargetList/TargetData.cpp"
  "../[CC]Header/TargetList/TargetList.cpp"
  "../[CC]Header/TargetList/TargetListIterator.cpp"
  "../[CC]Header/AES/aes.cpp"
  "../hseos/Family/SHFamily.cpp"
  "../hseos/Family/SHFamilyManager.cpp"
  "../hseos/Group/SHGroup.cpp"
  "../hseos/Debug/SHDebug.cpp"
  "../hseos/Date/SHDateManager.cpp"
  "../hseos/ResidentRegist/SHResidentRegistManager.cpp"
  "../hseos/Farm/Animal.cpp"
  "../hseos/Farm/Pen.cpp"
  "../hseos/Farm/SHCrop.cpp"
  "../hseos/Farm/SHFarm.cpp"
  "../hseos/Farm/SHFarmManager.cpp"
  "../hseos/Farm/SHFarmObj.cpp"
  "../hseos/Farm/SHFarmRenderObj.cpp"
  "../hseos/Farm/SHFarmZone.cpp"
  "../hseos/Farm/SHGarden.cpp"
  "GMPowerList.cpp"
)
if(WIN32)
  add_executable(AgentServer WIN32 ${AGENT_SOURCES} "../[CC]ServerModule/Console.cpp")
else()
  # Linux (#12): the console runs in the terminal.
  add_executable(AgentServer ${AGENT_SOURCES} "../[CC]ServerModule/ConsoleTerminal.cpp")
endif()
target_include_directories(AgentServer PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${LUNA_ROOT}/[Lib]YHLibrary"
  "${LUNA_ROOT}/[CC]Header"
  "${LUNA_ROOT}/[CC]ServerModule"
)
luna_legacy_target(AgentServer MBCS)
target_compile_definitions(AgentServer PRIVATE _AGENTSERVER _AES_FILE_)
if(WIN32)
  target_link_libraries(AgentServer PRIVATE YHLibrary 4DyuchiGXGFunc 4DyuchiNET DBThread)
else()
  target_link_libraries(AgentServer PRIVATE YHLibrary 4DyuchiGXGFunc 4DyuchiNET DBThread luna_winmain)
  # Find libINetwork.so and libDBThread.so next to the server, as Windows finds its DLLs.
  set_target_properties(AgentServer PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
