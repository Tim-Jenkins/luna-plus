# Compatibility settings for code written for the Visual Studio .NET 2003 compiler.
# See docs/adr/0001-cmake-build-with-legacy-compat-flags.md for the reasoning behind each one.

# luna_legacy_target(<target> [MBCS] [NO_MP])
#   MBCS: the original project used the multi-byte character set (CharacterSet="2").
#   NO_MP: compile without /MP (needed for files that use #import).
function(luna_legacy_target target)
  cmake_parse_arguments(ARG "MBCS;NO_MP" "" "" ${ARGN})

  target_compile_definitions(${target} PRIVATE
    _CRT_SECURE_NO_WARNINGS
    _CRT_SECURE_NO_DEPRECATE
    _CRT_NONSTDC_NO_DEPRECATE
    _CRT_NON_CONFORMING_SWPRINTFS
    _SCL_SECURE_NO_WARNINGS
    _WINSOCK_DEPRECATED_NO_WARNINGS
    _SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS  # <hash_map>/<hash_set> are still available
  )
  # VS2003's time_t was 32-bit; the 64-bit CRT has only the 64-bit one. time_t is in no network
  # message (docs/wire-format.md), so that changes nothing on the wire (#10).
  if(ARG_MBCS)
    target_compile_definitions(${target} PRIVATE _MBCS)
  endif()

  target_compile_options(${target} PRIVATE
    /source-charset:.949
    /execution-charset:.949
    /Zc:forScope-
    /W3
    /wd4996  # deprecated CRT functions
    /wd4819  # character that can't be represented in the current code page
    /we4477  # printf/scanf format string doesn't match the argument type
    /we4473  # printf/scanf has fewer arguments than the format string needs
  )
  if(NOT ARG_NO_MP)
    target_compile_options(${target} PRIVATE /MP)
  endif()

  # VS2003 linked these by default; CMake's default library list lacks the ODBC ones.
  target_link_libraries(${target} PRIVATE odbc32 odbccp32 winmm)
endfunction()

# luna_pointer_checks(<target>)
#   For the engine libraries and the client (#84): a cast that cuts a pointer to 32 bits, or widens
#   a 32-bit value into a pointer, fails the build (C4311, C4302 and C4312), so code that keeps
#   pointers in DWORDs can't slip back in.
function(luna_pointer_checks target)
  target_compile_options(${target} PRIVATE /we4311 /we4302 /we4312)
endfunction()
