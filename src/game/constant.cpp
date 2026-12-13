#include "game/constant.h"

#include "game/game_descriptor.h"
#include "util/myerror.h"
#include "util/resource.h"

#include <string.h>

// FUNCTION: ALIEN 0x42df40
CONSTS::CONSTS(RESOURCE* p_res)
{
	memset(this, 0, sizeof(*this));
	RESOURCE* res = p_res;
	int ignored;
	if (res->GoBegin(0x54534e43)) {
		if (!GameDesc || GameDesc->m_objSchema != GAME_OBJ_KHON_HUNTER) {
			MYERROR::Log(
				::Error,
				// STRING: ALIEN 0x483ab8
				"!!!ERROR!!! CNST Load Constant section not found"
			);
		}
		return;
	}
	auto readScaled = [res](float& target, float scale) {
		if (GameDesc && GameDesc->m_id == GAME_LOCOLAND) {
			int value = 0;
			res->ReadWords(&value, 4);
			target = (float) value;
		}
		else {
			res->Read(&target, 4);
		}
		target *= scale;
	};
	readScaled(m_unk0x00, 0.001f);
	readScaled(m_unk0x04, 0.001f);
	readScaled(m_unk0x08, 0.000001f);
	readScaled(m_unk0x0c, 0.000001f);
	res->Read(&m_repairByRepairHp, 4);
	res->Read(&m_addAmmo, 4);
	readScaled(m_unk0x18, 0.001f);
	readScaled(m_unk0x1c, 0.001f);
	res->Read(&m_unk0x20, 4);
	res->Read(&m_unk0x24, 4);
	res->Read(&ignored, 4);
	res->Read(&m_unk0x2c, 4);
	res->Read(&m_unk0x30, 4);
	res->Read(&m_unk0x34, 4);
	res->Read(&m_depoAddHp, 4);
	res->Read(&m_buildingAddHp, 4);
	res->Read(&m_unk0x40, 4);
	res->Read(&m_repairDockTime, 4);
	res->Read(&m_unk0x48, 4);
	res->Read(&m_balloonAddAmmo, 4);
	res->Read(&m_unk0x50, 4);
	res->Read(&m_unk0x54, 4);
	res->Read(&m_unk0x58, 4);
	res->Read(&m_unk0x5c, 4);
	readScaled(m_minMoveSpeed, 0.001f);
	res->Read(&m_unk0x64, 4);
}
