#ifndef PICTURE_SDL_H
#define PICTURE_SDL_H

#include "gfx/picture_base.h"

class PICTURE_SDL : public PICTURE_BASE {
public:
	int Load(const STRING& p_name) override;
	int Rewind() override;
	int NextFrame() override;
};

#endif
