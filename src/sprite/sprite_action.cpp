#include "sprite/sprite.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/map.h"
#include "game/unit.h"
#include "game/viewport_math.h"
#include "gfx/graph.h"
#include "sprite/ex_sprite_data.h"
#include "sprite/sprite_state.h"
#include "util/game_random.h"
#include "util/myerror.h"
#include "util/resource.h"
#include "video/vid.h"
#include "video/vid_exdata.h"
#include "world/hash_map.h"

#include <algorithm>
#include <bit>
#include <math.h>
#include <memory>
#include <stdlib.h>

static bool FlagmanNearAction(decomp_intptr p_x, decomp_intptr p_y, decomp_intptr p_radius)
{
	const int army = Map->m_curArmy & 3;
	const SPRITE* flagman = Map->m_player[army] ? Map->Flagman(army) : nullptr;
	return flagman && SPRITE::NearDistanceTo((float) p_x - flagman->m_x, (float) p_y - flagman->m_y) < (float) p_radius;
}

inline static int AniStepTime(const VID* p_vid, int p_ani)
{
	unsigned int duration = p_vid->m_aniDuration[p_ani];
	unsigned int dt = CurrentTime - PrevCurrentTime;
	return (int) (dt > duration ? dt : duration);
}

inline static void ActionFloat(float* p_out, int p_value)
{
	float converted = (float) p_value;
	*p_out = converted;
}

// STUB: ALIEN 0x440830
decomp_intptr SPRITE::Action(int p_action, decomp_intptr p_a, decomp_intptr p_b, decomp_intptr p_c)
{
	const bool zombieScript = GameDesc->m_scriptDialect == GAME_SCRIPT_ZS1;
	if ((p_action & 0xff) == 113 && GameDesc->m_scriptDialect == GAME_SCRIPT_CRAZY_LUNCH) {
		if (!m_exData)
			m_exData = new EX_SPRITE_DATA(this);
		m_exData->m_unk0x10 = p_a;
		return 0;
	}

	switch (p_action & 0xff) {
	case 201:
		ChangeAnimation(p_a);
		ChangeDirection(ANGLE((unsigned char) p_b));
		return 0;
	case 202:
		return m_ani;
	case 203:
		ChangeCoor((float) p_a, (float) p_b, Z());
		return 0;
	case 204:
		ChangeCoor(m_x, m_y, (float) p_a);
		return 0;
	case 9:                     // ACT_SALUT
		if (m_ani != 8) {       // ANI_FIGHT
			ChangeAnimation(9); // ANI_SALUT
		}
		return 0;
	case 112:
		if (GameDesc->m_scriptDialect == GAME_SCRIPT_CRAZY_LUNCH) {

			SetCommand((int) p_a, (SPRITE*) p_b);
			return 0;
		}
		if (!m_exData) {
			m_exData = new EX_SPRITE_DATA(this);
		}
		m_exData->m_unk0x10 = p_a;
		return 0;
	case 118:
		if (zombieScript) {
			SetGamma(GAMMA(GAMMA::DECODE, (unsigned int) p_a));
		}
		return 0;
	case 119:
		if (zombieScript) {
			SetCommand((int) p_a, (SPRITE*) p_b);
		}
		return 0;
	case 138:
		if (zombieScript) {
			if (!m_exData) {
				m_exData = new EX_SPRITE_DATA(this);
			}
			m_exData->m_unk0x20 = (float) p_a * 0.001f;
			if (m_speed > m_exData->m_unk0x20) {
				m_speed = m_exData->m_unk0x20;
			}
		}
		return 0;
	case 134: {
		if (zombieScript && p_a == -1) {
			ScalarDeletingDestructor(1);
			return 0;
		}
		if (p_a < 0 || p_a >= Map->m_noVid || !Map->m_vids[p_a]) {
			return 0;
		}
		if (zombieScript && p_a > 0 && p_b == 0 && p_c == 0) {
			while (SPRITE* victim = Map->FindNearestSprite(MAP::MakeVidQuery((int) p_a), 0.0f, 0.0f, 40000.0f, 0)) {
				victim->ScalarDeletingDestructor(1);
			}
			return 0;
		}
		SPRITE* found = Map->GetSpriteScr(MAP::MakeVidQuery((int) p_a), (float) p_b, (float) p_c);
		if (found) {
			found->ScalarDeletingDestructor(1);
		}
		return 0;
	}
	case 35: {
		int nvid = p_a;
		if (!nvid) {
			nvid = (int) Action(59, 4, 0, 0);
		}
		if (nvid <= 0 || nvid >= Map->m_noVid || !Map->m_vids[nvid]) {
			return 0;
		}

		float x;
		ActionFloat(&x, p_b);
		float y;
		ActionFloat(&y, p_c);
		if (p_b == 0 && p_c == 0) {
			x = m_x;
			y = m_y;
		}
		else {
			if (p_b < 0) {
				x = m_x - (float) p_b - (float) (2 * (GameRand() % (1 - p_b)));
			}
			if (p_c < 0) {
				y = m_y - (float) p_c - (float) (2 * (GameRand() % (1 - p_c)));
			}
		}

		SPRITE* child = Map->CreateSprite(Map->Vid(nvid), x, y, GetZ(), Direction(), this);
		if (!child) {
			return 0;
		}
		if (zombieScript && !ActionStackHaveCommand(73)) {
			return 0;
		}
		Action(75, (decomp_intptr) child, 0, 0);
		return 0;
	}
	case 101:
		return (decomp_intptr) m_child;
	case 103:
		return (decomp_intptr) m_parent;
	case 132:
		m_flag |= 0x100;
		Hash->Delete(this);
		Remove();
		return 0;
	case 43: {
		if (FlagmanNearAction(p_a, p_b, p_c)) {
			return 0;
		}
		ACT act(p_action, p_a, p_b, p_c);
		m_actions.Insert(act);
		return 0;
	}
	case 133:
		m_flag &= ~0x100;
		Hash->Insert(this);
		Insert();
		return 0;
	case 98:
		if (p_a) {
			m_flag |= 0x10000;
			if (m_child) {
				m_child->InvisibleOn();
			}
		}
		else {
			m_flag &= ~0x10000;
			if (m_child) {
				m_child->InvisibleOff();
			}
		}
		return 0;
	case 109:
		return (int) (m_speed * 1000.0f);
	case 110:
		m_speed = (float) p_a * 0.001f;
		return 0;
	case 107:
		return (int) (m_unk0x24 * 1000.0f);
	case 108:
		m_unk0x24 = (float) p_a * 0.001f;
		return 0;
	case 73:
		m_actions.Insert(ACT(p_action, p_a, p_b, p_c));
		Action(130, 0, 0, 0);
		return 0;
	case 72: {
		m_actions.Release();
	}
		return 0;
	case 76:
		return m_actions.m_n;
	case 71:
		m_actions.SetNumber(p_a + 1);
		m_noCadr = m_endCadr;
		return 0;
	case 75: {
		SPRITE* dest = (SPRITE*) p_a;
		if (!dest || dest == this) {
			return 0;
		}
		dest->ResetActionStack();
		if (m_actions.m_n <= 0) {
			return 0;
		}
		for (int i = 0; i < m_actions.m_n; ++i) {
			ACT& src = m_actions.m_data[i];
			if (src.m_cmd == 0x49) {
				return 0;
			}
			ACT act(src.m_cmd, src.m_a, src.m_b, src.m_c);
			dest->m_actions.Insert(act);
		}
		return 0;
	}
	case 74:

		SetCommand((p_action >> 8) & 0xff, (SPRITE*) p_a);
		if (p_a) {
			((SPRITE*) p_a)->ReleaseRef();
		}
		return 0;
	case 68: // ACT_CHANGE_COORDINATES
		m_x = (float) p_a;
		m_y = (float) p_b;
		return 0;
	case 69: // ACT_CHANGE_COORDINATE_Z
		m_z = (float) p_a;
		return 0;
	case 70: {
		ACT act((((m_flag >> 2) & 0x1f) << 8) + 0x4a, (decomp_intptr) m_goal, 0, 0);
		m_actions.Insert(act);
		if (m_goal) {
			++m_goal->m_noRef;
		}
		return 0;
	}
	case 54:
		InsertItem(p_a);
		return 0;
	case 58:
		if (!m_exData || p_a < 0 || p_a >= m_exData->m_list.m_n) {
			return 0;
		}
		return m_exData->m_list.m_data[p_a];
	case 56: {
		if (!m_exData) {
			return 0;
		}
		int value = p_a;
		if (m_exData->m_list.Location(&value) < 0) {
			return 0;
		}
		return 1;
	}
	case 55: {
		if (!m_exData) {
			return 0;
		}
		int value = p_a;
		int idx = m_exData->m_list.Location(&value);
		if (m_exData->m_list.DeleteNumber(idx)) {
			return 0;
		}
		return 1;
	}
	case 57:
		if (m_exData) {
			LIST_INT& list = m_exData->m_list;
			int* data = list.m_data;
			list.m_max = 0;
			list.m_n = 0;
			delete[] data;
			list.m_data = 0;
		}
		return 0;
	case 59: {
		unsigned int mask = p_a ? (unsigned int) p_a : 0xffffff;
		EX_SPRITE_DATA* ex = m_exData;
		if (!ex) {
			return -1;
		}

		int count = 0;
		for (int i = 0; i < ex->m_list.m_n; ++i) {
			int idx = ex->m_list.m_data[i];
			VID* vid = idx >= 0 && idx < Map->m_noVid ? Map->m_vids[idx] : 0;
			if (!vid) {
				vid = EmptyVid;
			}
			if (vid->m_unk0x0c & mask) {
				++count;
			}
		}

		int pick = GameRand() % count;
		ex = m_exData;
		if (ex->m_list.m_n <= 0) {
			return -1;
		}
		for (int j = 0; j < ex->m_list.m_n; ++j) {
			int idx = ex->m_list.m_data[j];
			VID* vid = idx >= 0 && idx < Map->m_noVid ? Map->m_vids[idx] : 0;
			if (!vid) {
				vid = EmptyVid;
			}
			if ((vid->m_unk0x0c & mask) && --pick < 0) {
				return ex->m_list.m_data[j];
			}
		}
		return -1;
	}
	case 130: {
		if (m_ani >= 0xf) {
			return 0;
		}

		int sway;
		if (m_parent) {
			sway = 1;
		}
		else {
			float speed = m_exData ? m_exData->m_unk0x20 : m_vid->m_unk0x2c;
			sway = speed == 0.0f;
		}
		if (sway && (m_vid->m_flag & 0x1000) && Graph->m_windForce != 0.0f) {
			unsigned char windDir;
			Rotate(*(ANGLE*) Graph->WindDirection(&windDir), AniStepTime(m_vid, m_ani));
		}

		if (m_speed != 0.0f) {
			if (m_ani != 2) {
				ChangeAnimation(2);
			}
		}
		else {
			if (m_ani < 6 || m_ani == 0xa) {
				return 0;
			}
			ChangeAnimation(0);
		}
		return 0;
	}
	case 62: { // ACT_CHANGE_VID
		if (p_a < 0 || p_a >= Map->m_noVid) {
			return 0;
		}
		VID* newVid = Map->m_vids[p_a];
		if (!newVid) {
			return 0;
		}
		if (m_vid->m_idx == p_a) {
			return 0;
		}

		if (m_vid->m_sprClass != newVid->m_sprClass) {
			MYERROR::Error(
				::Error,
				"SPRITE %i",
				4,
				// STRING: ALIEN 0x484494
				"ACT_CHANGE_VID",
				p_a,
				m_vid ? m_vid->m_idx : -1
			);
		}

		for (VID* link = m_vid->m_linkVid; link; link = link->m_linkVid) {
			DestroyLink(link);
		}

		m_flag &= ~0x2000;
		Hash->Delete(this);
		Remove();
		int oldArmy = (m_flag >> 11) & 3;
		if (m_vid->m_entitiesNumber[oldArmy]) {
			--m_vid->m_entitiesNumber[oldArmy];
		}

		VID* target = p_a >= 0 && p_a < Map->m_noVid && Map->m_vids[p_a] ? Map->m_vids[p_a] : EmptyVid;
		m_vid = target;
		target->m_unk0x458 = RealCurrentTime;
		int newArmy = (m_flag >> 11) & 3;
		++target->m_entitiesNumber[newArmy];

		int anim = p_b >= 0 ? p_b : m_ani;
		unsigned char savedDir = m_dir;
		AngleAssign((ANGLE*) &m_dir, ANGLE(0));
		m_ani = 0;
		m_begCadr = 0;
		m_noCadr = 0;
		m_endCadr = m_vid->m_aniDirCadrs[0] - 1;

		if (m_vid->m_unk0x478) {
			if (!m_exData) {
				m_exData = new EX_SPRITE_DATA(this);
			}
			else {
				m_exData->m_unk0x10 = m_vid->DefaultLifetime();
			}
		}

		Insert();
		Hash->Insert(this);
		CreateLink();
		ChangeAnimation(anim);
		ChangeDirection(ANGLE(savedDir));
		return 0;
	}
	case 135:
		PlaySFX(p_a);
		return 0;
	case 131:
		if (zombieScript) {
			int value = (int) p_b;
			if ((int) p_c == 1) {
				value = static_cast<int>(int64_t(value) + Map->m_logic.GetActionN(static_cast<int>(p_a)));
			}
			Map->m_logic.SetActionN((int) p_a, value);
			return 0;
		}
		Map->ScriptRun(p_a, this, 0, 0);
		return 0;
	case 42: // ACT_STOP
		SetCommand(0, 0);
		return 0;
	case 61:
		ChangeAnimation(p_a);
		return 0;
	case 60:
		ChangeDirection(ANGLE((unsigned char) p_a));
		return 0;
	case 63:
		if (HasUIScriptLayout() && Graph && Map) {
			GRAPH_CORE* graph = (GRAPH_CORE*) Graph;
			if (HasMenuScriptLayout() && GameDesc->m_menuScriptWidth > 0 && GameDesc->m_menuScriptHeight > 0) {
				const auto point = UI_SCALING::TransformCenteredMenuPoint(
					(float) p_a - Map->m_shiftX,
					(float) p_b - Map->m_shiftY,
					(float) p_c,
					0,
					0,
					GameDesc->m_menuScriptWidth,
					GameDesc->m_menuScriptHeight,
					graph->m_width,
					graph->m_height,
					UIDrawScale()
				);
				ChangeCoor(point.m_x + Map->m_shiftX, point.m_y + Map->m_shiftY, point.m_z);
				return 0;
			}
			// Preserve the menu root's assigned anchor.
			UI_SCALING::AXIS_ANCHOR anchorX = UIAnchorX();
			UI_SCALING::AXIS_ANCHOR anchorY = UIAnchorY();
			UI_SCALING::MENU_POINT point = UI_SCALING::TransformAnchoredScriptPoint(
				(float) p_a - Map->m_shiftX,
				(float) p_b - Map->m_shiftY,
				(float) p_c,
				graph->m_width,
				graph->m_height,
				UIDrawScale(),
				anchorX,
				anchorY
			);
			ChangeCoor(point.m_x + Map->m_shiftX, point.m_y + Map->m_shiftY, point.m_z);
			SetUIScriptLayout(UIScale(), anchorX, anchorY);
		}
		else {
			ChangeCoor((float) p_a, (float) p_b, (float) p_c);
		}
		return 0;
	case 105:
		return (decomp_intptr) m_unk0x50;
	case 106:
		m_unk0x50 = p_a;
		return 0;
	case 97:
		ChangeArmy(p_a);
		return 0;
	case 96:
		return (m_flag >> 11) & 3;
	case 90:
		return (decomp_intptr) m_goal;
	case 91: {
		SPRITE* goal = new SPRITE(EmptyVid, (float) p_a, (float) p_b, (float) p_c, ANGLE(0), 0);
		SetGoal(goal);
		return 0;
	}
	case 92:
	case 93:
		if (!m_parent) {
			return 0;
		}
		return m_parent->Action(p_action, p_a, p_b, p_c);
	case 83: // ACT_SET_INVULNERABLE
		m_invulnerable = (int) p_a;
		return 0;
	case 84: // ACT_GET_INVULNERABLE
		return m_invulnerable;
	case 99: // ACT_GET_PARENT
		if (GameDesc->m_scriptDialect == GAME_SCRIPT_CRAZY_LUNCH) {
			Map->m_logic.RuntimeError("unsupported Crazy Lunch SET_HASH action", p_action);
			return 0;
		}
		return (decomp_intptr) m_parent;
	case 111:
		return (m_flag >> 2) & 0x1f;
	case 100: {
		VID* vid = m_vid;
		SPRITE* child = m_child;
		if (child) {
			VID* childVid = child->m_vid;
			if (childVid == vid->m_linkVid && childVid->m_weaponVid && childVid->m_weapon &&
				vid->m_exData->m_unk0x18 == 0.0f) {
				return (int) childVid->m_exData->m_unk0x18;
			}
		}
		return (int) vid->m_exData->m_unk0x18;
	}
	case 87:
		return m_unk0x54;
	case 88:
		if (!p_a) {
			ChangeHp(MaxHp() * p_b / 100);
		}
		else {
			ChangeHp(p_a);
		}
		return 0;
	case 89:
		return PercentHp() * 100 / 255;
	case 85:
		if (m_unk0x54 >= MaxHp() && p_a < 0) {
			return 1;
		}
		if (m_ani >= 15) {
			return 0;
		}
		if (m_vid->m_unk0x408[18] >= 0) {
			int hook = Map->ScriptRun(m_vid->m_unk0x408[18], this, (SPRITE*) p_b, p_a);
			if (zombieScript) {
				if (hook > 0) {
					return 0;
				}
				if (hook < 0) {
					p_a = -hook;
				}
			}
			else if (hook) {
				return 0;
			}
		}
		if (m_vid->m_defaultMaxHp) {
			ChangeHp(m_unk0x54 - p_a);
		}
		if (m_unk0x54 > MaxHp() && p_a < 0) {
			m_unk0x54 = MaxHp();
		}
		if (p_a <= 0) {
			return 0;
		}
		if (m_vid->m_noAnimCadr[7] && (m_ani == 0 || m_ani == 2)) {
			ChangeAnimation(7);
			return 0;
		}
		if (m_vid->m_unk0x408[7] >= 0 && Map->ScriptRun(m_vid->m_unk0x408[7], this, (SPRITE*) p_b, 0)) {
			return 0;
		}
		if (m_vid->m_aniSfx[7]) {
			PlaySFX(m_vid->m_aniSfx[7]);
		}
		if (m_vid->m_aniChildVid[7]) {
			p_c = m_ani;
			m_ani = 7;
			CreateChild();
			m_ani = p_c;
		}
		return 0;
	case 86: {
		DestroyLink(m_vid->m_unk0x284);
		m_unk0x54 = MaxHp();
		if (m_child && m_child->m_vid == m_vid->m_linkVid) {
			m_child->Action(86, 0, 0, 0);
		}
		else {
			CreateLink();
		}
		return 0;
	}
	case 38: {
		if (GameRand() % 5 == 0) {
			ChangeAnimation(0);
			return 0;
		}
		if (GameRand() % 5 == 0) {
			ChangeAnimation(12);
			return 0;
		}

		if (m_ani == 4 && GameRand() % 3 != 0) {
			Rotate(ANGLE(m_dir) - (unsigned char) 0x40, AniStepTime(m_vid, m_ani));
			return 0;
		}
		if (m_ani == 5 && GameRand() % 3 != 0) {
			Rotate(ANGLE(m_dir) + (unsigned char) 0x40, AniStepTime(m_vid, m_ani));
			return 0;
		}
		if (GameRand() % 4 != 0) {
			return 0;
		}
		if (GameRand() % 2 != 0) {
			Rotate(ANGLE(m_dir) - (unsigned char) 0x40, AniStepTime(m_vid, m_ani));
		}
		else {
			Rotate(ANGLE(m_dir) + (unsigned char) 0x40, AniStepTime(m_vid, m_ani));
		}
		return 0;
	}
	case 40:
		if (m_speed != 0.0f) {
			Stop();
		}
		m_unk0x50 = p_a + GameRand() % (p_b + 1);
		if (m_unk0x50) {
			SetCommand(18, 0);
		}
		return 0;
	case 41: {
		unsigned int duration = m_vid->m_aniDuration[m_ani];
		if (CurrentTime - PrevCurrentTime <= duration) {
			Rotate(ANGLE((unsigned char) p_a), (int) duration);
		}
		return 0;
	}
	case 39:
		Stop();
		if (p_a) {
			m_speed = 0.0f;
		}
		return 0;
	case 33: {
		SPRITE* goal = new SPRITE(EmptyVid, (float) p_a, (float) p_b, (float) p_c, ANGLE(0), 0);
		Move(goal);
		return 0;
	}
	case 34: // ACT_MOVE
		Move((SPRITE*) p_a);
		return 0;
	case 32: // ACT_ATTACK
		Attack((SPRITE*) p_a);
		return 0;
	case 37: {
		int weaponType;
		if (m_child && m_child->m_vid == m_vid->m_linkVid && m_child->m_vid->m_weaponVid && m_child->m_vid->m_weapon) {
			weaponType = m_child->m_vid->m_exData->m_unk0x00;
		}
		else {
			weaponType = m_vid->m_exData->m_unk0x00;
		}

		float gz;
		if (weaponType == 8) {
			gz = Map->GetGroundZ_ff((float) p_a, (float) p_b + 80.0f) + 80.0f;
			p_b += (int) gz;
		}
		else {
			gz = Map->GetGroundZ_ff((float) p_a, (float) p_b) + 19.0f;
			p_b += (int) gz - 19;
		}

		SPRITE* marker = new SPRITE(EmptyVid, (float) p_a, (float) p_b, gz, ANGLE(0), 0);
		SetCommand(4, marker);
		return 0;
	}
	case 200: {
		STREAM* res = (STREAM*) p_a;
		if (!ReadOldSpriteActions(res, m_actions))
			return 0;

		if (p_b < 7) {
			m_actions.Release();
		}

		for (int idx = 0; idx < m_actions.m_n; ++idx) {
			ACT& act = m_actions.m_data[idx];
			act.m_cmd &= 0xff;
			act.m_c = 0;
			if (act.m_cmd == 0x28) {
				act.m_cmd = 0x21;
			}
			else if (act.m_cmd == 0x27) {
				act.m_cmd = 0x20;
			}
			else if (act.m_cmd == 0x2f) {
				act.m_cmd = 0x49;
			}
			else {
				MYERROR::Error(
					::Error,
					"SPRITE %i",
					14,
					// STRING: ALIEN 0x48447c
					"actionStack.act restore",
					act.m_cmd,
					m_vid ? m_vid->m_idx : -1
				);
			}
			int cmd = act.m_cmd;
			if (SpriteActionHasTarget(cmd)) {
				act.m_a = (decomp_intptr) Map->m_relation.Decode((const void*) act.m_a);
			}
		}

		if (p_b < 7) {
			return 0;
		}
		unsigned char army = 0;
		if (res->Read(&army, 1))
			return 0;
		ChangeArmy((int) army);
		return 0;
	}
	case 80: { // ACT_SAVE
		STREAM* res = (STREAM*) p_a;
		const bool hasItems = !GameDesc->m_unitRecordsHaveShortList;
		const bool hasName = hasItems && zombieScript && p_b >= 13;
		const char* name = hasName ? (m_exData ? m_exData->m_spriteName.m_str : "") : nullptr;
		WriteSpriteState(
			res,
			m_actions,
			m_exData ? &m_exData->m_list : nullptr,
			Map ? &Map->m_saveSpriteIds : nullptr,
			hasItems,
			name,
			(p_c & SAVE_SPRITE_APPEND_STOP) != 0
		);
		return 0;
	}
	case 81: { // ACT_RESTORE
		const bool hasItems = p_b >= 12 && !GameDesc->m_unitRecordsHaveShortList;
		const bool hasName = hasItems && SpriteHasLegacyStoredName(m_vid, (int) p_b);
		auto* stream = reinterpret_cast<STREAM*>(p_a);
		SPRITE_STATE state;
		if (!state.Read(stream, hasItems, hasName)) {
			return 0;
		}

		const auto* resource = dynamic_cast<const RESOURCE*>(stream);
		const RELATION& relation =
			resource && resource->m_restoreRelation ? *resource->m_restoreRelation : Map->m_relation;
		size_t count = 0;
		for (ACT act : state.m_actions) {
			if (SpriteActionHasTarget(act.m_cmd)) {
				act.m_a = (decomp_intptr) relation.Decode((const void*) act.m_a);
			}
			if (act.m_cmd == STOP_ACTION_STACK && count && state.m_actions[count - 1].m_cmd == STOP_ACTION_STACK) {
				continue;
			}
			state.m_actions[count++] = act;
		}
		state.m_actions.resize(count);
		StoreSpriteActions(m_actions, state.m_actions);

		if ((!state.m_items.empty() || *state.m_name.m_str) && !m_exData) {
			m_exData = new EX_SPRITE_DATA(this);
		}
		if (!state.m_items.empty()) {
			auto items = std::make_unique<int[]>(state.m_items.size());
			std::copy(state.m_items.begin(), state.m_items.end(), items.get());
			LIST_INT& list = m_exData->m_list;
			delete[] list.m_data;
			list.m_data = items.release();
			list.m_n = list.m_max = (int) state.m_items.size();
		}
		if (*state.m_name.m_str) {
			m_exData->m_spriteName = state.m_name;
		}
		return 0;
	}
	case 125: {
		static STRING emptyName;
		if (!zombieScript) {
			MYERROR::Error(::Error, "SPRITE %i", 10, "Action() have not this act", p_action, m_vid ? m_vid->m_idx : -1);
			return 0;
		}
		if (m_exData && *m_exData->m_spriteName.m_str) {
			return (decomp_intptr) &m_exData->m_spriteName;
		}
		emptyName = "";
		return (decomp_intptr) &emptyName;
	}
	case 15: {
		VID* vid = m_vid;
		int blastDamage = vid->m_fireDamage;
		if (!blastDamage)
			return 0;
		m_unk0x54 = 0;

		float rx = vid->m_unk0x384 + vid->m_blastRadius;
		float ry = vid->m_unk0x388 + vid->m_blastRadius;
		float rz = 20.0f > vid->m_unk0x24 ? 20.0f : vid->m_unk0x24;

		for (SPRITE* t = Hash->FirstInBox(m_x - rx, m_y - ry, m_x + rx, m_y + ry); t; t = Hash->NextInBox()) {
			if (t == this) {
				continue;
			}
			VID* tvid = t->m_vid;
			if (!tvid->m_defaultMaxHp) {
				continue;
			}

			if (m_vid->m_flag & 0x80000000) {
				const bool friendly = !((t->m_flag ^ m_flag) & 0x1800);
				if (friendly)
					continue;
			}
			if ((float) fabs(m_x - t->m_x) >= rx + tvid->m_unk0x384) {
				continue;
			}
			if ((float) fabs(m_y - t->m_y) >= ry + tvid->m_unk0x388) {
				continue;
			}
			if ((float) fabs(m_z - t->m_z) >= rz + tvid->m_unk0x24) {
				continue;
			}

			if (Map->GetGroundZ_ff((t->m_x + m_x) * 0.5f, (t->m_y + m_y) * 0.5f) <= t->m_z + tvid->m_unk0x24) {
				if (Map->GetGroundZ_ff((m_x * 3.0f + t->m_x) * 0.25f, (m_y * 3.0f + t->m_y) * 0.25f) <=
					t->m_z + tvid->m_unk0x24) {
					if (Map->GetGroundZ_ff((t->m_x * 3.0f + m_x) * 0.25f, (t->m_y * 3.0f + m_y) * 0.25f) <=
						t->m_z + tvid->m_unk0x24) {

						if ((m_vid->m_flag & 0x4000000) && m_vid->m_blastRadius != 0.0f) {

							float dx = (float) fabs(t->m_x - m_x);
							float dy = (float) fabs(t->m_y - m_y);
							float dist = dx > dy ? dy * 0.5f + dx : dx * 0.5f + dy;
							if (dist > m_vid->m_blastRadius) {
								continue;
							}
							float fireDamage = (float) blastDamage;
							int damage = (int) (fireDamage - fireDamage * dist / m_vid->m_blastRadius);
							t->Action(85, damage, (decomp_intptr) this, 0);
						}
						else {
							t->Action(85, blastDamage, (decomp_intptr) this, 0);
						}
					}
				}
			}
		}
		return 0;
	}
	case 95:
		return 0;
	default:
		MYERROR::Error(
			::Error,
			"SPRITE %i",
			10,
			// STRING: ALIEN 0x484430
			"Action() have not this act",
			p_action,
			m_vid ? m_vid->m_idx : -1
		);
		return 0;
	}
	return 0;
}

// FUNCTION: ALIEN 0x444750
int SPRITE::SetCommandWithoutLink(int p_cmd, SPRITE* p_goal)
{
	if ((m_flag & 0x7c) == 0x48 && p_cmd != 18) {
		m_unk0x50 = 0;
	}
	SetGoal(p_goal);
	if (p_cmd < 16 && !m_goal) {
		m_flag &= 0xffffff83;
		return 1;
	}
	m_flag = (m_flag & 0xffffff83) | ((p_cmd & 0x1f) << 2);
	return 0;
}

int SPRITE::ActionStackHaveCommand(int p_cmd)
{
	for (int i = 0; i < m_actions.m_n; i++) {
		if (m_actions.m_data[i].m_cmd == p_cmd) {
			return 1;
		}
	}
	return 0;
}
