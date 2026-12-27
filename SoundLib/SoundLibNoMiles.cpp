// 64-bit builds only: SoundLib without the Miles Sound System (#84).
//
// The repo has only Miles' 32-bit import library (mss/mss32.lib) and the game ships only the
// 32-bit mss32.dll, so a 64-bit SoundLib can't use Miles. Until #86 replaces Miles with
// miniaudio, a 64-bit SoundLib.dll has no sound: CreateSoundLib fails, as it would with no sound
// library at all, and the client's CMHAudioManager::Initialize then runs without sound.
// 32-bit builds still build the Miles backend (MilesSoundLib.cpp and the rest) instead of this.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "SoundLib.h"

BOOL APIENTRY DllMain(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	return TRUE;
}

SOUNDLIB_API BOOL CreateSoundLib(IMilesSoundLib** ppISoundLib)
{
	*ppISoundLib = NULL;
	return FALSE;
}
