#include "audio/music_sample.h"

#include "audio/mixer.h"

MUSIC_SAMPLE::MUSIC_SAMPLE(const STRING& p_name, SOUND_SAMPLE* p_sample)
	: MUSIC(p_name), m_sample(p_sample), m_pos(0), m_running(0), m_volume(0)
{
	if (m_sample) {
		m_sample->AddRef();
	}
}

MUSIC_SAMPLE::~MUSIC_SAMPLE()
{
	if (m_sample) {
		m_sample->Release();
		m_sample = nullptr;
	}
}

int MUSIC_SAMPLE::IsPlaying()
{
	return m_running;
}

void MUSIC_SAMPLE::Tact()
{
}

void MUSIC_SAMPLE::Pause()
{
	m_running = 0;
}

void MUSIC_SAMPLE::Resume()
{
	if (m_sample) {
		m_running = 1;
	}
}

void MUSIC_SAMPLE::Stop()
{
	m_running = 0;
}

void MUSIC_SAMPLE::Play()
{
	if (!m_sample)
		return;
	m_pos = 0;
	m_running = 1;
}

void MUSIC_SAMPLE::SetVolume(int p_volume)
{
	m_volume = p_volume;
}

void MUSIC_SAMPLE::Mix(float* p_out, int p_frames)
{
	if (!m_running || !m_sample)
		return;
	const float gain = Mixer_Gain(m_volume);
	m_sample->Mix(p_out, p_frames, &m_pos, 1, gain, gain);
}
