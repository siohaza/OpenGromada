#pragma once

#include "util/resource.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

inline constexpr int MAX_LEGACY_MAP_VERSION = 13;
inline constexpr int LEGACY_MAP_PLAYER_COUNT = 4;

inline constexpr int MapVersionOffset(bool p_old)
{
	return p_old ? 16 : 20;
}

struct MAP_PLAYER_REFERENCES {
	std::array<int32_t, LEGACY_MAP_PLAYER_COUNT> tokens{};
	int count = 0;

	bool Read(RESOURCE& p_resource)
	{
		const int bytes = p_resource.Remaining();
		if (p_resource.m_noSubRes > 1 || bytes != LEGACY_MAP_PLAYER_COUNT * (int) sizeof(int32_t)) {
			return p_resource.Fail("MAP PLAY section must contain four sprite references in one record");
		}
		MAP_PLAYER_REFERENCES value;
		if (p_resource.ReadWords(value.tokens.data(), bytes)) {
			return false;
		}
		value.count = bytes / (int) sizeof(int32_t);
		*this = value;
		return true;
	}
};

struct MAP_HEADER {
	float width = 0, height = 0, shiftX = 0, shiftY = 0;
	uint32_t time = 0;
	int version = 0;

	bool Read(RESOURCE& resource, bool old, int maximumVersion = MAX_LEGACY_MAP_VERSION)
	{
		MAP_HEADER value;
		if (resource.Remaining() < MapVersionOffset(old) + 4)
			return resource.Fail("truncated MAP HEAD prefix");
		uint32_t x = 0, y = 0;
		resource.ReadWords(&x, 4);
		resource.ReadWords(&y, 4);
		if (old) {
			int16_t sx = 0, sy = 0;
			resource.ReadWords(&sx, 2, 2);
			resource.ReadWords(&sy, 2, 2);
			value.shiftX = sx;
			value.shiftY = sy;
		}
		else {
			resource.ReadWords(&value.shiftX, 4);
			resource.ReadWords(&value.shiftY, 4);
		}
		resource.ReadWords(&value.time, 4);
		resource.ReadWords(&value.version, 4);
		if (!resource.Good())
			return false;
		if (value.version < 0 || value.version > maximumVersion) {
			return resource.Fail("unsupported MAP version for this profile");
		}
		if (old || value.version <= 9) {
			value.width = (float) std::bit_cast<int32_t>(x);
			value.height = (float) std::bit_cast<int32_t>(y);
			if (!old) {
				value.shiftX = (float) std::bit_cast<int32_t>(value.shiftX);
				value.shiftY = (float) std::bit_cast<int32_t>(value.shiftY);
			}
		}
		else {
			value.width = std::bit_cast<float>(x);
			value.height = std::bit_cast<float>(y);
		}

		if (!std::isfinite(value.width) || !std::isfinite(value.height) || !std::isfinite(value.shiftX) ||
			!std::isfinite(value.shiftY) || value.width < 1 || value.height < 1 || value.width > 65536 ||
			value.height > 65536 || std::fabs(value.shiftX) > 16777216 || std::fabs(value.shiftY) > 16777216) {
			return resource.Fail("MAP dimensions or camera exceed supported storage bounds");
		}
		const uint64_t columns = (int) (value.width + 7.0f) / 8;
		const uint64_t rows = (int) (value.height + 7.0f) / 8;
		if (!columns || !rows || columns * rows > 16777216)
			return resource.Fail("MAP ground grid is too large");
		*this = value;
		return true;
	}
};

struct MAP_SPRITE_RECORD {
	int32_t token = -1, vidIndex = -1, direction = 0, army = 0;
	float x = 0, y = 0, z = 0;

	bool Read(RESOURCE& resource, int version)
	{
		MAP_SPRITE_RECORD value;
		if (resource.ReadWords(&value.token, 4)) {
			return false;
		}
		if (value.token == -1) {
			*this = value;
			return true;
		}
		constexpr int baseBytes = 24;
		if (resource.Remaining() < baseBytes) {
			return resource.Fail("truncated MAP sprite record");
		}
		uint32_t coords[3];
		if (resource.ReadWords(&value.vidIndex, 4) || resource.ReadWords(coords, sizeof(coords)) ||
			resource.ReadWords(&value.direction, 4) || resource.ReadWords(&value.army, 4)) {
			return false;
		}
		const auto coordinate = [version](uint32_t bits) {
			return version <= 9 ? (float) std::bit_cast<int32_t>(bits) : std::bit_cast<float>(bits);
		};
		value.x = coordinate(coords[0]);
		value.y = coordinate(coords[1]);
		value.z = coordinate(coords[2]);
		if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z)) {
			return resource.Fail("invalid MAP sprite coordinates");
		}
		*this = value;
		return true;
	}
};
