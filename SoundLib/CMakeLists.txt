# SoundLib.dll: the game's music and sound effects, on miniaudio (#86). The client links it for
# CreateSoundLib (SoundLib.h). It replaced a wrapper around the Miles Sound System.
#
# miniaudio comes from vcpkg as a single header. Its implementation is compiled in a library of
# its own, with the compiler's usual settings: the game code's settings (luna_legacy_target) are
# for the game's old sources.
find_path(MINIAUDIO_INCLUDE_DIR "miniaudio.h" REQUIRED)
add_library(luna_miniaudio STATIC "miniaudio.c")
target_include_directories(luna_miniaudio PUBLIC "${MINIAUDIO_INCLUDE_DIR}")
target_compile_definitions(luna_miniaudio PUBLIC MA_NO_ENCODING)
if(APPLE)
  target_link_libraries(luna_miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
elseif(UNIX)
  target_link_libraries(luna_miniaudio PUBLIC pthread m dl)
endif()

add_library(SoundLib SHARED "SoundLib.cpp")
target_compile_definitions(SoundLib PRIVATE _WINDOWS _USRDLL SOUNDLIB_EXPORTS)
target_include_directories(SoundLib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(SoundLib PRIVATE luna_miniaudio 4DyuchiGXGFunc)
luna_legacy_target(SoundLib MBCS)
luna_pointer_checks(SoundLib)

# soundlib_test: plays a generated .wav through SoundLib on miniaudio's null device (CI runs it).
add_executable(soundlib_test "test/soundlib_test.cpp")
target_link_libraries(soundlib_test PRIVATE SoundLib)
luna_legacy_target(soundlib_test MBCS)
