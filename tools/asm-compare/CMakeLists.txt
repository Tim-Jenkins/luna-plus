# GXGFuncCompare_asm and GXGFuncCompare_c: the same test, built with 4DyuchiGXGFunc's assembly and
# with its C versions (LUNA_NO_INLINE_ASM). They must print the same (#10, docs/64-bit.md).
# 32-bit only, since 64-bit builds have no assembly. Not built by default.
set(GXGFUNC "${LUNA_ROOT}/4DyuchiGXGFunc")
foreach(variant asm c)
  add_executable(GXGFuncCompare_${variant} EXCLUDE_FROM_ALL
    GXGFuncCompare.cpp
    "${GXGFUNC}/create_index.cpp"
    "${GXGFUNC}/look_aside_list.cpp"
    "${GXGFUNC}/performance.cpp"
    "${GXGFUNC}/global.cpp"
  )
  target_include_directories(GXGFuncCompare_${variant} PRIVATE "${GXGFUNC}")
  luna_legacy_target(GXGFuncCompare_${variant})
  target_link_libraries(GXGFuncCompare_${variant} PRIVATE user32 gdi32)
endforeach()
target_compile_definitions(GXGFuncCompare_c PRIVATE LUNA_NO_INLINE_ASM)
