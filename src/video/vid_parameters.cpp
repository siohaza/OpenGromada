#include "video/vid.h"
#include "audio/sound.h"
#include "game/game_descriptor.h"
#include "game/map.h"
#include "util/myerror.h"
#include "util/resource.h"

#include <climits>
#include <cmath>
#include <stdlib.h>
#include <string.h>

// STUB: ALIEN 0x413a30
int VID::Error(int p_type, const char* p_msg, int p_size)
{
	int idx = m_idx;
	return MYERROR::Error(
		::Error,
		// STRING: ALIEN 0x482b0c
		"VID [%i-%s]",
		p_type,
		p_msg,
		p_size,
		idx,
		m_name
	);
}

// FUNCTION: ALIEN 0x413c30
void VID::LoadParameters(RESOURCE* p_res)
{
	const auto schema = GameDesc->m_objSchema;
	const bool extendedSpeed = schema == GAME_OBJ_ZS1;
	const bool loco = schema == GAME_OBJ_LOCOLAND;
	const bool khon = schema == GAME_OBJ_KHON_HUNTER;
	const int parameterBytes = GameDesc->ObjectParameterBytes();
	if (p_res->Remaining() < parameterBytes) {
		p_res->Fail("unsupported or truncated OBJ parameter schema");
		return;
	}
	if (khon) {
		unsigned char spriteType = 0, spriteClass = 0, moveMask = 0, maxHp = 0, weaponIndex = 0, damage = 0;
		unsigned int flags = 0;
		short sizeX = 0, sizeY = 0, sizeZ = 0;
		short speed = 0, speedZ = 0, acceleration = 0, rotation = 0;
		short damageRadius = 0, linkX = 0, linkY = 0, linkZ = 0, linkVid = 0, altitude = 0;
		unsigned char directions = 0;
		unsigned char frames[16] = {};
		short sounds[16] = {};
		short childForward[16] = {};
		short childSide[16] = {};
		short childZ[16] = {};
		short childVid[16] = {};
		unsigned char childCounts[16] = {};

		p_res->Read(&spriteType, 1);
		p_res->Read(&spriteClass, 1);
		p_res->ReadWords(&flags, 4);
		p_res->Read(&moveMask, 1);
		p_res->ReadWords(&sizeX, 2, 2);
		p_res->ReadWords(&sizeY, 2, 2);
		p_res->ReadWords(&sizeZ, 2, 2);
		p_res->Read(&maxHp, 1);
		p_res->ReadWords(&speed, 2, 2);
		p_res->ReadWords(&speedZ, 2, 2);
		p_res->ReadWords(&acceleration, 2, 2);
		p_res->ReadWords(&rotation, 2, 2);
		p_res->Read(&weaponIndex, 1);
		p_res->ReadWords(&damageRadius, 2, 2);
		p_res->Read(&damage, 1);
		p_res->ReadWords(&linkX, 2, 2);
		p_res->ReadWords(&linkY, 2, 2);
		p_res->ReadWords(&linkZ, 2, 2);
		p_res->ReadWords(&linkVid, 2, 2);
		p_res->ReadWords(&altitude, 2, 2);
		p_res->Skip(16);
		p_res->Read(&directions, 1);
		p_res->Read(frames, sizeof(frames));
		p_res->ReadWords(sounds, sizeof(sounds), 2);
		p_res->ReadWords(childForward, sizeof(childForward), 2);
		p_res->ReadWords(childSide, sizeof(childSide), 2);
		p_res->ReadWords(childZ, sizeof(childZ), 2);
		p_res->ReadWords(childVid, sizeof(childVid), 2);
		p_res->Read(childCounts, sizeof(childCounts));
		if (!p_res->Good()) {
			return;
		}

		const float scaleSpeed = speed == 9999 ? 999999.0f : speed * 0.001f;
		const float scaleSpeedZ = speedZ == 9999 ? 999999.0f : speedZ * 0.001f;
		const float scaleAcceleration = acceleration == 9999 ? 999999.0f : acceleration * 0.000001f;
		const float scaleRotation = rotation == 0 ? 0.0f : (6.0f * rotation / (directions ? directions : 1)) * 0.03f;

		m_unk0x0c = spriteType;
		m_sprClass = spriteClass;
		m_flag = flags;
		m_unk0x18 = moveMask;
		m_footprintWidth = (float) sizeX;
		m_footprintHeight = (float) sizeY;
		m_unk0x24 = (float) sizeZ;
		m_defaultMaxHp = maxHp;
		m_unk0x2c = scaleSpeed;
		m_unk0x30 = scaleSpeedZ;
		m_unk0x34 = scaleAcceleration;
		m_unk0x38 = scaleAcceleration;
		m_unk0x3c = scaleRotation;
		m_weaponIdx = weaponIndex;
		m_blastRadius = (float) damageRadius;
		m_fireDamage = damage;
		m_unk0x4c = (float) linkX;
		m_unk0x50 = (float) linkY;
		m_unk0x54 = (float) linkZ;
		m_nLinkVid = linkVid;
		m_unk0x60 = (float) altitude;
		m_unk0x6c = 999999;
		m_noDir = directions;
		m_defaultAniPeriod = m_defaultAniPeriod ? m_defaultAniPeriod : 71;
		for (int i = 0; i < 17; ++i) {
			m_noAnimCadr[i] = i < 16 ? frames[i] : 0;
			m_aniSfx[i] = i < 16 ? sounds[i] : 0;
			m_aniDuration[i] = m_defaultAniPeriod;
			m_unk0x140[i] = 0.0f;
			m_unk0x184[i] = 0.0f;
			m_unk0x1c8[i] = 0.0f;
			m_unk0x20c[i] = 0;
			m_aniFireCount[i] = i < 16 ? childCounts[i] : 0;
		}
		m_colorSub = 0;
		m_colorAdd = 0;
		m_gammaR = m_gammaG = m_gammaB = 1.0f;
		for (int i = 0; i < 16; ++i) {
			m_unk0x140[i] = (float) childForward[i];
			m_unk0x184[i] = (float) childSide[i];
			m_unk0x1c8[i] = (float) childZ[i];
			m_unk0x20c[i] = childVid[i];
		}
		m_unk0x384 = m_footprintWidth * 0.5f;
		m_unk0x388 = m_footprintHeight * 0.5f;
		m_unk0x390 = directions ? 128 / directions : 0;
		m_canMove = m_unk0x2c != 0.0f || m_unk0x30 != 0.0f || (m_flag & 6) != 0 || (m_flag & 0x1000) != 0;
		if (!m_noDir || m_noDir > 32000) {
			p_res->Fail("OBJ direction count is outside the legacy range");
			return;
		}
		for (int count : m_noAnimCadr) {
			if (count < 0 || count > INT_MAX / (17 * (int) m_noDir)) {
				p_res->Fail("OBJ animation count overflows legacy frame indexing");
				return;
			}
		}
		int firstAnimation = -1;
		int startFrame = 0;
		for (int i = 0; i < 17; ++i) {
			if (m_idx != -1 && Sound && !Sound->ValidateSFX(m_aniSfx[i])) {
				m_aniSfx[i] = 0;
			}
			if (m_noAnimCadr[i]) {
				m_aniBegCadr[i] = startFrame;
				m_aniDirCadrs[i] = m_noAnimCadr[i];
				if (firstAnimation < 0) {
					firstAnimation = i;
					if (i > 0) {
						for (int m = 0; m < i; ++m) {
							if (!m_aniDirCadrs[m]) {
								m_aniDirCadrs[m] = m_aniDirCadrs[i];
							}
						}
					}
				}
			}
			else {
				m_aniBegCadr[i] = 0;
				m_aniDirCadrs[i] = firstAnimation >= 0 ? m_aniDirCadrs[firstAnimation] : 0;
			}
			startFrame += m_noDir * m_noAnimCadr[i];
		}
		if (m_sprClass == 8) {
			m_unk0x47c |= 0x20u;
		}
		if (m_sprClass == 8 && Map && (Map->m_flag & 1)) {
			m_sprClass = 0;
		}
		if (m_flag & 8) {
			const int gridWidth = ((int) m_footprintWidth + 17) / 8;
			const int gridHeight = ((int) m_footprintHeight + 17) / 8;
			const int dots = gridWidth * gridHeight;
			m_nLinkDots = 0;
			m_dotCoords =
				static_cast<float*>(operator new(sizeof(float) * 3 * (size_t) (dots + gridWidth + gridHeight + 2)));
			const float z = m_unk0x24;
			const float halfWidth = m_footprintWidth * 0.5f;
			const float halfHeight = m_footprintHeight * 0.5f;
			for (int yi = 0; yi < gridHeight; ++yi) {
				const float y = (float) (yi * 8) - halfHeight;
				for (int xi = 0; xi < gridWidth; ++xi) {
					m_dotCoords[3 * m_nLinkDots] = (float) (xi * 8) - halfWidth;
					m_dotCoords[3 * m_nLinkDots + 1] = y;
					m_dotCoords[3 * m_nLinkDots + 2] = z;
					++m_nLinkDots;
				}
				m_dotCoords[3 * m_nLinkDots] = halfWidth;
				m_dotCoords[3 * m_nLinkDots + 1] = y;
				m_dotCoords[3 * m_nLinkDots + 2] = z;
				++m_nLinkDots;
			}
			for (int xi = 0; xi < gridWidth; ++xi) {
				m_dotCoords[3 * m_nLinkDots] = (float) (xi * 8) - halfWidth;
				m_dotCoords[3 * m_nLinkDots + 1] = halfHeight;
				m_dotCoords[3 * m_nLinkDots + 2] = z;
				++m_nLinkDots;
			}
			m_dotCoords[3 * m_nLinkDots] = halfWidth;
			m_dotCoords[3 * m_nLinkDots + 1] = halfHeight;
			m_dotCoords[3 * m_nLinkDots + 2] = z;
			++m_nLinkDots;
		}
		return;
	}
	m_randomSpeed = m_randomZSpeed = 0.0f;
	p_res->ReadWords(&m_unk0x0c, 4);
	p_res->ReadWords(&m_sprClass, 4);
	p_res->ReadWords(&m_flag, 4);
	p_res->ReadWords(&m_unk0x18, 4);
	p_res->ReadWords(&m_footprintWidth, 4);
	p_res->ReadWords(&m_footprintHeight, 4);
	p_res->ReadWords(&m_unk0x24, 4);
	p_res->ReadWords(&m_defaultMaxHp, 4);
	p_res->ReadWords(&m_unk0x2c, 4);
	if (extendedSpeed) {
		p_res->ReadWords(&m_randomSpeed, 4);
	}
	p_res->ReadWords(&m_unk0x30, 4);
	if (extendedSpeed) {
		p_res->ReadWords(&m_randomZSpeed, 4);
	}
	p_res->ReadWords(&m_unk0x34, 4);
	p_res->ReadWords(&m_unk0x38, 4);
	p_res->ReadWords(&m_unk0x3c, 4);
	p_res->ReadWords(&m_weaponIdx, 4);
	p_res->ReadWords(&m_blastRadius, 4);
	p_res->ReadWords(&m_fireDamage, 4);
	p_res->ReadWords(&m_unk0x4c, 4);
	p_res->ReadWords(&m_unk0x50, 4);
	p_res->ReadWords(&m_unk0x54, 4);
	p_res->ReadWords(&m_nLinkVid, 4);
	p_res->ReadWords(&m_unk0x60, 4);
	if (loco) {

		m_unk0x64 = m_unk0x68 = 0.0f;
		m_unk0x6c = 0;
		m_ext1Property = m_ext2Property = 0;
		p_res->Skip(28);
	}
	else {
		p_res->ReadWords(&m_unk0x64, 4);
		p_res->ReadWords(&m_unk0x68, 4);
		p_res->ReadWords(&m_unk0x6c, 4);
		if (schema == GAME_OBJ_ZS1) {
			p_res->ReadWords(&m_ext1Property, 4);
			p_res->ReadWords(&m_ext2Property, 4);
			p_res->Skip(8);
		}
		else {
			m_ext1Property = m_ext2Property = 0;
			p_res->Skip(16);
		}
	}
	p_res->ReadWords(&m_noDir, 4);
	p_res->ReadWords(m_noAnimCadr, 68);
	p_res->ReadWords(m_aniSfx, 68);
	if (loco) {

		for (auto& duration : m_aniDuration)
			duration = m_defaultAniPeriod;
	}
	else
		p_res->ReadWords(m_aniDuration, 68);
	p_res->ReadWords(m_unk0x140, 68);
	p_res->ReadWords(m_unk0x184, 68);
	p_res->ReadWords(m_unk0x1c8, 68);
	p_res->ReadWords(m_unk0x20c, 68);
	p_res->ReadWords(m_aniFireCount, 68);

	int start;
	int a;
	int r;
	int g;
	int b;
	p_res->ReadWords(&r, 4);
	p_res->ReadWords(&g, 4);
	p_res->ReadWords(&b, 4);
	p_res->ReadWords(&a, 4);
	start = a;
	if (start < -255) {
		start = -255;
	}
	else if (start > 255) {
		start = 255;
	}
	unsigned int neg = 0;
	unsigned int pos = 0;
	if (start < 0) {
		neg = -start << 24;
	}
	else {
		pos = start << 24;
	}
	start = r;
	if (start < -255) {
		start = -255;
	}
	else if (start > 255) {
		start = 255;
	}
	neg &= 0xff00ffff;
	pos &= 0xff00ffff;
	if (start < 0) {
		neg |= -start << 16;
	}
	else {
		pos |= start << 16;
	}
	start = g;
	if (start < -255) {
		start = -255;
	}
	else if (start > 255) {
		start = 255;
	}
	neg &= 0xffff00ff;
	pos &= 0xffff00ff;
	if (start < 0) {
		neg |= -start << 8;
	}
	else {
		pos |= start << 8;
	}
	start = b;
	if (start < -255) {
		start = -255;
	}
	else if (start > 255) {
		start = 255;
	}
	neg &= 0xffffff00;
	pos &= 0xffffff00;
	if (start < 0) {
		neg |= -start;
	}
	else {
		pos |= start;
	}
	m_colorAdd = pos;
	m_colorSub = neg;
	p_res->ReadWords(&m_gammaR, 4);
	p_res->ReadWords(&m_gammaG, 4);
	p_res->ReadWords(&m_gammaB, 4);
	if (!p_res->Good()) {
		return;
	}
	const float geometry[] = {m_footprintWidth, m_footprintHeight, m_unk0x24, m_unk0x2c, m_unk0x30,
							  m_randomSpeed,    m_randomZSpeed,    m_unk0x34, m_unk0x38, m_unk0x3c,
							  m_blastRadius,    m_unk0x4c,         m_unk0x50, m_unk0x54, m_unk0x60,
							  m_unk0x64,        m_unk0x68,         m_gammaR,  m_gammaG,  m_gammaB};
	for (float value : geometry) {
		if (!std::isfinite(value)) {
			p_res->Fail("non-finite OBJ geometry or motion parameter");
			return;
		}
	}
	short flag2 = m_pixelFlag16;
	if ((flag2 & 4) && (flag2 & 0x20)) {
		m_gammaB = 1.0f;
		m_gammaG = 1.0f;
		m_gammaR = 1.0f;
	}
	if (m_unk0x3c == 999999.0f) {
		m_unk0x3c = 0.0f;
	}
	else if (m_unk0x3c == 0.0f) {
		m_unk0x3c = 999999.0f;
	}
	else {
		m_unk0x3c = 256.0f / m_unk0x3c;
	}
	if (m_unk0x2c != 999999.0f) {
		m_unk0x2c = m_unk0x2c * 0.001f;
	}
	if (m_unk0x30 != 999999.0f) {
		m_unk0x30 = m_unk0x30 * 0.001f;
	}
	if (m_randomSpeed != 999999.0f) {
		m_randomSpeed = m_randomSpeed * 0.001f;
	}
	if (m_randomZSpeed != 999999.0f) {
		m_randomZSpeed = m_randomZSpeed * 0.001f;
	}
	if (m_unk0x34 != 999999.0f) {
		m_unk0x34 = m_unk0x34 * 0.000001f;
	}
	if (m_unk0x38 != 999999.0f) {
		m_unk0x38 = m_unk0x38 * 0.000001f;
	}
	m_canMove = m_unk0x2c != 0.0f || m_unk0x30 != 0.0f || (m_flag & 6) != 0 || (m_flag & 0x1000) != 0;
	if (extendedSpeed && (m_randomSpeed != 0.0f || m_randomZSpeed != 0.0f)) {
		m_canMove = 1;
	}
	if (!m_noDir || m_noDir > 32000) {
		p_res->Fail("OBJ direction count is outside the legacy range");
		return;
	}
	for (int count : m_noAnimCadr) {
		if (count < 0 || count > INT_MAX / (17 * (int) m_noDir)) {
			p_res->Fail("OBJ animation count overflows legacy frame indexing");
			return;
		}
	}
	int i;
	for (i = 0; i < 17; ++i) {
		if (!m_aniDuration[i]) {
			m_aniDuration[i] = m_defaultAniPeriod;
		}
	}
	m_unk0x384 = m_footprintWidth * 0.5f;
	m_unk0x388 = m_footprintHeight * 0.5f;
	m_unk0x390 = 128 / (int) m_noDir;
	short noCadr = m_dotFrameCount;
	if (!noCadr) {
		Error(
			4,
			// STRING: ALIEN 0x482b7c
			"noCadr==0",
			0
		);
	}
	else if (noCadr < (int) m_noDir) {
		Error(
			4,
			// STRING: ALIEN 0x482b6c
			"noCadr < noDir",
			0
		);
		m_noDir = m_dotFrameCount;
	}
	int total = 0;
	for (i = 0; i < 17; ++i) {
		total += m_noAnimCadr[i] * (int) m_noDir;
	}
	if (total > m_dotFrameCount) {
		Error(
			13,
			// STRING: ALIEN 0x482b4c
			"noCadr for noAnimCadr and noDir",
			0
		);
		int k = 16;
		while (k >= 0) {
			if (total - m_noAnimCadr[k] * (int) m_noDir <= m_dotFrameCount) {
				m_noAnimCadr[k] -= (total - m_dotFrameCount) / (int) m_noDir;
				break;
			}
			total -= m_noAnimCadr[k] * (int) m_noDir;
			m_noAnimCadr[k] = 0;
			--k;
		}
	}
	start = 0;
	int firstAni = -1;
	for (i = 0; i < 17; ++i) {
		if (m_idx != -1 && Sound && !Sound->ValidateSFX(m_aniSfx[i])) {
			Error(
				4,
				// STRING: ALIEN 0x482b48
				"sfx",
				m_aniSfx[i]
			);
			m_aniSfx[i] = 0;
		}
		if (m_noAnimCadr[i]) {
			m_aniBegCadr[i] = start;
			m_aniDirCadrs[i] = m_noAnimCadr[i];
			if (firstAni < 0) {
				firstAni = i;
				if (i > 0) {
					for (int m = 0; m < i; ++m) {
						if (!m_aniDirCadrs[m]) {
							m_aniDirCadrs[m] = m_aniDirCadrs[i];
						}
					}
				}
			}
		}
		else if (m_sprClass == 10 && (i & 1) && i <= 7 && m_noAnimCadr[firstAni + 1]) {
			m_aniBegCadr[i] = m_aniBegCadr[firstAni + 1];
			m_aniDirCadrs[i] = m_aniDirCadrs[firstAni + 1];
		}
		else {
			m_aniBegCadr[i] = 0;
			m_aniDirCadrs[i] = firstAni >= 0 ? m_aniDirCadrs[firstAni] : 0;
		}
		start += m_noDir * m_noAnimCadr[i];
		if (start > m_dotFrameCount) {
			Error(
				10,
				// STRING: ALIEN 0x482b28
				"noCadr and noAnimCadr and noDir",
				i
			);
			m_aniBegCadr[i] = 0;
			m_aniDirCadrs[i] = firstAni >= 0 ? m_aniDirCadrs[firstAni] : 0;
		}
	}
	if (m_sprClass == 8) {
		m_unk0x47c |= 0x20u;
	}
	if (m_sprClass == 8 && Map && (Map->m_flag & 1)) {
		m_sprClass = 0;
	}
	if (m_flag & 8) {
		if (m_footprintWidth < 0 || m_footprintHeight < 0 || m_footprintWidth >= (float) (INT_MAX - 17) ||
			m_footprintHeight >= (float) (INT_MAX - 17)) {
			p_res->Fail("OBJ footprint exceeds grid coordinate range");
			return;
		}
		const size_t gridWidth = ((int) m_footprintWidth + 17) / 8;
		const size_t gridHeight = ((int) m_footprintHeight + 17) / 8;
		if (gridHeight && gridWidth > ((size_t) INT_MAX / (3 * sizeof(float)) - 1) / gridHeight) {
			p_res->Fail("OBJ footprint grid size overflows");
			return;
		}
		float* dots = new float[3 * (gridWidth * gridHeight + 1)];
		m_nLinkDots = 0;
		int yi = 0;
		if (0.0f < m_footprintHeight) {
			float y = 0.0f;
			do {
				int xi = 0;
				if (0.0f < m_footprintWidth) {
					float x = 0.0f;
					do {
						dots[3 * m_nLinkDots] = x - m_footprintWidth * 0.5f;
						dots[3 * m_nLinkDots + 1] = y - m_footprintHeight * 0.5f;
						dots[3 * m_nLinkDots + 2] = m_unk0x24;
						++m_nLinkDots;
						xi += 8;
						x = (float) xi;
					} while (x < m_footprintWidth);
				}
				dots[3 * m_nLinkDots] = m_footprintWidth * 0.5f;
				dots[3 * m_nLinkDots + 1] = y - m_footprintHeight * 0.5f;
				dots[3 * m_nLinkDots + 2] = m_unk0x24;
				++m_nLinkDots;
				yi += 8;
				y = (float) yi;
			} while (y < m_footprintHeight);
		}
		int xi = 0;
		if (0.0f < m_footprintWidth) {
			float x = 0.0f;
			do {
				dots[3 * m_nLinkDots] = x - m_footprintWidth * 0.5f;
				dots[3 * m_nLinkDots + 1] = m_footprintHeight * 0.5f;
				dots[3 * m_nLinkDots + 2] = m_unk0x24;
				++m_nLinkDots;
				xi += 8;
				x = (float) xi;
			} while (x < m_footprintWidth);
		}
		dots[3 * m_nLinkDots] = m_footprintWidth * 0.5f;
		dots[3 * m_nLinkDots + 1] = m_footprintHeight * 0.5f;
		dots[3 * m_nLinkDots + 2] = m_unk0x24;
		float* old = m_dotCoords;
		++m_nLinkDots;
		if (old) {
			operator delete(old);
		}
		m_dotCoords = static_cast<float*>(operator new(sizeof(float) * 3 * (size_t) m_nLinkDots));
		int k = 0;
		if (m_nLinkDots > 0) {
			int j = 0;
			do {
				memcpy(m_dotCoords + j, dots + j, 3 * sizeof(float));
				++k;
				j += 3;
			} while (k < m_nLinkDots);
		}
		delete[] dots;
	}
}
