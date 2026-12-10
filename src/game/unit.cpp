#include "game/unit.h"
#include "game/gametime.h"
#include "game/map.h"
#include "util/game_random.h"
#include "video/vid.h"
#include "video/vid_exdata.h"

#include <stdlib.h>

// FUNCTION: ALIEN 0x447130
UNIT::UNIT(VID* p_vid, float p_x, float p_y, float p_z, ANGLE p_dir, SPRITE* p_parent)
	: TERRAIN(p_vid, p_x, p_y, p_z, p_dir, p_parent)
{
	m_unk0x84 = -1;
	m_unk0x78 = 0;
	m_unk0x7c = 0;
	m_turn = 0;
	VID* vid = m_vid;
	VID* linkVid = vid->m_linkVid;
	m_unk0x8c = m_child && m_child->m_vid == m_vid->m_linkVid && m_child->m_vid->m_weaponVid && m_child->m_vid->m_weapon
					? m_vid->m_linkVid->m_exData->m_defaultBehavior
					: m_vid->m_exData->m_defaultBehavior;
	m_ammo = (m_vid->m_linkVid && m_vid->m_linkVid->m_weaponVid && m_vid->m_linkVid->m_weapon
				  ? m_vid->m_linkVid->m_exData->m_maxAmmo
				  : m_vid->m_exData->m_maxAmmo)
			 << 6;
}

// FUNCTION: ALIEN 0x447220
void* UNIT::ScalarDeletingDestructor(unsigned int p_flags)
{
	UNIT* result = this;
	this->~UNIT();
	if (p_flags & 1) {
		operator delete(result);
	}
	return result;
}

// FUNCTION: ALIEN 0x447240
UNIT::~UNIT()
{
	Map->DeletePointerToSprite(this);
}

// FUNCTION: ALIEN 0x447260
void UNIT::MoveTact()
{
	int sprClass = m_vid->m_sprClass;
	if (sprClass != 2 && sprClass != 4) {
		SPRITE::MoveTact();
		return;
	}
	float x, y, z;
	MoveTactCalcCoor(&x, &y, &z);
	if (m_turn) {
		int fps = Map->m_fps;
		if (abs(m_turn) > fps) {
			if (m_turn > 0) {
				m_turn = fps / 2;
			}
			else {
				m_turn = fps / -2;
			}
		}
		unsigned char sign = m_turn > 0 ? 0x40 : 0xc0;
		Rotate(Direction() + ANGLE(sign), CurrentTime - PrevCurrentTime);
		if (m_turn < 0) {
			m_turn++;
		}
		else {
			m_turn--;
		}
	}
	else if (m_goal && m_speed != 0.0f) {
		int t = m_speed < 0.0f ? 0x80 : 0;
		char glide = (char) t;
		Rotate(GlideDirection(DirectionTo(Goal()) + ANGLE((unsigned char) glide)), CurrentTime - PrevCurrentTime);
		if ((m_flag & 0x4000) && (m_flag & 0x8000)) {
			Stop();
		}
	}
	if (m_x != x || m_y != y || m_z != z) {
		if (!CanPlaceWithCrushAndGlide(&x, &y, &z)) {
			MoveTactMapLimit(x, y);
			ChangeCoor(x, y, z);
			return;
		}
		if (!m_turn) {
			if (GameRand() % 2 != 0) {
				m_turn = Map->m_fps / 2;
				return;
			}
			m_turn = Map->m_fps / -2;
		}
	}
}

// FUNCTION: ALIEN 0x447f10
void UNIT::DrawSecondaryInfo()
{
	SPRITE::DrawSecondaryInfo();
}

// FUNCTION: ALIEN 0x447f20
int UNIT::AddAmmoTick(int p_ammo)
{
	VID* vid = m_vid;
	VID* linkVid = vid->m_unk0x5c;
	int maxAmmo;
	if (linkVid && linkVid->m_weaponVid && linkVid->m_unk0x40) {
		maxAmmo = linkVid->m_exData->m_maxAmmo;
	}
	else {
		maxAmmo = vid->m_exData->m_maxAmmo;
	}
	maxAmmo <<= 6;
	if (maxAmmo == 0 || maxAmmo <= m_ammo) {
		return 0;
	}
	if (!p_ammo || (m_ammo = m_ammo + maxAmmo / p_ammo, m_ammo > maxAmmo)) {
		m_ammo = maxAmmo;
	}
	return 1;
}
