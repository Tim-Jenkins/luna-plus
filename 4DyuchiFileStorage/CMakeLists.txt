# Converted from 4DyuchiFileStorage.vcproj (Release|Win32). Pack-file storage, a COM DLL
# exported through its .def file and loaded by the engine at runtime.
set(STORAGE_SOURCES
  "CoStorage.cpp"
  "factory.cpp"
  "PackFile.cpp"
  "storage_asm.cpp"
)
if(WIN32)
  add_library(4DyuchiFileStorage SHARED ${STORAGE_SOURCES} "4DyuchiFileStorage.def" "dllmain.cpp" "Script1.rc")
else()
  # macOS (#89): libFileStorage.dylib, which Executive loads as on Windows (LoadLibrary, from the
  # platform layer). dllmain.cpp's COM registration is Windows-only; DllCreateInstance is exported.
  add_library(4DyuchiFileStorage SHARED ${STORAGE_SOURCES} "dllmain.cpp")
endif()
set_target_properties(4DyuchiFileStorage PROPERTIES OUTPUT_NAME FileStorage)
target_compile_definitions(4DyuchiFileStorage PRIVATE _WINDOWS _USRDLL MY4DYUCHIFILESTORAGE_EXPORTS)
target_link_libraries(4DyuchiFileStorage PRIVATE 4DyuchiGXGFunc)
luna_legacy_target(4DyuchiFileStorage MBCS)
luna_pointer_checks(4DyuchiFileStorage)
