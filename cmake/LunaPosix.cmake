# The Linux server build (#12) and the macOS build (#84, #89): clang in Microsoft-compatibility
# mode, with platform/ standing in for the Windows headers and calls the code uses. See
# docs/linux.md and docs/macos.md.

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "Builds off Windows need clang (for -fms-compatibility); set CXX=clang++.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Builds off Windows are 64-bit only.")
endif()

# char is signed, as MSVC has it on every target. On 64-bit ARM it would be unsigned, and code
# that widens a char gives other values: the HSEL checksum on network messages, for one, then
# differs from the client's and the server drops it.
add_compile_options(-fsigned-char)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Keep each shared library's symbols to itself, as a Windows DLL does: 4DyuchiNET and DBThread
# define classes with the same names as the servers (CNetwork, CMemoryPool and others).
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# Servers and their shared libraries go in one folder, where the servers look for the libraries
# ($ORIGIN), as Windows looks for DLLs next to the program.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# On Linux, link with lld, which can be told to ignore the Windows libraries that
# #pragma comment(lib, ...) names (see luna_legacy_target). macOS links with Apple's linker.
if(NOT APPLE)
  add_link_options(-fuse-ld=lld)
endif()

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
    # Optimize as MSVC does where the code relies on it: it calls methods on null pointers that
    # check this == NULL themselves (cPtrList and CPlex, as in MFC), casts between pointer types
    # freely, and assumes signed arithmetic wraps.
    -fno-delete-null-pointer-checks
    -fno-strict-aliasing
    -fwrapv
    -include luna_compat.h
    -Wno-everything       # the code predates these warnings; errors still stop the build
  )
  # #pragma comment(lib, ...) names Windows libraries (winmm.lib and others): lld would look for
  # them, so it's told to ignore them. Apple's linker only warns about the ones it can't find.
  if(NOT APPLE)
    target_link_options(${target} PRIVATE -Wl,--no-dependent-libraries)
  endif()
  target_link_libraries(${target} PRIVATE luna_platform)
endfunction()

# luna_pointer_checks(<target>): the counterpart of the one in LunaLegacy.cmake. clang already
# rejects a cast that cuts a pointer to 32 bits in C++, so there is nothing to add.
function(luna_pointer_checks target)
endfunction()
