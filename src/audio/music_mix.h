#ifndef MUSIC_MIX_H
#define MUSIC_MIX_H

#include "audio/music.h"

struct MIX_Audio;
struct MIX_Track;

class MUSIC_MIX : public MUSIC {
public:
	MUSIC_MIX(const STRING& p_name, MIX_Audio* p_audio);
	~MUSIC_MIX();

	int IsPlaying();
	void Tact();
	void Pause();
	void Resume();
	void Stop();
	void Play();
	void SetVolume(int p_volume);
	void Mix(float* p_out, int p_frames);

private:
	MIX_Audio* m_audio;
	MIX_Track* m_track;
	int m_volume;
};

MIX_Audio* MixerLoadMusicAudio(const char* p_name);

#endif
