# Converted from SoundLib.vcproj (Release|Win32). Miles Sound System wrapper; the client links
# its import library for CreateSoundLib. mss32.lib is the import library for the proprietary
# mss32.dll that ships with the game.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  # There is no 64-bit Miles (no mss64.lib in the repo, and the game ships only the 32-bit
  # mss32.dll), so 64-bit builds have no sound until #86 replaces Miles with miniaudio:
  # SoundLibNoMiles.cpp's CreateSoundLib fails, and the client runs without sound (#84).
  add_library(SoundLib SHARED "SoundLibNoMiles.cpp")
else()
  add_library(SoundLib SHARED
    "../4DyuchiGRX_myself97/CheckClock.cpp"
    "../4DyuchiGRX_myself97/Logger.cpp"
    "MilesSoundLib.cpp"
    "SoundEffect.cpp"
    "SoundEffectFile.cpp"
    "SoundLib.cpp"
    "SoundSample.cpp"
    "StdAfx.cpp"
  )
  target_link_libraries(SoundLib PRIVATE 4DyuchiGXGFunc "${CMAKE_CURRENT_SOURCE_DIR}/mss/mss32.lib")
  # mss32.lib's static stubs predate SafeSEH.
  target_link_options(SoundLib PRIVATE /SAFESEH:NO)
endif()
target_compile_definitions(SoundLib PRIVATE _WINDOWS _USRDLL SOUNDLIB_EXPORTS)
target_include_directories(SoundLib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
luna_legacy_target(SoundLib MBCS)
luna_pointer_checks(SoundLib)
