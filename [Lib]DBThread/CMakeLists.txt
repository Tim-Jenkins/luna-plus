# Converted from DBThread.vcproj (Release|Win32). DBThread.dll. The servers link its import
# library and call CreateDBThread; the COM registration exports remain but aren't needed.
add_library(DBThread SHARED
  "CODB.CPP"
  "DB.cpp"
  "DBThread.cpp"
  "DBThreadDll.cpp"
  "dbthreaddll.def"
  "DBThreadFactory.cpp"
  "MemoryPool.cpp"
  "Script1.rc"
  "Voidlist.cpp"
)
luna_legacy_target(DBThread)
target_compile_definitions(DBThread PRIVATE
  _DLLEXPORT_     # stdafx.h otherwise declares DllRegisterServer as dllimport, clashing with the SDK
)
