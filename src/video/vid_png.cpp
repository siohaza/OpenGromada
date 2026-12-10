#include "video/vid_hardware.h"

#include "gfx/gfxdefs.h"
#include "gfx/texture.h"
#include "platform/ini.h"
#include "platform/paths.h"

#include <SDL3/SDL.h>
#ifdef OPENGROMADA_HAVE_SDL3_IMAGE
#include <SDL3_image/SDL_image.h>
#endif
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace
{

using PNG_FILE = std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)>;
using PNG_SURFACE = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

PNG_FILE OpenPNG(std::string& p_path)
{
	if (Platform_IsAbsolutePath(p_path.c_str())) {
		p_path = Platform_ResolvePath(p_path.c_str());
		return {SDL_IOFromFile(p_path.c_str(), "rb"), SDL_CloseIO};
	}
	const std::string relative = p_path;
	const std::string installed = Platform_BasePath() + relative;
	p_path = Platform_ResolvePath(installed.c_str());
	SDL_IOStream* file = SDL_IOFromFile(p_path.c_str(), "rb");
	if (!file) {
		const std::string user = Platform_PrefPath() + relative;
		p_path = Platform_ResolvePath(user.c_str());
		file = SDL_IOFromFile(p_path.c_str(), "rb");
	}
	return {file, SDL_CloseIO};
}

std::string PNGFrameName(std::string p_name, int p_index)
{
	const char number[] = {char('0' + p_index / 10), char('0' + p_index % 10)};
	for (size_t pos = p_name.find("00."); pos != std::string::npos; pos = p_name.find("00.", pos + 3)) {
		p_name.replace(pos, 2, number, sizeof(number));
	}
	return p_name;
}

bool ReadPNGSize(SDL_IOStream* p_input, Uint32& p_width, Uint32& p_height)
{
	constexpr Uint8 signature[] = {137, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
	Uint8 header[sizeof(signature)];
	return SDL_ReadIO(p_input, header, sizeof(header)) == sizeof(header) &&
		   std::memcmp(header, signature, sizeof(header)) == 0 && SDL_ReadU32BE(p_input, &p_width) &&
		   SDL_ReadU32BE(p_input, &p_height) && p_width > 0 && p_width <= Uint32(g_textureMaxWidth) && p_height > 0 &&
		   p_height <= Uint32(g_textureMaxHeight) && SDL_SeekIO(p_input, 0, SDL_IO_SEEK_SET) == 0;
}

int ReadGlyphWidth(const INI_FILE& p_ini, unsigned char p_glyph, int p_cellWidth)
{
	char key[4];
	std::snprintf(key, sizeof(key), "%03u", (unsigned) p_glyph);
	const char* value = p_ini.Get("width", key);
	const long long delta = value ? std::strtoll(value, nullptr, 10) : 0;
	return p_cellWidth + (int) std::clamp(delta, -1LL * p_cellWidth, (long long) g_textureMaxWidth - p_cellWidth);
}

}

int VID_HARDWARE::GlyphWidth(unsigned char p_glyph) const
{
	return m_hasGlyphWidths ? m_unk0x484[p_glyph].m_glyphAdvance : 0;
}

bool VID_HARDWARE::LoadImageFile(const char* p_name)
{
#ifdef OPENGROMADA_HAVE_SDL3_IMAGE
	if (m_unk0x488)
		return SDL_SetError("image loading requires a new VID");
	const std::string absolute = std::string(Platform_BasePath()) + p_name;
	const char* resolved = Platform_ResolvePath(absolute.c_str());
	SDL_Surface* decoded = IMG_Load(resolved);
	if (!decoded)
		return false;
	SDL_Surface* argb = SDL_ConvertSurface(decoded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(decoded);
	if (!argb)
		return false;
	const int width = argb->w;
	const int height = argb->h;
	auto texture = std::make_unique<TEXTURE>(width, height, D3DFMT_A8R8G8B8, 0);
	if (!texture->m_data) {
		SDL_DestroySurface(argb);
		return SDL_SetError("Cannot allocate image texture");
	}
	for (int y = 0; y < height; ++y) {
		std::memcpy(
			static_cast<Uint8*>(texture->m_data) + size_t(y) * texture->m_pitch,
			static_cast<const Uint8*>(argb->pixels) + size_t(y) * argb->pitch,
			size_t(width) * 4
		);
	}
	SDL_DestroySurface(argb);
	m_unk0x484 = static_cast<VID_TEXCOOR*>(operator new(sizeof(VID_TEXCOOR), std::nothrow));
	m_unk0x48c = static_cast<TEXTURE**>(operator new(sizeof(TEXTURE*), std::nothrow));
	if (!m_unk0x484 || !m_unk0x48c) {
		operator delete(m_unk0x484);
		operator delete(m_unk0x48c);
		return SDL_SetError("Cannot allocate image frame tables");
	}
	m_unk0x484[0] = {{0}, 0, 0, 0, width, height, 0, 0, 0};
	m_unk0x48c[0] = texture.release();
	m_unk0x488 = 1;
	m_pixelFlag16 = 0x20 | 2 | 1;
	m_defaultAniPeriod = 60000;
	m_dotFrameCount = 1;
	m_unk0x2f6 = (short) width;
	m_messageLineHeight = (short) height;
	m_pngFrames = false;
	return true;
#else
	(void) p_name;
	return false;
#endif
}

bool VID_HARDWARE::LoadPNG(const char* p_name, int p_frameCount, bool p_font)
{
	if (m_unk0x488)
		return SDL_SetError("PNG loading requires a new VID");
	const std::string name(p_name);
	const int frames = !p_font && name.find("00.") != std::string::npos ? std::clamp(p_frameCount, 1, 100) : 1;
	constexpr size_t maxTextureBytes = 256 * 1024 * 1024;
	size_t allocated = 0;
	std::vector<std::unique_ptr<TEXTURE>> textures;
	std::string fontIniPath;
	Uint32 width = 0, height = 0;
	for (int i = 0; i < frames; ++i) {
		std::string path = i ? PNGFrameName(name, i) : name;
		PNG_FILE input = OpenPNG(path);
		if (!input) {
			if (i)
				break;
			return false;
		}
		Uint32 frameWidth = 0, frameHeight = 0;
		if (!ReadPNGSize(input.get(), frameWidth, frameHeight)) {
			return SDL_SetError("Invalid PNG header or texture dimensions in '%s'", path.c_str());
		}
		if (i && (width != frameWidth || height != frameHeight)) {
			return SDL_SetError("PNG sequence frame '%s' has different dimensions", path.c_str());
		}
		width = frameWidth;
		height = frameHeight;
		if (p_font && (width % 16 || height % 16)) {
			return SDL_SetError("PNG font dimensions must fit a 16 by 16 glyph grid");
		}
		if (p_font)
			fontIniPath = path.substr(0, path.size() - 4) + ".ini";
		const size_t frameBytes = size_t(width) * height * 4;
		if (frameBytes > maxTextureBytes - allocated) {
			return SDL_SetError("PNG sequence exceeds texture storage limit");
		}
		PNG_SURFACE decoded(SDL_LoadPNG_IO(input.get(), false), SDL_DestroySurface);
		if (!decoded)
			return false;
		PNG_SURFACE argb(SDL_ConvertSurface(decoded.get(), SDL_PIXELFORMAT_ARGB8888), SDL_DestroySurface);
		if (!argb)
			return false;
		auto texture = std::make_unique<TEXTURE>((int) width, (int) height, D3DFMT_A8R8G8B8, 0);
		if (!texture->m_data)
			return SDL_SetError("Cannot allocate PNG texture");
		for (int y = 0; y < argb->h; ++y) {
			std::memcpy(
				static_cast<Uint8*>(texture->m_data) + size_t(y) * texture->m_pitch,
				static_cast<const Uint8*>(argb->pixels) + size_t(y) * argb->pitch,
				size_t(width) * 4
			);
		}
		textures.push_back(std::move(texture));
		allocated += frameBytes;
	}

	const int count = p_font ? 256 : (int) textures.size();
	const int cellWidth = p_font ? width / 16 : width;
	const int cellHeight = p_font ? height / 16 : height;
	m_unk0x484 = static_cast<VID_TEXCOOR*>(operator new(sizeof(VID_TEXCOOR) * count, std::nothrow));
	if (!m_unk0x484)
		return SDL_SetError("Cannot allocate PNG frame coordinates");
	m_unk0x48c = static_cast<TEXTURE**>(operator new(sizeof(TEXTURE*) * textures.size(), std::nothrow));
	if (!m_unk0x48c) {
		operator delete(m_unk0x484);
		m_unk0x484 = nullptr;
		return SDL_SetError("Cannot allocate PNG texture table");
	}
	INI_FILE widths;
	m_hasGlyphWidths = p_font && widths.Load(fontIniPath.c_str()) && widths.KeyAt("width", 0);
	for (int i = 0; i < count; ++i) {
		const int advance = m_hasGlyphWidths ? ReadGlyphWidth(widths, i, cellWidth) : cellWidth;
		m_unk0x484[i] = {
			{0},
			p_font ? 0 : i,
			p_font ? (i % 16) * cellWidth : 0,
			p_font ? (i / 16) * cellHeight : 0,
			std::min(cellWidth, advance),
			cellHeight,
			0,
			0,
			0
		};
		if (m_hasGlyphWidths)
			m_unk0x484[i].m_glyphAdvance = advance;
	}
	m_unk0x488 = (unsigned short) textures.size();
	for (int i = 0; i < m_unk0x488; ++i) {
		m_unk0x48c[i] = textures[i].release();
	}
	m_pixelFlag16 = 0x20 | 2 | 1;
	m_defaultAniPeriod = 60000;
	m_dotFrameCount = (short) count;
	m_unk0x2f6 = (short) cellWidth;
	m_messageLineHeight = (short) cellHeight;
	m_pngFrames = true;
	return true;
}
