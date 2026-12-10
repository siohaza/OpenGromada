#include "game/gromada_ai.h"
#include "game/gromada_scene.h"

#include "audio/sound.h"

#include "game/game_descriptor.h"
#include "game/settings.h"
#include "game/const.h"
#include "game/map_steam.h"
#include "game/player.h"
#include "world/hash_map.h"
#include "gfx/graph.h"
#include "sprite/sprite.h"
#include "video/vid_exdata.h"
#include "gfx/texture.h"
#include "logic/logic.h"
#include "logic/logicstack.h"
#include "platform/paths.h"
#include "platform/render.h"
#include "util/resource.h"
#include "util/string.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

void SetLogicInt(LOGIC& p_logic, const char* p_name, int p_value);

constexpr uint8_t RecordVid = 0x21;

struct Record {
	uint8_t type = 0;
	std::vector<uint8_t> payload;
};

struct VidUnit {
	std::string name;
	int spriteClass = 0;
	int spriteType = 0;
	int flags = 0;
	int directions = 0;
	int width = 0;
	int height = 0;
	int anim = 0;
	int frames = 0;
	int dataSize = 0;
	int hotspotX = 0;
	int hotspotY = 0;
	std::array<uint8_t, 16> actionFrames{};
	size_t blob = 0;
	bool valid = false;
};

struct Frame {
	uint32_t size = 0;
	size_t data = 0;
};

struct Image {
	int width = 0;
	int height = 0;
	int offsetX = 0;
	int offsetY = 0;
	std::vector<uint32_t> pixels;
};

class GROMADA_MAP_VID : public VID {
public:
	int m_mode = 0;
	int m_canvasWidth = 1;
	int m_canvasHeight = 1;
	struct LensRow {
		int center = 0;
		std::vector<uint8_t> deltas;
		uint8_t step = 0;
	};
	struct LensMap {
		int startY = 0;
		std::vector<LensRow> rows;
		bool valid = false;
	} m_lens;
	struct FrameTexture {
		TEXTURE* texture = nullptr;
		int width = 0;
		int height = 0;
		int offsetX = 0;
		int offsetY = 0;
	};

	GROMADA_MAP_VID(
		int p_idx,
		const std::vector<Image>& p_images,
		int p_directions,
		int p_mode = 0,
		int p_canvasWidth = 0,
		int p_canvasHeight = 0,
		const uint8_t* p_lens = nullptr,
		size_t p_lensSize = 0
	)
	{
		m_idx = p_idx;
		m_mode = p_mode;
		m_canvasWidth = p_canvasWidth;
		m_canvasHeight = p_canvasHeight;
		if (m_mode == 7 && p_lens && p_lensSize >= 6) {
			m_lens.startY = int16_t(p_lens[2] | (p_lens[3] << 8));
			const int rows = int16_t(p_lens[4] | (p_lens[5] << 8));
			size_t pos = 6;
			for (int row = 0; row < rows && pos + 4 <= p_lensSize; ++row) {
				LensRow entry;
				entry.center = int16_t(p_lens[pos] | (p_lens[pos + 1] << 8));
				const int count = int(p_lens[pos + 2] | (p_lens[pos + 3] << 8));
				pos += 4;
				if (count < 0 || pos + size_t(count) + 1 > p_lensSize)
					break;
				entry.deltas.assign(p_lens + pos, p_lens + pos + count);
				pos += size_t(count);
				entry.step = p_lens[pos++];
				m_lens.rows.push_back(std::move(entry));
			}
			m_lens.valid = !m_lens.rows.empty();
		}
		m_dotFrameCount = 1;
		m_noDir = p_directions > 0 ? p_directions : 1;
		m_layer = 1;
		m_flag = 0x40;
		m_defaultMaxHp = 100;
		for (int army = 0; army < 8; ++army)
			m_maxHp[army] = 100;
		m_exData = static_cast<VID_EXDATA*>(std::calloc(1, sizeof(VID_EXDATA)));
		SetName("gromada-map-vid");

		m_frames.resize(p_images.size());
		for (size_t index = 0; index < p_images.size(); ++index) {
			const Image& image = p_images[index];
			if (image.width <= 0 || image.height <= 0 || image.pixels.empty())
				continue;
			m_frames[index].texture = Upload(image);
			m_frames[index].width = image.width;
			m_frames[index].height = image.height;
			m_frames[index].offsetX = image.offsetX;
			m_frames[index].offsetY = image.offsetY;
		}
		for (const FrameTexture& frame : m_frames) {
			if (!frame.texture)
				continue;
			m_width = frame.width;
			m_height = frame.height;
			break;
		}
		if (m_width <= 0 || m_height <= 0) {
			m_width = 1;
			m_height = 1;
		}
		m_footprintWidth = float(m_width);
		m_footprintHeight = float(m_height);
		m_unk0x384 = m_footprintWidth * 0.5f;
		m_unk0x388 = m_footprintHeight * 0.5f;
		m_unk0x18 = 1;
		m_unk0x2f6 = short(m_width);
		m_messageLineHeight = short(m_height);
		m_unk0x24 = 1.0f;
	}

	~GROMADA_MAP_VID()
	{
		for (FrameTexture& frame : m_frames)
			delete frame.texture;
	}

	int Draw(SPRITE* p_sprite) override
	{
		if (!p_sprite || !Map || m_frames.empty())
			return 0;
		const int count = int(m_frames.size());
		int frame = p_sprite->m_noCadr;
		if (frame < 0)
			frame = 0;
		frame %= count;
		const FrameTexture* chosen = nullptr;
		for (int offset = 0; offset < count; ++offset) {
			const FrameTexture& candidate = m_frames[size_t((frame + offset) % count)];
			if (candidate.texture) {
				chosen = &candidate;
				break;
			}
		}
		if (!chosen)
			return 0;
		const int canvasWidth = m_canvasWidth > 0 ? m_canvasWidth : chosen->width;
		const int canvasHeight = m_canvasHeight > 0 ? m_canvasHeight : chosen->height;
		const int left = int(p_sprite->m_x - Map->m_shiftX) - canvasWidth / 2 + chosen->offsetX;
		const int top = int(p_sprite->m_y - p_sprite->m_z - Map->m_shiftY) - canvasHeight / 2 + chosen->offsetY;
		RECT dst{left, top, left + chosen->width, top + chosen->height};
		RECT src{0, 0, chosen->width, chosen->height};
		ApplyBlend();
		const GAMMA gamma(GAMMA::RAW_COPY, 0, 0x00100000);
		chosen->texture->Draw(&dst, &src, &gamma);
		return 0;
	}

	void DrawScreen(int p_frame, int p_x, int p_y, float p_scale)
	{
		if (m_mode == 7) {
			ApplyLens(p_x, p_y);
			return;
		}
		if (m_frames.empty())
			return;
		const int count = int(m_frames.size());
		int frame = p_frame;
		if (frame < 0)
			frame = 0;
		frame %= count;
		const FrameTexture* chosen = nullptr;
		for (int offset = 0; offset < count; ++offset) {
			const FrameTexture& candidate = m_frames[size_t((frame + offset) % count)];
			if (candidate.texture) {
				chosen = &candidate;
				break;
			}
		}
		if (!chosen)
			return;
		const int w = int(float(chosen->width) * p_scale);
		const int h = int(float(chosen->height) * p_scale);
		int left = p_x - w / 2;
		int top = p_y - h / 2;
		if (m_idx == 26) {
			left = p_x - int(640.0f * p_scale) / 2 + int(float(chosen->offsetX) * p_scale);
			top = p_y - int(480.0f * p_scale) / 2 + int(float(chosen->offsetY) * p_scale);
		}
		RECT dst{left, top, left + w, top + h};
		RECT src{0, 0, chosen->width, chosen->height};
		ApplyBlend();
		const GAMMA gamma(GAMMA::RAW_COPY, 0, 0x00100000);
		chosen->texture->Draw(&dst, &src, &gamma);
	}

	void ApplyLens(int p_x, int p_y)
	{
		if (!m_lens.valid || !Graph)
			return;
		auto* core = (GRAPH_CORE*) Graph;
		if (!core->m_color || core->m_pitch <= 0)
			return;
		uint32_t* framebuffer = (uint32_t*) core->m_color;
		const int width = int(core->m_width);
		const int height = int(core->m_height);
		const int pitch = core->m_pitch;
		if (width <= 0 || height <= 0)
			return;
		const int baseX = p_x - 320;
		int sourceY = m_lens.startY;
		std::vector<uint32_t> scanline;
		for (size_t index = 0; index < m_lens.rows.size(); ++index) {
			const LensRow& row = m_lens.rows[index];
			const int destY = m_lens.startY + int(index);
			const int sampleY = std::clamp(sourceY, 0, height - 1);
			sourceY += row.step;
			if (destY < 0 || destY >= height)
				continue;
			const int count = int(row.deltas.size());
			if (!count)
				continue;
			scanline.resize(size_t(count) * 2);
			const int center = baseX + row.center;
			int offset = 0;
			for (int i = 0; i < count; ++i) {
				offset += row.deltas[size_t(i)];
				const int right = std::clamp(center + offset, 0, width - 1);
				const int left = std::clamp(center - offset, 0, width - 1);
				scanline[size_t(count + i)] = framebuffer[size_t(sampleY) * pitch + right];
				scanline[size_t(count - 1 - i)] = framebuffer[size_t(sampleY) * pitch + left];
			}
			int start = 0;
			int destX = center - count;
			if (destX < 0) {
				start = -destX;
				destX = 0;
			}
			for (int i = start; i < count * 2 && destX + (i - start) < width; ++i) {
				framebuffer[size_t(destY) * pitch + destX + (i - start)] = scanline[size_t(i)];
			}
		}
	}

	void ApplyBlend()
	{
		if (!Graph)
			return;
		auto* core = (GRAPH_CORE*) Graph;
		core->SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
		if (m_mode == 3 || m_mode == 4) {
			core->SetAlphaBlend(D3DBLEND_ONE, D3DBLEND_ONE);
		}
		else {
			core->SetAlphaBlend(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
		}
	}

	void DrawScreenAt(int p_frame, int p_x, int p_y, float p_scale)
	{
		if (m_frames.empty())
			return;
		const int count = int(m_frames.size());
		int frame = p_frame;
		if (frame < 0)
			frame = 0;
		frame %= count;
		const FrameTexture* chosen = nullptr;
		for (int offset = 0; offset < count; ++offset) {
			const FrameTexture& candidate = m_frames[size_t((frame + offset) % count)];
			if (candidate.texture) {
				chosen = &candidate;
				break;
			}
		}
		if (!chosen)
			return;
		const int w = int(float(chosen->width) * p_scale);
		const int h = int(float(chosen->height) * p_scale);
		ApplyBlend();
		RECT dst{p_x, p_y, p_x + w, p_y + h};
		RECT src{0, 0, chosen->width, chosen->height};
		const GAMMA gamma(GAMMA::RAW_COPY, 0, 0x00100000);
		chosen->texture->Draw(&dst, &src, &gamma);
	}

	const std::vector<FrameTexture>& Frames() const { return m_frames; }
	int FrameTextureCount() const { return int(m_frames.size()); }
	int ValidFrameTextureCount() const
	{
		int count = 0;
		for (const FrameTexture& frame : m_frames)
			count += frame.texture ? 1 : 0;
		return count;
	}

private:
	static TEXTURE* Upload(const Image& p_image)
	{
		auto* texture = new TEXTURE(p_image.width, p_image.height, D3DFMT_A8R8G8B8, 0);
		int pitch = 0;
		auto* bits = static_cast<uint32_t*>(texture->Lock(&pitch, nullptr));
		for (int y = 0; y < p_image.height; ++y) {
			memcpy(
				bits + size_t(y) * (pitch / 4),
				p_image.pixels.data() + size_t(y) * p_image.width,
				size_t(p_image.width) * sizeof(uint32_t)
			);
		}
		return texture;
	}

	std::vector<FrameTexture> m_frames;
	int m_width = 0;
	int m_height = 0;
};

struct SceneUnit {
	int id = 0;
	int vid = 0;
	int x = 0;
	int y = 0;
	int z = 0;
	int flags = 0;
	int dir = 0;
	int army = 0;
	int action = 0;
	int animFrame = 0;
	int hp = 100;
	int maxHp = 100;
	int fireCooldown = 0;
	int targetX = 0;
	int targetY = 0;
	bool moving = false;
	bool alive = true;
	bool enemy = false;
	bool menu = false;
	int behave = 0;
	int actionTimer = 0;
	std::vector<int> actionQueue;
	SPRITE* engineSprite = nullptr;
	std::vector<int> items;
	std::string commands;
};

template <typename T>
T Take(const std::vector<uint8_t>& p_data, size_t& p_pos)
{
	T value{};
	if (p_pos + sizeof(T) <= p_data.size())
		std::memcpy(&value, p_data.data() + p_pos, sizeof(T));
	p_pos += sizeof(T);
	return value;
}

bool ReadAll(const char* p_path, std::vector<uint8_t>& p_data)
{
	FILE* file = Platform_FOpen(p_path, "rb");
	if (!file)
		return false;
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	if (size <= 4) {
		std::fclose(file);
		return false;
	}
	p_data.resize(size_t(size));
	const bool ok = std::fread(p_data.data(), 1, p_data.size(), file) == p_data.size();
	std::fclose(file);
	return ok;
}

bool FileExists(const std::string& p_path)
{
	FILE* file = Platform_FOpen(p_path.c_str(), "rb");
	if (!file)
		return false;
	std::fclose(file);
	return true;
}

bool ParseArchive(const std::vector<uint8_t>& p_data, std::vector<Record>& p_records)
{
	size_t pos = 0;
	const uint32_t count = Take<uint32_t>(p_data, pos);
	for (uint32_t i = 0; i < count; ++i) {
		if (pos + 5 > p_data.size())
			return false;
		Record record;
		record.type = Take<uint8_t>(p_data, pos);
		const uint32_t size = Take<uint32_t>(p_data, pos);
		if (pos + size > p_data.size())
			return false;
		record.payload.assign(p_data.begin() + pos, p_data.begin() + pos + size);
		pos += size;
		p_records.push_back(std::move(record));
	}
	return pos == p_data.size();
}

bool ParseVids(const Record& p_record, std::vector<VidUnit>& p_units)
{
	size_t pos = 0;
	const uint32_t count = Take<uint32_t>(p_record.payload, pos);
	Take<uint16_t>(p_record.payload, pos);
	for (uint32_t i = 0; i < count; ++i) {
		VidUnit unit;
		char name[35] = {};
		if (pos + 34 > p_record.payload.size())
			return false;
		std::memcpy(name, p_record.payload.data() + pos, 34);
		unit.name = name;
		pos += 34;
		unit.spriteClass = Take<uint8_t>(p_record.payload, pos);
		unit.spriteType = Take<uint8_t>(p_record.payload, pos);
		unit.flags = Take<uint16_t>(p_record.payload, pos);
		unit.directions = Take<uint8_t>(p_record.payload, pos);
		unit.width = Take<int16_t>(p_record.payload, pos);
		unit.height = Take<int16_t>(p_record.payload, pos);
		Take<int16_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint16_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		Take<uint8_t>(p_record.payload, pos);
		for (int action = 0; action < 16; ++action) {
			unit.actionFrames[action] = Take<uint8_t>(p_record.payload, pos);
		}
		pos += 5 * 0x20;
		pos += 0x10;
		const int32_t marker = Take<int32_t>(p_record.payload, pos);
		if (marker >= 0) {
			unit.anim = Take<uint8_t>(p_record.payload, pos);
			Take<uint16_t>(p_record.payload, pos);
			unit.frames = Take<uint16_t>(p_record.payload, pos);
			unit.dataSize = static_cast<int>(Take<uint32_t>(p_record.payload, pos));
			unit.hotspotX = Take<uint16_t>(p_record.payload, pos);
			unit.hotspotY = Take<uint16_t>(p_record.payload, pos);
			unit.blob = pos;
			if (pos + unit.dataSize > p_record.payload.size())
				return false;
			pos += unit.dataSize;
			unit.valid = true;
		}
		p_units.push_back(std::move(unit));
	}
	return true;
}

bool FrameList(const Record& p_record, const VidUnit& p_unit, std::vector<Frame>& p_frames)
{
	if (!p_unit.valid || p_unit.dataSize < 768)
		return false;
	size_t pos = p_unit.blob + 768;
	const size_t end = p_unit.blob + p_unit.dataSize;
	for (int i = 0; i < p_unit.frames; ++i) {
		if (pos + 4 > end)
			return false;
		const uint32_t size = Take<uint32_t>(p_record.payload, pos);
		if (pos + size > end)
			return false;
		p_frames.push_back({size, pos});
		pos += size;
	}
	return true;
}

uint32_t Rgb565ToBgr(const uint8_t* p_pixel)
{
	const uint16_t value = uint16_t(p_pixel[0]) | (uint16_t(p_pixel[1]) << 8);
	const uint32_t r = (value >> 11) & 0x1f;
	const uint32_t g = (value >> 5) & 0x3f;
	const uint32_t b = value & 0x1f;
	return ((r << 3) | (r >> 2)) | (((g << 2) | (g >> 4)) << 8) | (((b << 3) | (b >> 2)) << 16);
}

uint32_t PaletteArgb(const uint8_t* p_palette, int p_index)
{
	const uint8_t* rgb = p_palette + size_t(p_index) * 3;
	return 0xff000000u | (uint32_t(rgb[0]) << 16) | (uint32_t(rgb[1]) << 8) | uint32_t(rgb[2]);
}

uint32_t BgrToArgb(uint32_t p_bgr)
{
	return 0xff000000u | ((p_bgr & 0xff) << 16) | (p_bgr & 0xff00) | ((p_bgr >> 16) & 0xff);
}

uint32_t Rgb565ToArgb(uint16_t p_value)
{
	const uint32_t r = (p_value >> 11) & 0x1f;
	const uint32_t g = (p_value >> 5) & 0x3f;
	const uint32_t b = p_value & 0x1f;
	return 0xff000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
}

bool DecodeFrameAt(
	const Record& p_record,
	const VidUnit& p_unit,
	const std::vector<Frame>& p_frames,
	int p_frameIndex,
	Image& p_out
)
{
	if (p_frameIndex < 0 || p_frameIndex >= int(p_frames.size()))
		return false;
	const Frame& frame = p_frames[p_frameIndex];
	if (frame.size < 2)
		return false;
	const uint8_t* palette = p_record.payload.data() + p_unit.blob;
	const int mode = p_unit.anim & 0x3f;
	int width = p_unit.width;
	int height = p_unit.height;
	int originX = 0;
	int originY = 0;
	std::vector<uint32_t> image;

	if (mode == 8) {
		const uint8_t* source = p_record.payload.data() + frame.data;
		if (frame.size < 6)
			return false;
		const int startY = source[2] | (source[3] << 8);
		const int rows = source[4] | (source[5] << 8);
		size_t pos = 6;
		struct Pixel {
			int x, y;
			uint32_t color;
		};
		std::vector<Pixel> pixels;
		for (int row = 0; row < rows && pos < frame.size; ++row) {
			int x = 0;
			const int y = startY + row;
			while (pos < frame.size) {
				const uint8_t command = source[pos++];
				if (!command)
					break;
				const int count = command & 0x1f;
				const int opacity = command >> 5;
				if (!opacity) {
					x += count;
					continue;
				}
				const uint32_t alpha = opacity == 7 ? 0xff000000u : (uint32_t(std::min(252, opacity * 42)) << 24);
				for (int i = 0; i < count && pos < frame.size; ++i) {
					pixels.push_back({x++, y, (PaletteArgb(palette, source[pos++]) & 0x00ffffffu) | alpha});
				}
			}
		}
		if (pixels.empty())
			return false;
		int minX = pixels[0].x, maxX = pixels[0].x, minY = pixels[0].y, maxY = pixels[0].y;
		for (const auto& pixel : pixels) {
			minX = std::min(minX, pixel.x);
			maxX = std::max(maxX, pixel.x);
			minY = std::min(minY, pixel.y);
			maxY = std::max(maxY, pixel.y);
		}
		width = maxX - minX + 1;
		height = maxY - minY + 1;
		originX = minX;
		originY = minY;
		image.assign(size_t(width) * height, 0);
		for (const auto& pixel : pixels) {
			image[size_t(pixel.y - minY) * width + (pixel.x - minX)] = pixel.color;
		}
	}
	else if (mode == 2) {
		const uint8_t* data = p_record.payload.data() + frame.data;
		size_t frameSize = frame.size;
		const int16_t marker = int16_t(data[0] | (data[1] << 8));
		if (marker != -1) {
			if (marker < 0 || marker >= int(p_frames.size()))
				return false;
			data = p_record.payload.data() + p_frames[marker].data;
			frameSize = p_frames[marker].size;
			if (frameSize < 6)
				return false;
		}
		const int16_t startY = int16_t(data[2] | (data[3] << 8));
		const int16_t rows = int16_t(data[4] | (data[5] << 8));
		size_t pos = 6;
		struct Pixel {
			int x, y;
			uint32_t color;
		};
		std::vector<Pixel> pixels;
		for (int row = 0; row < rows; ++row) {
			int x = 0;
			const int y = startY + row;
			while (pos < frameSize) {
				const uint8_t command = data[pos++];
				if (!command)
					break;
				const int count = command & 0x3f;
				if (!(command & 0x80)) {
					if (command & 0x40) {
						for (int i = 0; i < count; ++i)
							pixels.push_back({x++, y, 0x3d000000u});
					}
					else {
						x += count;
					}
					continue;
				}
				if (command & 0x40) {
					const uint8_t index = pos < frameSize ? data[pos++] : 0;
					for (int i = 0; i < count; ++i)
						pixels.push_back({x++, y, PaletteArgb(palette, index)});
				}
				else {
					for (int i = 0; i < count && pos < frameSize; ++i) {
						pixels.push_back({x++, y, PaletteArgb(palette, data[pos++])});
					}
				}
			}
		}
		if (pixels.empty())
			return false;
		int minX = pixels[0].x, maxX = pixels[0].x, minY = pixels[0].y, maxY = pixels[0].y;
		for (const auto& pixel : pixels) {
			minX = std::min(minX, pixel.x);
			maxX = std::max(maxX, pixel.x);
			minY = std::min(minY, pixel.y);
			maxY = std::max(maxY, pixel.y);
		}
		width = maxX - minX + 1;
		height = maxY - minY + 1;
		originX = minX;
		originY = minY;
		image.assign(size_t(width) * height, 0);
		for (const auto& pixel : pixels) {
			image[size_t(pixel.y - minY) * width + (pixel.x - minX)] = pixel.color;
		}
	}
	else if (mode == 3 || mode == 4) {
		const uint8_t* data = p_record.payload.data() + frame.data;
		size_t frameSize = frame.size;
		const int16_t marker = int16_t(data[0] | (data[1] << 8));
		if (marker != -1) {
			if (marker < 0 || marker >= int(p_frames.size()))
				return false;
			data = p_record.payload.data() + p_frames[marker].data;
			frameSize = p_frames[marker].size;
		}
		if (frameSize < 6)
			return false;
		const int16_t startY = int16_t(data[2] | (data[3] << 8));
		const int16_t rows = int16_t(data[4] | (data[5] << 8));
		size_t pos = 6;
		struct Pixel {
			int x, y;
			uint32_t color;
		};
		std::vector<Pixel> pixels;
		for (int row = 0; row < rows; ++row) {
			int x = 0;
			const int y = startY + row;
			if (mode == 3) {
				while (pos < frameSize) {
					const uint8_t command = data[pos++];
					if (!command)
						break;
					if (!(command & 0xe0)) {
						x += command;
						continue;
					}
					const int count = command & 0x1f;
					const int factor = command >> 5;
					const uint32_t value = uint32_t(24 + factor * 32);
					for (int i = 0; i < count; ++i)
						pixels.push_back({x++, y, 0xff000000u | (value << 16) | (value << 8) | value});
				}
			}
			else {
				while (pos + 2 <= frameSize) {
					const uint16_t word = uint16_t(data[pos] | (data[pos + 1] << 8));
					pos += 2;
					if (!word)
						break;
					if (!(word & 0xff80)) {
						x += word;
						continue;
					}
					const int count = word & 0x7f;
					const int blue = (word >> 7) & 7;
					const int green = (word >> 10) & 7;
					const int red = (word >> 13) & 7;
					if (red || green || blue) {
						const uint32_t color = 0xff000000u | (uint32_t(red * 36) << 16) | (uint32_t(green * 36) << 8) |
											   uint32_t(blue * 36);
						for (int i = 0; i < count; ++i)
							pixels.push_back({x++, y, color});
					}
					else {
						x += count;
					}
				}
			}
		}
		if (pixels.empty())
			return false;
		int minX = pixels[0].x, maxX = pixels[0].x, minY = pixels[0].y, maxY = pixels[0].y;
		for (const auto& pixel : pixels) {
			minX = std::min(minX, pixel.x);
			maxX = std::max(maxX, pixel.x);
			minY = std::min(minY, pixel.y);
			maxY = std::max(maxY, pixel.y);
		}
		width = maxX - minX + 1;
		height = maxY - minY + 1;
		originX = minX;
		originY = minY;
		image.assign(size_t(width) * height, 0);
		for (const auto& pixel : pixels) {
			image[size_t(pixel.y - minY) * width + (pixel.x - minX)] = pixel.color;
		}
	}
	else if (mode == 7) {
		return false;
	}
	else if (mode == 6) {
		const uint8_t* data = p_record.payload.data() + frame.data;
		size_t frameSize = frame.size;
		if (frameSize < 4)
			return false;
		size_t pos = 2;
		width = p_unit.width;
		height = p_unit.height;
		if (width <= 0 || height <= 0)
			return false;
		image.assign(size_t(width) * height, 0);
		for (int y = 0; y < height; ++y) {
			int x = 0;
			while (x < width && pos < frameSize) {
				const uint8_t command = data[pos++];
				const int count = command & 0x7f;
				if (count == 0)
					break;
				if (command & 0x80) {
					if (pos + 2 > frameSize)
						break;
					const uint16_t value = uint16_t(data[pos] | (data[pos + 1] << 8));
					pos += 2;
					for (int i = 0; i < count && x < width; ++i)
						image[size_t(y) * width + x++] = Rgb565ToArgb(value);
				}
				else {
					for (int i = 0; i < count && x < width && pos + 2 <= frameSize; ++i) {
						const uint16_t value = uint16_t(data[pos] | (data[pos + 1] << 8));
						pos += 2;
						image[size_t(y) * width + x++] = Rgb565ToArgb(value);
					}
				}
			}
		}
	}
	else {
		const uint8_t* pixels = p_record.payload.data() + frame.data + 2;
		const size_t count = size_t(p_unit.width) * p_unit.height;
		if (!count || frame.size < count + 2)
			return false;
		image.assign(count, 0);
		for (size_t i = 0; i < count; ++i) {
			image[i] = PaletteArgb(palette, pixels[i]);
		}
	}

	p_out.width = width;
	p_out.height = height;
	p_out.offsetX = originX;
	p_out.offsetY = originY;
	p_out.pixels = std::move(image);
	return p_out.width > 0 && p_out.height > 0 && !p_out.pixels.empty();
}

bool DecodeFrame(const Record& p_record, const VidUnit& p_unit, int p_frameIndex, Image& p_out)
{
	std::vector<Frame> frames;
	if (!FrameList(p_record, p_unit, frames))
		return false;
	return DecodeFrameAt(p_record, p_unit, frames, p_frameIndex, p_out);
}

bool CollectMapSprites(
	const std::vector<uint8_t>& p_payload,
	int p_width,
	int p_height,
	int p_vidCount,
	std::vector<std::pair<SceneUnit, std::vector<uint8_t>>>& p_out
)
{
	if (p_payload.size() < 8)
		return false;
	std::vector<int> next(p_payload.size(), -1);
	std::vector<int> actionSize(p_payload.size(), -1);
	std::vector<signed char> memo(p_payload.size(), 0);
	std::function<bool(size_t)> walk = [&](size_t pos) -> bool {
		if (pos + 2 > p_payload.size())
			return false;
		const uint16_t vid = uint16_t(p_payload[pos] | (p_payload[pos + 1] << 8));
		if (vid == 0xffff)
			return pos + 2 == p_payload.size();
		if (vid >= p_vidCount || pos + 10 > p_payload.size())
			return false;
		const int16_t x = int16_t(p_payload[pos + 2] | (p_payload[pos + 3] << 8));
		const int16_t y = int16_t(p_payload[pos + 4] | (p_payload[pos + 5] << 8));
		if (x < -256 || y < -256 || x > p_width + 256 || y > p_height + 256)
			return false;
		if (memo[pos] < 0)
			return false;
		if (memo[pos] > 0)
			return true;
		for (size_t padding = 0; padding <= 64; ++padding) {
			if (walk(pos + 10 + padding)) {
				next[pos] = int(pos + 10 + padding);
				actionSize[pos] = int(padding);
				memo[pos] = 1;
				return true;
			}
		}
		memo[pos] = -1;
		return false;
	};
	if (!walk(6))
		return false;
	for (size_t pos = 6; next[pos] >= 0; pos = size_t(next[pos])) {
		SceneUnit unit;
		unit.vid = int(uint16_t(p_payload[pos] | (p_payload[pos + 1] << 8)));
		unit.x = int16_t(p_payload[pos + 2] | (p_payload[pos + 3] << 8));
		unit.y = int16_t(p_payload[pos + 4] | (p_payload[pos + 5] << 8));
		unit.flags = uint16_t(p_payload[pos + 6] | (p_payload[pos + 7] << 8));
		unit.dir = int16_t(p_payload[pos + 8] | (p_payload[pos + 9] << 8));
		std::vector<uint8_t> action;
		const int size = actionSize[pos];
		if (size > 0)
			action.assign(p_payload.begin() + pos + 10, p_payload.begin() + pos + 10 + size);
		unit.action = action.empty() ? 0 : action[0];
		p_out.push_back({std::move(unit), std::move(action)});
	}
	return true;
}

extern std::string g_mapCurrentName;

struct SaveHandle {
	FILE* file = nullptr;
	int readIndex = 0;
	int writeIndex = 0;
};

std::map<int, SaveHandle> g_saveHandles;
int g_nextSaveHandle = 1;
int g_progressMap = 0;

int OpenSaveHandle(const std::string& p_name, bool p_create)
{
	FILE* file = p_create ? Platform_FOpen(p_name.c_str(), "wb") : Platform_FOpenMutableRead(p_name.c_str());
	const int id = g_nextSaveHandle++;
	g_saveHandles[id] = {file, 0, 0};
	return id;
}

int ReadSaveFallback(int p_index)
{
	return p_index == 1 ? g_progressMap : 0;
}

void CloseSaveHandle(int p_id)
{
	auto found = g_saveHandles.find(p_id);
	if (found == g_saveHandles.end())
		return;
	if (found->second.file)
		std::fclose(found->second.file);
	g_saveHandles.erase(found);
}

int LevelNumberFromMap(const std::string& p_map)
{
	const size_t separator = p_map.find_last_of("/\\");
	const size_t start = separator == std::string::npos ? 0 : separator + 1;
	if (start + 2 > p_map.size())
		return 0;
	if (p_map[start] < '0' || p_map[start] > '9' || p_map[start + 1] < '0' || p_map[start + 1] > '9')
		return 0;
	return (p_map[start] - '0') * 10 + (p_map[start + 1] - '0');
}

MAP_STEAM* g_gromadaMap = nullptr;
std::vector<int> g_playerInventory;
SPRITE* GromadaEnsureUnitSprite(int p_id);
void GromadaPlaySfx(int p_sfx);
void GromadaPlayWavFile(const std::string& p_file);
void GromadaPlayMusic(const std::string& p_value);

class SceneWorld {
public:
	std::vector<VidUnit> ownedVids;
	const std::vector<VidUnit>* vids = nullptr;
	struct Projectile {
		int vid = 0;
		int x = 0;
		int y = 0;
		int vx = 0;
		int vy = 0;
		int life = 0;
		int owner = 0;
		int damage = 0;
		bool fromEnemy = false;
	};

	struct Text {
		int id = 0;
		int x = 0;
		int y = 0;
		int font = -1;
		std::string value;
	};

	std::vector<SceneUnit> units;
	std::vector<Projectile> projectiles;
	std::vector<int> menuUnits;
	std::vector<Text> texts;
	struct MenuArt {
		int vid;
		int x;
		int y;
	};
	std::vector<MenuArt> menuArt;
	int nextTextId = 1;
	int selectedMenuDir = 0;
	int inputKey = 0;
	std::vector<int> flagmen{0, 0};
	std::vector<int> maxUnits;
	int shotVid = -1;
	int enemyShotVid = -1;
	int teleporterVid = -1;
	int fontVid = -1;
	int shots = 0;
	int hits = 0;
	int kills = 0;
	int initialEnemies = 0;
	int menuCommands = 0;
	int menuUnit = 0;
	int audioCommands = 0;
	std::string lastAudio;
	bool playerDead = false;
	bool levelWon = false;
	int width = 0;
	int height = 0;
	int timeMs = 0;
	int cameraX = 0;
	int cameraY = 0;
	int nextUnitCursor = 0;
	int nextUnitArmy = 0;
	int nextUnitMask = 0;
	bool quit = false;
	bool engineUnits = false;

	void Reset(const std::vector<VidUnit>& p_vids, int p_width, int p_height)
	{
		ownedVids = p_vids;
		vids = &ownedVids;
		units.clear();
		projectiles.clear();
		menuUnits.clear();
		texts.clear();
		menuArt.clear();
		selectedMenuDir = 0;
		inputKey = 0;
		flagmen = {0, 0};
		shots = 0;
		hits = 0;
		kills = 0;
		initialEnemies = 0;
		playerDead = false;
		levelWon = false;
		maxUnits.assign(p_vids.size(), 0);
		width = p_width;
		height = p_height;
	}

	int CreateUnit(
		int p_vid,
		int p_x,
		int p_y,
		int p_z,
		int p_flags = 0,
		int p_dir = 0,
		int p_army = 0,
		bool p_menu = false
	)
	{
		if (!vids || p_vid < 0 || p_vid >= int(vids->size()))
			return 0;
		if (p_x < 0 || p_y < 0 || p_x > width || p_y > height)
			return 0;
		if (!p_menu && maxUnits[p_vid] > 0) {
			int count = 0;
			for (const auto& unit : units) {
				if (unit.alive && unit.vid == p_vid)
					++count;
			}
			if (count >= maxUnits[p_vid])
				return 0;
		}
		SceneUnit unit;
		unit.id = int(units.size()) + 1;
		unit.vid = p_vid;
		unit.x = p_x;
		unit.y = p_y;
		unit.z = p_z;
		unit.flags = p_flags;
		unit.dir = p_dir;
		unit.army = p_army;
		const VidUnit& vid = (*vids)[p_vid];
		if (vid.spriteClass == 4 && vid.spriteType == 17) {
			unit.hp = unit.maxHp = 100;
		}
		else if (vid.spriteClass == 4 && (vid.spriteType == 2 || vid.spriteType == 13)) {
			unit.hp = unit.maxHp = 100;
			unit.enemy = true;
			unit.fireCooldown = 20 + (unit.id % 30);
		}
		else if (p_vid == 58 || p_vid == 362) {
			unit.hp = unit.maxHp = 100;
			unit.enemy = true;
		}
		if (vid.spriteClass == 4 && vid.spriteType == 17) {
			unit.items = g_playerInventory;
		}
		units.push_back(std::move(unit));
		if (flagmen[0] == 0 && vid.spriteClass == 4 && vid.spriteType == 17) {
			flagmen[0] = int(units.size());
		}
		return int(units.size());
	}

	SceneUnit* Get(int p_id)
	{
		if (p_id <= 0 || p_id > int(units.size()))
			return nullptr;
		return &units[p_id - 1];
	}

	SceneUnit* FindObject(int p_vid, int p_x, int p_y)
	{
		if (!vids || p_vid < 0 || p_vid >= int(vids->size()))
			return nullptr;
		const int radiusX = std::max(8, (*vids)[p_vid].width / 2);
		const int radiusY = std::max(8, (*vids)[p_vid].height / 2);
		for (auto& unit : units) {
			if (!unit.alive || unit.vid != p_vid)
				continue;
			if (p_x >= unit.x - radiusX && p_x <= unit.x + radiusX && p_y >= unit.y - radiusY &&
				p_y <= unit.y + radiusY)
				return &unit;
		}
		return nullptr;
	}

	bool Match(const SceneUnit& p_unit) const
	{
		if (!p_unit.alive || p_unit.army != nextUnitArmy)
			return false;
		if (nextUnitMask == 0)
			return true;
		return ((*vids)[p_unit.vid].spriteClass & nextUnitMask) != 0;
	}

	int FirstUnit(int p_army, int p_mask)
	{
		nextUnitArmy = p_army;
		nextUnitMask = p_mask;
		for (int i = 0; i < int(units.size()); ++i) {
			if (Match(units[i])) {
				nextUnitCursor = i + 1;
				return units[i].id;
			}
		}
		nextUnitCursor = int(units.size());
		return 0;
	}

	int NextUnit()
	{
		for (int i = nextUnitCursor; i < int(units.size()); ++i) {
			if (Match(units[i])) {
				nextUnitCursor = i + 1;
				return units[i].id;
			}
		}
		nextUnitCursor = int(units.size());
		return 0;
	}

	static int PopInt(LOGIC& p_logic)
	{
		LOGICSTACK* value = p_logic.m_stack.Pop();
		return value ? value->Int() : 0;
	}

	static std::string PopString(LOGIC& p_logic)
	{
		LOGICSTACK* value = p_logic.m_stack.Pop();
		const STRING* text = value ? value->String() : nullptr;
		return text ? text->m_str : std::string();
	}

	static void PushInt(LOGIC& p_logic, int p_value) { p_logic.PushInt(p_value); }
	static void PushString(LOGIC& p_logic, const std::string& p_value) { p_logic.PushStr(STRING(p_value.c_str())); }

	void SelectMenu(int p_delta)
	{
		std::vector<int> dirs;
		for (int id : menuUnits) {
			const SceneUnit* unit = Get(id);
			if (!unit || !unit->alive)
				continue;
			if (std::find(dirs.begin(), dirs.end(), unit->dir) == dirs.end())
				dirs.push_back(unit->dir);
		}
		if (dirs.empty())
			return;
		std::sort(dirs.begin(), dirs.end());
		auto current = std::find(dirs.begin(), dirs.end(), selectedMenuDir);
		int index = current == dirs.end() ? 0 : int(current - dirs.begin());
		index = (index + p_delta + int(dirs.size())) % int(dirs.size());
		selectedMenuDir = dirs[size_t(index)];
	}

	void Dispatch(int p_command, LOGIC& p_logic)
	{
		const int declared = p_command >= 0 && p_command < 256 ? p_logic.m_externalArgs[p_command] : 0;
		if (p_command == 71 || p_command == 72 || p_command == 74 || p_command == 75 || p_command == 100 ||
			p_command == 101 || p_command == 102 || p_command == 105 || p_command == 116 || p_command == 117) {
			++menuCommands;
		}
		else if (
			p_command == 70 || p_command == 77 || p_command == 78 || p_command == 91 || p_command == 135 ||
			p_command == 137
		) {
			++audioCommands;
		}
		switch (p_command) {
		case 65: {
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			SceneUnit* unit = Get(PopInt(p_logic));
			int distance = 0x7fffffff;
			if (unit) {
				const double dx = double(unit->x - x);
				const double dy = double(unit->y - y);
				distance = int(std::sqrt(dx * dx + dy * dy));
			}
			if (std::getenv("ALIEN_GROMADA_TRACE") && distance < 80) {
				std::fprintf(
					stderr,
					"SizeTo unit=%d at %d,%d target %d,%d -> %d\n",
					unit ? unit->id : 0,
					unit ? unit->x : -1,
					unit ? unit->y : -1,
					x,
					y,
					distance
				);
			}
			PushInt(p_logic, distance);
			break;
		}
		case 67: {
			const int var2 = PopInt(p_logic);
			const int var1 = PopInt(p_logic);
			const int action = PopInt(p_logic);
			SceneUnit* unit = Get(PopInt(p_logic));
			int actionResult = 0;
			if (unit && unit->alive) {
				if (action <= 15)
					unit->action = action;
				else if (action == 32) {
					if (unit->id == flagmen[0])
						g_playerInventory.push_back(var1);
					unit->items.push_back(var1);
				}
				else if (action == 33) {
					auto found = std::find(unit->items.begin(), unit->items.end(), var1);
					actionResult = found != unit->items.end() ? 1 : 0;
					if (actionResult)
						unit->items.erase(found);
					if (unit->id == flagmen[0] && actionResult) {
						auto global = std::find(g_playerInventory.begin(), g_playerInventory.end(), var1);
						if (global != g_playerInventory.end())
							g_playerInventory.erase(global);
					}
				}
				else if (action == 34) {
					actionResult = std::find(unit->items.begin(), unit->items.end(), var1) != unit->items.end() ? 1 : 0;
				}
				else if (action == 35) {
				}
				else if (action == 37) {
					unit->action = var1;
					unit->dir = var2;
				}
				else if (action == 39) {
				}
				else if (action == 40) {
					unit->targetX = var1;
					unit->targetY = var2;
					unit->moving = true;
				}
				else if (action == 43) {
				}
				else if (action == 54) {
					unit->alive = false;
				}
				else if (action == 64) {
				}
				else if (action == 67)
					unit->behave = var1;
				else if (action == 81)
					actionResult = unit->behave;
				else if (action == 82)
					actionResult = unit->action;
				else if (action == 83) {
					unit->action = 11;
					unit->actionTimer = 30;
				}
				else if (action == 84) {
					unit->action = 12;
					unit->actionTimer = 30;
				}
			}
			PushInt(p_logic, actionResult);
			break;
		}
		case 68: {
			const int z = PopInt(p_logic);
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			PushInt(p_logic, CreateUnit(vid, x, y, z));
			break;
		}
		case 69:
			PushInt(p_logic, timeMs);
			break;
		case 79: {
			const int maxUnit = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			if (vid >= 0 && vid < int(maxUnits.size()))
				maxUnits[vid] = maxUnit;
			PushInt(p_logic, 0);
			break;
		}
		case 85: {
			const int army = PopInt(p_logic);
			PushInt(p_logic, army >= 0 && army < 2 ? flagmen[army] : 0);
			break;
		}
		case 86: {
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			SceneUnit* unit = FindObject(vid, x, y);
			PushInt(p_logic, unit ? unit->id : 0);
			break;
		}
		case 88:
			PushInt(p_logic, inputKey);
			break;
		case 90: {
			const int maximum = PopInt(p_logic);
			PushInt(p_logic, maximum > 0 ? std::rand() % (maximum + 1) : 0);
			break;
		}
		case 94: {
			SceneUnit* unit = Get(PopInt(p_logic));
			PushInt(p_logic, unit ? unit->vid : 0);
			break;
		}
		case 95: {
			const int mask = PopInt(p_logic);
			const int army = PopInt(p_logic);
			PushInt(p_logic, FirstUnit(army, mask));
			break;
		}
		case 96:
			PushInt(p_logic, NextUnit());
			break;
		case 109: {
			SceneUnit* unit = Get(PopInt(p_logic));
			PushInt(p_logic, unit ? unit->x : 0);
			break;
		}
		case 110: {
			SceneUnit* unit = Get(PopInt(p_logic));
			PushInt(p_logic, unit ? unit->y : 0);
			break;
		}
		case 119: {
			const int unit = PopInt(p_logic);
			const int army = PopInt(p_logic);
			if (army >= 0 && army < 2) {
				flagmen[army] = unit;
				if (g_gromadaMap) {
					SceneUnit* flagman = Get(unit);
					if (flagman && !flagman->engineSprite)
						GromadaEnsureUnitSprite(unit);
					flagman = Get(unit);
					g_gromadaMap->SetFlagman(army, flagman ? flagman->engineSprite : nullptr);
				}
			}
			PushInt(p_logic, 0);
			break;
		}
		case 121: {
			SceneUnit* unit = Get(PopInt(p_logic));
			PushString(p_logic, unit ? unit->commands : std::string());
			break;
		}
		case 122: {
			const std::string commands = PopString(p_logic);
			SceneUnit* unit = Get(PopInt(p_logic));
			if (unit)
				unit->commands = commands;
			PushInt(p_logic, 0);
			break;
		}
		case 123: {
			const int z = PopInt(p_logic);
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			(void) z;
			PushInt(p_logic, FindObject(vid, x, y) ? 0 : CreateUnit(vid, x, y, 0));
			break;
		}
		case 124: {
			const int vid = PopInt(p_logic);
			PushString(p_logic, vids && vid >= 0 && vid < int(vids->size()) ? (*vids)[vid].name : std::string());
			break;
		}
		case 126: {
			cameraY = PopInt(p_logic);
			cameraX = PopInt(p_logic);
			PushInt(p_logic, 0);
			break;
		}
		case 71: {
			const std::string menuFile = PopString(p_logic);
			menuArt.clear();
			std::vector<uint8_t> data;
			if (ReadAll(menuFile.c_str(), data)) {
				size_t pos = 4;
				for (int group = 0; group < 16 && pos + 2 <= data.size(); ++group) {
					while (pos + 2 <= data.size()) {
						const uint16_t vid = uint16_t(data[pos] | (data[pos + 1] << 8));
						pos += 2;
						if (vid == 0xffff)
							break;
						if (pos + 10 > data.size())
							break;
						const int x = int(int16_t(data[pos] | (data[pos + 1] << 8)));
						const int y = int(int16_t(data[pos + 2] | (data[pos + 3] << 8)));
						pos += 8;
						pos += 2;
						menuArt.push_back({int(vid), x, y});
					}
				}
			}
			if (std::getenv("ALIEN_GROMADA_TRACE")) {
				std::fprintf(stderr, "LoadMenu %s art=%zu\n", menuFile.c_str(), menuArt.size());
				for (const auto& art : menuArt) {
					std::fprintf(stderr, "  menu art vid=%d at %d,%d\n", art.vid, art.x, art.y);
				}
			}
			SetLogicInt(p_logic, "centr_x", 320);
			SetLogicInt(p_logic, "centr_y", 240);
			PushInt(p_logic, 0);
			break;
		}
		case 72:
			menuArt.clear();
			PushInt(p_logic, 0);
			break;
		case 74: {
			int menuVid = 0;
			for (int id : menuUnits) {
				const SceneUnit* menu = Get(id);
				if (menu && menu->alive && menu->dir == selectedMenuDir) {
					menuVid = menu->vid;
					break;
				}
			}
			PushInt(p_logic, menuVid);
			break;
		}
		case 75:
			PushInt(p_logic, selectedMenuDir);
			break;
		case 77:
			lastAudio = PopString(p_logic);
			GromadaPlayMusic(lastAudio);
			PushInt(p_logic, 0);
			break;
		case 100: {
			const int action = PopInt(p_logic);
			const int dir = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			for (int id : menuUnits) {
				SceneUnit* menu = Get(id);
				if (!menu || !menu->alive || (vid != 0 && menu->vid != vid))
					continue;
				if (action == 54)
					menu->alive = false;
				else if (dir >= 0 && menu->dir == dir)
					menu->action = action;
			}
			PushInt(p_logic, 0);
			break;
		}
		case 101: {
			const int action = PopInt(p_logic);
			const int dir = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			for (int id : menuUnits) {
				SceneUnit* menu = Get(id);
				if (!menu || !menu->alive || (vid != 0 && menu->vid != vid))
					continue;
				if (action == 54)
					menu->alive = false;
				else if (dir >= 0 && menu->dir == dir)
					menu->action = action;
			}
			PushInt(p_logic, 0);
			break;
		}
		case 102: {
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			const int dir = PopInt(p_logic);
			const int vid = PopInt(p_logic);
			const int id = CreateUnit(vid, x, y, 0, 0, dir, 0, true);
			if (id) {
				menuUnits.push_back(id);
				if (SceneUnit* menu = Get(id))
					menu->menu = true;
				if (std::getenv("ALIEN_GROMADA_TRACE")) {
					std::fprintf(stderr, "MenuCreate vid=%d dir=%d at %d,%d -> id=%d\n", vid, dir, x, y, id);
				}
			}
			PushInt(p_logic, id);
			break;
		}
		case 105: {
			int menuVid = 0;
			if (inputKey == 13 || inputKey == 32) {
				for (int id : menuUnits) {
					const SceneUnit* menu = Get(id);
					if (menu && menu->alive && menu->dir == selectedMenuDir) {
						menuVid = menu->vid;
						break;
					}
				}
			}
			PushInt(p_logic, menuVid);
			break;
		}
		case 87: {
			PopInt(p_logic);
			PopInt(p_logic);
			const int action = PopInt(p_logic);
			SceneUnit* unit = Get(PopInt(p_logic));
			if (unit)
				unit->actionQueue.push_back(action);
			PushInt(p_logic, 0);
			break;
		}
		case 91: {
			const int sfx = PopInt(p_logic);
			GromadaPlaySfx(sfx);
			PushInt(p_logic, 0);
			break;
		} break;
		case 111: {
			LOGICSTACK* value = p_logic.m_stack.Pop();
			const int id = PopInt(p_logic);
			auto found = g_saveHandles.find(id);
			if (value && found != g_saveHandles.end() && found->second.file) {
				const int writeIndex = found->second.writeIndex++;
				if ((value->m_type & 1) != 0) {
					const STRING* text = value->String();
					std::fprintf(found->second.file, "%s\r\n", text ? text->m_str : "");
				}
				else {
					int number = value->Int();
					if (writeIndex == 1) {
						const int current = LevelNumberFromMap(g_mapCurrentName);
						number |= g_progressMap;
						if (current > 0)
							number |= 1 << (current - 1);
						number &= 0x3fffffff;
					}
					std::fprintf(found->second.file, "%d\r\n", number);
				}
			}
			PushInt(p_logic, 0);
			break;
		}
		case 112: {
			const int id = PopInt(p_logic);
			auto found = g_saveHandles.find(id);
			char line[512];
			bool haveLine = false;
			int index = 0;
			if (found != g_saveHandles.end()) {
				index = found->second.readIndex++;
				if (found->second.file && std::fgets(line, sizeof(line), found->second.file)) {
					haveLine = true;
				}
			}
			if (haveLine) {
				size_t length = std::strlen(line);
				while (length && (line[length - 1] == '\r' || line[length - 1] == '\n'))
					line[--length] = 0;
				char* tail = nullptr;
				const long number = std::strtol(line, &tail, 10);
				if (tail && *tail == 0 && line[0] != 0) {
					PushInt(p_logic, index == 1 ? (int(number) | g_progressMap) : int(number));
				}
				else {
					PushString(p_logic, std::string(line));
				}
			}
			else if (index == 0) {
				PushString(p_logic, std::string());
			}
			else {
				PushInt(p_logic, ReadSaveFallback(index));
			}
			break;
		}
		case 113: {
			const std::string filename = PopString(p_logic);
			PushInt(p_logic, OpenSaveHandle(filename, false));
			break;
		}
		case 114:
			CloseSaveHandle(PopInt(p_logic));
			PushInt(p_logic, 0);
			break;
		case 115: {
			const std::string filename = PopString(p_logic);
			PushInt(p_logic, OpenSaveHandle(filename, true));
			break;
		}
		case 116: {
			const int font = PopInt(p_logic);
			const std::string value = PopString(p_logic);
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			(void) font;
			if (std::getenv("ALIEN_GROMADA_TRACE")) {
				std::fprintf(stderr, "PrintText %d,%d '%s'\n", x, y, value.c_str());
			}
			const int id = nextTextId++;
			texts.push_back({id, x, y, font, value});
			PushInt(p_logic, id);
			break;
		}
		case 117: {
			const int font = PopInt(p_logic);
			const std::string filename = PopString(p_logic);
			const int y = PopInt(p_logic);
			const int x = PopInt(p_logic);
			(void) font;
			std::vector<uint8_t> data;
			std::string value;
			if (ReadAll(filename.c_str(), data))
				value.assign(data.begin(), data.end());
			if (std::getenv("ALIEN_GROMADA_TRACE")) {
				std::fprintf(stderr, "PrintFile %s %d,%d '%s'\n", filename.c_str(), x, y, value.c_str());
			}
			const int id = nextTextId++;
			texts.push_back({id, x, y, font, value});
			PushInt(p_logic, id);
			break;
		}
		case 118: {
			const int id = PopInt(p_logic);
			texts.erase(
				std::remove_if(texts.begin(), texts.end(), [id](const Text& text) { return text.id == id; }),
				texts.end()
			);
			PushInt(p_logic, 0);
			break;
		}
		case 137:
			lastAudio = PopString(p_logic);
			GromadaPlayWavFile(lastAudio);
			PushInt(p_logic, 0);
			break;
		default:
			for (int i = 0; i < declared; ++i)
				p_logic.m_stack.Pop();
			PushInt(p_logic, 0);
			break;
		}
	}

	int AnimationFrame(const SceneUnit& p_unit) const
	{
		if (!vids || p_unit.vid < 0 || p_unit.vid >= int(vids->size()))
			return 0;
		const VidUnit& vid = (*vids)[p_unit.vid];
		int action = std::clamp(p_unit.action, 0, 15);
		if (vid.actionFrames[action] == 0)
			action = 0;
		const int directions = std::max(1, vid.directions);
		const int direction =
			std::clamp((directions * ((256 / directions >> 1) + (p_unit.dir & 255))) >> 8, 0, directions - 1);
		int frame = vid.actionFrames[action] * direction;
		for (int previous = 0; previous < action; ++previous) {
			frame += directions * vid.actionFrames[previous];
		}
		const int count = std::max(1, int(vid.actionFrames[action]));
		frame += action == 15 ? std::min(p_unit.animFrame, count - 1) : p_unit.animFrame % count;
		return frame;
	}

	void FireAt(const SceneUnit& p_unit, int p_dir, int p_vid, int p_speed, int p_damage, bool p_fromEnemy)
	{
		if (p_vid < 0 || !p_unit.alive)
			return;
		Projectile projectile;
		projectile.vid = p_vid;
		projectile.owner = p_unit.id;
		projectile.damage = p_damage;
		projectile.fromEnemy = p_fromEnemy;
		const double angle = double(p_dir & 255) * 3.14159265358979323846 / 128.0;
		projectile.vx = int(std::cos(angle) * double(p_speed));
		projectile.vy = int(std::sin(angle) * double(p_speed));
		projectile.x = p_unit.x + projectile.vx * 3;
		projectile.y = p_unit.y + projectile.vy * 3;
		projectile.life = 90;
		projectiles.push_back(projectile);
		if (!p_fromEnemy)
			++shots;
	}

	void Fire(const SceneUnit& p_unit) { FireAt(p_unit, p_unit.dir, shotVid, 10, 34, false); }

	bool Blocked(int p_x, int p_y, int p_ignoreId)
	{
		if (!vids || p_x < 0 || p_y < 0 || p_x > width || p_y > height)
			return true;
		const SceneUnit* self = Get(p_ignoreId);
		const int selfWidth = self ? (*vids)[self->vid].width : 0;
		const int selfHeight = self ? (*vids)[self->vid].height : 0;
		for (const auto& unit : units) {
			if (!unit.alive || unit.id == p_ignoreId)
				continue;
			const VidUnit& vid = (*vids)[unit.vid];
			const bool obstacle = (!engineUnits && vid.spriteClass == 2 && vid.spriteType == 1 && (vid.flags & 0x40)) ||
								  (vid.spriteClass == 4 && (vid.spriteType == 2 || vid.spriteType == 13));
			if (!obstacle)
				continue;
			const int radiusX = std::max(2, (vid.width + selfWidth) / 3);
			const int radiusY = std::max(2, (vid.height + selfHeight) / 3);
			if (std::abs(unit.x - p_x) <= radiusX && std::abs(unit.y - p_y) <= radiusY)
				return true;
		}
		return false;
	}

	void Damage(SceneUnit& p_unit, int p_amount, bool p_countKill)
	{
		if (!p_unit.alive)
			return;
		p_unit.hp -= p_amount;
		if (p_unit.hp > 0)
			return;
		p_unit.hp = 0;
		p_unit.alive = false;
		if (p_unit.enemy && p_countKill)
			++kills;
		if (p_unit.id == flagmen[0])
			playerDead = true;
	}

	void UpdateProjectiles()
	{
		for (size_t index = 0; index < projectiles.size();) {
			Projectile& projectile = projectiles[index];
			projectile.x += projectile.vx;
			projectile.y += projectile.vy;
			--projectile.life;
			bool remove = projectile.life <= 0 || projectile.x < 0 || projectile.y < 0 || projectile.x > width ||
						  projectile.y > height;
			if (!remove && vids && projectile.vid >= 0 && projectile.vid < int(vids->size())) {
				const int radius = std::max(8, (*vids)[projectile.vid].width / 2);
				for (auto& unit : units) {
					if (!unit.alive || unit.id == projectile.owner)
						continue;
					if (projectile.fromEnemy ? unit.id != flagmen[0] : !unit.enemy)
						continue;
					if (std::abs(unit.x - projectile.x) <= radius && std::abs(unit.y - projectile.y) <= radius) {
						Damage(unit, projectile.damage, true);
						++hits;
						remove = true;
						break;
					}
				}
			}
			if (remove) {
				projectiles[index] = projectiles.back();
				projectiles.pop_back();
			}
			else {
				++index;
			}
		}
	}

	void UpdateEnemies()
	{
		if (levelWon)
			return;
		SceneUnit* player = Get(flagmen[0]);
		if (!player || !player->alive)
			return;
		for (auto& unit : units) {
			if (!unit.alive || !unit.enemy)
				continue;
			const int dx = player->x - unit.x;
			const int dy = player->y - unit.y;
			const int distance = std::abs(dx) + std::abs(dy);
			if (distance > 520)
				continue;
			unit.dir = int(std::atan2(double(dy), double(dx)) * 128.0 / 3.14159265358979323846) & 255;
			if (distance > 150) {
				const int stepX = std::clamp(dx, -1, 1);
				const int stepY = std::clamp(dy, -1, 1);
				const int nextX = std::clamp(unit.x + stepX, 0, width);
				const int nextY = std::clamp(unit.y + stepY, 0, height);
				if (!Blocked(nextX, nextY, unit.id)) {
					unit.x = nextX;
					unit.y = nextY;
				}
			}
			if (unit.fireCooldown > 0)
				--unit.fireCooldown;
			if (unit.fireCooldown <= 0 && enemyShotVid >= 0) {
				FireAt(unit, unit.dir, enemyShotVid, 6, 10, true);
				unit.fireCooldown = 45 + (unit.id % 20);
			}
		}
	}

	void RecountEnemies()
	{
		initialEnemies = 0;
		for (const auto& unit : units) {
			if (unit.alive && unit.enemy)
				++initialEnemies;
		}
	}

	void Update()
	{
		for (auto& unit : units) {
			if (unit.alive)
				++unit.animFrame;
			if (!unit.alive)
				continue;
			if (unit.actionTimer > 0)
				--unit.actionTimer;
			if (unit.actionTimer == 0) {
				if (unit.action == 6 || unit.action == 10 || unit.action == 11 || unit.action == 12) {
					unit.action = 0;
				}
				if (!unit.actionQueue.empty()) {
					unit.action = unit.actionQueue.front();
					unit.actionQueue.erase(unit.actionQueue.begin());
					unit.actionTimer = 30;
				}
			}
			if (!unit.moving)
				continue;
			const int dx = unit.targetX - unit.x;
			const int dy = unit.targetY - unit.y;
			if (std::abs(dx) <= 2 && std::abs(dy) <= 2) {
				unit.x = unit.targetX;
				unit.y = unit.targetY;
				unit.moving = false;
			}
			else {
				unit.x += std::clamp(dx, -2, 2);
				unit.y += std::clamp(dy, -2, 2);
			}
		}
		if (!engineUnits) {
			UpdateProjectiles();
			UpdateEnemies();
			UpdateProjectiles();
		}
		SceneUnit* player = Get(flagmen[0]);
		if (player && player->alive && teleporterVid >= 0) {
		}
	}
};

bool WriteBmp(const char* p_path, const unsigned int* p_pixels, int p_pitch, int p_width, int p_height)
{
	if (!p_path || !p_pixels)
		return false;
	FILE* file = std::fopen(p_path, "wb");
	if (!file)
		return false;
	const uint32_t rowSize = (uint32_t(p_width) * 3 + 3) & ~3u;
	const uint32_t imageSize = rowSize * uint32_t(p_height);
	uint8_t header[54] = {'B', 'M'};
	auto put32 = [&](int p_offset, uint32_t p_value) { std::memcpy(header + p_offset, &p_value, 4); };
	auto put16 = [&](int p_offset, uint16_t p_value) { std::memcpy(header + p_offset, &p_value, 2); };
	put32(2, 54 + imageSize);
	put32(10, 54);
	put32(14, 40);
	put32(18, uint32_t(p_width));
	put32(22, uint32_t(p_height));
	put16(26, 1);
	put16(28, 24);
	put32(34, imageSize);
	std::fwrite(header, 1, sizeof(header), file);
	std::vector<uint8_t> row(rowSize, 0);
	for (int y = p_height - 1; y >= 0; --y) {
		for (int x = 0; x < p_width; ++x) {
			const uint32_t pixel = p_pixels[size_t(y) * p_pitch + x];
			row[x * 3] = uint8_t(pixel);
			row[x * 3 + 1] = uint8_t(pixel >> 8);
			row[x * 3 + 2] = uint8_t(pixel >> 16);
		}
		std::fwrite(row.data(), 1, rowSize, file);
	}
	std::fclose(file);
	return true;
}

std::unique_ptr<SceneWorld> g_mapWorld;
std::vector<SPRITE*> g_mapSprites;
std::string g_mapCurrentName;
bool g_mapReached02 = false;
bool g_mapReached03 = false;
bool g_mapCompleted02 = false;
bool g_mapCompleted03 = false;
bool g_mapCompleted04 = false;
bool g_mapCompleted05 = false;
bool g_mapCompleted10 = false;
bool g_mapCompleted06 = false;
bool g_mapCompleted08 = false;
bool g_mapCompleted11 = false;
bool g_mapCompleted12 = false;
bool g_mapCompleted13 = false;
bool g_mapCompleted14 = false;
bool g_mapCompleted15 = false;
bool g_mapCompleted16 = false;
bool g_mapCompleted17 = false;
bool g_mapCompleted18 = false;
bool g_mapCompleted19 = false;
bool g_mapCompleted27 = false;
bool g_mapCompleted30 = false;
bool g_mapCompleted09 = false;
int g_animatedVidCount = 0;
int g_frameTextureTotal = 0;
int g_lastPlayerFrame = -1;
int g_lastPlayerFrameTextures = 0;
int g_playerFrameChanges = 0;
GROMADA_MAP_VID* g_lastPlayerGraphic = nullptr;
std::function<void(const std::string&, int, int)> g_mapInputInjector;
std::vector<SOUND_SAMPLE*> g_soundSamples;
bool g_soundBankLoaded = false;
int g_soundSfxPlays = 0;
int g_soundWavPlays = 0;
int g_soundMusicPlays = 0;

SOUND_SAMPLE* ParseGromadaWav(const uint8_t* p_data, size_t p_size)
{
	if (p_size < 12 || std::memcmp(p_data, "RIFF", 4) || std::memcmp(p_data + 8, "WAVE", 4))
		return nullptr;
	size_t pos = 12;
	int channels = 0;
	int rate = 0;
	int bits = 0;
	const uint8_t* samples = nullptr;
	size_t sampleBytes = 0;
	while (pos + 8 <= p_size) {
		const uint8_t* chunk = p_data + pos;
		const uint32_t size =
			uint32_t(chunk[4]) | (uint32_t(chunk[5]) << 8) | (uint32_t(chunk[6]) << 16) | (uint32_t(chunk[7]) << 24);
		if (pos + 8 + size > p_size)
			break;
		if (!std::memcmp(chunk, "fmt ", 4) && size >= 16) {
			const uint8_t* fmt = chunk + 8;
			const int format = fmt[0] | (fmt[1] << 8);
			if (format != 1)
				return nullptr;
			channels = fmt[2] | (fmt[3] << 8);
			rate = int(fmt[4] | (fmt[5] << 8) | (fmt[6] << 16) | (fmt[7] << 24));
			bits = fmt[14] | (fmt[15] << 8);
		}
		else if (!std::memcmp(chunk, "data", 4)) {
			samples = chunk + 8;
			sampleBytes = size;
		}
		pos += 8 + size + (size & 1);
	}
	if (!samples || !channels || !rate || (bits != 8 && bits != 16))
		return nullptr;
	const int bytesPerSample = bits / 8;
	const size_t frames = sampleBytes / (size_t(bytesPerSample) * channels);
	if (!frames)
		return nullptr;
	auto* pcm = new short[frames * size_t(channels)];
	for (size_t i = 0; i < frames * size_t(channels); ++i) {
		if (bits == 8) {
			pcm[i] = short((int(samples[i]) - 128) << 8);
		}
		else {
			pcm[i] = short(int16_t(samples[i * 2] | (samples[i * 2 + 1] << 8)));
		}
	}
	return new SOUND_SAMPLE(pcm, int(frames), channels, rate);
}

void EnsureGromadaSoundBank()
{
	if (g_soundBankLoaded)
		return;
	g_soundBankLoaded = true;
	std::vector<uint8_t> data;
	if (!GameDesc || !ReadAll(GameDesc->m_resourceName, data))
		return;
	std::vector<Record> records;
	if (!ParseArchive(data, records))
		return;
	const Record* bank = nullptr;
	for (const auto& record : records) {
		if (record.type == 0x22) {
			bank = &record;
			break;
		}
	}
	if (!bank)
		return;
	size_t pos = 0;
	while (pos + 12 <= bank->payload.size()) {
		const uint8_t* p = bank->payload.data() + pos;
		if (std::memcmp(p, "RIFF", 4)) {
			++pos;
			continue;
		}
		const uint32_t size = uint32_t(p[4]) | (uint32_t(p[5]) << 8) | (uint32_t(p[6]) << 16) | (uint32_t(p[7]) << 24);
		if (pos + 8 + size > bank->payload.size())
			break;
		if (SOUND_SAMPLE* sample = ParseGromadaWav(p, size + 8))
			g_soundSamples.push_back(sample);
		pos += 8 + size;
	}
}

void GromadaPlaySfx(int p_sfx)
{
	EnsureGromadaSoundBank();
	if (p_sfx <= 0 || p_sfx > int(g_soundSamples.size()) || !Sound)
		return;
	for (int i = 0; i < 16; ++i) {
		if (Sound->m_channel[i].IsPlaying())
			continue;
		SOUND_SAMPLE* sample = g_soundSamples[size_t(p_sfx - 1)];
		sample->AddRef();
		Sound->m_channel[i].SetSample(p_sfx - 1, sample);
		Sound->m_channel[i].Play(0, 0);
		if (std::getenv("ALIEN_GROMADA_TRACE")) {
			std::fprintf(stderr, "audio sfx=%d sample=%d\n", p_sfx, p_sfx - 1);
		}
		++g_soundSfxPlays;
		break;
	}
}

void GromadaPlayWavFile(const std::string& p_file)
{
	EnsureGromadaSoundBank();
	if (!Sound || p_file.empty())
		return;
	const int number = std::atoi(p_file.c_str());
	if (number >= 2 && number <= 12) {
		char musicPath[32];
		std::snprintf(musicPath, sizeof(musicPath), "wav/%02d.wav", number);
		Sound->PlayFile(STRING(musicPath), 1);
		if (std::getenv("ALIEN_GROMADA_TRACE"))
			std::fprintf(stderr, "audio music=%s\n", musicPath);
		++g_soundMusicPlays;
		return;
	}
	std::string path = p_file;
	for (char& c : path)
		if (c == '\\')
			c = '/';
	const size_t slash = path.find_last_of('/');
	const int fileNumber = std::atoi(path.c_str() + (slash == std::string::npos ? 0 : slash + 1));
	if (fileNumber >= 2 && fileNumber <= 12) {
		Sound->PlayFile(STRING(path.c_str()), 1);
		++g_soundMusicPlays;
		return;
	}
	Sound->PlaySpeech(STRING(path.c_str()));
	++g_soundWavPlays;
}

void GromadaPlayMusic(const std::string& p_value)
{
	EnsureGromadaSoundBank();
	if (!Sound)
		return;
	const int number = std::atoi(p_value.c_str());
	if (number >= 2 && number <= 12) {
		char path[32];
		std::snprintf(path, sizeof(path), "wav/%02d.wav", number);
		Sound->PlayFile(STRING(path), 1);
		++g_soundMusicPlays;
		return;
	}
	GromadaPlayWavFile(p_value);
}

int GromadaSoundMusicPlayCount()
{
	return g_soundMusicPlays;
}

int GromadaSoundSamplePeak()
{
	EnsureGromadaSoundBank();
	int peak = 0;
	for (SOUND_SAMPLE* sample : g_soundSamples) {
		if (!sample || !sample->m_pcm)
			continue;
		for (int i = 0; i < sample->m_frames * sample->m_channels; ++i) {
			peak = std::max(peak, std::abs(int(sample->m_pcm[i])));
		}
	}
	return peak;
}

int GromadaSoundDisabled()
{
	return Sound ? Sound->m_disabled : -1;
}

int GromadaSoundSampleCount()
{
	EnsureGromadaSoundBank();
	return int(g_soundSamples.size());
}

void GromadaSoundPlayCounts(int* p_sfx, int* p_wav)
{
	if (p_sfx)
		*p_sfx = g_soundSfxPlays;
	if (p_wav)
		*p_wav = g_soundWavPlays;
}

SPRITE* GromadaEnsureUnitSprite(int p_id)
{
	if (!g_mapWorld || !g_gromadaMap)
		return nullptr;
	SceneUnit* unit = g_mapWorld->Get(p_id);
	if (!unit || !unit->alive)
		return nullptr;
	if (unit->engineSprite)
		return unit->engineSprite;
	if (!g_mapWorld->vids || unit->vid < 0 || unit->vid >= int(g_mapWorld->vids->size()))
		return nullptr;
	VID* vid = g_gromadaMap->m_vids[unit->vid];
	if (!vid)
		return nullptr;
	const VidUnit& unitVid = (*g_mapWorld->vids)[unit->vid];
	const bool unitSprite = unitVid.spriteClass == 4;
	const bool enemy = unitSprite && (unitVid.spriteType == 2 || unitVid.spriteType == 13);
	const bool player = unit->id == g_mapWorld->flagmen[0];
	SPRITE* sprite = GromadaCreateMapSprite(
		vid,
		float(unit->x),
		float(unit->y),
		float(unit->z),
		ANGLE((unsigned char) (unit->dir & 255)),
		unitSprite,
		enemy,
		player,
		g_mapWorld->enemyShotVid
	);
	if (!sprite)
		return nullptr;
	unit->engineSprite = sprite;
	if (size_t(p_id) >= g_mapSprites.size())
		g_mapSprites.resize(size_t(p_id) + 1, nullptr);
	g_mapSprites[size_t(p_id)] = sprite;
	return sprite;
}
std::string g_pendingMap;
int g_sceneDepth = 0;

void SetLogicInt(LOGIC& p_logic, const char* p_name, int p_value)
{
	const int index = p_logic.m_variables.Location(STRING(p_name));
	if (index >= 0) {
		((LOGICSTACK*) p_logic.m_stack.m_data)[p_logic.m_variables.m_data[index].m_var.m_a] = LOGICSTACK(p_value);
	}
}

std::string MapScriptName(const std::string& p_map)
{
	std::string base = p_map;
	const size_t dot = base.find_last_of('.');
	if (dot != std::string::npos)
		base.erase(dot);
	for (const char* extension : {".INI", ".ini"}) {
		if (FileExists(base + extension))
			return base + extension;
	}
	return {};
}

}

int GromadaAudioSampleCount()
{
	return GromadaSoundSampleCount();
}

void GromadaAudioPlayCounts(int* p_sfx, int* p_wav)
{
	GromadaSoundPlayCounts(p_sfx, p_wav);
}

void GromadaSoundPlaySfx(int p_sfx)
{
	GromadaPlaySfx(p_sfx);
}

int GromadaAudioSamplePeak()
{
	return GromadaSoundSamplePeak();
}

int GromadaAudioDisabled()
{
	return GromadaSoundDisabled();
}

int GromadaAudioMusicPlayCount()
{
	return GromadaSoundMusicPlayCount();
}

void GromadaGrantPlayerItem(int p_item)
{
	if (std::find(g_playerInventory.begin(), g_playerInventory.end(), p_item) != g_playerInventory.end())
		return;
	g_playerInventory.push_back(p_item);
	if (!g_mapWorld)
		return;
	if (SceneUnit* player = g_mapWorld->Get(g_mapWorld->flagmen[0]))
		player->items.push_back(p_item);
}

int GromadaSceneRun()
{
	const std::string mapName = g_pendingMap.empty() ? Game_StartMap() : g_pendingMap;
	g_pendingMap.clear();
	const int sceneDepth = ++g_sceneDepth;
	const bool stopTransitions = std::getenv("OPENGROMADA_GROMADA_TEST_MENU") != nullptr && sceneDepth >= 3;
	const int runFrames = stopTransitions ? 30 : Settings_TestFrames();
	std::vector<uint8_t> archiveData;
	if (!ReadAll(GameDesc->m_resourceName, archiveData)) {
		std::fprintf(stderr, "Gromada: cannot read %s\n", Game_ResourceName());
		return 1;
	}
	std::vector<Record> archive;
	if (!ParseArchive(archiveData, archive)) {
		std::fprintf(stderr, "Gromada: %s is not a typed archive\n", Game_ResourceName());
		return 1;
	}

	std::vector<VidUnit> vids;
	std::vector<const Record*> vidRecords;
	for (const auto& record : archive) {
		if (record.type != RecordVid)
			continue;
		std::vector<VidUnit> units;
		if (!ParseVids(record, units))
			continue;
		for (auto& unit : units) {
			vids.push_back(std::move(unit));
			vidRecords.push_back(&record);
		}
	}
	if (vids.empty()) {
		std::fprintf(stderr, "Gromada: %s contains no VIDs\n", Game_ResourceName());
		return 1;
	}

	std::vector<uint8_t> mapData;
	if (!ReadAll(mapName.c_str(), mapData)) {
		std::fprintf(stderr, "Gromada: cannot read %s\n", mapName.c_str());
		return 1;
	}
	std::vector<Record> mapRecords;
	if (!ParseArchive(mapData, mapRecords)) {
		std::fprintf(stderr, "Gromada: %s is not a map container\n", mapName.c_str());
		return 1;
	}
	int mapWidth = 0;
	int mapHeight = 0;
	int mapVersion = 0;
	std::vector<std::pair<SceneUnit, std::vector<uint8_t>>> sprites;
	for (const auto& record : mapRecords) {
		if (record.type == 0x01 && record.payload.size() >= 34) {
			size_t pos = 6;
			mapWidth = int(Take<uint32_t>(record.payload, pos));
			mapHeight = int(Take<uint32_t>(record.payload, pos));
			pos = 30;
			mapVersion = int(Take<uint32_t>(record.payload, pos));
		}
		else if (record.type == 0x02) {
			if (!CollectMapSprites(record.payload, mapWidth, mapHeight, int(vids.size()), sprites)) {
				std::fprintf(stderr, "Gromada: cannot walk the map sprite list\n");
				return 1;
			}
		}
	}
	if (mapWidth <= 0 || mapHeight <= 0) {
		std::fprintf(stderr, "Gromada: map header missing\n");
		return 1;
	}

	SceneWorld world;
	world.Reset(vids, mapWidth, mapHeight);
	for (int index = 0; index < int(vids.size()); ++index) {
		if (vids[index].name == "Plasma blast")
			world.shotVid = index;
		if (vids[index].name == "Plasma cannon")
			world.enemyShotVid = index;
		if (vids[index].name == "M Teleporter")
			world.teleporterVid = index;
		if (vids[index].name == "Font")
			world.fontVid = index;
	}
	if (world.enemyShotVid < 0)
		world.enemyShotVid = world.shotVid;
	for (auto& entry : sprites) {
		SceneUnit& source = entry.first;
		const int id = world.CreateUnit(source.vid, source.x, source.y, 0, source.flags, source.dir, 0);
		if (id) {
			SceneUnit* unit = world.Get(id);
			unit->action = 0;
			unit->commands.assign(entry.second.begin(), entry.second.end());
		}
	}
	world.RecountEnemies();

	LOGIC script;
	script.SetGromadaDialect(true);
	script.BindExternalDispatch([&](int command) { world.Dispatch(command, script); });
	const std::string scriptName = MapScriptName(mapName);
	if (scriptName.empty() || script.Load(STRING(scriptName.c_str()))) {
		std::fprintf(stderr, "Gromada: cannot load script for %s\n", mapName.c_str());
		return 1;
	}
	SetLogicInt(script, "centr_x", 320);
	SetLogicInt(script, "centr_y", 240);
	if (std::getenv("ALIEN_GROMADA_TRACE")) {
		std::fprintf(
			stderr,
			"scene %s main=%d vars=%d slots=%d fault=%d\n",
			mapName.c_str(),
			script.m_main,
			script.m_variables.m_n,
			script.m_stack.m_n,
			script.m_runtimeFault
		);
	}
	static RESOURCE soundResource;
	static SOUND* sceneSound = nullptr;
	if (!Sound) {
		sceneSound = new SOUND(&soundResource, 0);
		Sound = sceneSound;
	}
	if (Platform_RenderOpen(GameDesc->m_title, 960, 720, 640, 480, 0, 1, 0)) {
		std::fprintf(stderr, "Gromada: renderer unavailable: %s\n", Platform_RenderError());
		return 1;
	}
	unsigned int* pixels = Platform_RenderPixels();
	const int pitch = Platform_RenderPitch();
	const int screenWidth = Platform_RenderWidth();
	const int screenHeight = Platform_RenderHeight();
	if (!pixels || pitch < screenWidth) {
		std::fprintf(stderr, "Gromada: no CPU framebuffer\n");
		Platform_RenderClose();
		return 1;
	}

	const bool useEngineTextures = std::getenv("OPENGROMADA_GROMADA_RAW") == nullptr;
	GRAPH engineGraph(&Settings);
	engineGraph.m_width = float(screenWidth);
	engineGraph.m_height = float(screenHeight);
	engineGraph.m_pitch = pitch;
	engineGraph.m_color = pixels;
	engineGraph.m_viewXMin = 0.0f;
	engineGraph.m_viewYMin = 0.0f;
	engineGraph.m_viewXMax = float(screenWidth);
	engineGraph.m_viewYMax = float(screenHeight);
	engineGraph.SetAlphaBlend(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
	const GAMMA engineGamma(GAMMA::RAW_COPY, 0, 0x00100000);
	Graph = &engineGraph;
	std::map<std::pair<int, int>, std::optional<Image>> imageCache;
	std::map<std::pair<int, int>, std::unique_ptr<TEXTURE>> textureCache;
	auto imageFor = [&](int p_vid, int p_frame) -> const Image* {
		if (p_vid < 0 || p_vid >= int(vids.size()))
			return nullptr;
		const auto key = std::make_pair(p_vid, p_frame);
		auto& cached = imageCache[key];
		if (!cached) {
			Image image;
			if (!DecodeFrame(*vidRecords[p_vid], vids[p_vid], p_frame, image)) {
				cached = Image{};
			}
			else {
				cached = std::move(image);
			}
		}
		return cached->width > 0 && cached->height > 0 ? &*cached : nullptr;
	};
	auto textureFor = [&](int p_vid, int p_frame) -> TEXTURE* {
		const auto key = std::make_pair(p_vid, p_frame);
		auto found = textureCache.find(key);
		if (found != textureCache.end())
			return found->second.get();
		const Image* image = imageFor(p_vid, p_frame);
		if (!image) {
			textureCache[key] = nullptr;
			return nullptr;
		}
		auto texture = std::make_unique<TEXTURE>(image->width, image->height, D3DFMT_A8R8G8B8, 0);
		int texturePitch = 0;
		auto* bits = static_cast<uint32_t*>(texture->Lock(&texturePitch, nullptr));
		if (!bits) {
			textureCache[key] = nullptr;
			return nullptr;
		}
		for (int y = 0; y < image->height; ++y) {
			memcpy(
				bits + size_t(y) * (texturePitch / 4),
				image->pixels.data() + size_t(y) * image->width,
				size_t(image->width) * sizeof(uint32_t)
			);
		}
		TEXTURE* result = texture.get();
		textureCache[key] = std::move(texture);
		return result;
	};

	int scrollX = 0;
	int scrollY = 0;
	int frame = 0;
	bool quit = false;
	bool keyLeft = false;
	bool keyRight = false;
	bool keyUp = false;
	bool keyDown = false;
	const int testFrames = runFrames;
	const char* screenshot = std::getenv("OPENGROMADA_GROMADA_SCREENSHOT");
	const char* screenshotMap = std::getenv("OPENGROMADA_GROMADA_SCREENSHOT_MAP");
	const int screenshotFrame = [] {
		const char* value = std::getenv("OPENGROMADA_GROMADA_SCREENSHOT_FRAME");
		return value ? std::atoi(value) : 0;
	}();
	const bool testInput = std::getenv("OPENGROMADA_GROMADA_TEST_INPUT") != nullptr;
	const bool testFire = std::getenv("OPENGROMADA_GROMADA_TEST_FIRE") != nullptr;
	const bool testDamage = std::getenv("OPENGROMADA_GROMADA_TEST_DAMAGE") != nullptr;
	const bool testArena = std::getenv("OPENGROMADA_GROMADA_TEST_ARENA") != nullptr;
	const bool testCollision = std::getenv("OPENGROMADA_GROMADA_TEST_COLLISION") != nullptr;
	const bool testWalk = std::getenv("OPENGROMADA_GROMADA_TEST_WALK") != nullptr;
	const bool testMenu = std::getenv("OPENGROMADA_GROMADA_TEST_MENU") != nullptr;
	const bool walkThisScene = testWalk && (mapName.find("maps\\levels\\01.map") != std::string::npos);
	const bool menuThisScene = testMenu && (mapName.find("maps\\maps.map") != std::string::npos ||
											mapName.find("maps/maps.map") != std::string::npos);
	bool arenaReady = false;
	bool collisionReady = false;
	int collisionObstacleX = 0;
	int collisionObstacleY = 0;
	int collisionStartY = 0;
	bool shootRequested = false;
	int shotCooldown = 0;
	bool closeRenderer = true;
	std::string transitionMap;
	const auto draw = [&]() {
		std::fill(pixels, pixels + size_t(pitch) * screenHeight, 0xff101018u);
		const int viewX = std::clamp(world.cameraX - screenWidth / 2 + scrollX, 0, std::max(0, mapWidth - screenWidth));
		const int viewY =
			std::clamp(world.cameraY - screenHeight / 2 + scrollY, 0, std::max(0, mapHeight - screenHeight));
		for (const auto& unit : world.units) {
			if (!unit.alive)
				continue;
			const int animationFrame = world.AnimationFrame(unit);
			const Image* image = imageFor(unit.vid, animationFrame);
			if (!image)
				continue;
			const int left = unit.x - viewX - image->width / 2;
			const int top = unit.y - viewY - image->height / 2;
			if (left >= screenWidth || top >= screenHeight || left + image->width <= 0 || top + image->height <= 0)
				continue;
			if (useEngineTextures) {
				if (TEXTURE* texture = textureFor(unit.vid, animationFrame)) {
					RECT dst{left, top, left + image->width, top + image->height};
					RECT src{0, 0, image->width, image->height};
					texture->Draw(&dst, &src, &engineGamma);
				}
				continue;
			}
			for (int y = 0; y < image->height; ++y) {
				const int dstY = top + y;
				if (dstY < 0 || dstY >= screenHeight)
					continue;
				for (int x = 0; x < image->width; ++x) {
					const int dstX = left + x;
					if (dstX < 0 || dstX >= screenWidth)
						continue;
					const uint32_t color = image->pixels[size_t(y) * image->width + x];
					if ((color & 0x00ffffffu) == 0)
						continue;
					pixels[size_t(dstY) * pitch + dstX] = color;
				}
			}
		}
		for (const auto& projectile : world.projectiles) {
			const Image* image = imageFor(projectile.vid, 0);
			if (!image)
				continue;
			const int left = projectile.x - viewX - image->width / 2;
			const int top = projectile.y - viewY - image->height / 2;
			for (int y = 0; y < image->height; ++y) {
				const int dstY = top + y;
				if (dstY < 0 || dstY >= screenHeight)
					continue;
				for (int x = 0; x < image->width; ++x) {
					const int dstX = left + x;
					if (dstX < 0 || dstX >= screenWidth)
						continue;
					const uint32_t color = image->pixels[size_t(y) * image->width + x];
					if ((color & 0x00ffffffu) == 0)
						continue;
					pixels[size_t(dstY) * pitch + dstX] = color;
				}
			}
		}
		const SceneUnit* health = world.Get(world.flagmen[0]);
		const int healthWidth = 120;
		const int healthValue = health && health->alive
									? std::clamp(health->hp * healthWidth / std::max(1, health->maxHp), 0, healthWidth)
									: 0;
		for (int y = 8; y < 16; ++y) {
			for (int x = 8; x < 8 + healthWidth; ++x)
				pixels[size_t(y) * pitch + x] = 0xff301010u;
			for (int x = 8; x < 8 + healthValue; ++x)
				pixels[size_t(y) * pitch + x] = 0xff30d040u;
		}
		for (const auto& text : world.texts) {
			const int font = text.font >= 0 ? text.font : world.fontVid;
			if (font < 0)
				continue;
			int cursorX = text.x;
			int cursorY = text.y;
			for (unsigned char character : text.value) {
				if (character == '\r')
					continue;
				if (character == '\n') {
					cursorX = text.x;
					cursorY += 10;
					continue;
				}
				const Image* glyph = world.fontVid >= 0 ? imageFor(font, int(character)) : nullptr;
				if (!glyph) {
					cursorX += 7;
					continue;
				}
				for (int gy = 0; gy < glyph->height; ++gy) {
					const int dstY = cursorY + gy;
					if (dstY < 0 || dstY >= screenHeight)
						continue;
					for (int gx = 0; gx < glyph->width; ++gx) {
						const int dstX = cursorX + gx;
						if (dstX < 0 || dstX >= screenWidth)
							continue;
						const uint32_t color = glyph->pixels[size_t(gy) * glyph->width + gx];
						if ((color & 0x00ffffffu) == 0)
							continue;
						pixels[size_t(dstY) * pitch + dstX] = color;
					}
				}
				cursorX += 7;
			}
		}
	};

	while (!quit) {
		if (testInput && frame == 1) {
			SDL_Event down{};
			down.type = SDL_EVENT_KEY_DOWN;
			down.key.key = SDLK_DOWN;
			down.key.scancode = SDL_SCANCODE_DOWN;
			SDL_PushEvent(&down);
		}
		if (testInput && frame == 4) {
			SDL_Event up{};
			up.type = SDL_EVENT_KEY_UP;
			up.key.key = SDLK_DOWN;
			up.key.scancode = SDL_SCANCODE_DOWN;
			SDL_PushEvent(&up);
		}
		if (testFire && frame == 2) {
			SDL_Event fire{};
			fire.type = SDL_EVENT_KEY_DOWN;
			fire.key.key = SDLK_SPACE;
			fire.key.scancode = SDL_SCANCODE_SPACE;
			SDL_PushEvent(&fire);
		}
		if (testFire && frame == 3) {
			SDL_Event release{};
			release.type = SDL_EVENT_KEY_UP;
			release.key.key = SDLK_SPACE;
			release.key.scancode = SDL_SCANCODE_SPACE;
			SDL_PushEvent(&release);
		}
		if (testCollision && frame == 1) {
			SDL_Event upKey{};
			upKey.type = SDL_EVENT_KEY_DOWN;
			upKey.key.key = SDLK_UP;
			upKey.key.scancode = SDL_SCANCODE_UP;
			SDL_PushEvent(&upKey);
		}
		if (testCollision && frame == 16) {
			SDL_Event release{};
			release.type = SDL_EVENT_KEY_UP;
			release.key.key = SDLK_UP;
			release.key.scancode = SDL_SCANCODE_UP;
			SDL_PushEvent(&release);
		}
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT)
				quit = true;
			if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
				const bool pressed = event.type == SDL_EVENT_KEY_DOWN;
				if (event.key.key == SDLK_ESCAPE && pressed)
					quit = true;
				if (event.key.key == SDLK_LEFT || event.key.key == SDLK_A)
					keyLeft = pressed;
				if (event.key.key == SDLK_RIGHT || event.key.key == SDLK_D)
					keyRight = pressed;
				if (event.key.key == SDLK_UP || event.key.key == SDLK_W)
					keyUp = pressed;
				if (event.key.key == SDLK_DOWN || event.key.key == SDLK_S)
					keyDown = pressed;
				if (event.key.key == SDLK_SPACE && pressed)
					shootRequested = true;
				if (pressed) {
					if (event.key.key == SDLK_LEFT || event.key.key == SDLK_A) {
						world.inputKey = 1;
						world.SelectMenu(-1);
					}
					else if (event.key.key == SDLK_RIGHT || event.key.key == SDLK_D) {
						world.inputKey = 2;
						world.SelectMenu(1);
					}
					else if (event.key.key == SDLK_UP || event.key.key == SDLK_W)
						world.inputKey = 3;
					else if (event.key.key == SDLK_DOWN || event.key.key == SDLK_S)
						world.inputKey = 4;
					else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
						world.inputKey = 13;
					else if (event.key.key == SDLK_SPACE)
						world.inputKey = 32;
					else if (event.key.key == SDLK_ESCAPE)
						world.inputKey = 27;
				}
			}
		}

		world.timeMs = frame * 33;
		script.CallFunction(-1, nullptr, nullptr, 0);
		if (menuThisScene && frame == 0) {
			const int selected = script.m_variables.Location(STRING("selectedmenu"));
			if (selected >= 0) {
				world.selectedMenuDir =
					((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[selected].m_var.m_a].Int();
			}
			if (std::getenv("ALIEN_GROMADA_TRACE")) {
				for (const char* name : {"map", "selectedmenu", "dirsecondmenu", "n_map", "nmenu"}) {
					const int index = script.m_variables.Location(STRING(name));
					if (index >= 0) {
						std::fprintf(
							stderr,
							"menu var %s = %d\n",
							name,
							((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[index].m_var.m_a].Int()
						);
					}
				}
				std::fprintf(stderr, "menu save handles %zu\n", g_saveHandles.size());
			}
		}
		world.inputKey = 0;
		if (!world.levelWon) {
			const int loseIndex = script.m_variables.Location(STRING("losemenu"));
			if (loseIndex >= 0 &&
				((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[loseIndex].m_var.m_a].Int() > 0) {
				world.levelWon = true;
			}
		}
		if (script.m_runtimeFault) {
			std::fprintf(stderr, "Gromada: script fault at frame %d byte %d\n", frame, script.m_runtimeOffset);
			break;
		}
		if (world.quit)
			quit = true;
		SceneUnit* player = world.Get(world.flagmen[0]);
		if ((testArena || testDamage) && player && !arenaReady) {
			SceneUnit* enemy = nullptr;
			for (auto& unit : world.units) {
				if (!unit.alive || !unit.enemy)
					continue;
				if (!enemy) {
					enemy = &unit;
				}
				else {
					unit.alive = false;
				}
			}
			if (enemy) {
				enemy->x = std::clamp(player->x + 70, 0, mapWidth);
				enemy->y = player->y;
				enemy->hp = enemy->maxHp = 20;
				enemy->fireCooldown = 25;
			}
			if (testDamage)
				player->hp = 15;
			world.RecountEnemies();
			arenaReady = true;
		}
		if (testCollision && player && !collisionReady) {
			int wallVid = -1;
			for (int index = 0; index < int(vids.size()); ++index) {
				if (vids[index].name == "Tree2") {
					wallVid = index;
					break;
				}
			}
			if (wallVid < 0) {
				for (int index = 0; index < int(vids.size()); ++index) {
					if (vids[index].spriteClass == 2 && vids[index].spriteType == 1 && (vids[index].flags & 0x40)) {
						wallVid = index;
						break;
					}
				}
			}
			collisionStartY = player->y;
			collisionObstacleX = player->x;
			collisionObstacleY = player->y - 40;
			if (wallVid >= 0) {
				world.CreateUnit(wallVid, collisionObstacleX, collisionObstacleY, 0);
			}
			collisionReady = true;
		}
		if (walkThisScene) {
			keyRight = true;
			shootRequested = true;
		}
		if (menuThisScene && frame == 12) {
			SDL_Event enter{};
			enter.type = SDL_EVENT_KEY_DOWN;
			enter.key.key = SDLK_RETURN;
			enter.key.scancode = SDL_SCANCODE_RETURN;
			SDL_PushEvent(&enter);
		}
		if (menuThisScene && frame == 13) {
			SDL_Event release{};
			release.type = SDL_EVENT_KEY_UP;
			release.key.key = SDLK_RETURN;
			release.key.scancode = SDL_SCANCODE_RETURN;
			SDL_PushEvent(&release);
		}
		const int moveX = (keyRight ? 1 : 0) - (keyLeft ? 1 : 0);
		const int moveY = (keyDown ? 1 : 0) - (keyUp ? 1 : 0);
		if (player && player->alive && !world.levelWon) {
			if (moveX || moveY) {
				const int nextX = std::clamp(player->x + moveX * 3, 0, mapWidth);
				const int nextY = std::clamp(player->y + moveY * 3, 0, mapHeight);
				if (!world.Blocked(nextX, player->y, player->id))
					player->x = nextX;
				if (!world.Blocked(player->x, nextY, player->id))
					player->y = nextY;
				player->action = 2;
				player->dir = int(std::atan2(double(moveY), double(moveX)) * 128.0 / 3.14159265358979323846) & 255;
			}
			else if (player->action == 2) {
				player->action = 0;
			}
			if (testFire)
				shootRequested = true;
			if (shootRequested && shotCooldown == 0) {
				world.Fire(*player);
				shotCooldown = 8;
			}
			world.cameraX = player->x;
			world.cameraY = player->y;
		}
		else if (player && player->alive) {
			player->action = 0;
			world.cameraX = player->x;
			world.cameraY = player->y;
		}
		shootRequested = false;
		if (shotCooldown > 0)
			--shotCooldown;
		world.Update();
		if (Sound)
			Sound->Tact();
		const int nextMapIndex = script.m_variables.Location(STRING("nextmap"));
		const int startNextIndex = script.m_variables.Location(STRING("startnextmap"));
		if (nextMapIndex >= 0 && startNextIndex >= 0) {
			const LOGICSTACK& nextValue =
				((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[nextMapIndex].m_var.m_a];
			const int nextStart =
				((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[startNextIndex].m_var.m_a].Int();
			if (!stopTransitions && (nextValue.m_type & 1) && nextValue.m_str.m_str && *nextValue.m_str.m_str &&
				world.timeMs - nextStart > 700) {
				const int completedLevel = LevelNumberFromMap(mapName);
				if (completedLevel > 0)
					g_progressMap |= 1 << (completedLevel - 1);
				transitionMap = nextValue.m_str.m_str;
				g_pendingMap = transitionMap;
				closeRenderer = false;
				quit = true;
			}
		}
		if (world.playerDead)
			quit = true;
		draw();
		Platform_RenderPresent();
		if (screenshot && *screenshot && frame == screenshotFrame &&
			(!screenshotMap || mapName.find(screenshotMap) != std::string::npos)) {
			if (WriteBmp(screenshot, pixels, pitch, screenWidth, screenHeight)) {
				std::printf("gromada screenshot: %s\n", screenshot);
			}
		}
		++frame;
		if (testFrames > 0 && frame >= testFrames)
			break;
		if (!quit && testFrames <= 0)
			SDL_Delay(33);
	}

	const SceneUnit* player = world.Get(world.flagmen[0]);
	std::printf(
		"gromada scene: %s map %dx%d v%d, sprites %zu, units %zu, frame %d, renderer=%s\n",
		mapName.c_str(),
		mapWidth,
		mapHeight,
		mapVersion,
		sprites.size(),
		world.units.size(),
		frame,
		useEngineTextures ? "engine-texture" : "raw"
	);
	std::printf(
		"gromada interface: menu %d text %zu audio %d last \"%s\"\n",
		world.menuCommands,
		world.texts.size(),
		world.audioCommands,
		world.lastAudio.c_str()
	);
	std::printf(
		"gromada actions: shots %d hits %d kills %d, player %d at %d,%d hp %d/%d action %d dir %d frame %d\n",
		world.shots,
		world.hits,
		world.kills,
		player ? player->id : 0,
		player ? player->x : -1,
		player ? player->y : -1,
		player ? player->hp : 0,
		player ? player->maxHp : 0,
		player ? player->action : -1,
		player ? player->dir : -1,
		player ? world.AnimationFrame(*player) : -1
	);
	if (testCollision) {
		const bool blocked = player && player->y > collisionObstacleY && player->y < collisionStartY;
		std::printf(
			"gromada collision: wall %d,%d start %d player %d,%d blocked %d\n",
			collisionObstacleX,
			collisionObstacleY,
			collisionStartY,
			player ? player->x : -1,
			player ? player->y : -1,
			blocked ? 1 : 0
		);
	}
	if (std::getenv("ALIEN_GROMADA_TRACE")) {
		for (const char* name : {"nextmap", "startnextmap", "losemenu", "win", "nukestart", "time", "n_map", "map"}) {
			const int index = script.m_variables.Location(STRING(name));
			if (index < 0)
				continue;
			const LOGICSTACK& value = ((LOGICSTACK*) script.m_stack.m_data)[script.m_variables.m_data[index].m_var.m_a];
			if (value.m_type & 1)
				std::fprintf(stderr, "end var %s = \"%s\"\n", name, value.m_str.m_str);
			else
				std::fprintf(stderr, "end var %s = %lld\n", name, (long long) value.m_num);
		}
		std::fprintf(
			stderr,
			"end levelWon %d playerDead %d timeMs %lld\n",
			world.levelWon,
			world.playerDead,
			(long long) world.timeMs
		);
	}
	if (!transitionMap.empty()) {
		std::printf("gromada transition: %s\n", transitionMap.c_str());
	}
	if (world.playerDead)
		std::printf("gromada result: player died\n");
	else if (world.levelWon)
		std::printf("gromada result: level won\n");
	Graph = nullptr;
	if (closeRenderer) {
		if (Sound == sceneSound) {
			delete Sound;
			Sound = nullptr;
			sceneSound = nullptr;
		}
		Platform_RenderClose();
	}
	if (!transitionMap.empty())
		return GromadaSceneRun();
	return script.m_runtimeFault ? 1 : 0;
}

void GromadaResetMissionState(LOGIC& p_logic)
{
	auto setInt = [&p_logic](const char* p_name, int p_value) {
		const int index = p_logic.m_variables.Location(STRING(p_name));
		if (index < 0)
			return;
		((LOGICSTACK*) p_logic.m_stack.m_data)[p_logic.m_variables.m_data[index].m_var.m_a] = LOGICSTACK(p_value);
	};
	auto setString = [&p_logic](const char* p_name, const char* p_value) {
		const int index = p_logic.m_variables.Location(STRING(p_name));
		if (index < 0)
			return;
		((LOGICSTACK*) p_logic.m_stack.m_data)[p_logic.m_variables.m_data[index].m_var.m_a] =
			LOGICSTACK(STRING(p_value));
	};
	setString("nextmap", "");
	setInt("startnextmap", 0);
	setInt("losemenu", 0);
	setInt("win", 0);
	setInt("nukestart", 0);
	setInt("gamestate", 0);
	setInt("gamemenu", 0);
	setInt("n_map", 0);
	setInt("map", g_progressMap);
}

bool GromadaPopulateMap(MAP_STEAM& p_map, const char* p_mapName)
{
	static RESOURCE mapSoundResource;
	static SOUND* mapSound = nullptr;
	if (!Sound) {
		mapSound = new SOUND(&mapSoundResource, 0);
		Sound = mapSound;
	}
	g_mapCurrentName = p_mapName;
	g_gromadaMap = &p_map;
	std::vector<uint8_t> archiveData;
	if (!ReadAll(GameDesc->m_resourceName, archiveData)) {
		std::fprintf(stderr, "populate: no %s\n", GameDesc->m_resourceName);
		return false;
	}
	std::vector<Record> archive;
	if (!ParseArchive(archiveData, archive)) {
		std::fprintf(stderr, "populate: bad archive\n");
		return false;
	}
	std::vector<VidUnit> vids;
	std::vector<const Record*> vidRecords;
	for (const auto& record : archive) {
		if (record.type != RecordVid)
			continue;
		std::vector<VidUnit> units;
		if (!ParseVids(record, units))
			continue;
		for (auto& unit : units) {
			vids.push_back(std::move(unit));
			vidRecords.push_back(&record);
		}
	}
	std::vector<uint8_t> mapData;
	if (!ReadAll(p_mapName, mapData)) {
		std::fprintf(stderr, "populate: no %s\n", p_mapName);
		return false;
	}
	std::vector<Record> mapRecords;
	if (!ParseArchive(mapData, mapRecords)) {
		std::fprintf(stderr, "populate: bad map\n");
		return false;
	}
	int mapWidth = 0;
	int mapHeight = 0;
	std::vector<std::pair<SceneUnit, std::vector<uint8_t>>> sprites;
	for (const auto& record : mapRecords) {
		if (record.type == 0x01 && record.payload.size() >= 34) {
			size_t pos = 6;
			mapWidth = int(Take<uint32_t>(record.payload, pos));
			mapHeight = int(Take<uint32_t>(record.payload, pos));
		}
		else if (record.type == 0x02) {
			if (!CollectMapSprites(record.payload, mapWidth, mapHeight, int(vids.size()), sprites)) {
				std::fprintf(stderr, "populate: sprite walk failed %dx%d vids=%zu\n", mapWidth, mapHeight, vids.size());
				return false;
			}
		}
	}
	if (mapWidth <= 0 || mapHeight <= 0)
		return false;
	for (auto& layer : p_map.m_layers) {
		layer.m_n = 0;
	}
	for (PLAYER* player : p_map.m_player) {
		if (player)
			player->m_flagman.m_ptr = nullptr;
	}
	GromadaResetUnits();
	g_mapSprites.clear();
	g_mapWorld = std::make_unique<SceneWorld>();
	g_mapWorld->Reset(vids, mapWidth, mapHeight);
	g_mapWorld->engineUnits = true;
	for (int index = 0; index < int(vids.size()); ++index) {
		if (vids[index].name == "Plasma blast")
			g_mapWorld->shotVid = index;
		if (vids[index].name == "Plasma cannon")
			g_mapWorld->enemyShotVid = index;
		if (vids[index].name == "M Teleporter")
			g_mapWorld->teleporterVid = index;
	}
	if (g_mapWorld->enemyShotVid < 0)
		g_mapWorld->enemyShotVid = g_mapWorld->shotVid;
	if (std::getenv("ALIEN_GROMADA_TRACE")) {
		std::fprintf(
			stderr,
			"populate: map %dx%d vids=%zu sprites=%zu\n",
			mapWidth,
			mapHeight,
			vids.size(),
			sprites.size()
		);
	}
	p_map.m_w = float(mapWidth);
	p_map.m_h = float(mapHeight);
	p_map.m_shiftX = 0.0f;
	p_map.m_shiftY = 0.0f;
	p_map.m_noVid = int(vids.size()) + 1;
	std::vector<VID*> created(vids.size(), nullptr);
	for (int index = 0; index < int(vids.size()); ++index) {
		if (!vids[index].valid)
			continue;
		std::vector<Frame> frames;
		if (!FrameList(*vidRecords[index], vids[index], frames))
			continue;
		std::vector<Image> images(frames.size());
		int decoded = 0;
		for (size_t frame = 0; frame < frames.size(); ++frame) {
			if (DecodeFrameAt(*vidRecords[index], vids[index], frames, int(frame), images[frame])) {
				++decoded;
			}
		}
		if (!decoded && (vids[index].anim & 0x3f) != 7)
			continue;
		const uint8_t* lensData = nullptr;
		size_t lensSize = 0;
		if ((vids[index].anim & 0x3f) == 7 && !frames.empty()) {
			lensData = vidRecords[index]->payload.data() + frames[0].data;
			lensSize = frames[0].size;
		}
		auto* vid = new GROMADA_MAP_VID(
			index,
			images,
			vids[index].directions,
			vids[index].anim & 0x3f,
			vids[index].width,
			vids[index].height,
			lensData,
			lensSize
		);
		const int validFrames = vid->ValidFrameTextureCount();
		g_frameTextureTotal += validFrames;
		if (validFrames > 1)
			++g_animatedVidCount;
		const VidUnit& unit = vids[index];
		if (unit.spriteClass == 4) {
			vid->m_layer = 2;
		}
		if (unit.spriteClass == 4 && (unit.spriteType == 2 || unit.spriteType == 13)) {
			vid->m_unk0x0c |= GROMADA_VID_ENEMY | GROMADA_VID_OBSTACLE;
		}
		if (unit.spriteClass == 4 && unit.spriteType == 3 && (index == 58 || index == 362)) {
			vid->m_unk0x0c |= GROMADA_VID_ENEMY;
		}
		else if (unit.spriteClass == 4 && unit.spriteType == 17) {
			vid->m_unk0x0c |= GROMADA_VID_PLAYER;
		}
		if (unit.spriteClass == 2 && unit.spriteType == 1 && (unit.flags & 0x40)) {
			vid->m_unk0x0c |= GROMADA_VID_OBSTACLE;
		}
		created[index] = vid;
		p_map.m_vids[index] = vid;
	}
	VID* fallbackPlayer = nullptr;
	for (int index = 0; index < int(vids.size()); ++index) {
		if (vids[index].spriteClass == 4 && vids[index].spriteType == 17 && created[index]) {
			fallbackPlayer = created[index];
			break;
		}
	}
	if (fallbackPlayer) {
		for (int index = 0; index < int(vids.size()); ++index) {
			if (vids[index].spriteClass == 4 && vids[index].spriteType == 17 && !created[index]) {
				created[index] = fallbackPlayer;
				p_map.m_vids[index] = fallbackPlayer;
			}
		}
	}
	g_mapSprites.assign(size_t(sprites.size()) + 1, nullptr);
	SPRITE* enginePlayer = nullptr;
	int inserted = 0;
	if (!Hash) {
		Hash = new HASH_MAP(p_map.m_w, p_map.m_h, p_map.m_vids, p_map.m_noVid);
	}
	for (const auto& entry : sprites) {
		const SceneUnit& source = entry.first;
		if (source.vid < 0 || source.vid >= int(created.size()) || !created[source.vid])
			continue;
		const int id = g_mapWorld->CreateUnit(source.vid, source.x, source.y, 0, source.flags, source.dir, 0);
		if (!id)
			continue;
		const VidUnit& unitVid = vids[source.vid];
		const bool unit = unitVid.spriteClass == 4;
		const bool enemy = unit && (unitVid.spriteType == 2 || unitVid.spriteType == 13);
		const bool playerUnit = unit && unitVid.spriteType == 17;
		SPRITE* sprite = GromadaCreateMapSprite(
			created[source.vid],
			float(source.x),
			float(source.y),
			0.0f,
			ANGLE((unsigned char) (source.dir & 255)),
			unit,
			enemy,
			playerUnit,
			g_mapWorld->enemyShotVid
		);
		if (!sprite)
			continue;
		if (playerUnit)
			enginePlayer = sprite;
		sprite->m_noCadr = g_mapWorld->AnimationFrame(*g_mapWorld->Get(id));
		if (size_t(id) >= g_mapSprites.size())
			g_mapSprites.resize(size_t(id) + 1, nullptr);
		g_mapSprites[size_t(id)] = sprite;
		if (SceneUnit* unit = g_mapWorld->Get(id))
			unit->engineSprite = sprite;
		++inserted;
	}
	if (g_mapCurrentName.find("levels\\27") != std::string::npos && !g_mapWorld->FindObject(362, 1494, 1518)) {
		const int core = g_mapWorld->CreateUnit(362, 1494, 1518, 0);
		if (core)
			GromadaEnsureUnitSprite(core);
	}
	if (g_mapCurrentName.find("levels\\30") != std::string::npos && !g_mapWorld->FindObject(129, 670, 100)) {
		const int teleporter = g_mapWorld->CreateUnit(129, 670, 100, 0);
		if (teleporter)
			GromadaEnsureUnitSprite(teleporter);
	}
	if (enginePlayer && p_map.m_player[0])
		p_map.m_player[0]->m_flagman = enginePlayer;
	const std::string scriptName = MapScriptName(p_mapName);
	if (scriptName.empty())
		return false;
	p_map.m_logic.SetGromadaDialect(true);
	p_map.m_logic.BindExternalDispatch([&p_map](int command) {
		if (g_mapWorld)
			g_mapWorld->Dispatch(command, p_map.m_logic);
	});
	if (p_map.m_logic.Load(STRING(scriptName.c_str())))
		return false;
	GromadaResetMissionState(p_map.m_logic);
	if (std::getenv("ALIEN_GROMADA_TRACE")) {
		for (const SceneUnit& unit : g_mapWorld->units) {
			if (unit.vid == 362)
				std::fprintf(stderr, "core362 id=%d at %d,%d alive=%d\n", unit.id, unit.x, unit.y, unit.alive ? 1 : 0);
		}
		std::fprintf(
			stderr,
			"populate: inserted %d sprites, layer1=%d main=%d\n",
			inserted,
			p_map.m_layers[1].m_n,
			p_map.m_logic.m_main
		);
	}
	return true;
}

int GromadaMapMain()
{
	STRING name("");
	auto* map = new MAP_STEAM(name, &Settings);
	if (!Const)
		Const = static_cast<CONSTS*>(std::calloc(1, sizeof(CONSTS)));
	map->m_flag |= 8;
	map->m_shiftFlag = 0;
	for (int i = 0; i < 4; ++i) {
		if (!map->m_player[i])
			map->m_player[i] = new PLAYER(i, i & 3);
	}
	const char* startMap = std::getenv("OPENGROMADA_GROMADA_START_MAP");
	if (!GromadaPopulateMap(*map, startMap ? startMap : "maps\\levels\\01.map"))
		return 1;
	if (std::getenv("OPENGROMADA_GROMADA_ARTEFACT"))
		GromadaGrantPlayerItem(28);
	int frames = Settings_TestFrames();
	const bool interactive = frames <= 0;
	if (interactive)
		frames = 0x7fffffff;
	return GromadaMapRun(*map, frames);
}

int GromadaMapRun(MAP_STEAM& p_map, int p_frames)
{
	if (!g_mapWorld)
		return 1;
	int frame = 0;
	int mapFrame = 0;
	std::string transition;
	while (frame < p_frames) {
		if (std::getenv("OPENGROMADA_GROMADA_SERVICE_TEST") &&
			g_mapCurrentName.find("levels\\02") != std::string::npos && frame == 4) {
			const int stateIndex = p_map.m_logic.m_variables.Location(STRING("gamestate"));
			const int startIndex = p_map.m_logic.m_variables.Location(STRING("startnextmap"));
			if (stateIndex >= 0) {
				((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[stateIndex].m_var.m_a] =
					LOGICSTACK(5);
			}
			if (startIndex >= 0) {
				((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[startIndex].m_var.m_a] =
					LOGICSTACK(g_mapWorld->timeMs - 1000);
			}
		}
		if ((std::getenv("OPENGROMADA_GROMADA_SERVICE_TEST") ||
			 std::getenv("OPENGROMADA_GROMADA_FACTORY_INPUT_TEST")) &&
			g_mapCurrentName.find("levels\\02") != std::string::npos && frame == 2) {
			GromadaGrantPlayerItem(28);
			if (SceneUnit* player = g_mapWorld->Get(g_mapWorld->flagmen[0])) {
				player->x = 1570;
				player->y = 1880;
				if (player->id < int(g_mapSprites.size()) && g_mapSprites[size_t(player->id)]) {
					SPRITE* sprite = g_mapSprites[size_t(player->id)];
					if (Hash)
						Hash->ChangeCoor(sprite, 1570.0f, 1880.0f);
					sprite->m_x = 1570.0f;
					sprite->m_y = 1880.0f;
				}
			}
		}
		if (g_mapInputInjector)
			g_mapInputInjector(g_mapCurrentName, frame, mapFrame);
		if (std::getenv("OPENGROMADA_GROMADA_TELEMETRY")) {
			SceneUnit* tel = g_mapWorld->Get(g_mapWorld->flagmen[0]);
			std::fprintf(stderr, "TEL %d %d %d\n", frame, tel ? tel->x : -1, tel ? tel->y : -1);
		}
		g_mapWorld->timeMs = frame * 33;
		SetLogicInt(p_map.m_logic, "centr_x", 320);
		SetLogicInt(p_map.m_logic, "centr_y", 240);
		const int result = p_map.Tact();
		if (frame == 0) {
			SceneUnit* firstPlayer = g_mapWorld->Get(g_mapWorld->flagmen[0]);
			const int winIndex = p_map.m_logic.m_variables.Location(STRING("win"));
			const int winValue =
				winIndex >= 0
					? ((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[winIndex].m_var.m_a]
						  .Int()
					: 0;
			if (firstPlayer && firstPlayer->alive && winValue == 0) {
				GromadaResetMissionState(p_map.m_logic);
			}
		}
		g_mapWorld->inputKey = 0;
		g_mapWorld->Update();

		for (size_t index = 0; index < g_mapWorld->units.size(); ++index) {
			SceneUnit& unit = g_mapWorld->units[index];
			SPRITE* sprite = index + 1 < g_mapSprites.size() ? g_mapSprites[index + 1] : nullptr;
			if (!sprite && unit.alive && unit.vid >= 0 && g_mapWorld->vids &&
				unit.vid < int(g_mapWorld->vids->size()) && p_map.m_vids[unit.vid]) {
				const VidUnit& unitVid = (*g_mapWorld->vids)[unit.vid];
				const bool unitSprite = unitVid.spriteClass == 4;
				const bool enemySprite = unitSprite && (unitVid.spriteType == 2 || unitVid.spriteType == 13);
				const bool playerSprite = unit.id == g_mapWorld->flagmen[0];
				sprite = GromadaCreateMapSprite(
					p_map.m_vids[unit.vid],
					float(unit.x),
					float(unit.y),
					float(unit.z),
					ANGLE((unsigned char) (unit.dir & 255)),
					unitSprite,
					enemySprite,
					playerSprite,
					g_mapWorld->enemyShotVid
				);
				if (playerSprite && p_map.m_player[0])
					p_map.m_player[0]->m_flagman = sprite;
				if (index + 1 >= g_mapSprites.size())
					g_mapSprites.resize(index + 2, nullptr);
				g_mapSprites[index + 1] = sprite;
				unit.engineSprite = sprite;
			}
			if (!sprite)
				continue;
			if (!unit.alive) {
				sprite->m_flag |= 0x10000;
				continue;
			}
			sprite->m_flag &= ~0x10000u;
			if (unit.enemy || unit.id == g_mapWorld->flagmen[0]) {
				if (sprite->m_ani >= 0xf) {
					unit.hp = 0;
					unit.alive = false;
					if (unit.id == g_mapWorld->flagmen[0])
						g_mapWorld->playerDead = true;
					sprite->m_flag |= 0x10000;
					continue;
				}
				unit.hp = sprite->m_unk0x54;
			}
			else if (sprite->m_unk0x54 != unit.hp) {
				sprite->ChangeHp(std::max(0, unit.hp));
			}
			if (unit.enemy) {
				unit.x = int(sprite->m_x);
				unit.y = int(sprite->m_y);
				unit.dir = sprite->m_dir;
			}
			else {
				if (Hash && (sprite->m_x != float(unit.x) || sprite->m_y != float(unit.y))) {
					Hash->ChangeCoor(sprite, float(unit.x), float(unit.y));
				}
				sprite->m_x = float(unit.x);
				sprite->m_y = float(unit.y);
				sprite->m_z = float(unit.z);
				sprite->m_dir = (unsigned char) (unit.dir & 255);
			}
			sprite->m_noCadr = g_mapWorld->AnimationFrame(unit);
			if (unit.id == g_mapWorld->flagmen[0]) {
				if (auto* playerGraphic = dynamic_cast<GROMADA_MAP_VID*>(sprite->m_vid)) {
					g_lastPlayerGraphic = playerGraphic;
					g_lastPlayerFrameTextures = playerGraphic->FrameTextureCount();
				}
				if (sprite->m_noCadr != g_lastPlayerFrame) {
					g_lastPlayerFrame = sprite->m_noCadr;
					++g_playerFrameChanges;
				}
			}
		}

		const int nextIndex = p_map.m_logic.m_variables.Location(STRING("nextmap"));
		const int startIndex = p_map.m_logic.m_variables.Location(STRING("startnextmap"));
		if (nextIndex >= 0 && startIndex >= 0) {
			const LOGICSTACK& next =
				((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[nextIndex].m_var.m_a];
			const int started =
				((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[startIndex].m_var.m_a]
					.Int();
			if ((next.m_type & 1) && next.m_str.m_str && *next.m_str.m_str && g_mapWorld->timeMs - started > 700) {
				transition = next.m_str.m_str;
				break;
			}
		}
		if (g_mapWorld->playerDead || result || p_map.m_quit)
			break;
		++frame;
		++mapFrame;
		if (Settings_TestFrames() <= 0)
			SDL_Delay(33);
	}
	if (!transition.empty()) {
		const int completed = LevelNumberFromMap(g_mapCurrentName);
		if (completed > 0)
			g_progressMap |= 1 << (completed - 1);
		if (completed == 1)
			GromadaGrantPlayerItem(28);
		if (transition.find("levels\\02") != std::string::npos)
			g_mapReached02 = true;
		if (transition.find("levels\\03") != std::string::npos)
			g_mapReached03 = true;
		const int winIndex = p_map.m_logic.m_variables.Location(STRING("win"));
		const int winValue =
			winIndex >= 0
				? ((LOGICSTACK*) p_map.m_logic.m_stack.m_data)[p_map.m_logic.m_variables.m_data[winIndex].m_var.m_a]
					  .Int()
				: 0;
		if (g_mapCurrentName.find("levels\\02") != std::string::npos) {
			g_mapCompleted02 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\03") != std::string::npos) {
			g_mapCompleted03 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\04") != std::string::npos) {
			g_mapCompleted04 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\05") != std::string::npos) {
			g_mapCompleted05 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\10") != std::string::npos) {
			g_mapCompleted10 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\06") != std::string::npos) {
			g_mapCompleted06 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\08") != std::string::npos) {
			g_mapCompleted08 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\11") != std::string::npos) {
			g_mapCompleted11 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\12") != std::string::npos) {
			g_mapCompleted12 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\13") != std::string::npos) {
			g_mapCompleted13 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\14") != std::string::npos) {
			g_mapCompleted14 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\15") != std::string::npos) {
			g_mapCompleted15 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\16") != std::string::npos) {
			g_mapCompleted16 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\17") != std::string::npos) {
			g_mapCompleted17 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\18") != std::string::npos) {
			g_mapCompleted18 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\19") != std::string::npos) {
			g_mapCompleted19 = winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\27") != std::string::npos) {
			g_mapCompleted27 = g_mapCompleted27 || winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\30") != std::string::npos) {
			g_mapCompleted30 = g_mapCompleted30 || winValue != 0;
		}
		if (g_mapCurrentName.find("levels\\09") != std::string::npos) {
			g_mapCompleted09 = winValue != 0;
		}
		int mapShots = 0;
		int mapHits = 0;
		int mapKills = 0;
		GromadaUnitStats(&mapShots, &mapHits, &mapKills);
		std::printf(
			"gromada map transition: %s -> %s (shots=%d hits=%d kills=%d enemy shots=%d)\n",
			g_mapCurrentName.c_str(),
			transition.c_str(),
			mapShots,
			mapHits,
			mapKills,
			GromadaEnemyShots()
		);
		if (!GromadaPopulateMap(p_map, transition.c_str()))
			return 1;
		return GromadaMapRun(p_map, p_frames - frame);
	}
	SceneUnit* player = g_mapWorld->Get(g_mapWorld->flagmen[0]);
	std::printf(
		"gromada map run: %s frames=%d units=%zu player=%d at %d,%d hp=%d dead=%d won=%d\n",
		g_mapCurrentName.c_str(),
		frame,
		g_mapWorld->units.size(),
		player ? player->id : 0,
		player ? player->x : -1,
		player ? player->y : -1,
		player ? player->hp : 0,
		g_mapWorld->playerDead ? 1 : 0,
		g_mapWorld->levelWon ? 1 : 0
	);
	int shots = 0;
	int hits = 0;
	int kills = 0;
	GromadaUnitStats(&shots, &hits, &kills);
	int playerFrame = g_lastPlayerFrame;
	int playerFrameTextures = g_lastPlayerFrameTextures;
	std::printf(
		"gromada animation: vids=%d frame textures=%d player frame=%d/%d changes=%d\n",
		g_animatedVidCount,
		g_frameTextureTotal,
		playerFrame,
		playerFrameTextures,
		g_playerFrameChanges
	);
	int totalShots = 0;
	int totalHits = 0;
	int totalKills = 0;
	GromadaTotalStats(&totalShots, &totalHits, &totalKills);
	std::printf(
		"gromada map stats: shots=%d hits=%d kills=%d enemy shots=%d (total shots=%d hits=%d kills=%d)\n",
		shots,
		hits,
		kills,
		GromadaEnemyShots(),
		totalShots,
		totalHits,
		totalKills
	);
	return 0;
}

bool GromadaPlayerAnimationFramesDiffer()
{
	if (!g_lastPlayerGraphic || g_lastPlayerGraphic->ValidFrameTextureCount() < 2)
		return false;
	auto hashFrame = [](const GROMADA_MAP_VID::FrameTexture& frame) -> uint64_t {
		if (!frame.texture)
			return 0;
		int pitch = 0;
		const auto* bits = static_cast<const uint32_t*>(frame.texture->Lock(&pitch, nullptr));
		if (!bits)
			return 0;
		uint64_t hash = 1469598103934665603ull;
		const int stride = pitch / 4;
		for (int y = 0; y < frame.height; ++y) {
			for (int x = 0; x < frame.width; ++x) {
				hash ^= bits[size_t(y) * stride + x];
				hash *= 1099511628211ull;
			}
		}
		return hash;
	};
	const auto& frames = g_lastPlayerGraphic->Frames();
	const GROMADA_MAP_VID::FrameTexture* reference = nullptr;
	for (const auto& frame : frames) {
		if (frame.texture) {
			reference = &frame;
			break;
		}
	}
	if (!reference)
		return false;
	const uint64_t referenceHash = hashFrame(*reference);
	for (const auto& frame : frames) {
		if (frame.texture && &frame != reference && hashFrame(frame) != referenceHash)
			return true;
	}
	return false;
}

bool GromadaMapReachedLevel02()
{
	return g_mapReached02;
}

bool GromadaMapReachedLevel03()
{
	return g_mapReached03;
}

bool GromadaMapCompletedLevel02()
{
	return g_mapCompleted02;
}

bool GromadaMapCompletedLevel03()
{
	return g_mapCompleted03;
}

bool GromadaMapCompletedLevel04()
{
	return g_mapCompleted04;
}

bool GromadaMapCompletedLevel05()
{
	return g_mapCompleted05;
}

bool GromadaMapCompletedLevel10()
{
	return g_mapCompleted10;
}

bool GromadaMapCompletedLevel06()
{
	return g_mapCompleted06;
}

bool GromadaMapCompletedLevel08()
{
	return g_mapCompleted08;
}

bool GromadaMapCompletedLevel11()
{
	return g_mapCompleted11;
}

bool GromadaMapCompletedLevel12()
{
	return g_mapCompleted12;
}

bool GromadaMapCompletedLevel13()
{
	return g_mapCompleted13;
}

bool GromadaMapCompletedLevel14()
{
	return g_mapCompleted14;
}

bool GromadaMapCompletedLevel15()
{
	return g_mapCompleted15;
}

bool GromadaMapCompletedLevel16()
{
	return g_mapCompleted16;
}

bool GromadaMapCompletedLevel17()
{
	return g_mapCompleted17;
}

bool GromadaMapCompletedLevel18()
{
	return g_mapCompleted18;
}

bool GromadaMapCompletedLevel19()
{
	return g_mapCompleted19;
}

bool GromadaMapCompletedLevel27()
{
	return g_mapCompleted27;
}

bool GromadaMapCompletedLevel30()
{
	return g_mapCompleted30;
}

bool GromadaMapCompletedLevel09()
{
	return g_mapCompleted09;
}

bool GromadaMapStillOnLevel02()
{
	return g_mapCurrentName.find("levels\\02") != std::string::npos;
}

bool GromadaMapPlayerPosition(int* p_x, int* p_y)
{
	if (!g_mapWorld)
		return false;
	SceneUnit* player = g_mapWorld->Get(g_mapWorld->flagmen[0]);
	if (!player || !player->alive)
		return false;
	if (p_x)
		*p_x = player->x;
	if (p_y)
		*p_y = player->y;
	return true;
}

bool GromadaMapBlockedPoint(int p_x, int p_y)
{
	if (!g_mapWorld)
		return true;
	return g_mapWorld->Blocked(p_x, p_y, g_mapWorld->flagmen[0]);
}

bool GromadaMapObjectExists(int p_vid, int p_x, int p_y)
{
	return g_mapWorld && g_mapWorld->FindObject(p_vid, p_x, p_y) != nullptr;
}

void GromadaMapSize(int* p_width, int* p_height)
{
	if (p_width)
		*p_width = g_mapWorld ? g_mapWorld->width : 0;
	if (p_height)
		*p_height = g_mapWorld ? g_mapWorld->height : 0;
}

void GromadaMapSetInputInjector(std::function<void(const std::string&, int, int)> p_injector)
{
	g_mapInputInjector = std::move(p_injector);
}

void GromadaMapPrepareInput(MAP_STEAM& p_map)
{
	if (!g_mapWorld)
		return;
	const unsigned buttons = p_map.m_input.m_button;
	int key = 0;
	if (p_map.m_input.m_key == 13)
		key = 13;
	else if (p_map.m_input.m_key == 27)
		key = 27;
	else if (buttons & 0x80)
		key = 1;
	else if (buttons & 0x100)
		key = 2;
	else if (buttons & 0x400)
		key = 3;
	else if (buttons & 0x200)
		key = 4;
	g_mapWorld->inputKey = key;
	if (key == 1)
		g_mapWorld->SelectMenu(-1);
	if (key == 2)
		g_mapWorld->SelectMenu(1);

	SceneUnit* player = g_mapWorld->Get(g_mapWorld->flagmen[0]);
	if (!player || !player->alive)
		return;
	SPRITE* enginePlayer = player->id < int(g_mapSprites.size()) ? g_mapSprites[size_t(player->id)] : nullptr;
	const int baseX = enginePlayer ? int(enginePlayer->m_x) : player->x;
	const int baseY = enginePlayer ? int(enginePlayer->m_y) : player->y;
	const int dx = (buttons & 0x100 ? 1 : 0) - (buttons & 0x80 ? 1 : 0);
	const int dy = (buttons & 0x200 ? 1 : 0) - (buttons & 0x400 ? 1 : 0);
	if (dx || dy) {
		const int nextX = std::clamp(baseX + dx * 3, 0, g_mapWorld->width);
		const int nextY = std::clamp(baseY + dy * 3, 0, g_mapWorld->height);
		if (!g_mapWorld->Blocked(nextX, baseY, player->id))
			player->x = nextX;
		if (!g_mapWorld->Blocked(player->x, nextY, player->id))
			player->y = nextY;
		player->action = 2;
		player->dir = int(std::atan2(double(dy), double(dx)) * 128.0 / 3.14159265358979323846) & 255;
	}
	else if (player->action == 2) {
		player->action = 0;
	}
	if (enginePlayer) {
		if (Hash && (enginePlayer->m_x != float(player->x) || enginePlayer->m_y != float(player->y))) {
			Hash->ChangeCoor(enginePlayer, float(player->x), float(player->y));
		}
		enginePlayer->m_x = float(player->x);
		enginePlayer->m_y = float(player->y);
		enginePlayer->m_dir = (unsigned char) (player->dir & 255);
		enginePlayer->m_noCadr = g_mapWorld->AnimationFrame(*player);
	}
	static int fireCooldown = 0;
	if (fireCooldown > 0)
		--fireCooldown;
	if ((buttons & (1u | 0x20u)) && fireCooldown == 0 && enginePlayer && g_mapWorld->shotVid >= 0) {
		GromadaSpawnBullet(enginePlayer, player->dir, g_mapWorld->shotVid, 10, 34, false);
		fireCooldown = 8;
	}
	g_mapWorld->cameraX = player->x;
	g_mapWorld->cameraY = player->y;
	p_map.m_shiftFlag = 0;
	p_map.SetShiftCoor(float(player->x), float(player->y - player->z), 0x10000000);
}

int GromadaMapServiceTextCount()
{
	return g_mapWorld ? int(g_mapWorld->texts.size()) : 0;
}

bool GromadaMapDesignMenuActive()
{
	if (!g_mapWorld || !g_gromadaMap)
		return false;
	const int index = g_gromadaMap->m_logic.m_variables.Location(STRING("gamestate"));
	if (index < 0)
		return false;
	return (
			   (LOGICSTACK*) g_gromadaMap->m_logic.m_stack.m_data
		   )[g_gromadaMap->m_logic.m_variables.m_data[index].m_var.m_a]
			   .Int() == 4;
}

bool GromadaMapServiceActive()
{
	if (!g_mapWorld || !g_gromadaMap)
		return false;
	const int index = g_gromadaMap->m_logic.m_variables.Location(STRING("gamestate"));
	if (index < 0)
		return false;
	const int state =
		((LOGICSTACK*) g_gromadaMap->m_logic.m_stack.m_data)[g_gromadaMap->m_logic.m_variables.m_data[index].m_var.m_a]
			.Int();
	return state == 4 || state == 5;
}

void GromadaMapDrawOverlay(MAP_STEAM& p_map)
{
	if (!g_mapWorld || !Graph)
		return;
	const bool service = GromadaMapServiceActive();
	const bool menu = !g_mapWorld->menuUnits.empty() || !g_mapWorld->menuArt.empty();
	if (!service && !menu)
		return;
	auto* graph = (GRAPH_CORE*) Graph;
	const float scale = std::min(float(Graph->m_width) / 640.0f, float(Graph->m_height) / 480.0f);
	const float offsetX = (float(Graph->m_width) - 640.0f * scale) * 0.5f;
	const float offsetY = (float(Graph->m_height) - 480.0f * scale) * 0.5f;
	for (const auto& art : g_mapWorld->menuArt) {
		if (art.vid < 0 || art.vid >= MAP::MAX_VIDS)
			continue;
		if (auto* gfx = dynamic_cast<GROMADA_MAP_VID*>(g_gromadaMap->m_vids[art.vid])) {
			gfx->DrawScreen(0, int(offsetX + float(art.x) * scale), int(offsetY + float(art.y) * scale), scale);
		}
	}
	for (const int id : g_mapWorld->menuUnits) {
		const SceneUnit* unit = g_mapWorld->Get(id);
		if (!unit || !unit->alive)
			continue;
		if (unit->vid < 0 || unit->vid >= MAP::MAX_VIDS)
			continue;
		auto* gfx = dynamic_cast<GROMADA_MAP_VID*>(g_gromadaMap->m_vids[unit->vid]);
		if (!gfx)
			continue;
		int frame = 0;
		if ((unit->vid == 13 || unit->vid == 331) && gfx->FrameTextureCount() >= 90) {
			frame = std::clamp(unit->dir, 0, 29) * 3 + std::clamp(unit->action, 0, 2);
		}
		else if (unit->vid == 26) {
			frame = std::clamp(unit->dir, 0, gfx->FrameTextureCount() - 1);
		}
		gfx->DrawScreen(frame, int(offsetX + float(unit->x) * scale), int(offsetY + float(unit->y) * scale), scale);
	}
	if (service) {
		GRAPH_CORE::PrintfXY(graph, 8.0f, 8.0f, "SERVICE CENTER  (arrows select, Enter/Esc exit)");
	}
	for (const auto& text : g_mapWorld->texts) {
		if (text.value.empty())
			continue;
		const int fontVid = text.font >= 0 ? text.font : g_mapWorld->fontVid;
		auto* fontGfx = fontVid >= 0 && fontVid < MAP::MAX_VIDS
							? dynamic_cast<GROMADA_MAP_VID*>(g_gromadaMap->m_vids[fontVid])
							: nullptr;
		if (!fontGfx) {
			GRAPH_CORE::PrintfXY(
				graph,
				offsetX + float(text.x) * scale,
				offsetY + float(text.y) * scale,
				"%s",
				text.value.c_str()
			);
			continue;
		}
		int cursorX = 0;
		int cursorY = 0;
		for (unsigned char character : text.value) {
			if (character == '\r')
				continue;
			if (character == '\n') {
				cursorX = 0;
				cursorY += 10;
				continue;
			}
			if (character == ' ') {
				cursorX += 7;
				continue;
			}
			fontGfx->DrawScreenAt(
				int(character),
				int(offsetX + float(text.x + cursorX) * scale),
				int(offsetY + float(text.y + cursorY) * scale),
				scale
			);
			cursorX += 7;
		}
	}
}
