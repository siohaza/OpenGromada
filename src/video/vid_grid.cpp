#include "video/vid.h"
#include "game/map.h"
#include "sprite/sprite.h"
#include "ui/mouse.h"

// FUNCTION: ALIEN 0x4145b0
void VID::SetGridZ(SPRITE* p_sprite)
{
	if (p_sprite == Mouse) {
		return;
	}
	int begin;
	int end;
	if (m_dotFrameStarts) {
		begin = p_sprite->m_noCadr < m_dotFrameCount ? m_dotFrameStarts[p_sprite->m_noCadr] : 0;
		end = p_sprite->m_noCadr < m_dotFrameCount - 1 ? m_dotFrameStarts[p_sprite->m_noCadr + 1] : m_nLinkDots;
	}
	else {
		begin = 0;
		end = m_nLinkDots;
	}
	if (!(Map->m_flag & 1) && p_sprite->m_vid->m_sprClass == 8) {
		for (int i = begin; i < end; ++i) {
			float* dot = m_dotCoords + 3 * i;
			Map->SetGroundZ(
				p_sprite->X() + m_dotCoords[3 * i],
				p_sprite->Y() + m_dotCoords[3 * i + 1],
				p_sprite->Z() + m_dotCoords[3 * i + 2]
			);
		}
	}
	else {
		for (int i = begin; i < end; ++i) {
			float* dot = m_dotCoords + 3 * i;
			Map->SetTempGroundZ(
				p_sprite->X() + m_dotCoords[3 * i],
				p_sprite->Y() + m_dotCoords[3 * i + 1],
				p_sprite->Z() + m_dotCoords[3 * i + 2]
			);
		}
	}
}

// FUNCTION: ALIEN 0x4146b0
void VID::ResetGridZ(SPRITE* p_sprite)
{
	if (p_sprite == Mouse || (!(Map->m_flag & 1) && p_sprite->m_vid->m_sprClass == 8)) {
		return;
	}
	int begin;
	int end;
	if (m_dotFrameStarts) {
		begin = p_sprite->m_noCadr < m_dotFrameCount ? m_dotFrameStarts[p_sprite->m_noCadr] : 0;
		end = p_sprite->m_noCadr < m_dotFrameCount - 1 ? m_dotFrameStarts[p_sprite->m_noCadr + 1] : m_nLinkDots;
	}
	else {
		begin = 0;
		end = m_nLinkDots;
	}
	for (int i = begin; i < end; ++i) {
		float* dot = m_dotCoords + 3 * i;
		Map->ClearTempGroundZ(
			p_sprite->X() + m_dotCoords[3 * i],
			p_sprite->Y() + m_dotCoords[3 * i + 1],
			p_sprite->Z() + m_dotCoords[3 * i + 2]
		);
	}
}
