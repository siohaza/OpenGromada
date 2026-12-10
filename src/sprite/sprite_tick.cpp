#include "sprite/sprite.h"
#include "audio/sound.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/map.h"
#include "game/region.h"
#include "gfx/graph.h"
#include "sprite/ex_sprite_data.h"
#include "util/game_random.h"
#include "util/myerror.h"
#include "video/vid.h"
#include "video/vid_exdata.h"

#include <math.h>
#include <stdlib.h>

// STUB: ALIEN 0x440110
void SPRITE::Tact()
{
	VID* vid = m_vid;
	if (vid->m_unk0x47c & 0xf) {
		EX_SPRITE_DATA* exData = m_exData;
		VID_EXDATA* vex = vid->m_exData;
		unsigned int elapsed = CurrentTime - exData->m_time;
		unsigned int total = vex->m_unk0x40;
		int aged = 0;
		if (total == 999999) {
			if (m_ani >= 15 && m_endCadr != m_begCadr) {
				total = (m_endCadr - m_begCadr) * vid->m_aniDuration[m_ani];
			}
			else if (exData && exData->m_unk0x10 != 999999) {
				total = exData->m_unk0x10 + elapsed;
			}
			else {
				aged = 1;
			}
		}
		if (!aged && total && vex->m_unk0x44) {
			float* stages = vex->m_unk0x44;
			float progress = exData->m_unk0x1c;
			int stage = std::isfinite(progress) ? (int) progress + 1 : 1;
			if (stage < 1)
				stage = 1;
			if (stage > 7)
				stage = 7;
			while (stage < 7) {
				if ((float) elapsed < (float) total * stages[stage]) {
					break;
				}
				++stage;
			}
			--stage;
			const float span = (stages[stage + 1] - stages[stage]) * (float) total;
			exData->m_unk0x1c =
				span != 0.0f ? (float) stage + ((float) elapsed - (float) total * stages[stage]) / span : (float) stage;
		}
	}
	if (!m_parent) {
		unsigned int saved = m_tactTime;
		m_tactTime = PrevCurrentTime;
		MoveTact();
		m_tactTime = saved;
	}
	if (m_vid->m_nLinkDots) {
		m_vid->SetGridZ(this);
	}

	VID* childVid = (VID*) m_vid->m_aniChildVid[m_ani];

	if (childVid) {
		if (m_vid->m_sprClass == 23 // B_REGION
			&& m_vid->m_unk0x140[m_ani] == 0.0f && m_vid->m_unk0x184[m_ani] == 0.0f) {
			REGION* region = (REGION*) this;
			float w = (region->m_flag & 8) ? Map->m_w : region->m_w;
			float h = (region->m_flag & 8) ? Map->m_h : region->m_h;
			unsigned int density = (unsigned int) (h * w / childVid->m_footprintWidth / childVid->m_footprintHeight);
			if (density && CurrentTime != PrevCurrentTime) {
				int odds = 1000 / (CurrentTime - PrevCurrentTime) / density;
				if (!(GameRand() % (odds + 1))) {
					CreateChild();
				}
			}
		}
		else if (childVid->m_flag & 0x80) {
			EX_SPRITE_DATA* exData = m_exData;
			if (CurrentTime - CurrentTime % exData->m_unk0x14 > PrevCurrentTime) {
				float vx = ANGLE::SinTable[m_dir] * m_speed;
				float vy = m_unk0x24 - childVid->m_unk0x30 + ANGLE::CosTable[m_dir] * m_speed;
				if (childVid->m_flag & 0x1000) {
					vx = vx - ANGLE::SinTable[Graph->m_windDirection] * Graph->m_windForce;
					vy = vy - ANGLE::CosTable[Graph->m_windDirection] * Graph->m_windForce;
				}
				float px = (vx != 0.0f) ? childVid->m_footprintWidth / (vx < 0.0f ? -vx : vx) : 30000.0f;
				float py = (vy != 0.0f) ? childVid->m_footprintHeight / (vy < 0.0f ? -vy : vy) : 30000.0f;
				if (px < py) {
					py = px;
				}
				exData->m_unk0x14 = (int) py;
				if (m_ani == 8 && (m_vid->m_exData->m_unk0x04 & 0x10)) {
					(unsigned int&) m_exData->m_unk0x14 >>= 1;
				}
				if ((unsigned int) m_exData->m_unk0x14 > 30000) {
					m_exData->m_unk0x14 = 30000;
				}
				if (!m_exData->m_unk0x14) {
					m_exData->m_unk0x14 = 1;
				}
				CreateChild();
			}
		}
	}

	if (m_createTime == CurrentTime) {
		return;
	}
	const unsigned int framePeriod = m_vid->m_aniDuration[m_ani];
	if (framePeriod && CurrentTime - CurrentTime % framePeriod <= PrevCurrentTime) {
		return;
	}

	if (m_flag & 0x7c) {
		int cmd = (m_flag >> 2) & 0x1f;
		if (cmd < 16 && !m_goal) {
			MYERROR::Error(
				::Error,
				"SPRITE %i",
				10,
				// STRING: ALIEN 0x48440c
				"command need goal, but goal==NULL",
				cmd,
				m_vid ? m_vid->m_idx : -1
			);
			SetCommand(0, 0);
		}
	}
	if (m_unk0x50) {
		if (CurrentTime - m_tactTime >= m_unk0x50) {
			int cmd = m_flag & 0x7c;
			m_unk0x50 = 0;
			if (cmd == 72) {
				SetCommand(0, 0);
			}
		}
		else {
			m_unk0x50 = m_unk0x50 - CurrentTime + m_tactTime;
		}
	}

	for (int script = m_vid->m_unk0x408[m_ani]; script >= 0; script = m_vid->m_unk0x408[m_ani]) {
		if (m_noCadr != m_begCadr && !(m_vid->m_flag & 0x10) &&
			!(GameDesc->m_repeatAnimationScript && (m_vid->m_flag & 0x400))) {
			break;
		}
		int ani = m_ani;
		if (Map->ScriptRun(script, this, 0, 0)) {
			return;
		}
		if (ani == m_ani) {
			break;
		}
	}

	int sfx = m_vid->m_aniSfx[m_ani];
	if (sfx) {
		if (!(m_flag & 0x200) || Sound->IsLooped(sfx)) {
			m_flag |= 0x200;
			PlaySFX(m_vid->m_aniSfx[m_ani]);
		}
	}

	childVid = (VID*) m_vid->m_aniChildVid[m_ani];
	if (childVid && !(childVid->m_flag & 0x80)) {
		if (m_ani == 8 && (m_vid->m_exData->m_unk0x04 & 0x10)) {
			unsigned int mid = (m_endCadr + m_begCadr + 1) / 2;
			if (m_noCadr == mid || m_noCadr == (unsigned int) ((m_vid->m_flag & 0x40000) ? m_endCadr : m_begCadr)) {
				CreateChild();
			}
		}
		else if ((m_vid->m_flag & 0x10) || m_noCadr == (int) ((m_vid->m_flag & 0x40000) ? m_endCadr : m_begCadr)) {
			CreateChild();
		}
	}

	int frame = ++m_noCadr;
	int ani = m_ani;
	if (ani >= 15 && (frame > m_endCadr || !m_vid->m_noAnimCadr[ani])) {
		m_noCadr = m_endCadr;
		Action(15, 0, 0, 0);
		ScalarDeletingDestructor(1);
		return;
	}
	int cmd = m_flag & 0x7c;
	if (cmd == 68 || cmd == 72) {
		if (ani < 15 && ani != 10 && frame > m_endCadr) {
			if (m_speed != 0.0f) {
				if (ani != 2) {
					ChangeAnimation(2); // ANI_GO
				}
			}
			else if (ani == 2 || ani >= 7) {
				ChangeAnimation(0); // ANI_STAND
			}
		}
	}
	else if (frame > m_endCadr || (m_vid->m_flag & 0x10)) {
		if (!m_actions.m_n || cmd) {
			Action(130, 0, 0, 0); // ACT_NEXT_COMMAND
		}
		else {
			if (((ani < 15 && ani >= 7 && ani != 10) || (ani == 2 && m_speed == 0.0f)) &&
				m_actions.m_data[m_actions.m_n - 1].m_cmd >= 17) {
				ChangeAnimation(0);
			}
			int topCmd = m_actions.m_data[m_actions.m_n - 1].m_cmd;
			if (GameDesc->m_scriptDialect == GAME_SCRIPT_ZS1 && topCmd == 79) {
				ACT* wait = &m_actions.m_data[m_actions.m_n - 1];
				if (Map->m_logic.GetActionN((int) wait->m_a) == (int) wait->m_b) {
					--m_actions.m_n;
				}
			}
			else if (topCmd != 73) {
				ACT* act = &m_actions.m_data[--m_actions.m_n];
				if (act->m_cmd < 17) {
					ChangeAnimation(act->m_cmd);
				}
				else {
					Action(act->m_cmd, act->m_a, act->m_b, act->m_c);
				}
			}
		}
	}
	EX_SPRITE_DATA* exData = m_exData;
	if (exData) {
		unsigned int lifetime = exData->m_unk0x10;
		if (lifetime != 999999 && m_ani < 15) {
			if (CurrentTime - m_tactTime < lifetime) {
				exData->m_unk0x10 = lifetime + m_tactTime - CurrentTime;
			}
			else {
				ChangeAnimation(15); // ANI_DEATH
			}
		}
		unsigned int aging = m_vid->m_exData->m_unk0x40;
		if (GameDesc->m_weaponHasKeyframes && aging != 999999) {
			if (CurrentTime - m_exData->m_time > aging) {
				m_exData->m_time = CurrentTime;
			}
		}
	}
	int wrap = m_noCadr > m_endCadr;
	m_tactTime = CurrentTime;
	if (wrap) {
		m_noCadr = m_begCadr;
	}
	return;
}
