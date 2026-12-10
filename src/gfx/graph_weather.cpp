#include "gfx/graph.h"
#include "game/gametime.h"
#include "game/map.h"
#include "gfx/graph_core.h"
#include "gfx/picture.h"
#include "gfx/render_math.h"
#include "gfx/texture.h"
#include "gfx/weather_raster.h"
#include "util/game_random.h"
#include "util/myerror.h"
#include "util/packed.h"
#include "util/string.h"

#include <algorithm>
#include <bit>
#include <math.h>
#include <stdlib.h>

// GLOBAL: ALIEN 0x4b2c70
static unsigned int g_startSquall;

// GLOBAL: ALIEN 0x483d38
static float g_oldWindSpeed = -1.0f;

// FUNCTION: ALIEN 0x431d50
void GRAPH::DrawSquall()
{
	if (Map->m_flag & 0x10) {
		return;
	}
	if (m_env & 0x80) {
		if (g_oldWindSpeed == -1.0f) {
			g_oldWindSpeed = m_windForce;
		}
		unsigned int elapsed = CurrentTime - g_startSquall;
		if (elapsed <= 0x800) {
			float ramp = elapsed * g_oldWindSpeed;
			m_windForce = ramp * 0.001953125f + g_oldWindSpeed;
			return;
		}
		if (elapsed <= 0x1000) {
			float ramp = (g_startSquall - CurrentTime + 0x1000) * g_oldWindSpeed;
			m_windForce = ramp * 0.001953125f + g_oldWindSpeed;
			return;
		}
		m_env &= ~0x80u;
		m_windForce = g_oldWindSpeed;
	}
	else {
		g_startSquall = CurrentTime;
		if (g_oldWindSpeed != -1.0f) {
			m_windForce = g_oldWindSpeed;
		}
	}
	g_oldWindSpeed = -1.0f;
}

// GLOBAL: ALIEN 0x4b2c74
static unsigned int s_snowStart;

// GLOBAL: ALIEN 0x4b2c78
static unsigned int s_snowFade;

// FUNCTION: ALIEN 0x431e40
void GRAPH::DrawFog(
	float p_x0,
	float p_y0,
	float p_x1,
	float p_y1,
	int p_zTop,
	int p_zBottom,
	COLOR p_color,
	const unsigned short* p_ramp,
	int p_zBase,
	int p_blend
)
{
	GRAPH_CORE* core = (GRAPH_CORE*) this;
	int x0 = (int) p_x0;
	int y0 = (int) p_y0;
	int x1 = (int) p_x1;
	int y1 = (int) p_y1;
	if ((core->m_flags & 0x20) || !p_ramp || p_x1 < core->m_viewXMin || p_x0 >= core->m_viewXMax ||
		p_y1 < core->m_viewYMin || p_y0 >= core->m_viewYMax) {
		return;
	}

	if (p_x0 < core->m_viewXMin) {
		x0 = (int) core->m_viewXMin;
	}
	if (p_y0 < core->m_viewYMin) {
		y0 = (int) core->m_viewYMin;
	}
	if (p_x1 >= core->m_viewXMax) {
		x1 = (int) core->m_viewXMax;
	}
	if (p_y1 >= core->m_viewYMax) {
		y1 = (int) core->m_viewYMax;
	}
	if (x0 < 0) {
		x0 = 0;
	}
	if (y0 < 0) {
		y0 = 0;
	}
	if (x1 > (int) core->m_width) {
		x1 = (int) core->m_width;
	}
	if (y1 > (int) core->m_height) {
		y1 = (int) core->m_height;
	}
	int cols = x1 - x0;
	int rows = y1 - y0;
	if (cols < 4 || rows < 4) {
		return;
	}
	if (!core->m_texE0C || !core->m_zbuffer || core->m_zpitch < (int) core->m_width) {
		return;
	}

	int zFar = p_zBase + 8 * (p_zTop - p_zBottom);
	int srcRect[4];
	srcRect[0] = 0;
	srcRect[1] = 0;
	srcRect[2] = RENDER_MATH::QuarterExtent((float) cols);
	srcRect[3] = RENDER_MATH::QuarterExtent((float) rows);
	int dstRect[4];
	dstRect[0] = x0;
	dstRect[1] = y0;
	dstRect[2] = x1;
	dstRect[3] = y1;
	int pitch;
	unsigned char* dst = (unsigned char*) core->m_texE0C->Lock(&pitch, (const RECT*) srcRect);
	if (!dst) {
		if (::Error) {
			MYERROR::Error(
				::Error,
				"GRAPH",
				0,
				// STRING: ALIEN 0x483f44
				"fog buffer",
				0
			);
		}
		return;
	}

	if (core->m_texE0C->m_format != D3DFMT_P8) {
		if (!WEATHER_RASTER::FillFog<false>(
				dst,
				pitch,
				core->m_texE0C->m_width,
				core->m_texE0C->m_height,
				(const unsigned short*) core->m_zbuffer,
				core->m_zpitch,
				(int) core->m_width,
				(int) core->m_height,
				x0,
				y0,
				x1,
				y1,
				p_ramp,
				p_zBase,
				zFar
			)) {
			return;
		}
	}
	else {
		if (!WEATHER_RASTER::FillFog<true>(
				dst,
				pitch,
				core->m_texE0C->m_width,
				core->m_texE0C->m_height,
				(const unsigned short*) core->m_zbuffer,
				core->m_zpitch,
				(int) core->m_width,
				(int) core->m_height,
				x0,
				y0,
				x1,
				y1,
				p_ramp,
				p_zBase,
				zFar
			)) {
			return;
		}
	}
	core->SetAlphaBlend((p_blend == 0) + 1, 4);
	float zScale = (p_zBase + 1022) * 0.000015258789f;
	GAMMA fogGamma(p_color, COLOR((int) 0xff000000));
	core->m_texE0C->Draw_z(zScale, std::bit_cast<int>(zScale), dstRect, srcRect, &fogGamma);
}

// FUNCTION: ALIEN 0x4322a0
void GRAPH::DrawSnow()
{
	int pitch;
	char* bits;
	int yPhase;
	int xPhase;
	RECT quarter;
	RECT full;

	GRAPH_CORE* core = (GRAPH_CORE*) this;
	xPhase = -((int) Map->m_shiftX & 3) & 3;
	yPhase = -((int) Map->m_shiftY & 3) & 3;
	if (core->m_flags & 0x20) {
		return;
	}
	if (Map->m_flag & 0x10) {
		return;
	}
	if (!(m_env & 0x40)) {
		s_snowStart = CurrentTime;
		s_snowFade = 0;
		return;
	}
	if (s_snowFade < 0x100) {
		s_snowFade = std::min(0x100u, (CurrentTime - s_snowStart) >> 7);
	}
	quarter.left = 0;
	quarter.top = 0;
	int w = (int) m_width;
	quarter.right = RENDER_MATH::QuarterExtent((float) w);
	int h = (int) m_height;
	quarter.bottom = RENDER_MATH::QuarterExtent((float) h);
	full.left = 0;
	full.top = 0;
	full.right = w;
	full.bottom = h;
	bits = (char*) core->m_texE0C->Lock(&pitch, &quarter);
	if (!bits) {
		if (::Error) {
			MYERROR::Error(
				::Error,
				"GRAPH",
				0,
				// STRING: ALIEN 0x483f50
				"snow buffer",
				0
			);
		}
		return;
	}
	if (core->m_texE0C->m_format != D3DFMT_P8) {
		if (!WEATHER_RASTER::FillSnow<false>(
				(unsigned char*) bits,
				pitch,
				core->m_texE0C->m_width,
				core->m_texE0C->m_height,
				(const unsigned short*) m_zbuffer,
				m_zpitch,
				w,
				h,
				xPhase,
				yPhase,
				s_snowFade,
				core->m_snowRamp
			)) {
			return;
		}
	}
	else {
		if (!WEATHER_RASTER::FillSnow<true>(
				(unsigned char*) bits,
				pitch,
				core->m_texE0C->m_width,
				core->m_texE0C->m_height,
				(const unsigned short*) m_zbuffer,
				m_zpitch,
				w,
				h,
				xPhase,
				yPhase,
				s_snowFade,
				core->m_snowRamp
			)) {
			return;
		}
	}
	core->SetRenderState(D3DRS_SPECULARENABLE, 0);
	core->SetAlphaBlend(2, 4);
	GAMMA plain(GAMMA::RAW_COPY, 0, 0);
	core->m_texE0C->Draw(&full, &quarter, &plain);
}

// GLOBAL: ALIEN 0x4b27a8
static ANGLE s_lastWindDir;

// GLOBAL: ALIEN 0x483d3c
static float s_lastWindForce = 99999.0f;

// GLOBAL: ALIEN 0x4b27d0
static float s_windDrift;

// GLOBAL: ALIEN 0x4b2c7c
static int s_rainCount;

struct RAINDROPS {
	~RAINDROPS() {}
	RHW_VERTEX m_v[500];
};

// STUB: ALIEN 0x432770
void GRAPH::DrawRain()
{
	// GLOBAL: ALIEN 0x4b0078
	static RAINDROPS s_drops;

	GRAPH_CORE* core = (GRAPH_CORE*) this;
	int env = m_env;
	if (!(env & 0xc00)) {
		s_rainCount = 0;
		return;
	}
	if (core->m_flags & 0x20) {
		return;
	}
	if (Map->m_flag & 0x10) {
		return;
	}
	if (s_lastWindDir.m_dir != m_windDirection || s_lastWindForce != m_windForce) {
		float old = s_windDrift;
		s_windDrift = ANGLE::SinTable[m_windDirection] * m_windForce * 1000.0f;
		RHW_VERTEX* v = s_drops.m_v;
		for (int n = s_rainCount; n > 0; --n) {
			v[1].m_x += (v[1].m_y - v->m_y) * (s_windDrift - old) * 0.005f;
			v += 2;
		}
		AngleAssign(&s_lastWindDir, ANGLE(m_windDirection));
		s_lastWindForce = m_windForce;
	}
	env = m_env;
	if ((env & 0xc00) == 0xc00) {
		s_rainCount = 250;
	}
	else if ((env & 0xc00) == 0x800) {
		int count = s_rainCount;
		if (count < 250) {
			++count;
			s_rainCount = count;
		}
		else {
			SetEnvironment(0xc00);
		}
	}
	else if ((env & 0xc00) == 0x400) {
		int count = s_rainCount;
		if (count > 0) {
			s_rainCount = count - 1;
		}
		else {
			m_env = env & ~0xc00;
		}
	}
	int i = 0;
	int total = 0;
	int count = s_rainCount;
	if (count > 0) {
		float* pz1 = &s_drops.m_v[1].m_z;
		unsigned int* pc = &s_drops.m_v[0].m_color;
		float* prhw = &s_drops.m_v[0].m_rhw;
		float* pz = &s_drops.m_v[0].m_z;
		float* py = &s_drops.m_v[0].m_y;
		float* px = &s_drops.m_v[0].m_x;
		do {
			float x;
			float y;
			if (*pc && (x = *px, y = *py, x) >= core->m_viewXMin && x < core->m_viewXMax && y >= core->m_viewYMin &&
				y < core->m_viewYMax && *pz >= 0.015625f) {
				unsigned int dt = CurrentTime - PrevCurrentTime;
				float fall = (*pz1 - *pz) * dt * 200.0f;
				float drift = s_windDrift * fall * 0.005f;
				if (drift + *px < 0.0f) {
					drift = drift + m_width;
				}
				if (drift + *px > m_width) {
					drift = drift - m_width;
				}
				*px += drift;
				*py += fall;
				float zd = fall * 0.0001220703125f;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += drift;
				*py += fall;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
			}
			else {
				++total;
				float len = GameRand() % 51 + 15.0f;
				float windX = s_windDrift * len * -0.005f;
				float xmax = core->m_viewXMax - 1.0f;
				float x0 = GameRand() * xmax * 3.0518509e-5f;
				float ymax;
				if (total < 50) {
					ymax = 40.0f;
				}
				else {
					ymax = core->m_viewYMax;
				}
				float y0 = GameRand() * ymax * 3.0518509e-5f;
				*px = x0;
				float z0 = (len + 10.0f) * 0.001220703125f + 0.015625f;
				*py = y0;
				*pz = z0;
				*prhw = 1.0f;
				*pc = 0x70e0e0ff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px = x0 + windX;
				*py = y0 - len;
				*pz = len * 0.0001220703125f + z0;
				*prhw = 1.0f;
				*pc = 0x308080ff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
			}
			++i;
		} while (i < s_rainCount);
	}
	core->SetAlphaBlend(5, 6);
	core->DrawPrimitive(2, 0x44, s_drops.m_v, 0x14, 2 * s_rainCount);
}

// GLOBAL: ALIEN 0x4b0070
static ANGLE s_lastFlakeWindDir;

// GLOBAL: ALIEN 0x483d40
static float s_lastFlakeWindForce = 99999.0f;

// GLOBAL: ALIEN 0x4b27e0
static float s_flakeWindDrift;

// GLOBAL: ALIEN 0x4b2c80
static float s_lastShiftX;

// GLOBAL: ALIEN 0x4b2c84
static float s_lastShiftY;

// GLOBAL: ALIEN 0x4b2c88
static int s_flakeCount;

struct SNOWFLAKES {
	~SNOWFLAKES() {}
	RHW_VERTEX m_v[6000];
};

// STUB: ALIEN 0x432c10
void GRAPH::DrawSnowflakes()
{
	// GLOBAL: ALIEN 0x492b80
	static SNOWFLAKES s_flakes;

	GRAPH_CORE* core = (GRAPH_CORE*) this;
	int env = m_env;
	if (!(env & 0xc000)) {
		s_flakeCount = 0;
		return;
	}
	if (core->m_flags & 0x20) {
		return;
	}
	if (Map->m_flag & 0x10) {
		return;
	}
	if (s_lastFlakeWindDir.m_dir != m_windDirection || s_lastFlakeWindForce != m_windForce) {
		s_flakeWindDrift = ANGLE::SinTable[m_windDirection] * m_windForce * 1000.0f;
		AngleAssign(&s_lastFlakeWindDir, ANGLE(m_windDirection));
		s_lastFlakeWindForce = m_windForce;
	}
	env = m_env;
	if ((env & 0xc000) == 0xc000) {
		s_flakeCount = 1000;
	}
	else if ((env & 0xc000) == 0x8000) {
		if (s_flakeCount < 1000) {
			++s_flakeCount;
		}
		else {
			s_flakeCount = 1000;
			SetEnvironment(0xc000);
		}
	}
	else if ((env & 0xc000) == 0x4000) {
		if (s_flakeCount > 0) {
			--s_flakeCount;
		}
		else {
			m_env = env & ~0xc000;
		}
	}
	int i = 0;
	int total = 0;
	if (s_flakeCount > 0) {
		unsigned int* pc = &s_flakes.m_v[0].m_color;
		float* prhw = &s_flakes.m_v[1].m_z;
		float* pz = &s_flakes.m_v[0].m_z;
		float* py = &s_flakes.m_v[0].m_y;
		float* px = &s_flakes.m_v[0].m_x;
		float* pz1 = &s_flakes.m_v[0].m_rhw;
		for (; i < s_flakeCount; ++i) {
			if (*pc && *pz >= 0.015625f) {
				unsigned int dt = CurrentTime - PrevCurrentTime;
				float fall = (*prhw - *pz - 0.0001220703125f) * dt * 150.0f;
				int r = GameRand() % 101;
				float dx = (s_flakeWindDrift * fall + 50.0f - r) * 0.02f - (s_lastShiftX - (-Map->m_shiftX));
				float zd = fall * 0.0001220703125f;
				float dy = fall - (s_lastShiftY - (-Map->m_shiftY));
				if (dx + *px < core->m_viewXMin - 30.0f) {
					dx = dx + (core->m_viewXMax - core->m_viewXMin);
				}
				if (dx + *px > core->m_viewXMax + 30.0f) {
					dx = dx - (core->m_viewXMax - core->m_viewXMin);
				}
				if (dy + *py < core->m_viewYMin - 30.0f) {
					dy = dy + (core->m_viewYMax - core->m_viewYMin);
				}
				if (dy + *py > core->m_viewYMax + 30.0f) {
					dy = dy - (core->m_viewYMax - core->m_viewYMin);
				}
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px += dx;
				*py += dy;
				*pz -= zd;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
			}
			else {
				++total;
				float len = GameRand() % 3 + 2.0f;
				float xmax = core->m_viewXMax - 1.0f;
				float x0 = GameRand() * xmax * 3.0518509e-5f;
				float ymax;
				if (total < 50) {
					ymax = 40.0f;
				}
				else {
					ymax = core->m_viewYMax;
				}
				float y0 = GameRand() * ymax * 3.0518509e-5f;
				float z0 = GameRand() * (core->m_viewYMax + 50.0f) * 3.725404e-9f + 0.015625f;
				*px = x0 - len;
				*py = y0;
				*pz = z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px = x0 + len;
				*py = y0;
				*pz = len * 0.0001220703125f + z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				float half = len * 0.5f;
				*px = x0 - half;
				*py = y0 - len;
				*pz = z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px = x0 + half;
				*py = y0 + len;
				*pz = z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px = x0 - half;
				*py = y0 + len;
				*pz = z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
				*px = x0 + half;
				*py = y0 - len;
				*pz = z0;
				*pz1 = 1.0f;
				*pc = 0xffffffff;
				px += 5;
				py += 5;
				pz += 5;
				prhw += 5;
				pc += 5;
				pz1 += 5;
			}
		}
	}
	s_lastShiftX = -Map->m_shiftX;
	s_lastShiftY = -Map->m_shiftY;
	float* qx = &s_flakes.m_v[0].m_x;
	float* qy = &s_flakes.m_v[0].m_y;
	float* qx1 = &s_flakes.m_v[1].m_x;
	float* qy1 = &s_flakes.m_v[1].m_y;
	for (i = 0; i < s_flakeCount; ++i) {
		if (!(GameRand() % 5)) {
			float cx = (*qx1 + *qx) * 0.5f;
			float cy = (*qy1 + *qy) * 0.5f;
			float tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			tmp = *qx;
			*qx = cx + *qy - cy;
			*qy = tmp + cy - cx;
			qx += 5;
			qy += 5;
			qx1 += 30;
			qy1 += 30;
		}
		else {
			qx += 30;
			qy += 30;
			qx1 += 30;
			qy1 += 30;
		}
	}
	core->SetAlphaBlend(5, 6);
	core->DrawPrimitive(2, 0x44, s_flakes.m_v, 0x14, 2 * s_flakeCount);
}
