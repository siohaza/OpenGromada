#ifndef MUSIC_SAMPLE_H
#define MUSIC_SAMPLE_H

#include "audio/music.h"

class SOUND_SAMPLE;

class MUSIC_SAMPLE : public MUSIC {
public:
	MUSIC_SAMPLE(const STRING& p_name, SOUND_SAMPLE* p_sample);
	~MUSIC_SAMPLE();

	int IsPlaying();
	void Tact();
	void Pause();
	void Resume();
	void Stop();
	void Play();
	void SetVolume(int p_volume);
	void Mix(float* p_out, int p_frames);

private:
	SOUND_SAMPLE* m_sample;
	double m_pos;
	int m_running;
	int m_volume;
};

#endif
