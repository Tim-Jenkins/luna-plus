# Converted from DBThread.vcproj (Release|Win32). DBThread.dll. The servers link its import
# library and call CreateDBThread; the COM registration exports remain but aren't needed.
add_library(DBThread SHARED
  "CODB.CPP"
  "DB.cpp"
  "DBThread.cpp"
  "DBThreadFactory.cpp"
  "MemoryPool.cpp"
  "Voidlist.cpp"
)
# The COM registration code and resources are Windows-only; Linux uses CreateDBThread (#12).
if(WIN32)
  target_sources(DBThread PRIVATE "DBThreadDll.cpp" "dbthreaddll.def" "Script1.rc")
else()
  target_link_libraries(DBThread PRIVATE odbc)
endif()
luna_legacy_target(DBThread)
target_compile_definitions(DBThread PRIVATE
  _DLLEXPORT_     # stdafx.h otherwise declares DllRegisterServer as dllimport, clashing with the SDK
)
