#include "audio/music_mix.h"

#include "audio/mixer.h"

#include <SDL3_mixer/SDL_mixer.h>

MUSIC_MIX::MUSIC_MIX(const STRING& p_name, MIX_Audio* p_audio)
	: MUSIC(p_name), m_audio(p_audio), m_track(nullptr), m_volume(0)
{
}

MUSIC_MIX::~MUSIC_MIX()
{
	if (m_track) {
		MIX_StopTrack(m_track, 0);
		MIX_DestroyTrack(m_track);
		m_track = nullptr;
	}
	if (m_audio) {
		MIX_DestroyAudio(m_audio);
		m_audio = nullptr;
	}
}

int MUSIC_MIX::IsPlaying()
{
	return m_track && MIX_TrackPlaying(m_track) ? 1 : 0;
}

void MUSIC_MIX::Tact()
{
}

void MUSIC_MIX::Pause()
{
	if (m_track)
		MIX_PauseTrack(m_track);
}

void MUSIC_MIX::Resume()
{
	if (m_track)
		MIX_ResumeTrack(m_track);
}

void MUSIC_MIX::Stop()
{
	if (m_track)
		MIX_StopTrack(m_track, 0);
}

void MUSIC_MIX::Play()
{
	if (!m_audio)
		return;
	if (!m_track)
		m_track = MIX_CreateTrack(MixerMixer());
	if (!m_track)
		return;
	MIX_SetTrackAudio(m_track, m_audio);
	MIX_SetTrackLoops(m_track, -1);
	MIX_SetTrackGain(m_track, Mixer_Gain(m_volume));
	MIX_PlayTrack(m_track, 0);
}

void MUSIC_MIX::SetVolume(int p_volume)
{
	m_volume = p_volume;
	if (m_track)
		MIX_SetTrackGain(m_track, Mixer_Gain(m_volume));
}

void MUSIC_MIX::Mix(float* p_out, int p_frames)
{
	(void) p_out;
	(void) p_frames;
}
