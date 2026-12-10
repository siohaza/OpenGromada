#include "sprite/sprite.h"
#include "game/game_descriptor.h"
#include "game/map.h"
#include "sprite/ex_sprite_data.h"
#include "video/vid.h"
#include "video/vid_exdata.h"

#include <math.h>
#include <stdlib.h>

// FUNCTION: ALIEN 0x4454d0
void SPRITE::ChangeHp(int p_hp)
{
	if (p_hp <= 0 && m_vid->m_defaultMaxHp) {
		if (m_ani < 0xf) {
			VID* v = m_vid;
			v->m_deaths[(m_flag >> 11) & 3]++;
			int maxHp = MaxHp();
			int overkill = GameDesc->m_extendedDeathAnimations ? 3 * maxHp / 2 : maxHp;
			int hasDeath2 = GameDesc->m_extendedDeathAnimations ? (m_vid->m_unk0x290 || m_vid->m_noAnimCadr[16])
																: (m_vid->m_unk0x290 != 0);
			if (m_unk0x54 - p_hp > overkill && hasDeath2) {
				ChangeAnimation(0x10);
			}
			else {
				ChangeAnimation(0xf);
			}
		}
	}
	else {
		VID* v = m_vid;
		int half = MaxHp() / 2;
		if (p_hp > half && m_unk0x54 <= half) {
			DestroyLink(v->m_unk0x284);
		}
		int half2 = MaxHp() / 2;
		if (p_hp <= half2 && m_unk0x54 > half2) {
			if (GameDesc->m_extendedDeathAnimations && !(m_vid->m_noAnimCadr[13] && (m_ani == 0 || m_ani == 2))) {
				FireAniEvent(13, 0);
			}
			else {
				ChangeAnimation(0xd);
			}
		}
		m_unk0x54 = p_hp;
	}
}

inline static int EnemyPriority(SPRITE* p_sprite)
{
	SPRITE* child = p_sprite->m_child;
	if (child && child->m_vid == p_sprite->m_vid->m_unk0x5c && child->m_vid->m_weaponVid && child->m_vid->m_unk0x40) {
		return child->m_vid->m_exData->m_unk0x38;
	}
	return p_sprite->m_vid->m_exData->m_unk0x38;
}

// FUNCTION: ALIEN 0x445c80
int SPRITE::IsBetterEnemy(float p_dist, float p_bestDist, SPRITE* p_cand, SPRITE* p_best)
{
	if (!p_best) {
		return 1;
	}
	VID_EXDATA* ex = m_vid->m_exData;
	if (ex->m_unk0x04 & 0x100) {
		return p_bestDist > p_dist;
	}
	SPRITE* forced = m_unk0x6c;
	if (forced) {
		if (p_best == forced) {
			return 0;
		}
		if (p_cand == forced) {
			return 1;
		}
	}
	int candFlag = p_cand->m_flag & 0x1800;
	if (candFlag == 0x1000 && (p_best->m_flag & 0x1800) != 0x1000) {
		return 0;
	}
	if ((p_best->m_flag & 0x1800) != 0x1000 && candFlag == 0x1000) {
		return 1;
	}
	if (p_best->m_vid->m_unk0x0c & 8) {
		if (!(p_cand->m_vid->m_unk0x0c & 8)) {
			return 0;
		}
		ex = m_vid->m_exData;
	}
	if (!(p_best->m_vid->m_unk0x0c & 8) && (p_cand->m_vid->m_unk0x0c & 8)) {
		return 1;
	}
	SPRITE* child = m_child;
	float range;
	if (child && child->m_vid == m_vid->m_unk0x5c && child->m_vid->m_weaponVid && child->m_vid->m_unk0x40 &&
		ex->m_unk0x18 == 0.0f) {
		range = child->m_vid->m_exData->m_unk0x18;
	}
	else {
		range = ex->m_unk0x18;
	}
	if (p_bestDist > range && p_dist <= range) {
		return 1;
	}
	int candSeek = 0;
	if (p_cand->m_vid->m_unk0x0c & 4) {
		candSeek = p_cand->Action(92, 0, 0, 0);
	}
	int bestSeek = 0;
	if (p_best->m_vid->m_unk0x0c & 4) {
		bestSeek = p_best->Action(92, 0, 0, 0);
	}
	if (!bestSeek && candSeek) {
		return 1;
	}
	if (bestSeek && !candSeek) {
		return 0;
	}
	if (EnemyPriority(p_cand) > EnemyPriority(p_best)) {
		return 1;
	}
	return EnemyPriority(p_cand) >= EnemyPriority(p_best) && p_bestDist > p_dist;
}

inline static int HasAttackWeapon(const VID* p_vid)
{
	return p_vid->m_aniChildVid[8] && p_vid->m_weapon;
}

inline static int IsAttackBusy(const SPRITE* p_sprite)
{
	return p_sprite->m_unk0x50 > 5000 || (p_sprite->m_ani == 8 && p_sprite->m_noCadr <= p_sprite->m_endCadr);
}

// STUB: ALIEN 0x4460b0
int SPRITE::AttackTact(int p_time)
{
	SPRITE* child = m_child;
	if (child) {
		VID* childVid = child->m_vid;
		if (childVid == m_vid->m_linkVid && childVid->m_aniChildVid[8] && childVid->m_weapon) {
			int result = child->AttackTact(p_time);
			if (result == 5 && m_goal) {
				return 6;
			}
			return result;
		}
	}
	VID* vid = m_vid;
	if (!HasAttackWeapon(vid)) {
		return 8;
	}
	SPRITE* goal = m_goal;
	if (!goal) {
		if (m_parent && !m_unk0x50) {
			Rotate(m_parent->Direction(), p_time);
		}
		return 5;
	}
	if (IsAttackBusy(this)) {
		int d;
		Rotate(DirectionTo(Goal(), &d), p_time);
		return 4;
	}
	int cmd = m_flag & 0x7c;
	if (cmd != 20 && cmd != 12 && cmd != 16) {
		if (m_parent && !m_unk0x50) {
			Rotate(m_parent->Direction(), p_time);
		}
		return 6;
	}
	VID_EXDATA* vex = vid->m_exData;
	float dx = (float) fabs(goal->m_x - m_x);
	float dy = (float) fabs(goal->m_y - m_y);
	float dist;
	if (dx > dy) {
		dist = dx + dy * 0.5f;
	}
	else {
		dist = dx * 0.5f + dy;
	}
	if (m_parent && cmd != 20 && (dist >= vex->m_unk0x18 || dist <= vex->m_unk0x3c)) {
		Rotate(m_parent->Direction(), p_time);
	}
	else {
		int d;
		ANGLE aim = DirectionTo(Goal(), &d);
		if (!Rotate(aim, p_time).m_dir || (vex->m_unk0x04 & 1)) {
			if (dist <= vex->m_unk0x18) {
				int cost = m_vid->m_aniFireCount[8];
				if ((int) Action(92, 0, 0, 0) >= abs(cost)) {
					Action(93, -cost, 0, 0);
					ChangeAnimation(8); // ANI_FIGHT
					m_unk0x50 = m_vid->m_exData->m_unk0x20 + 5000;
					return 0;
				}
				return 7;
			}
			if ((m_flag & 0x7c) == 12) {
				return 1;
			}
			if (vex->m_unk0x14 + vex->m_unk0x14 <= dist) {
				return 3;
			}
			return 2;
		}
	}
	if (!(dist <= vex->m_unk0x18)) {
		if ((m_flag & 0x7c) == 12) {
			return 1;
		}
		if (!(vex->m_unk0x14 + vex->m_unk0x14 <= dist)) {
			return 2;
		}
		return 3;
	}
	return 4;
}
