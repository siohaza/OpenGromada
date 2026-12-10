#include "gfx/graph.h"
#include "game/gametime.h"
#include "game/map.h"
#include "gfx/graph_core.h"
#include "gfx/texture.h"
#include "video/vid.h"

#include <math.h>

inline static GAMMA InterpolateGamma(const GAMMA& p_cur, const GAMMA& p_tgt, double p_t)
{
	int base;
	int want;
	int cur;
	base = (p_cur.m_a & 0xff000000) ? -(int) ((unsigned int) p_cur.m_a >> 24) : (int) ((unsigned int) p_cur.m_b >> 24);
	want = ((unsigned int) p_tgt.m_a & 0xff000000) ? -(int) ((unsigned int) p_tgt.m_a >> 24)
												   : (int) ((unsigned int) p_tgt.m_b >> 24);
	cur = (p_cur.m_a & 0xff000000) ? -(int) ((unsigned int) p_cur.m_a >> 24) : (int) ((unsigned int) p_cur.m_b >> 24);
	int a = (int) ((want - cur) * p_t + base);
	base = (p_cur.m_a & 0xff0000) ? -(int) ((const unsigned char*) &p_cur.m_a)[2]
								  : (int) ((const unsigned char*) &p_cur.m_b)[2];
	want = (p_tgt.m_a & 0xff0000) ? -(int) (unsigned char) ((unsigned int) p_tgt.m_a >> 16)
								  : (int) (unsigned char) ((unsigned int) p_tgt.m_b >> 16);
	cur = (p_cur.m_a & 0xff0000) ? -(int) ((const unsigned char*) &p_cur.m_a)[2]
								 : (int) ((const unsigned char*) &p_cur.m_b)[2];
	int r = (int) ((want - cur) * p_t + base);
	base = (p_cur.m_a & 0xff00) ? -(int) ((const unsigned char*) &p_cur.m_a)[1]
								: (int) ((const unsigned char*) &p_cur.m_b)[1];
	want = ((unsigned char) ((unsigned int) p_tgt.m_a >> 8)) ? -(int) (unsigned char) ((unsigned int) p_tgt.m_a >> 8)
															 : (int) (unsigned char) ((unsigned int) p_tgt.m_b >> 8);
	cur = (p_cur.m_a & 0xff00) ? -(int) ((const unsigned char*) &p_cur.m_a)[1]
							   : (int) ((const unsigned char*) &p_cur.m_b)[1];
	int g = (int) ((want - cur) * p_t + base);
	base = ((unsigned char) p_cur.m_a) ? -(int) (unsigned char) p_cur.m_a : (int) (unsigned char) p_cur.m_b;
	want = ((unsigned char) p_tgt.m_a) ? -(int) (unsigned char) p_tgt.m_a : (int) (unsigned char) p_tgt.m_b;
	cur = ((unsigned char) p_cur.m_a) ? -(int) (unsigned char) p_cur.m_a : (int) (unsigned char) p_cur.m_b;
	int b = (int) ((want - cur) * p_t + base);
	return GAMMA(a, r, g, b);
}

inline static unsigned int QuantizeAlphaAppearSource(unsigned int p_color)
{
	unsigned int r5 = (p_color >> 19) & 0x1f;
	unsigned int g6 = (p_color >> 10) & 0x3f;
	unsigned int b5 = (p_color >> 3) & 0x1f;
	return 0xff000000u | (((r5 << 3) | (r5 >> 2)) << 16) | (((g6 << 2) | (g6 >> 4)) << 8) | ((b5 << 3) | (b5 >> 2));
}

static void BlendAlphaAppear(GRAPH_CORE* p_core, unsigned int p_alpha)
{
	if (!p_core || !p_core->m_screen || !p_core->m_color) {
		return;
	}

	int frameWidth = (int) p_core->m_width;
	int frameHeight = (int) p_core->m_height;
	if (frameWidth <= 0 || frameHeight <= 0 || p_core->m_pitch < frameWidth) {
		return;
	}
	int left = (int) p_core->m_viewXMin;
	int top = (int) p_core->m_viewYMin;
	int right = (int) p_core->m_viewXMax;
	int bottom = (int) p_core->m_viewYMax;
	if (left < 0) {
		left = 0;
	}
	if (top < 0) {
		top = 0;
	}
	if (right > frameWidth) {
		right = frameWidth;
	}
	if (bottom > frameHeight) {
		bottom = frameHeight;
	}
	int width = right - left;
	int height = bottom - top;
	if (width <= 0 || height <= 0) {
		return;
	}

	const unsigned int inverse = 255 - p_alpha;
	const unsigned int* saved =
		(const unsigned int*) p_core->m_screen + (size_t) top * (size_t) p_core->m_pitch + (size_t) left;
	unsigned int* current = (unsigned int*) p_core->m_color + (size_t) top * (size_t) p_core->m_pitch + (size_t) left;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			unsigned int oldColor = QuantizeAlphaAppearSource(saved[x]);
			unsigned int newColor = current[x];
			unsigned int r = ((((oldColor >> 16) & 0xff) * inverse) + (((newColor >> 16) & 0xff) * p_alpha)) / 255;
			unsigned int g = ((((oldColor >> 8) & 0xff) * inverse) + (((newColor >> 8) & 0xff) * p_alpha)) / 255;
			unsigned int b = (((oldColor & 0xff) * inverse) + ((newColor & 0xff) * p_alpha)) / 255;
			current[x] = 0xff000000u | (r << 16) | (g << 8) | b;
		}
		saved += p_core->m_pitch;
		current += p_core->m_pitch;
	}
}

// FUNCTION: ALIEN 0x4311a0
void GRAPH::DrawEffect(int p_draw)
{
	GRAPH_CORE* core = (GRAPH_CORE*) this;
	unsigned int t;
	if (core->m_effectStart[5]) {
		unsigned int elapsed = RealCurrentTime - core->m_effectStart[5];
		if (core->m_effectDuration[5] > 0 && elapsed < (unsigned int) core->m_effectDuration[5]) {
			core->SetAlphaBlend(6, 5);
			if (p_draw) {
				unsigned int alpha = (unsigned int) ((256ull * elapsed) / (unsigned int) core->m_effectDuration[5]);
				core->SetRenderState(D3DRS_SPECULARENABLE, 1);
				BlendAlphaAppear(core, alpha);
			}
			t = RealCurrentTime;
		}
		else {
			core->m_effectStart[5] = 0;
			t = RealCurrentTime;
		}
	}
	else {
		t = RealCurrentTime;
	}
	if (core->m_effectStart[2]) {
		unsigned int elapsed = t - core->m_effectStart[2];
		unsigned int dur = core->m_effectDuration[2];
		if (elapsed > dur) {
			Map->SetShiftCoor((float) core->m_effectA[2], (float) core->m_effectB[2], 0);
			core->m_effectStart[2] = 0;
		}
		else {
			float fe = (float) (int) elapsed;
			float fd = (float) (int) dur;
			float sy = ((float) core->m_effectB[2] - core->m_shiftBaseY) * fe / fd + core->m_shiftBaseY;
			float sx = ((float) core->m_effectA[2] - core->m_shiftBaseX) * fe / fd + core->m_shiftBaseX;
			Map->SetShiftCoor(sx, sy, 0);
		}
		t = RealCurrentTime;
	}
	if (core->m_effectStart[1]) {
		unsigned int start = core->m_effectStart[1];
		unsigned int dur = core->m_effectDuration[1];
		unsigned int elapsed = t - start;
		if (elapsed >= dur) {
			core->m_effectStart[1] = 0;
			t = RealCurrentTime;
		}
		else if (p_draw) {
			unsigned int num;
			if (elapsed < dur / 9) {
				num = 2304 * t - 2304 * start;
			}
			else {
				num = (start + dur - t) << 8;
				dur -= dur / 9;
			}
			unsigned int scale = num / dur;

			unsigned int sourceColor = (unsigned int) core->m_effectA[1];
			unsigned int color = ((((sourceColor & 0xff00u) * scale) >> 8) & 0xff00u) +
								 (((sourceColor & 0xffu) * scale) >> 8) + (((sourceColor * scale) >> 8) & 0xff0000u);
			LightBar(0, 0, core->m_width, core->m_height, color);
			LightBar(0, 0, core->m_width, core->m_height, color);
			LightBar(0, 0, core->m_width, core->m_height, color);
			t = RealCurrentTime;
		}
	}
	if (core->m_effectStart[3]) {
		unsigned int start = core->m_effectStart[3];
		unsigned int dur = core->m_effectDuration[3];
		unsigned int elapsed = t - start;
		if (elapsed >= dur) {
			core->m_effectStart[3] = 0;
			t = RealCurrentTime;
		}
		else if (p_draw) {
			unsigned int q = 4 * dur;
			unsigned int a;
			if (elapsed < 4 * dur / 9) {
				a = (2304 * t - 2304 * start) / q;
			}
			else if (elapsed <= 5 * dur / 9) {
				a = 255;
			}
			else {
				a = (2304 * (dur + start) - 2304 * t) / q;
			}
			ShadowBar(0, 0, core->m_width, core->m_height, a | ((a | (a << 8)) << 8));
			t = RealCurrentTime;
		}
	}
	if (core->m_effectStart[9]) {
		unsigned int start = core->m_effectStart[9];
		unsigned int dur = core->m_effectDuration[9];
		unsigned int elapsed = t - start;
		if (elapsed >= dur) {
			core->m_effectStart[9] = 0;
			t = RealCurrentTime;
		}
		else if (p_draw) {
			unsigned int a;
			if (elapsed < 4 * dur / 5) {
				a = (1280 * t - 1280 * start) / (4 * dur);
			}
			else {
				a = 255;
			}
			ShadowBar(0, 0, core->m_width, core->m_height, a | ((a | (a << 8)) << 8));
			t = RealCurrentTime;
		}
	}
	if (core->m_effectStart[10]) {
		unsigned int start = core->m_effectStart[10];
		unsigned int dur = core->m_effectDuration[10];
		if (t - start >= dur) {
			core->m_effectStart[10] = 0;
			t = RealCurrentTime;
		}
		else if (p_draw) {
			unsigned int a = ((start + dur - t) << 8) / dur;
			ShadowBar(0, 0, core->m_width, core->m_height, a | ((a | (a << 8)) << 8));
			t = RealCurrentTime;
		}
	}
	if (core->m_effectStart[11]) {
		unsigned int start = core->m_effectStart[11];
		unsigned int dur = core->m_effectDuration[11];
		unsigned int elapsed = t - start;
		if (elapsed >= dur) {
			SetGamma(GAMMA(GAMMA::DECODE, (unsigned int) core->m_effectA[11]));
			core->m_effectStart[11] = 0;
		}
		else if (p_draw) {
			double frac = (double) elapsed / (int) dur;
			GAMMA tgt(GAMMA::DECODE, (unsigned int) core->m_effectA[11]);
			SetGamma(GAMMA(GAMMA::RAW_COPY, InterpolateGamma(core->m_gammaCur, tgt, frac)));
		}
	}
}

// FUNCTION: ALIEN 0x431c50
void GRAPH::SetGamma(const GAMMA& p_gamma)
{
	m_mapBaseGamma = false;
	if (m_gammaSet.m_a != p_gamma.m_a || m_gammaSet.m_b != p_gamma.m_b) {
		m_gammaSet.m_a = p_gamma.m_a;
		m_gammaSet.m_b = p_gamma.m_b;
		for (int i = 0; i < Map->m_noVid && i < MAP::MAX_VIDS; ++i) {
			VID* vid = Map->GetVid(i);
			if (vid != EmptyVid) {
				vid = Map->GetVid(i);
				vid->SetGamma(p_gamma, 4);
			}
		}
	}
}
