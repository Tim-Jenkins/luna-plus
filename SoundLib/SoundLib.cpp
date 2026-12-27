// SoundLib on miniaudio (#86): the game's music and sound effects, behind the interface the
// client has always used (IMilesSoundLib and ISoundEffect, SoundLib.h). It replaced a wrapper
// around the Miles Sound System, which was proprietary, Windows-only and 32-bit only.
//
// What it keeps from the Miles version:
// - Music (PlayBGM) is streamed from the file and loops until stopped. The client fades it with
//   SetBGMVolume.
// - A sound effect file is loaded and decoded once, on its first CreateSoundEffectFile, and
//   shared by name with a reference count. Each sound effect plays it on a voice of its own.
// - A sound effect takes a voice when it starts playing and gives it back on Stop or Release.
//   No more than GetMaxVoiceCount voices play at once; a Play with none free plays nothing, and
//   IsAlive then says FALSE, so the client drops the sound.
// - Positions: SetListener keeps the listener's inverse transform, built exactly as before, and
//   SetPosition moves a sound's world position into the listener's space. A positioned sound is
//   placed by volume and pan, as Miles' software provider did (SoundPositional.h).
//
// With no sound device (the test VMs have none), it plays to miniaudio's null device, which
// takes the audio at the real rate and discards it, so sounds still start, end and loop as they
// would. LUNA_SOUND_DEVICE=null asks for the null device on any machine. LUNA_SOUND_LOG=<file>
// appends a line to that file for each thing the library does (start-up, music, sound effects).
#include "SoundLib.h"
#include "SoundPositional.h"
#include "../4DyuchiGXGFunc/global.h"

#include <miniaudio.h>

#include <chrono>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
// Voices that may play at once. Miles allowed what its 3D provider reported, less three; this
// is about what the software providers reported.
const DWORD kVoicePoolSize = 64;

const char* const kErrorStrings[] = {
	"SOUND_ERROR_NOERROR",
	"SOUND_ERROR_ALREADY_INITIALIZED",
	"SOUND_ERROR_INVALID_ARGUMENT",
	"SOUND_ERROR_MILES_STARTUP_FAILED",
	"SOUND_ERROR_BGMDRIVER_STARTUP_FAILED",
	"SOUND_ERROR_3DDRIVER_STARTUP_FAILED",
	"SOUND_ERROR_BGMDRIVER_NOT_LOADED",
	"SOUND_ERROR_UNABLE_OPEN_FILE",
	"SOUND_ERROR_OUT_OF_MAX_FILE_COUNT",
	"SOUND_ERROR_OUT_OF_MAX_EFFECT_COUNT",
};

// An environment variable, read from the process rather than from this DLL's copy of the C
// runtime's environment, which doesn't see variables set after the DLL loaded.
std::string GetEnv(const char* name)
{
#ifdef _WIN32
	char value[1024];
	const DWORD length = GetEnvironmentVariableA(name, value, sizeof(value));
	return length > 0 && length < sizeof(value) ? std::string(value, length) : std::string();
#else
	const char* const value = getenv(name);
	return value ? std::string(value) : std::string();
#endif
}

bool ReadWholeFile(const char* path, std::vector<unsigned char>& data)
{
	FILE* const file = fopen(path, "rb");
	if (!file)
		return false;
	fseek(file, 0, SEEK_END);
	const long size = ftell(file);
	fseek(file, 0, SEEK_SET);
	bool read = size > 0;
	if (read)
	{
		data.resize(size_t(size));
		read = fread(data.data(), 1, data.size(), file) == data.size();
	}
	fclose(file);
	return read;
}

float Clamp01(float value)
{
	return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

class CSoundLib;

// A sound file, decoded into memory once and shared by name (CreateSoundEffectFile).
struct CSoundFile
{
	CSoundLib* lib;
	std::string name;
	DWORD refCount;
	void* frames;	// 16-bit samples, ma_malloc'd by ma_decode_memory
	ma_uint64 frameCount;
	ma_uint32 channels;
	ma_uint32 sampleRate;
};

// What a playing sound effect holds: its own read position in the file's samples, and the sound.
struct CVoice
{
	ma_audio_buffer_ref buffer;
	ma_sound sound;
};

class CSoundEffect : public ISoundEffect
{
public:
	CSoundEffect(CSoundLib* lib, CSoundFile* file);

	void _stdcall Play(BOOL bLoop);
	void _stdcall Stop(void);
	void _stdcall SetMaxMinDistance(float fMaxDist, float fMinDist);
	void _stdcall SetPosition(VECTOR3* pPosition);
	void _stdcall SetRelativePosition(VECTOR3* pPosition);
	void _stdcall SetVolume(float fVolume);
	float _stdcall GetVolume(void) { return m_volume; }
	BOOL _stdcall IsAlive(void);
	BOOL _stdcall IsLoop(void) { return m_loop; }
	DWORD _stdcall AddRef() { return ++m_refCount; }
	DWORD _stdcall Release();

	DWORD RefCount() const { return m_refCount; }
	CSoundFile* File() const { return m_file; }

private:
	void Apply();	// sets the voice's volume and pan from the position, distances and volume

	CSoundLib* m_lib;
	CSoundFile* m_file;
	CVoice* m_voice;
	DWORD m_refCount;
	VECTOR3 m_position;	// relative to the listener
	float m_volume;
	float m_minDistance;
	float m_maxDistance;
	BOOL m_loop;
};

class CSoundLib : public IMilesSoundLib
{
public:
	CSoundLib();

	SOUND_ERROR_CODE _stdcall Init(DWORD dwMaxSoundFileCount, DWORD dwMaxSoundEffectCount, char* szMilesPass, BOOL bTryEAX, BOOL bForceSoftware);
	SOUND_3D_DRIVER _stdcall Get3DDriver(void);
	void _stdcall SetListener(VECTOR3* pPosition, VECTOR3* pAngle);
	SOUND_SPEAKER_TYPE _stdcall Get3DSpeakerType(void) { return m_speakerType; }
	void _stdcall Set3DSpeakerType(SOUND_SPEAKER_TYPE Type) { m_speakerType = Type; }
	SOUND_ERROR_CODE _stdcall PlayBGM(char* szBGMFileName);
	void _stdcall StopBGM(void);
	void _stdcall SetBGMVolume(float fVolume);
	SOUND_ERROR_CODE _stdcall CreateSoundEffectFile(SOUND_FILE_HANDLE* pOutHandle, char* szFileName);
	void _stdcall ReleaseSoundEffectFile(SOUND_FILE_HANDLE hFile);
	SOUND_ERROR_CODE _stdcall CreateSoundEffect(ISoundEffect** ppSoundEffect, SOUND_FILE_HANDLE hSound);
	void _stdcall Run() {}
	DWORD _stdcall GetAllocatedSoundEffectCount() { return DWORD(m_effects.size()); }
	DWORD _stdcall GetAllocatedSoundFileCount() { return DWORD(m_files.size()); }
	DWORD _stdcall ReleaseAllSoundEffect(void);
	DWORD _stdcall ReleaseAllSoundFile(void);
	void _stdcall Delete();
	void _stdcall GetErrorString(char** pszErrorString, SOUND_ERROR_CODE code);
	void _stdcall SetMaxVoiceCount(DWORD dwMaxVoice);
	DWORD _stdcall GetMaxVoiceCount() { return m_maxVoices; }

	// For CSoundEffect
	CVoice* AllocVoice(CSoundFile* file);
	void FreeVoice(CVoice* voice);
	void DeletingEffect(CSoundEffect* effect);
	void ReleaseFile(CSoundFile* file);
	void ToListenerSpace(VECTOR3* out, VECTOR3* world);
	void Log(const char* format, ...);
	bool Logging() const { return m_log != 0; }

private:
	bool StartEngine();
	void StopEngine();

	bool m_started;
	ma_context m_context;
	ma_engine m_engine;

	// Music
	bool m_bgmPlaying;
	std::vector<unsigned char> m_bgmData;
	ma_decoder m_bgmDecoder;
	ma_sound m_bgmSound;
	float m_bgmVolume;

	// Sound effect files, by name, and sound effects
	std::unordered_map<std::string, CSoundFile*> m_filesByName;
	std::unordered_set<CSoundFile*> m_files;
	std::unordered_set<CSoundEffect*> m_effects;
	DWORD m_maxFiles;
	DWORD m_maxEffects;
	DWORD m_voices;
	DWORD m_maxVoices;

	MATRIX4 m_listenerInverse;
	SOUND_SPEAKER_TYPE m_speakerType;

	FILE* m_log;
	std::chrono::steady_clock::time_point m_created;
};

//////////////////////////////////////////////////////////////////////////////////////////////////
// CSoundLib

CSoundLib::CSoundLib()
	: m_started(false), m_bgmPlaying(false), m_bgmVolume(0.5f), m_maxFiles(0), m_maxEffects(0),
	  m_voices(0), m_maxVoices(kVoicePoolSize), m_speakerType(SOUND_SPEAKER_TYPE_STEREO), m_log(0),
	  m_created(std::chrono::steady_clock::now())
{
	memset(&m_context, 0, sizeof(m_context));
	memset(&m_engine, 0, sizeof(m_engine));
	memset(&m_bgmDecoder, 0, sizeof(m_bgmDecoder));
	memset(&m_bgmSound, 0, sizeof(m_bgmSound));
	SetIdentityMatrix(&m_listenerInverse);

	const std::string logPath = GetEnv("LUNA_SOUND_LOG");
	if (!logPath.empty())
		m_log = fopen(logPath.c_str(), "a");
}

void CSoundLib::Log(const char* format, ...)
{
	if (!m_log)
		return;
	const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_created).count();
	fprintf(m_log, "[SoundLib %8lld ms] ", ms);
	va_list args;
	va_start(args, format);
	vfprintf(m_log, format, args);
	va_end(args);
	fputc('\n', m_log);
	fflush(m_log);
}

bool CSoundLib::StartEngine()
{
	const bool nullOnly = GetEnv("LUNA_SOUND_DEVICE") == "null";
	// The system's devices first, then the null device if there are none.
	for (int attempt = nullOnly ? 1 : 0; attempt < 2; ++attempt)
	{
		const ma_backend nullBackend[] = { ma_backend_null };
		ma_context_config contextConfig = ma_context_config_init();
		if (ma_context_init(attempt == 0 ? NULL : nullBackend, attempt == 0 ? 0 : 1, &contextConfig, &m_context) != MA_SUCCESS)
		{
			Log("no sound backend%s", attempt == 0 ? "; trying the null device" : "");
			continue;
		}
		ma_engine_config engineConfig = ma_engine_config_init();
		engineConfig.pContext = &m_context;
		const ma_result result = ma_engine_init(&engineConfig, &m_engine);
		if (result != MA_SUCCESS)
		{
			Log("no %s device (%s)%s", ma_get_backend_name(m_context.backend), ma_result_description(result), attempt == 0 ? "; trying the null device" : "");
			ma_context_uninit(&m_context);
			continue;
		}

		char deviceName[256] = "";
		ma_device_get_name(ma_engine_get_device(&m_engine), ma_device_type_playback, deviceName, sizeof(deviceName), NULL);
		Log("started: backend %s, device \"%s\", %u Hz, %u channels, miniaudio %s", ma_get_backend_name(m_context.backend), deviceName,
			ma_engine_get_sample_rate(&m_engine), ma_engine_get_channels(&m_engine), MA_VERSION_STRING);
		return true;
	}
	return false;
}

void CSoundLib::StopEngine()
{
	ma_engine_uninit(&m_engine);
	ma_context_uninit(&m_context);
}

SOUND_ERROR_CODE _stdcall CSoundLib::Init(DWORD dwMaxSoundFileCount, DWORD dwMaxSoundEffectCount, char*, BOOL, BOOL)
{
	if (m_started)
		return SOUND_ERROR_ALREADY_INITIALIZED;
	if (dwMaxSoundFileCount == 0 || dwMaxSoundEffectCount == 0)
		return SOUND_ERROR_INVALID_ARGUMENT;
	if (!StartEngine())
	{
		Log("Init failed: no sound device, not even the null device");
		return SOUND_ERROR_BGMDRIVER_STARTUP_FAILED;
	}
	m_started = true;
	m_maxFiles = dwMaxSoundFileCount;
	m_maxEffects = dwMaxSoundEffectCount;
	Log("Init: up to %lu files, %lu sound effects, %lu voices", (unsigned long)m_maxFiles, (unsigned long)m_maxEffects, (unsigned long)m_maxVoices);
	return SOUND_ERROR_NOERROR;
}

// Software positioning by volume and pan, as with Miles' "Miles Fast 2D Positional Audio", which
// the client asked for.
SOUND_3D_DRIVER _stdcall CSoundLib::Get3DDriver(void)
{
	return m_started ? SOUND_DRIVER_TYPE_MILES : SOUND_DRIVER_TYPE_NONE;
}

// The listener's inverse transform, as the Miles version built it: back by the position, then
// back through the angles about y, x and z.
void _stdcall CSoundLib::SetListener(VECTOR3* pPosition, VECTOR3* pAngle)
{
	if (!pPosition || !pAngle)
		return;
	VECTOR3 back = *pPosition;
	VECTOR3_MULEQU_FLOAT(&back, -1.0f);
	MATRIX4 moveBack;
	TranslateMatrix(&moveBack, &back);

	MATRIX4 rotate, rotateY, rotateX, rotateZ;
	SetRotationYMatrix(&rotateY, -1.0f * pAngle->y);
	SetRotationXMatrix(&rotateX, -1.0f * pAngle->x);
	SetRotationZMatrix(&rotateZ, -1.0f * pAngle->z);
	MatrixMultiply3(&rotate, &rotateY, &rotateX, &rotateZ);

	MatrixMultiply2(&m_listenerInverse, &moveBack, &rotate);
}

void CSoundLib::ToListenerSpace(VECTOR3* out, VECTOR3* world)
{
	TransformVector3_VPTR2(out, world, &m_listenerInverse, 1);
}

SOUND_ERROR_CODE _stdcall CSoundLib::PlayBGM(char* szBGMFileName)
{
	if (!m_started)
		return SOUND_ERROR_BGMDRIVER_NOT_LOADED;
	if (!szBGMFileName || !*szBGMFileName)
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	if (m_bgmPlaying)
		StopBGM();

	// The whole file is read here and decoded as it plays: no file reads on the audio thread.
	if (!ReadWholeFile(szBGMFileName, m_bgmData))
	{
		Log("PlayBGM %s: can't read the file", szBGMFileName);
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	}
	ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_f32, 0, 0);
	ma_result result = ma_decoder_init_memory(m_bgmData.data(), m_bgmData.size(), &decoderConfig, &m_bgmDecoder);
	if (result != MA_SUCCESS)
	{
		Log("PlayBGM %s: can't decode it (%s)", szBGMFileName, ma_result_description(result));
		std::vector<unsigned char>().swap(m_bgmData);
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	}
	result = ma_sound_init_from_data_source(&m_engine, &m_bgmDecoder, MA_SOUND_FLAG_NO_SPATIALIZATION, NULL, &m_bgmSound);
	if (result != MA_SUCCESS)
	{
		Log("PlayBGM %s: can't play it (%s)", szBGMFileName, ma_result_description(result));
		ma_decoder_uninit(&m_bgmDecoder);
		std::vector<unsigned char>().swap(m_bgmData);
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	}
	m_bgmPlaying = true;
	ma_sound_set_looping(&m_bgmSound, MA_TRUE);
	ma_sound_set_volume(&m_bgmSound, m_bgmVolume);
	ma_sound_start(&m_bgmSound);
	ma_format format;
	ma_uint32 channels, sampleRate;
	ma_data_source_get_data_format(&m_bgmDecoder, &format, &channels, &sampleRate, NULL, 0);
	Log("PlayBGM %s: playing, looped, %u Hz, %u channels, volume %.2f", szBGMFileName, sampleRate, channels, m_bgmVolume);
	return SOUND_ERROR_NOERROR;
}

void _stdcall CSoundLib::StopBGM(void)
{
	if (!m_bgmPlaying)
		return;
	ma_sound_uninit(&m_bgmSound);
	ma_decoder_uninit(&m_bgmDecoder);
	std::vector<unsigned char>().swap(m_bgmData);
	m_bgmPlaying = false;
	Log("StopBGM");
}

void _stdcall CSoundLib::SetBGMVolume(float fVolume)
{
	fVolume = Clamp01(fVolume);
	if (fVolume != m_bgmVolume)
		Log("SetBGMVolume %.2f", fVolume);
	m_bgmVolume = fVolume;
	if (m_bgmPlaying)
		ma_sound_set_volume(&m_bgmSound, m_bgmVolume);
}

SOUND_ERROR_CODE _stdcall CSoundLib::CreateSoundEffectFile(SOUND_FILE_HANDLE* pOutHandle, char* szFileName)
{
	if (!pOutHandle)
		return SOUND_ERROR_INVALID_ARGUMENT;
	*pOutHandle = 0;
	if (!m_started)
		return SOUND_ERROR_BGMDRIVER_NOT_LOADED;
	if (!szFileName || !*szFileName)
		return SOUND_ERROR_INVALID_ARGUMENT;

	const std::unordered_map<std::string, CSoundFile*>::iterator found = m_filesByName.find(szFileName);
	if (found != m_filesByName.end())
	{
		++found->second->refCount;
		*pOutHandle = found->second;
		return SOUND_ERROR_NOERROR;
	}
	if (m_files.size() >= m_maxFiles)
	{
		Log("CreateSoundEffectFile %s: already %lu files", szFileName, (unsigned long)m_maxFiles);
		return SOUND_ERROR_OUT_OF_MAX_FILE_COUNT;
	}

	std::vector<unsigned char> data;
	if (!ReadWholeFile(szFileName, data))
	{
		Log("CreateSoundEffectFile %s: can't read the file", szFileName);
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	}
	// Decoded to 16-bit samples, at the file's own rate and channels. miniaudio reads PCM and
	// ADPCM .wav files and .mp3 files, as Miles did, and also .flac files.
	ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_s16, 0, 0);
	ma_uint64 frameCount = 0;
	void* frames = 0;
	ma_result result = ma_decode_memory(data.data(), data.size(), &decoderConfig, &frameCount, &frames);
	if (result != MA_SUCCESS || frameCount == 0)
	{
		Log("CreateSoundEffectFile %s: can't decode it (%s)", szFileName, ma_result_description(result));
		ma_free(frames, NULL);
		return SOUND_ERROR_UNABLE_OPEN_FILE;
	}

	CSoundFile* const file = new CSoundFile;
	file->lib = this;
	file->name = szFileName;
	file->refCount = 1;
	file->frames = frames;
	file->frameCount = frameCount;
	file->channels = decoderConfig.channels;
	file->sampleRate = decoderConfig.sampleRate;
	m_filesByName[file->name] = file;
	m_files.insert(file);
	*pOutHandle = file;
	Log("CreateSoundEffectFile %s: %llu frames, %u Hz, %u channels", szFileName, (unsigned long long)frameCount, file->sampleRate, file->channels);
	return SOUND_ERROR_NOERROR;
}

void _stdcall CSoundLib::ReleaseSoundEffectFile(SOUND_FILE_HANDLE hFile)
{
	CSoundFile* const file = static_cast<CSoundFile*>(hFile);
	if (m_files.count(file))
		ReleaseFile(file);
}

void CSoundLib::ReleaseFile(CSoundFile* file)
{
	if (--file->refCount)
		return;
	m_filesByName.erase(file->name);
	m_files.erase(file);
	ma_free(file->frames, NULL);
	delete file;
}

SOUND_ERROR_CODE _stdcall CSoundLib::CreateSoundEffect(ISoundEffect** ppSoundEffect, SOUND_FILE_HANDLE hSound)
{
	if (!ppSoundEffect)
		return SOUND_ERROR_INVALID_ARGUMENT;
	*ppSoundEffect = 0;
	CSoundFile* const file = static_cast<CSoundFile*>(hSound);
	if (!m_files.count(file))
		return SOUND_ERROR_INVALID_ARGUMENT;
	if (m_effects.size() >= m_maxEffects)
	{
		Log("CreateSoundEffect %s: already %lu sound effects", file->name.c_str(), (unsigned long)m_maxEffects);
		return SOUND_ERROR_OUT_OF_MAX_EFFECT_COUNT;
	}
	CSoundEffect* const effect = new CSoundEffect(this, file);
	m_effects.insert(effect);
	*ppSoundEffect = effect;
	return SOUND_ERROR_NOERROR;
}

CVoice* CSoundLib::AllocVoice(CSoundFile* file)
{
	if (m_voices >= m_maxVoices)
	{
		Log("play %s: no voice free (%lu playing)", file->name.c_str(), (unsigned long)m_voices);
		return 0;
	}
	CVoice* const voice = new CVoice;
	ma_audio_buffer_ref_init(ma_format_s16, file->channels, file->frames, file->frameCount, &voice->buffer);
	voice->buffer.sampleRate = file->sampleRate;
	const ma_result result = ma_sound_init_from_data_source(&m_engine, &voice->buffer, MA_SOUND_FLAG_NO_SPATIALIZATION, NULL, &voice->sound);
	if (result != MA_SUCCESS)
	{
		Log("play %s: %s", file->name.c_str(), ma_result_description(result));
		ma_audio_buffer_ref_uninit(&voice->buffer);
		delete voice;
		return 0;
	}
	++m_voices;
	return voice;
}

void CSoundLib::FreeVoice(CVoice* voice)
{
	ma_sound_uninit(&voice->sound);
	ma_audio_buffer_ref_uninit(&voice->buffer);
	delete voice;
	--m_voices;
}

void CSoundLib::DeletingEffect(CSoundEffect* effect)
{
	m_effects.erase(effect);
}

DWORD _stdcall CSoundLib::ReleaseAllSoundEffect(void)
{
	const std::vector<CSoundEffect*> effects(m_effects.begin(), m_effects.end());
	for (size_t i = 0; i < effects.size(); ++i)
		while (effects[i]->Release()) {}
	return DWORD(effects.size());
}

DWORD _stdcall CSoundLib::ReleaseAllSoundFile(void)
{
	const std::vector<CSoundFile*> files(m_files.begin(), m_files.end());
	for (size_t i = 0; i < files.size(); ++i)
	{
		files[i]->refCount = 1;
		ReleaseFile(files[i]);
	}
	return DWORD(files.size());
}

void _stdcall CSoundLib::Delete()
{
	if (m_started)
	{
		StopBGM();
		const DWORD effects = ReleaseAllSoundEffect();
		const DWORD files = ReleaseAllSoundFile();
		Log("Delete: %lu sound effects and %lu files were left", (unsigned long)effects, (unsigned long)files);
		StopEngine();
		m_started = false;
	}
	if (m_log)
		fclose(m_log);
	delete this;
}

void _stdcall CSoundLib::GetErrorString(char** pszErrorString, SOUND_ERROR_CODE code)
{
	const size_t count = sizeof(kErrorStrings) / sizeof(kErrorStrings[0]);
	*pszErrorString = const_cast<char*>(size_t(code) < count ? kErrorStrings[code] : "SOUND_ERROR_UNKNOWN");
}

void _stdcall CSoundLib::SetMaxVoiceCount(DWORD dwMaxVoice)
{
	m_maxVoices = dwMaxVoice > kVoicePoolSize ? kVoicePoolSize : dwMaxVoice;
}

//////////////////////////////////////////////////////////////////////////////////////////////////
// CSoundEffect

CSoundEffect::CSoundEffect(CSoundLib* lib, CSoundFile* file)
	: m_lib(lib), m_file(file), m_voice(0), m_refCount(1), m_volume(1.0f), m_minDistance(10.0f),
	  m_maxDistance(100.0f), m_loop(FALSE)
{
	++file->refCount;
	m_position.x = m_position.y = m_position.z = 0.0f;
}

// Plays the sound from the start, on a voice of its own: a new one each time, so a sound played
// again while it plays starts over.
void _stdcall CSoundEffect::Play(BOOL bLoop)
{
	if (m_voice)
	{
		m_lib->FreeVoice(m_voice);
		m_voice = 0;
	}
	m_voice = m_lib->AllocVoice(m_file);
	if (!m_voice)
		return;
	m_loop = bLoop;
	ma_sound_set_looping(&m_voice->sound, bLoop ? MA_TRUE : MA_FALSE);
	Apply();
	ma_sound_start(&m_voice->sound);
	if (m_lib->Logging())
		m_lib->Log("play %s%s", m_file->name.c_str(), bLoop ? ", looped" : "");
}

void _stdcall CSoundEffect::Stop(void)
{
	if (!m_voice)
		return;
	// Where the sound was last, and how loud, now that the client has set its position and volume.
	if (m_lib->Logging())
		m_lib->Log("stop %s%s: volume %.2f at (%.0f, %.0f, %.0f), distances %.0f to %.0f: gain %.2f, pan %.2f", m_file->name.c_str(),
			ma_sound_at_end(&m_voice->sound) ? " (had ended)" : "", m_volume, m_position.x, m_position.y, m_position.z, m_minDistance,
			m_maxDistance, ma_sound_get_volume(&m_voice->sound), ma_sound_get_pan(&m_voice->sound));
	m_lib->FreeVoice(m_voice);
	m_voice = 0;
}

BOOL _stdcall CSoundEffect::IsAlive(void)
{
	return m_voice && ma_sound_is_playing(&m_voice->sound) && !ma_sound_at_end(&m_voice->sound);
}

void _stdcall CSoundEffect::SetMaxMinDistance(float fMaxDist, float fMinDist)
{
	m_maxDistance = fMaxDist;
	m_minDistance = fMinDist;
	Apply();
}

void _stdcall CSoundEffect::SetPosition(VECTOR3* pPosition)
{
	if (!pPosition)
		return;
	m_lib->ToListenerSpace(&m_position, pPosition);
	Apply();
}

void _stdcall CSoundEffect::SetRelativePosition(VECTOR3* pPosition)
{
	if (!pPosition)
		return;
	m_position = *pPosition;
	Apply();
}

void _stdcall CSoundEffect::SetVolume(float fVolume)
{
	m_volume = Clamp01(fVolume);
	Apply();
}

void CSoundEffect::Apply()
{
	if (!m_voice)
		return;
	const float distance = SoundDistance(m_position.x, m_position.y, m_position.z);
	ma_sound_set_volume(&m_voice->sound, m_volume * SoundDistanceGain(distance, m_minDistance, m_maxDistance));
	ma_sound_set_pan(&m_voice->sound, SoundPan(m_position.x, m_position.y, m_position.z, m_minDistance));
}

DWORD _stdcall CSoundEffect::Release()
{
	if (--m_refCount)
		return m_refCount;
	Stop();
	m_lib->DeletingEffect(this);
	m_lib->ReleaseFile(m_file);
	delete this;
	return 0;
}

} // namespace

#ifdef _WIN32
BOOL APIENTRY DllMain(HANDLE, DWORD, LPVOID)
{
	return TRUE;
}
#endif

SOUNDLIB_API BOOL CreateSoundLib(IMilesSoundLib** ppISoundLib)
{
	*ppISoundLib = new CSoundLib;
	return TRUE;
}
