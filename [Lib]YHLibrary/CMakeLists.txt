# Converted from YHLibrary.vcproj (Release|Win32). Static library linked into every server.
add_library(YHLibrary STATIC
  "hashtable.cpp"
  "MemoryPoolTempl.cpp"
  "HSEL.cpp"
  "StdAfx.cpp"
  "StrTokenizer.cpp"
  "cConstLinkedList.cpp"
  "cLinkedList.cpp"
  "cLooseLinkedList.cpp"
  "PtrList.cpp"
  "IndexGenerator.cpp"  # rewritten from the old prebuilt IndexGenerator.lib (#10)
)
# No server uses these, so the Linux build (#12) leaves them out.
if(WIN32)
  target_sources(YHLibrary PRIVATE
    "connection.cpp"
    "MemoryPool.cpp"
    "Strclass.cpp"
    "Fileio.cpp"
    "Encryptor.cpp"
  )
endif()
target_include_directories(YHLibrary PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
luna_legacy_target(YHLibrary MBCS)
target_compile_definitions(YHLibrary PRIVATE _LIB)

