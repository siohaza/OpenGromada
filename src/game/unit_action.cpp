#include "game/unit.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/map.h"
#include "sprite/ex_sprite_data.h"
#include "sprite/sprite_state.h"
#include "util/game_random.h"
#include "util/myerror.h"
#include "util/resource.h"
#include "util/stream.h"
#include "video/vid.h"
#include "video/vid_exdata.h"

#include <climits>
#include <cstdint>
#include <cstring>
#include <stdlib.h>
#include <vector>

namespace
{

bool UnitRecordError(STREAM* p_stream, const char* p_reason)
{
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream)) {
		return resource->Fail(p_reason);
	}
	if (Map) {
		Map->m_logic.RuntimeError(p_reason);
	}
	else {
		MYERROR::Log(::Error, "UNIT record: %s", p_reason);
	}
	return false;
}

bool ReadUnitWord(STREAM* p_stream, uint32_t& p_value, int p_bytes)
{
	unsigned char bytes[4] = {};
	if (!p_stream || p_stream->Read(bytes, p_bytes)) {
		return UnitRecordError(p_stream, "truncated native UNIT record");
	}
	p_value = 0;
	for (int i = 0; i < p_bytes; ++i) {
		p_value |= uint32_t(bytes[i]) << (8 * i);
	}
	return true;
}

bool WriteUnitWord(STREAM* p_stream, uint32_t p_value, int p_bytes)
{
	unsigned char bytes[4];
	for (int i = 0; i < p_bytes; ++i) {
		bytes[i] = (unsigned char) (p_value >> (8 * i));
	}
	return (p_stream && !p_stream->Write(bytes, p_bytes)) ||
		   UnitRecordError(p_stream, "cannot write native UNIT record");
}

bool ReadLegacyUnitTail(UNIT* p_unit, STREAM* p_stream, int p_version, bool p_compact)
{
	if (Map && Map->m_logic.m_runtimeFault) {
		return false;
	}
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream); resource && !resource->Good()) {
		return false;
	}
	if (p_compact && p_version < 0) {
		return UnitRecordError(p_stream, "invalid native UNIT map version");
	}
	uint32_t army = 0;
	uint32_t behavior = 0;
	if (p_compact && p_version < 7 && !ReadUnitWord(p_stream, army, 1)) {
		return false;
	}
	if (!ReadUnitWord(p_stream, behavior, p_compact ? 1 : 4)) {
		return false;
	}
	uint32_t count = 0;
	if ((!p_compact || p_version >= 6) && !ReadUnitWord(p_stream, count, p_compact ? 2 : 4)) {
		return false;
	}
	if (count > uint32_t(p_compact ? SHRT_MAX : INT_MAX / 2)) {
		return UnitRecordError(p_stream, "invalid native UNIT item count");
	}
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream); resource && count > uint32_t(resource->Remaining() / 2)) {
		return UnitRecordError(p_stream, "native UNIT items exceed record boundary");
	}
	std::vector<int> items;
	items.reserve(count < 512 ? count : 512);
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t value = 0;
		if (!ReadUnitWord(p_stream, value, 2)) {
			return false;
		}
		items.push_back(value >= 0x8000 ? int(value) - 0x10000 : int(value));
	}
	if (p_compact && p_version == 6) {
		uint32_t obsolete = 0;
		if (!ReadUnitWord(p_stream, obsolete, 1)) {
			return false;
		}
	}
	if (p_compact && p_version < 7) {
		items.clear();
	}
	if (!items.empty() && !p_unit->m_exData) {
		p_unit->m_exData = new EX_SPRITE_DATA(p_unit);
	}
	if (p_unit->m_exData) {
		LIST_INT& list = p_unit->m_exData->m_list;
		int* data = items.empty() ? nullptr : new int[items.size()];
		for (size_t i = 0; i < items.size(); ++i) {
			data[i] = items[i];
		}
		delete[] list.m_data;
		list.m_data = data;
		list.m_n = list.m_max = (int) items.size();
	}
	if (p_compact) {

		p_unit->m_unk0x8c = (p_unit->m_unk0x8c & ~0xff) | int(behavior);
		if (p_version < 7) {
			p_unit->ChangeArmy((int) army);
		}
	}
	else {
		static_assert(sizeof(p_unit->m_unk0x8c) == sizeof(behavior));
		memcpy(&p_unit->m_unk0x8c, &behavior, sizeof(behavior));
	}
	return true;
}

bool WriteLegacyUnitTail(UNIT* p_unit, STREAM* p_stream)
{
	if (Map && Map->m_logic.m_runtimeFault) {
		return false;
	}
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream); resource && !resource->Good()) {
		return false;
	}
	const LIST_INT* list = p_unit->m_exData ? &p_unit->m_exData->m_list : nullptr;
	const int count = list ? list->m_n : 0;
	if (count < 0 || count > INT_MAX / 2 || (count && !list->m_data)) {
		return UnitRecordError(p_stream, "invalid native UNIT item storage");
	}
	if (!WriteUnitWord(p_stream, (uint32_t) p_unit->m_unk0x8c, 4) || !WriteUnitWord(p_stream, (uint32_t) count, 4)) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (!WriteUnitWord(p_stream, (uint32_t) list->m_data[i], 2)) {
			return false;
		}
	}
	return true;
}

}

inline static int UnitHaveArmedLink(UNIT* p_unit)
{
	return p_unit->m_child && p_unit->m_child->m_vid == p_unit->m_vid->m_linkVid &&
		   p_unit->m_child->m_vid->m_aniChildVid[8] && p_unit->m_child->m_vid->m_weapon;
}

// FUNCTION: ALIEN 0x447500
decomp_intptr UNIT::Action(int p_action, decomp_intptr p_a, decomp_intptr p_b, decomp_intptr p_c)
{

	int state;
	switch (p_action) {
	case 93: { // ACT_ADD_AMMO
		int max = m_vid->GetMaxAmmo();
		if (max == 999999) {
			m_ammo = 63999936;
			return max;
		}
		m_ammo += p_a << 6;
		state = m_ammo;
		if (m_ammo < 0) {
			m_ammo = 0;
		}
		if (m_unk0x74) {
			m_ammo = m_vid->GetMaxAmmo() << 6;
		}
		return state;
	}
	case 92: // ACT_GET_AMMO
		return m_ammo / 64;
	case 95: // ACT_SET_BEHAVE
		m_unk0x8c = p_a;
		if (m_child) {
			m_child->Action(p_action, p_a, p_b, p_c);
		}
		break;
	case 94: // ACT_GET_BEHAVE
		return m_unk0x8c;
	case 130: { // ACT_NEXT_COMMAND
		int ani = m_ani;
		if (ani < 15) {
			if (m_speed != 0.0f) {
				if (ani != 2) {
					ChangeAnimation(2); // ANI_GO
				}
			}
			else {
				ChangeAnimation(0); // ANI_STAND
			}
			if ((m_flag & 0x7c) == 0xc) {
				SPRITE* turret = m_child;
				if (turret && turret->m_vid == m_vid->m_linkVid && turret->m_vid->m_aniChildVid[8] &&
					turret->m_vid->m_weapon && m_goal && !turret->m_goal) {
					turret->SetCommand(3, m_goal);
				}
			}
			if ((m_flag & 0x7c) == 0x10) {
				SPRITE* turret = m_child;
				if (turret && turret->m_vid == m_vid->m_linkVid && turret->m_vid->m_aniChildVid[8] &&
					turret->m_vid->m_weapon && m_goal && !turret->m_goal) {
					turret->SetCommand(4, m_goal);
				}
			}
			if (UnitHaveArmedLink(this) || !m_turn) {
				{
					unsigned int dur = m_vid->m_aniDuration[m_ani];
					int dt = CurrentTime - PrevCurrentTime;
					if ((unsigned int) dt <= dur) {
						dt = (int) dur;
					}
					state = m_unk0x04 = AttackTact(dt);
				}
				if (state != 7) {
					if (state == 1) {
						float speed = m_exData ? m_exData->m_unk0x20 : m_vid->m_unk0x2c;
						if (speed == 0.0f) {
							if (UnitHaveArmedLink(this) && m_child->m_goal) {
								SetCommand(0, 0);
							}
							else if (m_goal) {
								SetCommand(0, 0);
							}
						}
						else if (m_speed == 0.0f) {
							StartMove();
						}
						int cmd = m_flag & 0x7c;
						if ((cmd == 12 || cmd == 16) && UnitHaveArmedLink(this) && (m_unk0x8c & 1) &&
							(m_child->m_unk0x50 || !(GameRand() % 4))) {
							SPRITE* enemy = SeekEnemy();
							if (enemy) {
								m_child->SetCommand(4, enemy);
							}
						}
						goto notAttacking;
					}
					if (!state && m_speed != 0.0f) {
						if (!UnitHaveArmedLink(this) || m_goal == m_child->m_goal) {
							Stop();
							goto notAttacking;
						}
					}
					if (state == 2) {
					patrol:
						if ((m_unk0x8c & 2) && m_speed == 0.0f) {
							StartMove();
							goto notAttacking;
						}
						goto seekTick;
					}
					if (state != 3) {
						goto notAttacking;
					}
				}

				SetCommand(0, 0);
			}
			else {
				state = 2;
				goto patrol;
			}
		notAttacking:
			if (state == 6) {
				if (!(m_unk0x8c & 1)) {
					goto lastGuard;
				}
				if (m_unk0x8c & 2) {
					SPRITE* enemy = SeekEnemy();
					if (enemy) {
						SetCommand(4, enemy);
					}
				}
				else {
					if (!UnitHaveArmedLink(this)) {
						goto lastGuard;
					}
					SPRITE* enemy = SeekEnemy();
					if (enemy) {
						m_child->SetCommand(4, enemy);
					}
				}
			}
			if (state == 2 || state == 5) {
			seekTick:
				if (m_unk0x8c & 1) {
					int cmd = m_flag & 0x7c;
					if (!cmd || cmd == 4 || cmd == 16) {
						if (m_endCadr > m_begCadr || (UnitHaveArmedLink(this) ? m_child->m_unk0x50 : m_unk0x50) ||
							!(GameRand() % 11)) {
							SPRITE* enemy = SeekEnemy();
							if (enemy) {
								SetCommand(4, enemy);
							}
						}
					}
				}
			}
		lastGuard:
			if (0 == (m_flag & 0x7c) && !m_goal && !m_unk0x50) {
				Stop();
			}
		}
		break;
	}
	case 85: { // ACT_DAMAGE
		decomp_intptr result = TERRAIN::Action(p_action, p_a, p_b, p_c);
		if (GameDesc->m_wanderWhenHit && p_a >= 0 && 0 == (m_flag & 0x7c) &&
			(m_exData ? m_exData->m_unk0x20 : m_vid->m_unk0x2c) != 0.0f) {
			unsigned char dir = GameRand() % 256;
			float z = m_z;
			float y = m_y;
			float c = ANGLE::CosTable[dir];
			float x = m_x;
			float s = ANGLE::SinTable[dir];
			Move(new SPRITE(EmptyVid, s * 64.0f + x, y - c * 64.0f, z, ANGLE(0), 0));
		}
		return result;
	}
	case 86: { // ACT_REPAIR
		VID* vid = m_vid;
		VID* link = vid->m_linkVid;
		int maxAmmo;
		if (link && link->m_aniChildVid[8] && link->m_weapon) {
			maxAmmo = link->m_exData->m_maxAmmo;
		}
		else {
			maxAmmo = vid->m_exData->m_maxAmmo;
		}
		m_ammo = maxAmmo << 6;
		return TERRAIN::Action(p_action, p_a, p_b, p_c);
	}
	case 80: { // ACT_SAVE
		TERRAIN::Action(p_action, p_a, p_b, p_c);
		if (GameDesc->m_unitRecordsHaveShortList) {
			WriteLegacyUnitTail(this, (STREAM*) p_a);
			return 0;
		}
		((STREAM*) p_a)->Write(&m_unk0x8c, 4);
		break;
	}
	case 81: { // ACT_RESTORE
		TERRAIN::Action(p_action, p_a, p_b, p_c);
		STREAM* stream = (STREAM*) p_a;
		if (GameDesc->m_unitRecordsHaveShortList) {
			ReadLegacyUnitTail(this, stream, (int) p_b, false);
			return 0;
		}
		stream->Read(&m_unk0x8c, 4);
		if (p_b == 11) {
			LIST_INT list;
			list.Read(stream);
			for (int i = 0; i < list.m_n; ++i) {
				InsertItem(list.m_data[i]);
			}
		}
		else if (p_b < 11) {
			LIST_SHORT list;
			list.Read(stream);
			for (int i = 0; i < list.m_n; ++i) {
				InsertItem(list.m_data[i]);
			}
		}
		break;
	}
	case 200: {
		TERRAIN::Action(p_action, p_a, p_b, p_c);
		STREAM* stream = (STREAM*) p_a;
		if (GameDesc->m_unitRecordsHaveShortList) {
			ReadLegacyUnitTail(this, stream, (int) p_b, true);
			return 0;
		}
		if (p_b < 7) {
			state = 0;
			stream->Read(&state, 1);
			ChangeArmy(state);
		}
		stream->Read(&m_unk0x8c, 1);
		break;
	}
	case 97: { // ACT_SET_ARMY
		state = (m_flag >> 11) & 3;
		ChangeArmy(p_a);
		if (state != ((m_flag >> 11) & 3) && m_vid->m_idx == GameDesc->m_armyChangeCallbackVid) {
			Map->ScriptRun(EvFunctionNumber[15], this, 0, 0);
		}
		break;
	}
	default:
		return TERRAIN::Action(p_action, p_a, p_b, p_c);
	}
	return 0;
}
