#include "sprite/sprite.h"
#include "game/const.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/map.h"
#include "gfx/graph.h"
#include "sprite/ex_sprite_data.h"
#include "sprite/linker.h"
#include "ui/mouse.h"
#include "util/myerror.h"
#include "util/polar.h"
#include "video/vid.h"
#include "video/vid_exdata.h"
#include "world/hash_map.h"

#include <math.h>
#include <stdlib.h>

// FUNCTION: ALIEN 0x43f820
void SPRITE::MoveTact()
{
	if (!m_vid->m_canMove) {
		return;
	}
	float x, y, z;
	MoveTactCalcCoor(&x, &y, &z);
	float curGround = Map->GetGroundZ_ff(m_x, m_y);
	float newGround = Map->GetGroundZ_ff(x, y);
	VID* vid = m_vid;
	float cruise = newGround + vid->m_unk0x60;
	if ((vid->m_unk0x0c & 0x200) && (vid->m_flag & 2) && z <= newGround && m_z >= curGround) {
		z = m_z;
	}
	else if (m_z != z && !(vid->m_flag & 2) && cruise != 0.0f) {
		if (m_z < cruise) {
			if (z >= cruise) {
				z = cruise;
				m_unk0x24 = 0.0f;
			}
		}
		else if (m_z > cruise) {
			if (z < cruise) {
				z = cruise;
				m_unk0x24 = 0.0f;
			}
		}
		else if (!(vid->m_flag & 0x8000000)) {
			m_unk0x24 = 0.0f;
		}
	}
	if (m_goal && m_speed != 0.0f && (m_flag & 0x4000) && (m_flag & 0x8000)) {
		Stop();
	}
	if (m_x != x || m_y != y) {
		if (CanPlaceWithCrush(x, y, z)) {
			m_unk0x24 = 0.0f;
			m_speed = 0.0f;
			m_flag |= 0x400;
		}
		else {
			ChangeCoor(x, y, z);
		}
	}
	if (m_z != z) {
		ChangeZ(z);
	}
}

// FUNCTION: ALIEN 0x43fa00
int SPRITE::MoveTactMapLimit(float p_x, float p_y)
{
	if (p_x < 0.0f) {
		Rotate(ANGLE(64), CurrentTime - PrevCurrentTime);
		return 1;
	}
	if (p_y < 0.0f) {
		Rotate(ANGLE(128), CurrentTime - PrevCurrentTime);
		return 1;
	}
	if (Map->m_w <= p_x) {
		Rotate(ANGLE(192), CurrentTime - PrevCurrentTime);
		return 1;
	}
	if (Map->m_h <= p_y) {
		Rotate(ANGLE(0), CurrentTime - PrevCurrentTime);
		return 1;
	}
	return 0;
}

inline static int NearBetween(float p_value, float p_a, float p_b, float p_pad)
{
	if (p_a < p_b) {
		if (p_value >= p_a - p_pad) {
			return p_value <= p_b + p_pad;
		}
		return 0;
	}
	if (p_value < p_b - p_pad) {
		return 0;
	}
	return p_value <= p_a + p_pad;
}

// STUB: ALIEN 0x43fb10
void SPRITE::MoveTactCalcCoor(float* p_x, float* p_y, float* p_z)
{
	m_flag &= ~0x400;
	*p_x = X();
	*p_y = Y();
	*p_z = Z();
	if ((m_flag & 0x7c) == 4 && !(m_flag & 0x80)) {
		MYERROR::Error(
			::Error,
			"SPRITE %i",
			10,
			// STRING: ALIEN 0x4843f0
			"Move without StartMove()",
			0,
			m_vid ? m_vid->m_idx : -1
		);
		StartMove();
	}
	if ((m_flag & 0x7c) == 4 && !m_goal) {
		MYERROR::Error(
			::Error,
			"SPRITE %i",
			10,
			// STRING: ALIEN 0x4843dc
			"Move without goal",
			0,
			m_vid ? m_vid->m_idx : -1
		);
		Stop();
	}
	unsigned int flag = m_flag;
	if (m_flag & 0x80) {
		EX_SPRITE_DATA* exData = m_exData;
		float target = exData ? exData->m_unk0x20 : m_vid->m_unk0x2c;
		if (target > m_speed) {
			VID* vid = m_vid;
			if (vid->m_unk0x34 == 999999.0f) {
				m_speed = exData ? exData->m_unk0x20 : vid->m_unk0x2c;
			}
			else {
				int dt = CurrentTime - PrevCurrentTime;
				m_speed = (float) dt * vid->m_unk0x34 + m_speed;
				float limit = exData ? exData->m_unk0x20 : vid->m_unk0x2c;
				if (m_speed >= limit) {
					m_speed = limit;
				}
			}
		}
	}
	else if (m_speed > 0.0f) {
		VID* vid = m_vid;
		if (vid->m_unk0x38 == 999999.0f) {
			m_speed = 0.0f;
		}
		else {
			int dt = CurrentTime - PrevCurrentTime;
			m_speed = m_speed - (float) dt * vid->m_unk0x38;
			if (m_speed < 0.0f) {
				m_speed = 0.0f;
			}
		}
	}
	if (m_speed == 0.0f && (Graph->m_windForce == 0.0f || !(m_vid->m_flag & 0x1000))) {
	}
	else if (m_speed == 999999.0f) {
		SPRITE* goal = m_goal;
		if (goal && (!(flag & 0x4000) || !(flag & 0x8000))) {
			float x = goal->m_x;
			float y = goal->m_y;
			float z = goal->m_z;
			int hit = AskLine(&x, &y, &z);
			ChangeCoor(x, y, z);
			if (hit) {
				m_flag |= 0x400;
			}
			*p_x = x;
			*p_y = y;
			*p_z = z;
			m_flag |= 0xc000;
			return;
		}
		m_flag = flag | 0xc000;
	}
	else {
		int dt = CurrentTime - PrevCurrentTime;
		float dist = (float) dt * m_speed;
		unsigned char dir;
		if ((m_vid->m_flag & 0x100000) && m_goal) {
			dir = Decart2Polar_f(m_goal->m_x - m_x, m_goal->m_y - m_y).m_dir;
		}
		else {
			dir = m_dir;
		}
		*p_x = ANGLE::SinTable[dir] * dist + *p_x;
		*p_y = *p_y - ANGLE::CosTable[dir] * dist;
		if (m_vid->m_flag & 0x1000) {
			float wind = (float) (int) (CurrentTime - PrevCurrentTime) * Graph->m_windForce;
			*p_x = ANGLE::SinTable[Graph->m_windDirection] * wind + *p_x;
			*p_y = *p_y - ANGLE::CosTable[Graph->m_windDirection] * wind;
		}
	}
	unsigned int vflag = m_vid->m_flag;
	if (vflag & 2) {
		m_unk0x24 = m_unk0x24 - (float) (int) (CurrentTime - PrevCurrentTime) * Const->m_unk0x08;
	}
	else if (vflag & 4) {
		m_unk0x24 = m_unk0x24 - (float) (int) (CurrentTime - PrevCurrentTime) * Const->m_unk0x0c;
	}
	*p_z = (float) (int) (CurrentTime - PrevCurrentTime) * m_unk0x24 + *p_z;

	SPRITE* goal = m_goal;
	if (!goal) {
		return;
	}
	if (NearBetween(goal->m_x, m_x, *p_x, 0.5f)) {
		m_flag |= 0x4000;
	}
	if (NearBetween(goal->m_y, m_y, *p_y, 0.5f)) {
		m_flag |= 0x8000;
	}
}

// FUNCTION: ALIEN 0x440030
void SPRITE::ChangeCoor(float p_x, float p_y, float p_z)
{
	float dx = p_x - m_x;
	float dy = p_y - m_y;
	float dz = p_z - m_z;
	for (SPRITE* sprite = this; sprite; sprite = sprite->m_child) {
		VID* vid = sprite->m_vid;
		if (vid->m_nLinkDots) {
			vid->ResetGridZ(this);
		}
		if (sprite->m_vid->m_flag & 0x40) {
			Hash->ChangeCoor(sprite, sprite->m_x + dx, sprite->m_y + dy);
		}
		if (sprite->m_exData && sprite->m_exData->m_coorTime != RealCurrentTime) {
			sprite->m_exData->m_coorTime = RealCurrentTime;
			sprite->m_exData->m_x = sprite->m_x;
			sprite->m_exData->m_y = sprite->m_y;
			sprite->m_exData->m_z = sprite->m_z;
		}
		vid = sprite->m_vid;
		sprite->m_x += dx;
		sprite->m_y += dy;
		sprite->m_z += dz;
		if (vid->m_nLinkDots) {
			vid->SetGridZ(this);
		}
	}
}

inline static void AssignAngleValue(ANGLE* p_dst, const ANGLE& p_src)
{
	unsigned char value;
	if (p_dst != &p_src) {
		value = p_src.m_dir;
	}
	else {
		value = p_dst->m_dir;
	}
	p_dst->m_dir = value;
}

// FUNCTION: ALIEN 0x442be0
int SPRITE::ChangeDirection(ANGLE p_dir)
{
	unsigned char dir = p_dir.m_dir;
	ANGLE store = p_dir;
	if (m_unk0x24 != 0.0f && (m_vid->m_flag & 0x80000)) {
		float vert = (ANGLE::CosTable[p_dir.m_dir] * m_speed + m_unk0x24) * -1000000.0f;
		float horiz = ANGLE::SinTable[p_dir.m_dir] * m_speed * 1000000.0f;
		AssignAngleValue(&p_dir, Decart2Polar_f(horiz, vert));
	}
	if (m_dir != p_dir.m_dir) {
		if (m_child) {
			VID* vid = m_vid;
			VID* childVid = m_child->m_vid;
			if (childVid == vid->m_linkVid && !(childVid->m_flag & 0x2000000) &&
				(vid->m_unk0x4c != 0.0f || vid->m_unk0x50 != 0.0f)) {
				ANGLE stepped = m_vid->SteppedDirection(p_dir);
				float z = m_child->m_z;
				float y = ANGLE::SinTable2[stepped.m_dir] * m_vid->m_unk0x4c -
						  ANGLE::CosTable2[stepped.m_dir] * m_vid->m_unk0x50 + m_y;
				float x = ANGLE::CosTable[stepped.m_dir] * m_vid->m_unk0x4c -
						  -(ANGLE::SinTable[stepped.m_dir] * m_vid->m_unk0x50) + m_x;
				if (HasMenuScriptLayout()) {
					const float scale = UIDrawScale();
					if (scale != 1.0f) {
						x = m_x + scale * (x - m_x);
						y = m_y + scale * (y - m_y - (z - m_z)) + (z - m_z);
					}
				}
				m_child->ChangeCoor(x, y, z);
			}
			else if (childVid->m_sprClass == 12 && !(childVid->m_flag & 0x2000000)) {
				ANGLE stepped = m_vid->SteppedDirection(p_dir);
				((LINKER*) m_child)->LinkRotate(stepped);
			}
			if (m_child->m_vid->m_unk0x3c == 0.0f) {
				m_child->ChangeDirection(store);
			}
		}
		VID* vid = m_vid;
		if (m_vid->m_noDir != 1) {
			int len = m_noCadr - m_begCadr;
			int dirCadrs = m_vid->m_aniDirCadrs[m_ani];
			m_begCadr = m_vid->m_aniBegCadr[m_ani];
			m_begCadr += m_vid->m_aniDirCadrs[m_ani] * (int) m_vid->RealDirection(p_dir);
			m_endCadr = m_begCadr + m_vid->m_aniDirCadrs[m_ani] - 1;
			m_noCadr = m_begCadr + len;
		}
		AngleAssign((ANGLE*) &m_dir, store);
	}
	return 0;
}

// FUNCTION: ALIEN 0x4433f0
// Returns the blocking sprite, or null when the position is free. The
// global Mouse is used as the sentinel for "blocked by terrain".
SPRITE* SPRITE::CanPlace(float p_x, float p_y, float p_z)
{
	VID* vid;
	if (!m_vid->m_unk0x18) {
		return 0;
	}
	// Khon Hunter helicopters fly over the builded terrain. Treating every
	// tree or rock height as solid kept them circling outside the map edge.
	const bool skipTerrain = GameDesc->m_id == GAME_KHON_HUNTER && m_vid->m_sprClass == 4;
	if (!skipTerrain && (m_vid->m_flag & 0x200)) {
		if (Map->GetGroundZ_vid(m_vid, p_x, p_y) - p_z > m_vid->m_unk0x64) {
			return Mouse;
		}
		if (p_z - Map->GetGroundZ_vid(m_vid, p_x, p_y) > m_vid->m_unk0x68) {
			return Mouse;
		}
		vid = m_vid;
		if (vid->m_sprClass != 7) { // B_PLAYER
			float xr = vid->m_unk0x384 - 2.0f;
			float yr = vid->m_unk0x388 - 2.0f;
			float top = p_y - yr;
			float left = p_x - xr;
			if (Map->GetGroundZ_ff(left, top) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(left, top) > m_vid->m_unk0x68) {
				return Mouse;
			}
			float bot = yr + p_y;
			if (Map->GetGroundZ_ff(left, bot) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(left, bot) > m_vid->m_unk0x68) {
				return Mouse;
			}
			float right = xr + p_x;
			if (Map->GetGroundZ_ff(right, top) - p_z > m_vid->m_unk0x64 ||
				p_z - Map->GetGroundZ_ff(right, top) > m_vid->m_unk0x68 ||
				Map->GetGroundZ_ff(right, bot) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(right, bot) > m_vid->m_unk0x68) {
				return Mouse;
			}
		}
	}
	else if (!skipTerrain) {
		float ground = Map->GetGroundZ_vid(m_vid, p_x, p_y);
		if (ground > p_z) {
			return Mouse;
		}
		vid = m_vid;
		if (vid->m_sprClass != 7) { // B_PLAYER
			float xr = vid->m_unk0x384 - 2.0f;
			float yr = vid->m_unk0x388 - 2.0f;
			float top = p_y - yr;
			float left = p_x - xr;
			if (Map->GetGroundZ_ff(left, top) > p_z) {
				return Mouse;
			}
			float bot = yr + p_y;
			if (Map->GetGroundZ_ff(left, bot) > p_z) {
				return Mouse;
			}
			float right = xr + p_x;
			if (Map->GetGroundZ_ff(right, top) > p_z) {
				return Mouse;
			}
			if (Map->GetGroundZ_ff(right, bot) > p_z) {
				return Mouse;
			}
		}
	}
	VID* myVid = m_vid;
	SPRITE* s = Hash->FirstInBox(
		p_x - myVid->m_unk0x384,
		p_y - myVid->m_unk0x388,
		p_x + myVid->m_unk0x384,
		p_y + myVid->m_unk0x388
	);
	while (s) {
		if (s != this) {
			vid = m_vid;
			if (s->m_ani < 15) {
				VID* v = s->m_vid;
				if ((float) fabs(s->m_x - p_x) < v->m_unk0x384 + vid->m_unk0x384 &&
					(float) fabs(s->m_y - p_y) < v->m_unk0x388 + vid->m_unk0x388 && v->m_unk0x24 + s->m_z >= p_z &&
					p_z + vid->m_unk0x24 >= s->m_z && (v->m_unk0x18 & vid->m_unk0x18)) {
					return s;
				}
			}
		}
		s = Hash->NextInBox();
	}
	return 0;
}

// FUNCTION: ALIEN 0x443810
SPRITE* SPRITE::CanPlaceWithCrush(float p_x, float p_y, float p_z)
{
	if (!m_vid->m_unk0x18) {
		return 0;
	}
	const bool skipTerrain = GameDesc->m_id == GAME_KHON_HUNTER && m_vid->m_sprClass == 4;
	if (!skipTerrain && (m_vid->m_flag & 0x200)) {
		if (Map->GetGroundZ_vid(m_vid, p_x, p_y) - p_z > m_vid->m_unk0x64) {
			return Mouse;
		}
		if (p_z - Map->GetGroundZ_vid(m_vid, p_x, p_y) > m_vid->m_unk0x68) {
			return Mouse;
		}
		if (m_vid->m_sprClass != 7) { // B_PLAYER
			float xr = m_vid->m_unk0x384 - 2.0f;
			float yr = m_vid->m_unk0x388 - 2.0f;
			float top = p_y - yr;
			float left = p_x - xr;
			if (Map->GetGroundZ_ff(left, top) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(left, top) > m_vid->m_unk0x68) {
				return Mouse;
			}
			float bot = yr + p_y;
			if (Map->GetGroundZ_ff(left, bot) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(left, bot) > m_vid->m_unk0x68) {
				return Mouse;
			}
			float right = xr + p_x;
			if (Map->GetGroundZ_ff(right, top) - p_z > m_vid->m_unk0x64 ||
				p_z - Map->GetGroundZ_ff(right, top) > m_vid->m_unk0x68 ||
				Map->GetGroundZ_ff(right, bot) - p_z > m_vid->m_unk0x64) {
				return Mouse;
			}
			if (p_z - Map->GetGroundZ_ff(right, bot) > m_vid->m_unk0x68) {
				return Mouse;
			}
		}
	}
	else if (!skipTerrain) {
		float ground = Map->GetGroundZ_vid(m_vid, p_x, p_y);
		if (ground > p_z) {
			return Mouse;
		}
		if (m_vid->m_sprClass != 7) { // B_PLAYER
			float xr = m_vid->m_unk0x384 - 2.0f;
			float yr = m_vid->m_unk0x388 - 2.0f;
			float top = p_y - yr;
			float left = p_x - xr;
			if (Map->GetGroundZ_ff(left, top) > p_z) {
				return Mouse;
			}
			float bot = yr + p_y;
			if (Map->GetGroundZ_ff(left, bot) > p_z) {
				return Mouse;
			}
			float right = xr + p_x;
			if (Map->GetGroundZ_ff(right, top) > p_z) {
				return Mouse;
			}
			if (Map->GetGroundZ_ff(right, bot) > p_z) {
				return Mouse;
			}
		}
	}
	VID* myVid = m_vid;
	SPRITE* s = Hash->FirstInBox(
		p_x - myVid->m_unk0x384,
		p_y - myVid->m_unk0x388,
		p_x + myVid->m_unk0x384,
		p_y + myVid->m_unk0x388
	);
	while (s) {
		if (s != this) {
			VID* vid = m_vid;
			if (s->m_ani < 15) {
				VID* v = s->m_vid;
				if ((float) fabs(s->m_x - p_x) < v->m_unk0x384 + vid->m_unk0x384 &&
					(float) fabs(s->m_y - p_y) < v->m_unk0x388 + vid->m_unk0x388 && v->m_unk0x24 + s->m_z >= p_z &&
					p_z + vid->m_unk0x24 >= s->m_z) {
					if (v->m_unk0x18 & vid->m_unk0x18) {
						return s;
					}
					if (v->m_flag & 0x4000) {
						s->Action(85, 5, 0, 0); // ACT_DAMAGE
					}
				}
			}
		}
		s = Hash->NextInBox();
	}
	return 0;
}

// GLOBAL: ALIEN 0x5da54c
int no_moved_sprite;

int SPRITE::IsXYCross(const VID* p_vid, float p_x, float p_y) const
{
	return (float) fabs(m_x - p_x) < m_vid->m_unk0x384 + p_vid->m_unk0x384 &&
		   (float) fabs(m_y - p_y) < m_vid->m_unk0x388 + p_vid->m_unk0x388;
}

// STUB: ALIEN 0x443c40
SPRITE* SPRITE::CanPlaceWithCrushAndGlide(float* p_x, float* p_y, float* p_z)
{
	if (m_vid->m_unk0x18) {
		SPRITE* blocker = CanPlace(*p_x, *p_y, *p_z);
		if (!blocker) {
			goto placed;
		}
		{
			int script = m_vid->m_unk0x408[19];
			if (script >= 0 && Map->ScriptRun(script, this, blocker == Mouse ? 0 : blocker, 0)) {
				*p_x = X();
				*p_y = Y();
				*p_z = Z();
				return 0;
			}
		}
		if (blocker != Mouse && (blocker->m_vid->m_exData->m_unk0x04 & 0x40)) {
			SPRITE* other = blocker;
			float x2 = other->m_x + *p_x - m_x;
			float y2 = other->m_y + *p_y - m_y;
			float z2 = other->Z();
			++no_moved_sprite;
			if (no_moved_sprite < 5 && !other->CanPlaceWithCrushAndGlide(&x2, &y2, &z2)) {
				if (m_vid->m_exData->m_unk0x04 & 0x40) {
					unsigned char opposite = (unsigned char) (m_dir + 0x80);
					unsigned char d1 = (unsigned char) (other->m_dir - opposite);
					unsigned char d2 = (unsigned char) (opposite - other->m_dir);
					unsigned char delta = d1 < d2 ? d1 : d2;
					if (delta < 0x10) {
						if (m_dir < 0x80) {
							other->ChangeCoor(x2, y2, z2);
						}
						goto popDepth;
					}
				}
				other->ChangeCoor(x2, y2, z2);
			}
		popDepth:
			if (no_moved_sprite) {
				--no_moved_sprite;
			}
		}
		if (!CanPlace(X(), *p_y, *p_z)) {
			*p_x = X();
			goto placed;
		}
		if (!CanPlace(*p_x, Y(), *p_z)) {
			*p_y = Y();
			goto placed;
		}
		if (blocker != Mouse) {
			SPRITE* other = blocker;
			if (other->m_ani < 15) {
				VID* v = other->m_vid;
				VID* mine = m_vid;
				if (other->IsXYCross(mine, m_x, m_y) && v->m_unk0x24 + other->m_z >= m_z &&
					m_z + mine->m_unk0x24 >= other->m_z) {
					goto placed;
				}
			}
		}
		*p_x = X();
		*p_y = Y();
		*p_z = Z();
		return blocker;

	placed:
		if (m_vid->m_flag & 0x200) {
			*p_z = Map->GetGroundZ_vid(m_vid, *p_x, *p_y);
		}
	}
	return 0;
}

// STUB: ALIEN 0x443ed0
ANGLE SPRITE::GlideDirection(ANGLE p_dir)
{
	unsigned char a3 = p_dir.m_dir;
	if (a3 <= 0x60 || a3 >= 0xa0) {
		if (a3 > 0xe0 || a3 < 0x20) {
			float hw = m_vid->m_footprintWidth * 0.5f;
			float hh = m_vid->m_footprintHeight * 0.5f;
			if (CanPlace(
					m_x - (hw = m_vid->m_footprintWidth * 0.5f),
					m_y - (hh = m_vid->m_footprintHeight * 0.5f),
					m_z
				) &&
				!CanPlace(X() + (hw = m_vid->m_footprintWidth * 0.5f), m_y, m_z)) {
				return ANGLE((unsigned char) 40);
			}
			if (CanPlace(
					m_x + (hw = m_vid->m_footprintWidth * 0.5f),
					m_y - (hh = m_vid->m_footprintHeight * 0.5f),
					m_z
				) &&
				!CanPlace(X() - (hw = m_vid->m_footprintWidth * 0.5f), m_y, m_z)) {
				return ANGLE((unsigned char) -40);
			}
		}
		else if (a3 <= 0xb0 || a3 >= 0xd0) {
			if (a3 > 0x30 && a3 < 0x50) {
				float hw = m_vid->m_footprintWidth * 0.5f;
				float hh = m_vid->m_footprintHeight * 0.5f;
				if (CanPlace(m_x + hw, m_y + hh, m_z) && !CanPlace(m_x, m_y - hh, m_z)) {
					return ANGLE((unsigned char) 40);
				}
				if (CanPlace(m_x + hw, m_y - hh, m_z) && !CanPlace(m_x, m_y + hh, m_z)) {
					return ANGLE((unsigned char) 88);
				}
			}
		}
		else {
			float hw = m_vid->m_footprintWidth * 0.5f;
			float hh = m_vid->m_footprintHeight * 0.5f;
			if (CanPlace(m_x - hw, m_y + hh, m_z) && !CanPlace(m_x, m_y - hh, m_z)) {
				return ANGLE((unsigned char) -40);
			}
			if (CanPlace(m_x - hw, m_y - hh, m_z) && !CanPlace(m_x, m_y + hh, m_z)) {
				return ANGLE((unsigned char) -88);
			}
		}
	}
	else {
		float hw = m_vid->m_footprintWidth * 0.5f;
		float hh = m_y;
		if (CanPlace(X() - (hw = m_vid->m_footprintWidth * 0.5f), hh + m_vid->m_footprintHeight * 0.5f, m_z) &&
			!CanPlace(X() + (hw = m_vid->m_footprintWidth * 0.5f), m_y, m_z)) {
			return ANGLE((unsigned char) 88);
		}
		if (CanPlace(m_x + hw, (hh = m_y) + m_vid->m_footprintHeight * 0.5f, m_z) && !CanPlace(m_x - hw, m_y, m_z)) {
			return ANGLE((unsigned char) -88);
		}
	}
	return ANGLE((unsigned char) a3);
}
