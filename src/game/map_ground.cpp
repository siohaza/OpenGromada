#include "game/game_descriptor.h"
#include "game/map.h"
#include "video/vid.h"

// FUNCTION: ALIEN 0x410e60
float MAP::GetGroundZ_ff(float p_x, float p_y)
{
	// The 2001 build returns zero outside the grid instead of clamping to the
	// nearest edge cell. Aircraft spawn just outside the map, so clamping made
	// the edge terrain block them at their spawn point.
	if (GameDesc->m_id == GAME_KHON_HUNTER && (p_x < 0.0f || p_x >= m_w || p_y < 0.0f || p_y >= m_h)) {
		return 0.0f;
	}
	float v3;
	if (p_x < 0.0f) {
		v3 = 0.0f;
	}
	else {
		float v4;
		if (p_x >= m_w) {
			v4 = m_w - 1.0f;
		}
		else {
			v4 = p_x;
		}
		v3 = v4 * 0.125f;
	}
	float v5;
	if (p_y < 0.0f) {
		v5 = 0.0f;
	}
	else {
		float v6;
		if (p_y >= m_h) {
			v6 = m_h - 1.0f;
		}
		else {
			v6 = p_y;
		}
		v5 = v6 * 0.125f;
	}
	int v7 = (int) v3 + (int) v5 * m_groundW;
	short result;
	if (m_groundz[v7] > m_tempGroundz[v7]) {
		result = m_groundz[v7];
	}
	else {
		result = m_tempGroundz[v7];
	}
	return result;
}

// FUNCTION: ALIEN 0x411050
float MAP::GetGroundZ_vid(VID* p_vid, float p_x, float p_y)
{
	if (p_vid->m_sprClass != 7) {
		return GetGroundZ_ff(p_x, p_y);
	}

	float halfWidth = p_vid->m_footprintWidth * 0.5f;
	float halfHeight = halfWidth + p_x - 3.0f;
	float left = p_vid->m_footprintHeight * 0.5f;
	float bottom = p_y + left - 3.0f;
	p_x = p_x - (halfWidth - 3.0f);
	p_y = p_y - (left - 3.0f);

	float x0;
	if (p_x < 0.0f) {
		x0 = 0.0f;
	}
	else if (p_x >= m_w) {
		x0 = (m_w - 1.0f) * 0.125f;
	}
	else {
		x0 = p_x * 0.125f;
	}
	float y0;
	if (p_y < 0.0f) {
		y0 = 0.0f;
	}
	else if (p_y >= m_h) {
		y0 = (m_h - 1.0f) * 0.125f;
	}
	else {
		y0 = p_y * 0.125f;
	}
	float x1;
	if (halfHeight < 0.0f) {
		x1 = 0.0f;
	}
	else if (halfHeight >= m_w) {
		x1 = (m_w - 1.0f) * 0.125f;
	}
	else {
		x1 = halfHeight * 0.125f;
	}
	float y1;
	if (bottom < 0.0f) {
		y1 = 0.0f;
	}
	else if (bottom >= m_h) {
		y1 = (m_h - 1.0f) * 0.125f;
	}
	else {
		y1 = bottom * 0.125f;
	}
	int height = -16383;
	while (y0 <= y1) {
		for (float x = x0; x <= x1; x = x + 1.0f) {
			if (m_groundz[(int) x + (int) y0 * m_groundW] > height) {
				height = m_groundz[(int) x + (int) y0 * m_groundW];
			}
			if (m_tempGroundz[(int) x + (int) y0 * m_groundW] > height) {
				height = m_tempGroundz[(int) x + (int) y0 * m_groundW];
			}
		}
		y0 = y0 + 1.0f;
	}
	return height;
}

// FUNCTION: ALIEN 0x411260
void MAP::SetGroundZ(float p_x, float p_y, float p_z)
{
	if (p_x >= 0.0f && p_x < m_w && p_y >= 0.0f && p_y < m_h) {
		float y = p_y;
		int idx = (int) p_x / 8 - (int) (y * -0.125f) * m_groundW;
		if (m_groundz[idx] < (int) p_z) {
			m_groundz[idx] = (short) p_z;
		}
	}
}

// FUNCTION: ALIEN 0x411300
void MAP::SetTempGroundZ(float p_x, float p_y, float p_z)
{
	if (p_x >= 0.0f && p_x < m_w && p_y >= 0.0f && p_y < m_h) {
		float y = p_y;
		int idx = (int) p_x / 8 - (int) (y * -0.125f) * m_groundW;
		if (m_tempGroundz[idx] < (int) p_z) {
			m_tempGroundz[idx] = (short) p_z;
		}
	}
}

// FUNCTION: ALIEN 0x4113a0
void MAP::ClearTempGroundZ(float p_x, float p_y, float p_z)
{
	if (p_x >= 0.0f && p_x < m_w && p_y >= 0.0f && p_y < m_h) {
		float y = p_y;
		int idx = (int) p_x / 8 - (int) (y * -0.125f) * m_groundW;
		if (m_tempGroundz[idx] == (int) p_z) {
			m_tempGroundz[idx] = 0;
		}
	}
}
