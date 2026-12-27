# Prints [CC]Header/WireSizes.h: the size of every network message in this build. Not built by
# default; build it with --target WireSizeDump and run it (docs/wire-format.md). CI checks that it
# prints WireSizes.h as it is.
add_executable(WireSizeDump EXCLUDE_FROM_ALL WireSizeDump.cpp)
target_include_directories(WireSizeDump PRIVATE
  "${LUNA_ROOT}/[CC]Header"
  "${LUNA_ROOT}/[Server]Map"
  "${LUNA_ROOT}/[Lib]YHLibrary"
  "${LUNA_ROOT}/[CC]ServerModule"
  "${LUNA_ROOT}/[CC]BattleSystem"
  "${LUNA_ROOT}/[CC]Skill"
)
luna_legacy_target(WireSizeDump MBCS)
target_compile_definitions(WireSizeDump PRIVATE _MAPSERVER_ _AES_FILE_)
