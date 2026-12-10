#include "audio/sound.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <stdio.h>

// FUNCTION: ALIEN 0x41d050
int SOUND::DisableSound()
{
	int result = m_disabled;
	if (!result) {
		ReleaseDS();
	}
	return result;
}

// FUNCTION: ALIEN 0x41d0a0
int SOUND::DisableMusic()
{
	delete m_music;
	m_music = 0;
	m_fade = 0;
	return 0;
}

// FUNCTION: ALIEN 0x41db80
int SOUND::PauseMusic()
{
	if (m_music) {
		m_music->Pause();
	}
	return 0;
}

// FUNCTION: ALIEN 0x41dbd0
int SOUND::ResumeMusic()
{
	if (m_music) {
		m_music->Resume();
	}
	return 0;
}

// FUNCTION: ALIEN 0x41dc70
int SOUND::StopMusic()
{
	if (m_music) {
		m_music->Stop();
	}
	m_musicName = empty_str;
	m_loop = 0;
	return 0;
}

void SOUND::PlaySpeech(STRING p_file)
{
	if (!p_file.Length())
		return;
	StopSpeech();
	if (m_disabled || !m_speechVolume)
		return;

	const char* ext = std::strrchr(p_file.m_str, '.');
	auto* sample = ext && SDL_strcasecmp(ext, ".ogg") == 0 ? CreateOggSample(&p_file) : CreateWavSample(&p_file);
	if (!sample)
		return;
	m_speech.SetSample(-1, sample);
	m_speech.m_volume = (m_speechVolume - 100) * 32;
	m_speech.m_unk0x08 = m_speech.m_running = 1;
}

void SOUND::StopSpeech()
{
	m_speech.Release();
}

void SOUND::VolumeSpeech(int p_volume)
{
	m_speechVolume = std::clamp(p_volume, 0, 100);
	if (!m_speechVolume)
		StopSpeech();
	m_speech.m_volume = (m_speechVolume - 100) * 32;
}
