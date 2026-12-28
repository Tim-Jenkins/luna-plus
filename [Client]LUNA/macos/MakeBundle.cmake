# Puts LunaPlus.app together from the built client and libraries (#89, docs/macos.md). Run by the
# LunaPlusApp target in ../CMakeLists.txt as cmake -P, with:
#   APP        the bundle to make (it is made afresh)
#   CLIENT     the client program (LUNAClient), which becomes Contents/MacOS/LunaPlus
#   LIBRARIES  the dylibs the client links or loads, for Contents/Frameworks
#   PLIST      Info.plist.in
#   VERSION    the version for Info.plist
#   ICON       the Windows icon (.ico) to make LunaPlus.icns from
#   FONTS      files for Contents/Resources/fonts (Liberation Sans and its licence)
#   WORK       a folder for the icon's intermediate files
#
# It contains code only: the game data is found outside the app (StartFolder.cpp,
# docs/adr/0008-macos-game-data-outside-the-app.md). Every Mach-O file finds the others through
# its rpath (@executable_path/../Frameworks or @loader_path), not the build tree, and the bundle is
# signed ad hoc, which Apple Silicon needs to run it.

cmake_minimum_required(VERSION 3.21)

foreach(variable APP CLIENT LIBRARIES PLIST VERSION ICON FONTS WORK)
  if(NOT DEFINED ${variable})
    message(FATAL_ERROR "MakeBundle.cmake: ${variable} is not set")
  endif()
endforeach()

function(run)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT result EQUAL 0)
    string(REPLACE ";" " " command "${ARGN}")
    message(FATAL_ERROR "${command} failed (${result}):\n${output}${error}")
  endif()
endfunction()

# The rpaths of a Mach-O file.
function(get_rpaths file out)
  execute_process(COMMAND otool -l "${file}" OUTPUT_VARIABLE commands COMMAND_ERROR_IS_FATAL ANY)
  string(REGEX MATCHALL "cmd LC_RPATH\n[^\n]*\n *path [^\n]* \\(offset" entries "${commands}")
  set(paths)
  foreach(entry ${entries})
    string(REGEX REPLACE ".* path (.*) \\(offset$" "\\1" path "${entry}")
    list(APPEND paths "${path}")
  endforeach()
  set(${out} "${paths}" PARENT_SCOPE)
endfunction()

# Replaces a file's rpaths with one.
function(set_rpath file rpath)
  get_rpaths("${file}" paths)
  foreach(path ${paths})
    run(install_name_tool -delete_rpath "${path}" "${file}")
  endforeach()
  run(install_name_tool -add_rpath "${rpath}" "${file}")
endfunction()

# Fails if a file depends on a library outside the system and the bundle, or has another rpath.
function(check_links file rpath)
  execute_process(COMMAND otool -L "${file}" OUTPUT_VARIABLE links COMMAND_ERROR_IS_FATAL ANY)
  string(REPLACE "\n" ";" links "${links}")
  list(REMOVE_AT links 0)
  foreach(line ${links})
    string(STRIP "${line}" line)
    string(REGEX REPLACE " \\(compatibility.*" "" library "${line}")
    if(library AND NOT library MATCHES "^(/usr/lib/|/System/Library/|@rpath/)")
      message(FATAL_ERROR "${file} links ${library}, which is not in the app or the system")
    endif()
    if(library MATCHES "^@rpath/(.*)$")
      if(NOT EXISTS "${APP}/Contents/Frameworks/${CMAKE_MATCH_1}")
        message(FATAL_ERROR "${file} links ${library}, which is not in Contents/Frameworks")
      endif()
    endif()
  endforeach()
  get_rpaths("${file}" paths)
  if(NOT paths STREQUAL rpath)
    message(FATAL_ERROR "${file} has the rpaths '${paths}', not '${rpath}'")
  endif()
endfunction()

file(REMOVE_RECURSE "${APP}")
set(contents "${APP}/Contents")
file(MAKE_DIRECTORY "${contents}/MacOS" "${contents}/Frameworks" "${contents}/Resources/fonts")

# The program and the libraries. Symbolic links (libSDL3.dylib) are followed: each library is
# copied under the name it is linked by.
file(COPY_FILE "${CLIENT}" "${contents}/MacOS/LunaPlus")
set(libraries)
foreach(library ${LIBRARIES})
  execute_process(COMMAND otool -D "${library}" OUTPUT_VARIABLE id COMMAND_ERROR_IS_FATAL ANY)
  string(REGEX REPLACE "^[^\n]*\n([^\n]*).*" "\\1" id "${id}")
  get_filename_component(name "${id}" NAME)
  file(REAL_PATH "${library}" real)
  file(COPY_FILE "${real}" "${contents}/Frameworks/${name}")
  list(APPEND libraries "${contents}/Frameworks/${name}")
endforeach()

set_rpath("${contents}/MacOS/LunaPlus" "@executable_path/../Frameworks")
foreach(library ${libraries})
  set_rpath("${library}" "@loader_path")
endforeach()

check_links("${contents}/MacOS/LunaPlus" "@executable_path/../Frameworks")
foreach(library ${libraries})
  check_links("${library}" "@loader_path")
endforeach()

# Info.plist, with the version and the oldest macOS the program was built for.
execute_process(COMMAND otool -l "${CLIENT}" OUTPUT_VARIABLE commands COMMAND_ERROR_IS_FATAL ANY)
if(commands MATCHES "minos ([0-9.]+)")
  set(LUNA_APP_MINIMUM_SYSTEM "${CMAKE_MATCH_1}")
else()
  message(FATAL_ERROR "${CLIENT} has no LC_BUILD_VERSION")
endif()
set(LUNA_APP_VERSION "${VERSION}")
configure_file("${PLIST}" "${contents}/Info.plist" @ONLY)
run(plutil -lint "${contents}/Info.plist")

# The icon: the Windows client's, whose largest image is 256x256.
set(iconset "${WORK}/LunaPlus.iconset")
file(REMOVE_RECURSE "${iconset}")
file(MAKE_DIRECTORY "${iconset}")
run(sips -s format png "${ICON}" --out "${WORK}/LunaPlus.png")
foreach(size 16 32 128 256)
  math(EXPR double "${size} * 2")
  run(sips -z ${size} ${size} "${WORK}/LunaPlus.png" --out "${iconset}/icon_${size}x${size}.png")
  if(double LESS_EQUAL 256)
    run(sips -z ${double} ${double} "${WORK}/LunaPlus.png" --out "${iconset}/icon_${size}x${size}@2x.png")
  endif()
endforeach()
run(iconutil -c icns "${iconset}" -o "${contents}/Resources/LunaPlus.icns")

file(COPY ${FONTS} DESTINATION "${contents}/Resources/fonts")

# Signed ad hoc, the libraries first.
foreach(library ${libraries})
  run(codesign --force --sign - --timestamp=none "${library}")
endforeach()
run(codesign --force --sign - --timestamp=none "${APP}")
run(codesign --verify --strict --deep "${APP}")

message(STATUS "Made ${APP}")
