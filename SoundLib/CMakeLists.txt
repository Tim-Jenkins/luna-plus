# Converted from SoundLib.vcproj (Release|Win32). The client links its import library for
# CreateSoundLib. The game's SoundLib wrapped the Miles Sound System, but there is no 64-bit Miles
# (the repo has only the 32-bit import library, mss/mss32.lib, and the game ships only the 32-bit
# mss32.dll), so SoundLib.dll is built from SoundLibNoMiles.cpp alone: its CreateSoundLib fails,
# and the client runs without sound until #86 replaces Miles with miniaudio (#84). The Miles
# sources (MilesSoundLib.cpp and the rest) are no longer built; #86 replaces them.
add_library(SoundLib SHARED "SoundLibNoMiles.cpp")
target_compile_definitions(SoundLib PRIVATE _WINDOWS _USRDLL SOUNDLIB_EXPORTS)
target_include_directories(SoundLib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
luna_legacy_target(SoundLib MBCS)
luna_pointer_checks(SoundLib)
