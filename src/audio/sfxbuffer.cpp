#include "audio/sfxbuffer.h"

#include "audio/sfx.h"
#include "audio/sound.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"

// FUNCTION: ALIEN 0x41e4e0
SFXBUFFER::~SFXBUFFER()
{
	if (m_sample) {
		m_sample->Release();
		m_sample = 0;
	}
}

// FUNCTION: ALIEN 0x41e530
void SFXBUFFER::Release()
{
	if (m_mixTrack) {
		MixerStopSample(m_mixTrack);
		m_mixTrack = nullptr;
	}
	if (m_sample) {
		m_sample->Release();
		m_sample = 0;
	}
	m_unk0x08 = 0;
	m_unk0x18 = 0;
	m_unk0x0c = -1;
	m_pos = 0;
	m_running = 0;
	m_loop = 0;
}

// FUNCTION: ALIEN 0x41e560
int SFXBUFFER::Play(int p_pan, int p_volume)
{
	int result = m_unk0x0c;
	if (result >= 0 && m_sample) {
		m_volume = p_volume;
		m_pan = p_pan;
		if (!m_unk0x08) {
			SFX* sfx = Sound->m_sfx;
			int id = m_unk0x0c;
			m_loop = 0;
			if (sfx && id >= 0 && id <= Sound->m_noSfx && sfx[id].m_samples[0]) {
				m_loop = Sound->IsLooped(id);
			}
			m_running = 1;
		}
		const bool restart = !m_unk0x08 || !m_mixTrack || !MixerSamplePlaying(m_mixTrack);
		m_unk0x08 = 1;
		m_unk0x18 = CurrentTime;
		if (restart) {
			if (m_mixTrack)
				MixerStopSample(m_mixTrack);
			m_mixTrack = MixerPlaySample(m_sample, m_pan, p_volume, m_loop);
		}
		else {
			MixerUpdateSample(m_mixTrack, m_pan, p_volume);
		}
	}
	return result;
}

// FUNCTION: ALIEN 0x41e650
int SFXBUFFER::Resume()
{
	int result = m_unk0x0c;
	if (result >= 0 && m_sample && m_unk0x08) {
		m_running = 1;
	}
	return result;
}

// FUNCTION: ALIEN 0x41e6e0
int SFXBUFFER::IsPlaying()
{
	if (m_unk0x0c < 0) {
		return 0;
	}
	if (!m_sample || !m_unk0x08) {
		return 0;
	}
	if (m_mixTrack) {
		if (!MixerSamplePlaying(m_mixTrack)) {
			MixerStopSample(m_mixTrack);
			m_mixTrack = nullptr;
			m_unk0x08 = 0;
			m_running = 0;
		}
		return m_unk0x08;
	}

	if (Sound->IsLooped(m_unk0x0c) && CurrentTime - m_unk0x18 > GameDesc->SfxLoopTimeoutMs()) {
		m_unk0x08 = 0;
		m_running = 0;
	}
	return m_unk0x08;
}

// FUNCTION: ALIEN 0x41e780
void SFXBUFFER::SetSample(int p_id, SOUND_SAMPLE* p_sample)
{
	if (m_mixTrack) {
		MixerStopSample(m_mixTrack);
		m_mixTrack = nullptr;
	}
	m_unk0x0c = p_id;
	if (m_sample) {
		m_sample->Release();
	}
	m_sample = p_sample;
	m_unk0x08 = 0;
	m_unk0x18 = 0;
	m_pos = 0;
	m_running = 0;
	m_loop = 0;
}

void SFXBUFFER::Mix(float* p_out, int p_frames)
{
	(void) p_out;
	(void) p_frames;
}
