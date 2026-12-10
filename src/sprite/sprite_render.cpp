#include "sprite/sprite.h"
#include "sprite/ex_sprite_data.h"
#include "game/map.h"
#include "gfx/graph.h"
#include "video/vid.h"

#include <math.h>

// FUNCTION: ALIEN 0x40ec40
void SPRITE::Draw()
{
	m_vid->Draw(this);
}

// FUNCTION: ALIEN 0x442660
void SPRITE::DrawSecondaryInfo()
{
	float y = ((GRAPH_CORE*) Graph)->m_viewYMin;
	int goalIdx = m_goal ? m_goal->m_vid->m_idx : 0;
	int hp = m_unk0x54;
	float spriteY = m_y;
	float spriteX = m_x;
	float viewX = ((GRAPH_CORE*) Graph)->m_viewXMin;
	GRAPH_CORE::PrintfXY(
		(GRAPH_CORE*) Graph,
		viewX + 22.0f,
		y,
		// STRING: ALIEN 0x484500
		"Ref=%-3i cmd=%1i ani=%-2i hp=%-3i AT=%i goal=%-3i spd=%-3i,%-3i timer=%i ammo=%i mvE=%1u%1u %i,%i,%i",
		m_noRef,
		(m_flag >> 2) & 0x1f,
		m_ani,
		hp,
		m_unk0x04,
		goalIdx,
		(int) (m_speed * 1000.0f),
		(int) (m_unk0x24 * 1000.0f),
		m_unk0x50,
		(int) Action(92, 0, 0, 0),
		(m_flag >> 14) & 1,
		(m_flag >> 15) & 1,
		(int) spriteX,
		(int) spriteY,
		(int) m_z
	);
	if (m_child && m_child->m_vid == m_vid->m_linkVid) {
		y = y + 12.0f;
		int childGoalIdx = m_child->m_goal ? m_child->m_goal->m_vid->m_idx : 0;
		hp = m_child->m_unk0x54;
		float childViewX = ((GRAPH_CORE*) Graph)->m_viewXMin;
		GRAPH_CORE::PrintfXY(
			(GRAPH_CORE*) Graph,
			childViewX + 22.0f,
			y,
			// STRING: ALIEN 0x4844bc
			"Ref=%-3i cmd=%1i ani=%-2i hp=%-3i AT=%i goal=%-3i timer=%i ammo=%i",
			m_child->m_noRef,
			(m_child->m_flag >> 2) & 0x1f,
			m_child->m_ani,
			hp,
			m_child->m_unk0x04,
			childGoalIdx,
			m_child->m_unk0x50,
			(int) m_child->Action(92, 0, 0, 0)
		);
	}
	if (m_actions.m_n) {
		y = y + 12.0f;
		STRING text;
		text += Printf(
			// STRING: ALIEN 0x4844b4
			"%i - ",
			m_actions.m_n
		);
		for (int i = m_actions.m_n - 1; i >= 0; --i) {
			text += Printf(
				// STRING: ALIEN 0x4844a4
				// The action arguments are pointer-wide; %i would print half.
				"%i(%lli,%lli,%lli) ",
				m_actions.m_data[i].m_cmd,
				(long long) m_actions.m_data[i].m_a,
				(long long) m_actions.m_data[i].m_b,
				(long long) m_actions.m_data[i].m_c
			);
		}
		COLOR white;
		white.m_value = 0xffffffff;
		((GRAPH_CORE*) Graph)->PutsXY(((GRAPH_CORE*) Graph)->GetViewXMin() + 30.0f, y, text, white);
	}
	DrawGoalLine();
}

// FUNCTION: ALIEN 0x442900
void SPRITE::DrawGoalLine()
{
	if (m_goal) {
		Graph->Line(
			(float) ScreenX(),
			(float) ScreenY(),
			(float) Goal()->ScreenX(),
			(float) Goal()->ScreenY(),
			GRAPH_CORE::GREEN
		);
	}
	if (m_child && m_child->m_goal) {
		Graph->Line(
			(float) Child()->ScreenX(),
			(float) Child()->ScreenY(),
			(float) Child()->Goal()->ScreenX(),
			(float) Child()->Goal()->ScreenY(),
			GRAPH_CORE::RED
		);
	}
}
