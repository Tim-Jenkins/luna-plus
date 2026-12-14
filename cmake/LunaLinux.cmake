# The Linux server build (#12): clang in Microsoft-compatibility mode, with platform/ standing in
# for the Windows headers and calls the servers use. See docs/linux.md.

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "The Linux build needs clang (for -fms-compatibility); set CXX=clang++.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "The Linux build is 64-bit only.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Keep each shared library's symbols to itself, as a Windows DLL does: 4DyuchiNET and DBThread
# define classes with the same names as the servers (CNetwork, CMemoryPool and others).
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# Link with lld, which can be told to ignore the Windows libraries that #pragma comment(lib, ...)
# names (see luna_legacy_target).
add_link_options(-fuse-ld=lld)

add_subdirectory("${LUNA_ROOT}/platform" "${CMAKE_BINARY_DIR}/platform")

# luna_legacy_target(<target> [MBCS] [NO_MP]): the Linux counterpart of the one in LunaLegacy.cmake
function(luna_legacy_target target)
  cmake_parse_arguments(ARG "MBCS;NO_MP" "" "" ${ARGN})
  if(ARG_MBCS)
    target_compile_definitions(${target} PRIVATE _MBCS)
  endif()
  target_compile_options(${target} PRIVATE
    -fms-compatibility    # backslashes in include paths, MSVC's lookup rules for templates
    -fms-extensions       # __int64, __declspec, anonymous structs and the like
    -fgnuc-version=4.2.1  # -fms-compatibility drops __GNUC__, which glibc's headers need
    -fms-compatibility-version=19.40  # behave as VS2022, which has char16_t and char32_t
    -include luna_compat.h
    -Wno-everything       # the code predates these warnings; errors still stop the build
  )
  # #pragma comment(lib, ...) names Windows libraries (winmm.lib and others): lld would look for
  # them, so it's told to ignore them.
  target_link_options(${target} PRIVATE -Wl,--no-dependent-libraries)
  target_link_libraries(${target} PRIVATE luna_platform)
endfunction()
