#include "game/map.h"
#include "audio/sound.h"
#include "game/const.h"
#include "game/game_descriptor.h"
#include "game/viewport_math.h"
#include "gfx/graph.h"
#include "sprite/r_map.h"
#include "sprite/sprite.h"
#include "ui/mouse.h"
#include "video/vid.h"

inline static bool InViewPort(const GRAPH_CORE* p_graph, float p_x, float p_y)
{
	return p_x >= p_graph->m_viewXMin && p_x < p_graph->m_viewXMax && p_y >= p_graph->m_viewYMin &&
		   p_y < p_graph->m_viewYMax;
}

inline static float ViewXMin(const GRAPH_CORE* p_graph)
{
	return p_graph->m_viewXMin;
}
inline static float ViewXMax(const GRAPH_CORE* p_graph)
{
	return p_graph->m_viewXMax;
}
inline static float ViewYMin(const GRAPH_CORE* p_graph)
{
	return p_graph->m_viewYMin;
}

// FUNCTION: ALIEN 0x40b590
void MAP::DrawSecondaryInfo()
{
	if (m_flag & 0x20000) {
		GRAPH_CORE::PrintfXY(Graph, ViewXMin(Graph), ViewYMin(Graph) + 1.0f, "%i", m_fps);
	}
	if (!Const->m_debugMode) {
		return;
	}
	if (m_flag & 0x10000) {
		GRAPH_CORE::PrintfXY(
			Graph,
			ViewXMax(Graph) - 20.0f,
			ViewYMin(Graph) + 1.0f,
			// STRING: ALIEN 0x482504
			"%2i",
			Sound->GetNoPlayed()
		);
	}
	if ((m_flag & 0x800) && m_groundz) {
		for (int gy = 1; gy < m_groundH; ++gy) {
			for (int gx = 1; gx < m_groundW; ++gx) {
				int z1 = m_groundz[gx + gy * m_groundW] > m_tempGroundz[gx + gy * m_groundW]
							 ? m_groundz[gx + gy * m_groundW]
							 : m_tempGroundz[gx + gy * m_groundW];
				int z0 = m_groundz[gx + gy * m_groundW - 1] > m_tempGroundz[gx + gy * m_groundW - 1]
							 ? m_groundz[gx + gy * m_groundW - 1]
							 : m_tempGroundz[gx + gy * m_groundW - 1];
				if (InViewPort(Graph, (float) (8 * gx + 4) - m_shiftX, (float) (8 * gy + 4 - z1) - m_shiftY) ||
					InViewPort(Graph, (float) (8 * gx - 4) - m_shiftX, (float) (8 * gy + 4 - z0) - m_shiftY)) {
					Graph->Line(
						(float) (8 * gx + 4) - m_shiftX,
						(float) (8 * gy + 4 - z1) - m_shiftY,
						(float) (8 * gx - 4) - m_shiftX,
						(float) (8 * gy + 4 - z0) - m_shiftY,
						GRAPH_CORE::GRAY
					);
				}
			}
		}
	}
	if (m_flag & 0x8000) {
		for (int layer = 0; layer < MAP::LayerWalkCount(); ++layer) {
			int i;
			SPRITE* s = FirstSprite(layer, &i);
			while (s) {
				s->DrawRectangle();
				s = 0;
				for (--i; i >= 0; --i) {
					if (m_layers[layer].m_data[i]) {
						s = m_layers[layer].m_data[i];
						break;
					}
				}
			}
		}
	}
	if (m_flag & 0x1000) {
		if (Flagman(m_curArmy)) {
			((SPRITE*) Flagman(m_curArmy))->DrawSecondaryInfo();
		}
		else if (SpriteUnderCursor()) {
			SpriteUnderCursor()->DrawSecondaryInfo();
		}
		else if (m_menu.m_underCursor) {
			m_menu.m_underCursor->DrawSecondaryInfo();
		}
	}
	if (m_flag & 0x4000) {
		m_groups.DrawNumber();
	}
	if (m_flag & 0x2000) {
		RailMap.DebugDraw();
	}
}

// FUNCTION: ALIEN 0x40f7f0
void MAP::DrawLayer(int p_layer)
{
	int iter;

	const int uncullableLayer = GameDesc->m_layerRules == GAME_LAYERS_LOCOLAND ? 7 : 10;

	if (p_layer && p_layer != uncullableLayer) {
		float viewWidth = Graph->m_viewXMax - Graph->m_viewXMin;
		float viewHeight = Graph->m_viewYMax - Graph->m_viewYMin;
		int cx = VIEWPORT_MATH::LegacyCoordinate(((double) Graph->m_viewXMin + Graph->m_viewXMax) * 0.5 + m_shiftX);
		int cy = VIEWPORT_MATH::LegacyCoordinate(((double) Graph->m_viewYMin + Graph->m_viewYMax) * 0.5 + m_shiftY);
		iter = m_layers[p_layer].m_n;
		SPRITE* sprite = NextSprite(p_layer, &iter);
		while (sprite) {
			if (!(sprite->m_flag & 0x10000) && VIEWPORT_MATH::CoarseSpriteVisible(
												   VIEWPORT_MATH::LegacyCoordinate(sprite->m_x),
												   VIEWPORT_MATH::LegacyCoordinate((double) sprite->m_y - sprite->m_z),
												   VIEWPORT_MATH::LegacyCoordinate(sprite->m_y),
												   cx,
												   cy,
												   viewWidth,
												   viewHeight
											   )) {
				sprite->Draw();
			}
			sprite = 0;
			for (--iter; iter >= 0; --iter) {
				if (m_layers[p_layer].m_data[iter]) {
					sprite = m_layers[p_layer].m_data[iter];
					break;
				}
			}
		}
	}
	else {
		SPRITE* sprite = FirstSprite(p_layer, &iter);
		while (sprite) {
			if (!(sprite->m_flag & 0x10000)) {
				sprite->Draw();
			}
			sprite = 0;
			for (--iter; iter >= 0; --iter) {
				if (m_layers[p_layer].m_data[iter]) {
					sprite = m_layers[p_layer].m_data[iter];
					break;
				}
			}
		}
	}
	MOUSE* child = Mouse;
	if (Mouse && !Mouse->m_unk0x70 &&
		(GameDesc->m_layerRules == GAME_LAYERS_LOCOLAND || !(Mouse->m_vid->m_flag & 0x8000))) {
		do {
			if (child->m_vid->m_layer == p_layer && !(child->m_flag & 0x10000)) {
				child->Draw();
			}
			child = (MOUSE*) child->m_child;
		} while (child);
	}
}
