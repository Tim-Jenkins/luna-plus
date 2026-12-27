# Tests that run the functions with both inline assembly and C versions, and print what they do (#10,
# docs/64-bit.md). Each is built as NAME_asm, with the assembly, and NAME_c, with the C versions
# (LUNA_NO_INLINE_ASM); 64-bit builds have no assembly, so they build only NAME_c. All must print
# the same: CI compares them. Not built by default.
#
# Linux (#12) builds only the tests that need nothing from Windows, as NAME_c (64-bit). macOS (#84)
# builds every test but the network ones, which need sockets (docs/macos.md).
if(NOT WIN32)
  set(LUNA_64BIT ON)
endif()
function(luna_asm_compare name)
  cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDES;DEFINES;LIBS" ${ARGN})
  set(variants c)
  if(NOT LUNA_64BIT)
    list(PREPEND variants asm)
  endif()
  foreach(variant ${variants})
    set(target ${name}_${variant})
    add_executable(${target} EXCLUDE_FROM_ALL ${name}.cpp ${ARG_SOURCES})
    target_include_directories(${target} PRIVATE ${ARG_INCLUDES})
    luna_legacy_target(${target})
    target_compile_definitions(${target} PRIVATE ${ARG_DEFINES})
    target_link_libraries(${target} PRIVATE ${ARG_LIBS})
  endforeach()
  target_compile_definitions(${name}_c PRIVATE LUNA_NO_INLINE_ASM)
endfunction()

set(GXGFUNC "${LUNA_ROOT}/4DyuchiGXGFunc")
if(WIN32)
  set(GXGFUNC_LIBS user32 gdi32)
endif()
# The containers and the other functions the engine uses (#84). Also built on Linux.
luna_asm_compare(GXGFuncContainerCompare
  SOURCES
    "${GXGFUNC}/ItemQueue.cpp"
    "${GXGFUNC}/various_bytes_hash.cpp"
    "${GXGFUNC}/quad_bytes_hash.cpp"
    "${GXGFUNC}/DPCQ.cpp"
    "${GXGFUNC}/sort.cpp"
    "${GXGFUNC}/SortLink.cpp"
    "${GXGFUNC}/StaticResourcePool.cpp"
    "${GXGFUNC}/look_aside_list.cpp"
    "${GXGFUNC}/global.cpp"
  INCLUDES "${GXGFUNC}"
  LIBS ${GXGFUNC_LIBS}
)
if(NOT WIN32 AND NOT APPLE)
  return()
endif()

luna_asm_compare(GXGFuncCompare
  SOURCES
    "${GXGFUNC}/create_index.cpp"
    "${GXGFUNC}/look_aside_list.cpp"
    "${GXGFUNC}/performance.cpp"
    "${GXGFUNC}/global.cpp"
  INCLUDES "${GXGFUNC}"
  LIBS ${GXGFUNC_LIBS}
)

if(WIN32)
  set(NET "${LUNA_ROOT}/4DyuchiNET_Latest")
  luna_asm_compare(NetCompare
    SOURCES
      "${NET}/que.cpp"
      "${NET}/read_memory_handle.cpp"
      "${NET}/write_memory_handle.cpp"
      "${NET}/memory_object.cpp"
      "${NET}/create_index.cpp"
    INCLUDES "${NET}"
    DEFINES _WIN32_WINNT=0x0500 _USE_WINSOCK
    LIBS ws2_32
  )
endif()

set(GEOMETRY "${LUNA_ROOT}/4DyuchiGXGeometry")
luna_asm_compare(GeometryCompare
  SOURCES
    "${GEOMETRY}/geometry_asm.cpp"
    "${LUNA_ROOT}/4DyuchiGRX_myself97/CheckClock.cpp"
  INCLUDES "${GEOMETRY}" "${LUNA_ROOT}/4DyuchiGRX_myself97"
)

set(RENDER "${LUNA_ROOT}/4DYUCHIGX_RENDER")
luna_asm_compare(RenderCompare
  SOURCES "${RENDER}/render_asm.cpp"
  INCLUDES "${RENDER}"
)

set(EXECUTIVE "${LUNA_ROOT}/4DYUCHIGXEXECUTIVE")
luna_asm_compare(ExecutiveCompare
  SOURCES "${EXECUTIVE}/executive_asm.cpp"
  INCLUDES "${EXECUTIVE}"
)

set(STORAGE "${LUNA_ROOT}/4DyuchiFileStorage")
luna_asm_compare(StorageCompare
  SOURCES "${STORAGE}/storage_asm.cpp"
  INCLUDES "${STORAGE}"
)

# A pack file written and read by 4DyuchiFileStorage (#84): 64-bit builds must write and read the
# same bytes as 32-bit ones.
luna_asm_compare(PackFileCompare
  SOURCES
    "${STORAGE}/CoStorage.cpp"
    "${STORAGE}/PackFile.cpp"
    "${STORAGE}/storage_asm.cpp"
  INCLUDES "${STORAGE}"
  DEFINES _MBCS
  LIBS 4DyuchiGXGFunc
)

if(WIN32)
  set(BASENETWORK "${LUNA_ROOT}/[Lib]BaseNetwork")
  luna_asm_compare(BaseNetworkCompare
    SOURCES
      "${BASENETWORK}/create_index.cpp"
      "${BASENETWORK}/basenetwork_asm.cpp"
    INCLUDES "${BASENETWORK}"
    LIBS ws2_32
  )
endif()
