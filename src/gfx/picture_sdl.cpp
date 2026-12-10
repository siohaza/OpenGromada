#include "gfx/picture_sdl.h"

#include "platform/paths.h"
#include "util/myerror.h"

#include <SDL3/SDL.h>
#ifdef OPENGROMADA_HAVE_SDL3_IMAGE
#include <SDL3_image/SDL_image.h>
#endif

#include <cstring>
#include <string>

int PICTURE_SDL::Load(const STRING& p_name)
{
#ifdef OPENGROMADA_HAVE_SDL3_IMAGE
	if (PICTURE_BASE::Load(p_name)) {
		return 1;
	}
	if (m_file) {
		std::fclose(m_file);
		m_file = nullptr;
	}
	const std::string absolute = std::string(Platform_BasePath()) + p_name.m_str;
	const char* resolved = Platform_ResolvePath(absolute.c_str());
	SDL_Surface* decoded = IMG_Load(resolved);
	if (!decoded) {
		MYERROR::Error(::Error, "PICTURE '%s'", 7, SDL_GetError(), 0, m_name.m_str);
		return 1;
	}
	SDL_Surface* argb = SDL_ConvertSurface(decoded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(decoded);
	if (!argb) {
		return 1;
	}
	SetSize(argb->w, argb->h, 4);
	if (!m_pixels) {
		SDL_DestroySurface(argb);
		return 1;
	}
	for (int y = 0; y < m_height; ++y) {
		std::memcpy(
			m_pixels + size_t(y) * size_t(m_width) * 4,
			static_cast<const unsigned char*>(argb->pixels) + size_t(y) * argb->pitch,
			size_t(m_width) * 4
		);
	}
	SDL_DestroySurface(argb);
	for (size_t i = 0; i < size_t(m_width) * size_t(m_height); ++i) {
		unsigned char* pixel = m_pixels + i * 4;
		if (pixel[3] == 0) {
			pixel[0] = pixel[1] = pixel[2] = 0;
		}
	}
	m_noFrames = 1;
	m_frame = 0;
	return 0;
#else
	return PICTURE_BASE::Load(p_name);
#endif
}

int PICTURE_SDL::Rewind()
{
	m_frame = 0;
	return 0;
}

int PICTURE_SDL::NextFrame()
{
	return 0;
}
