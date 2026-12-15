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

# Queries through DBThread against a real SQL Server, through an ODBC data source (docs/linux.md).
if(NOT WIN32)
  add_executable(dbthread_test "test/dbthread_test.cpp")
  luna_legacy_target(dbthread_test)
  target_link_libraries(dbthread_test PRIVATE DBThread)
  set_target_properties(dbthread_test PROPERTIES BUILD_RPATH "$ORIGIN")
endif()
