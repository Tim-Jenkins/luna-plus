// soundlib_test: SoundLib on miniaudio (#86), through the interface the client uses.
//
// It plays to miniaudio's null device (LUNA_SOUND_DEVICE=null, set here), which takes the audio
// at the real rate and discards it, so nothing is heard and no sound device is needed: sounds
// still start, end and loop in real time. The sounds are .wav files it writes itself.
//
// Prints each check, and exits with 1 if any fails.
#include "SoundLib.h"
#include "SoundPositional.h"

#include <chrono>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>

namespace
{
int g_failures = 0;

void Check(bool passed, const char* what)
{
	printf("%s: %s\n", passed ? "ok" : "FAILED", what);
	if (!passed)
		++g_failures;
}

bool Near(float a, float b)
{
	return fabsf(a - b) < 0.001f;
}

void SetEnv(const char* name, const char* value)
{
#ifdef _WIN32
	SetEnvironmentVariableA(name, value);
#else
	setenv(name, value, 1);
#endif
}

void Put16(std::vector<unsigned char>& out, unsigned value)
{
	out.push_back((unsigned char)(value & 0xff));
	out.push_back((unsigned char)((value >> 8) & 0xff));
}

// Four characters of a chunk name. (Not insert(end, "RIFF", "RIFF" + 4): without string pooling,
// as in debug builds, the two literals are separate arrays.)
void PutTag(std::vector<unsigned char>& out, const char* tag)
{
	out.insert(out.end(), tag, tag + strlen(tag));
}

void Put32(std::vector<unsigned char>& out, unsigned value)
{
	Put16(out, value & 0xffff);
	Put16(out, value >> 16);
}

// A mono 16-bit PCM .wav of a 440 Hz tone, as most of the game's sound effects are.
bool WriteWav(const char* path, unsigned sampleRate, float seconds)
{
	const unsigned frames = unsigned(sampleRate * seconds);
	std::vector<unsigned char> wav;
	PutTag(wav, "RIFF");
	Put32(wav, 36 + frames * 2);
	PutTag(wav, "WAVEfmt ");
	Put32(wav, 16);
	Put16(wav, 1);	// PCM
	Put16(wav, 1);	// mono
	Put32(wav, sampleRate);
	Put32(wav, sampleRate * 2);
	Put16(wav, 2);
	Put16(wav, 16);
	PutTag(wav, "data");
	Put32(wav, frames * 2);
	for (unsigned i = 0; i < frames; ++i)
		Put16(wav, unsigned(short(8000.0 * sin(2.0 * 3.14159265 * 440.0 * i / sampleRate))) & 0xffff);

	FILE* const file = fopen(path, "wb");
	if (!file)
		return false;
	const bool written = fwrite(wav.data(), 1, wav.size(), file) == wav.size();
	fclose(file);
	return written;
}

// Waits up to the time given for the sound to stop playing.
bool EndsWithin(ISoundEffect* effect, int milliseconds)
{
	const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
	while (std::chrono::steady_clock::now() < end)
	{
		if (!effect->IsAlive())
			return true;
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	return false;
}

void Wait(int milliseconds)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}
} // namespace

int main()
{
	// Each line as it's printed, so a run that stops shows where.
	setvbuf(stdout, NULL, _IONBF, 0);
	// Positioning, as the sound effects use it (SoundPositional.h).
	Check(Near(SoundDistanceGain(5.0f, 10.0f, 100.0f), 1.0f), "full volume within the minimum distance");
	Check(Near(SoundDistanceGain(40.0f, 10.0f, 100.0f), 0.25f), "minimum / distance between the distances");
	Check(Near(SoundDistanceGain(100.0f, 10.0f, 100.0f), 0.1f), "minimum / maximum at the maximum distance");
	Check(Near(SoundDistanceGain(101.0f, 10.0f, 100.0f), 0.0f), "silent beyond the maximum distance");
	Check(Near(SoundPan(50.0f, 0.0f, 0.0f, 10.0f), 1.0f), "a sound to the right pans right");
	Check(Near(SoundPan(-50.0f, 0.0f, 0.0f, 10.0f), -1.0f), "a sound to the left pans left");
	Check(Near(SoundPan(0.0f, 0.0f, 50.0f, 10.0f), 0.0f), "a sound ahead is centred");
	Check(Near(SoundPan(30.0f, 0.0f, 40.0f, 10.0f), 0.6f), "a sound ahead and to the right pans part way");
	Check(Near(SoundPan(2.0f, 0.0f, 0.0f, 10.0f), 0.2f), "a sound within the minimum distance moves to the centre");

	SetEnv("LUNA_SOUND_DEVICE", "null");
	const char* const shortWav = "soundlib_test_short.wav";	// 0.2 s
	const char* const longWav = "soundlib_test_long.wav";	// 1 s, at the music's rate
	const char* const notSound = "soundlib_test_not_sound.wav";
	Check(WriteWav(shortWav, 22050, 0.2f), "write a short .wav");
	Check(WriteWav(longWav, 44100, 1.0f), "write a long .wav");
	if (FILE* const file = fopen(notSound, "wb"))
	{
		fputs("not a sound file", file);
		fclose(file);
	}

	IMilesSoundLib* lib = 0;
	Check(CreateSoundLib(&lib) && lib, "CreateSoundLib");
	if (!lib)
		return 1;

	SOUND_FILE_HANDLE early = 0;
	Check(lib->CreateSoundEffectFile(&early, (char*)shortWav) == SOUND_ERROR_BGMDRIVER_NOT_LOADED, "no files before Init");
	Check(lib->Init(0, 500, (char*)"system/miles", FALSE, TRUE) == SOUND_ERROR_INVALID_ARGUMENT, "Init with no files allowed fails");
	// As the client calls it (CMHAudioManager::Initialize).
	Check(lib->Init(500, 500, (char*)"system/miles", FALSE, TRUE) == SOUND_ERROR_NOERROR, "Init");
	Check(lib->Init(500, 500, (char*)"system/miles", FALSE, TRUE) == SOUND_ERROR_ALREADY_INITIALIZED, "a second Init fails");
	Check(lib->Get3DDriver() != SOUND_DRIVER_TYPE_NONE, "a 3D driver");
	lib->Set3DSpeakerType(SOUND_SPEAKER_TYPE_STEREO);
	Check(lib->Get3DSpeakerType() == SOUND_SPEAKER_TYPE_STEREO, "stereo speakers");

	// Music
	Check(lib->PlayBGM((char*)"soundlib_test_missing.mp3") == SOUND_ERROR_UNABLE_OPEN_FILE, "music from a missing file fails");
	Check(lib->PlayBGM((char*)notSound) == SOUND_ERROR_UNABLE_OPEN_FILE, "music from a file that isn't sound fails");
	Check(lib->PlayBGM((char*)longWav) == SOUND_ERROR_NOERROR, "music plays");
	lib->SetBGMVolume(0.3f);
	Check(lib->PlayBGM((char*)longWav) == SOUND_ERROR_NOERROR, "other music replaces it");
	lib->StopBGM();
	lib->StopBGM();
	Check(true, "music stops, twice");

	// Sound effect files
	SOUND_FILE_HANDLE file = 0, sameFile = 0, longFile = 0, missing = 0, bad = 0;
	Check(lib->CreateSoundEffectFile(&file, (char*)shortWav) == SOUND_ERROR_NOERROR && file, "load a sound effect file");
	Check(lib->CreateSoundEffectFile(&sameFile, (char*)shortWav) == SOUND_ERROR_NOERROR && sameFile == file, "the same file is shared");
	Check(lib->GetAllocatedSoundFileCount() == 1, "one file loaded");
	Check(lib->CreateSoundEffectFile(&missing, (char*)"soundlib_test_missing.wav") == SOUND_ERROR_UNABLE_OPEN_FILE && !missing, "a missing file fails");
	Check(lib->CreateSoundEffectFile(&bad, (char*)notSound) == SOUND_ERROR_UNABLE_OPEN_FILE && !bad, "a file that isn't sound fails");
	Check(lib->CreateSoundEffectFile(&longFile, (char*)longWav) == SOUND_ERROR_NOERROR, "load another file");
	lib->ReleaseSoundEffectFile(sameFile);
	Check(lib->GetAllocatedSoundFileCount() == 2, "a shared file stays until its last release");

	// A sound effect plays to its end
	ISoundEffect* effect = 0;
	Check(lib->CreateSoundEffect(&effect, file) == SOUND_ERROR_NOERROR && effect, "create a sound effect");
	Check(lib->GetAllocatedSoundEffectCount() == 1, "one sound effect");
	Check(!effect->IsAlive(), "not playing before Play");
	effect->SetVolume(0.5f);
	Check(Near(effect->GetVolume(), 0.5f), "volume set");
	effect->SetVolume(2.0f);
	Check(Near(effect->GetVolume(), 1.0f), "volume kept to 1 at most");
	effect->Play(FALSE);
	effect->SetMaxMinDistance(100.0f, 10.0f);
	VECTOR3 listener = { 1000.0f, 0.0f, 1000.0f }, angle = { 0.0f, 0.0f, 0.0f };
	lib->SetListener(&listener, &angle);
	VECTOR3 position = { 1030.0f, 0.0f, 1040.0f };
	effect->SetPosition(&position);
	Check(effect->IsAlive() && !effect->IsLoop(), "playing once");
	Wait(100);
	// At the device's rate (48000 Hz) rather than the file's, it would be over in 0.09 s.
	Check(effect->IsAlive(), "a 0.2 s sound at 22050 Hz still plays after 0.1 s");
	Check(EndsWithin(effect, 2000), "a 0.2 s sound ends");
	effect->Stop();

	// Played again, and looped
	effect->Play(TRUE);
	Wait(500);
	Check(effect->IsAlive() && effect->IsLoop(), "a looped 0.2 s sound still plays after 0.5 s");
	effect->Stop();
	Check(!effect->IsAlive(), "Stop stops it");

	// No more voices than allowed
	lib->SetMaxVoiceCount(100000);
	Check(lib->GetMaxVoiceCount() == 64, "voices kept to the pool's 64");
	lib->SetMaxVoiceCount(2);
	Check(lib->GetMaxVoiceCount() == 2, "voices set to 2");
	ISoundEffect* effects[3] = { 0, 0, 0 };
	for (int i = 0; i < 3; ++i)
	{
		lib->CreateSoundEffect(&effects[i], longFile);
		effects[i]->Play(FALSE);
	}
	Check(effects[0]->IsAlive() && effects[1]->IsAlive(), "two sounds play");
	Check(!effects[2]->IsAlive(), "a third finds no voice and doesn't play");
	effects[0]->Stop();
	effects[2]->Play(FALSE);
	Check(effects[2]->IsAlive(), "it plays once a voice is free");
	effects[1]->AddRef();
	Check(effects[1]->Release() == 1 && effects[1]->IsAlive(), "a sound with another reference survives a Release");
	for (int i = 0; i < 3; ++i)
		effects[i]->Release();
	Check(lib->GetAllocatedSoundEffectCount() == 1, "released sounds are gone");

	// Everything released
	lib->SetMaxVoiceCount(64);
	effect->Release();
	lib->ReleaseSoundEffectFile(file);
	lib->ReleaseSoundEffectFile(longFile);
	Check(lib->GetAllocatedSoundEffectCount() == 0 && lib->GetAllocatedSoundFileCount() == 0, "everything released");

	char* errorString = 0;
	lib->GetErrorString(&errorString, SOUND_ERROR_UNABLE_OPEN_FILE);
	Check(errorString && strcmp(errorString, "SOUND_ERROR_UNABLE_OPEN_FILE") == 0, "error strings");

	// Delete releases what the caller left
	SOUND_FILE_HANDLE left = 0;
	ISoundEffect* leftEffect = 0;
	lib->CreateSoundEffectFile(&left, (char*)shortWav);
	lib->CreateSoundEffect(&leftEffect, left);
	leftEffect->Play(TRUE);
	lib->PlayBGM((char*)longWav);
	lib->Delete();
	Check(true, "Delete with music, a sound and a file left");

	remove(shortWav);
	remove(longWav);
	remove(notSound);
	printf("%s\n", g_failures ? "soundlib_test FAILED" : "soundlib_test passed");
	return g_failures ? 1 : 0;
}
