#include "sprite/stext.h"

#include "game/map.h"
#include "game/game_descriptor.h"
#include "gfx/graph.h"
#include "gfx/graph_core.h"
#include "misc.h"
#include "platform/render.h"
#include "ui/text_encoding.h"
#include "util/profile.h"
#include "util/stream.h"
#include "video/vid.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// FUNCTION: ALIEN 0x40ed40
STEXT::STEXT(VID* p_vid, float p_x, float p_y, float p_z, ANGLE p_dir, SPRITE* p_parent)
	: FRAME(p_vid, p_x, p_y, p_z, p_dir, p_parent)
{
	m_len = 0;
	m_flag = 0;
	m_cols = 0;
	m_rows = 1;
}

// FUNCTION: ALIEN 0x40eda0
void* STEXT::ScalarDeletingDestructor(unsigned int p_flags)
{
	STEXT* result = this;
	this->~STEXT();
	if (p_flags & 1) {
		operator delete(result);
	}
	return result;
}

template <typename Visitor>
static void VisitText(const char* p_text, int p_units, VID* p_font, Visitor p_visit)
{
	const size_t size = strlen(p_text);
	for (size_t offset = 0; offset < size && p_units > 0; --p_units) {
		const size_t start = offset;
		auto [glyph, bytes] = TEXT_ENCODING::DecodeUnit(p_text, size, offset);
		offset += bytes;
		if (glyph == '<' && !strncmp(p_text + start, "<Font=", 6)) {
			const char* value = p_text + start + 6;
			const char* close = strchr(value, '>');
			if (close) {
				const long index = strtol(value, nullptr, 0);
				p_font = index >= 0 && index < Map->m_noVid && Map->m_vids[index] ? Map->m_vids[index] : EmptyVid;
				const size_t end = size_t(close - p_text) + 1;
				while (offset < end) {
					offset += TEXT_ENCODING::DecodeUnit(p_text, size, offset).m_bytes;
					--p_units;
				}
				continue;
			}
		}
		if (glyph == 27 && p_units > 1 && offset < size) {
			const auto [index, length] = TEXT_ENCODING::DecodeUnit(p_text, size, offset);
			offset += length;
			--p_units;
			p_font = index < Map->m_noVid && Map->m_vids[index] ? Map->m_vids[index] : EmptyVid;
			continue;
		}
		p_visit(*p_font, glyph);
	}
}

// FUNCTION: ALIEN 0x448ba0
void STEXT::Draw()
{
	VID* vid = m_vid;
	if (!vid || vid == EmptyVid || vid->m_noDir <= 126) {
		((GRAPH_CORE*) Graph)->PutsXY(m_x, m_y, m_text.m_str, COLOR((int) 0xffffffff));
		return;
	}

	if ((m_flag & 0x70) == 0x60) {
		char* value;
		const STRING resolved = *(STRING*) Map->GetVariableStr(&value, STRING(m_textId.m_str));
		if (value != STRING::EMPTY) {
			operator delete(value);
		}
		if (*resolved.m_str || !*m_text.m_str) {
			m_text = resolved;
			CalcTextProperty();
		}
	}
	if (!*m_text.m_str)
		return;
	const int saveCadr = m_noCadr;
	const float saveX = m_x, saveY = m_y;
	const float uiScale = UIDrawScale();
	const auto scaleX = [=](const VID& p_font) { return p_font.m_gammaR * uiScale; };
	const auto advance = [=](const VID& p_font, unsigned char p_glyph) {
		if (p_font.HasGlyphWidths()) {
			const int units = p_glyph >= 32 ? p_font.GlyphWidth(p_glyph) : p_font.m_unk0x2f6;
			return units * std::fabs(scaleX(p_font)) * (p_glyph == '\t' ? 8.0f : 1.0f);
		}
		return p_font.m_footprintWidth * uiScale * (p_glyph == '\t' ? 8.0f : 1.0f);
	};

	bool proportional = vid->HasGlyphWidths();
	float maxWidth = 0, lineWidth = 0;
	if (proportional || strpbrk(m_text.m_str, "<\x1b")) {
		VisitText(m_text.m_str, INT_MAX, vid, [&](const VID& p_font, unsigned char p_glyph) {
			proportional |= p_font.HasGlyphWidths();
			if (p_glyph == '\n' || p_glyph == '\r') {
				maxWidth = std::max(maxWidth, lineWidth);
				lineWidth = 0;
			}
			else {
				lineWidth += advance(p_font, p_glyph);
			}
		});
		maxWidth = std::max(maxWidth, lineWidth);
	}
	if (proportional) {
		if (m_flag & 1)
			m_x -= maxWidth * 0.5f;
		else if (m_flag & 2)
			m_x -= maxWidth;
	}
	else {
		if (m_flag & 1)
			m_x -= (m_cols - 1) * vid->m_footprintWidth * uiScale * 0.5f;
		else if (m_flag & 2)
			m_x -= ((m_cols - 1) * vid->m_footprintWidth + vid->m_unk0x384) * uiScale;
		else
			m_x += vid->m_unk0x384 * uiScale;
	}
	if (m_flag & 8)
		m_y -= (m_rows - 1) * vid->m_footprintHeight * uiScale * 0.5f;
	else if (m_flag & 4)
		m_y -= ((m_rows - 1) * vid->m_footprintHeight + vid->m_unk0x388) * uiScale;
	else
		m_y += vid->m_unk0x388 * uiScale;

	const float lineStart = m_x - (proportional ? 0 : vid->m_footprintWidth * uiScale);
	VisitText(m_text.m_str, m_len, vid, [&](VID& p_font, unsigned char p_glyph) {
		if (p_glyph == '\n' || p_glyph == '\r') {
			if (p_glyph == '\n')
				m_y += p_font.m_footprintHeight * uiScale;
			m_x = lineStart + (proportional ? 0 : p_font.m_footprintWidth * uiScale);
			return;
		}
		if (p_glyph >= 32) {
			const float penX = m_x;
			if (proportional) {
				if (p_font.HasGlyphWidths()) {
					const float glyphScale = scaleX(p_font);
					const int halfCell = p_font.m_unk0x2f6 / 2;
					const int textureWidth = std::min<int>(p_font.GlyphWidth(p_glyph), p_font.m_unk0x2f6);
					m_x += (glyphScale >= 0 ? halfCell : halfCell - textureWidth) * glyphScale;
				}
				else {
					m_x += p_font.m_unk0x384 * uiScale;
				}
			}
			m_noCadr = p_glyph;
			p_font.Draw(this);
			m_x = penX;
		}
		m_x += advance(p_font, p_glyph);
	});

	m_x = saveX;
	m_y = saveY;
	m_noCadr = saveCadr;
}

// FUNCTION: ALIEN 0x448ff0
decomp_intptr STEXT::Action(int p_action, decomp_intptr p_a, decomp_intptr p_b, decomp_intptr p_c)
{

	switch (p_action) {
	case 94: // ACT_GET_BEHAVE
		return m_flag;
	case 95: // ACT_SET_BEHAVE
		m_flag = p_a;
		return 0;
	case 120: { // ACT_SET_TEXT

		m_textId = p_a ? *(STRING*) p_a : STRING(empty_str);
		unsigned int behave = m_flag & 0x70;
		if (behave == 0x10) {
			m_text = Strings->GetString(
				STRING(
					// STRING: ALIEN 0x4847ec
					"menu"
				),
				m_textId,
				m_textId
			);
		}
		else if (behave == 0x20) {
			m_text.LoadFile(m_textId);
		}
		else if (behave) {
			char* value;
			m_text = *(STRING*) Map->GetVariableStr(&value, STRING(m_textId.m_str));
			if (value != STRING::EMPTY) {
				operator delete(value);
			}
			behave = m_flag & 0x70;
			if (behave == 0x40) {
				m_text.LoadFile(m_text);
			}
			else if (behave == 0x50) {
				m_text = Strings->GetString(STRING("menu"), m_text, m_text);
			}
		}
		else {
			m_text = m_textId;
		}
		CalcTextProperty();
		return 0;
	}
	case 124: // ACT_GET_TEXT
		return (decomp_intptr) &m_text;
	case 121: // ACT_GET_TEXT_DESC
		return (decomp_intptr) &m_textId;
	case 123: // ACT_SET_FILE

		m_text.LoadFile(*(STRING*) p_a);
		m_len = TEXT_ENCODING::LegacyLength(m_text.m_str);
		return 0;
	case 122: // ACT_SET_TEXT_COUNT
		m_len = p_a;
		return 0;
	case 80: { // ACT_SAVE
		STREAM* stream = (STREAM*) p_a;
		FRAME::Action(p_action, p_a, p_b, p_c);
		stream->Write(&m_flag, 4);
		stream->Write(m_textId.m_str, strlen(m_textId.m_str) + 1);
		return 0;
	}
	case 81: { // ACT_RESTORE
		STREAM* stream = (STREAM*) p_a;
		FRAME::Action(p_action, p_a, p_b, p_c);
		stream->Read(&m_flag, 4);
		m_textId.Read_res(stream);
		Action(120, (decomp_intptr) &m_textId, 0, 0);
		return 0;
	}
	case 130: { // ACT_NEXT_COMMAND
		short sawNewline = 0;
		if (strcmp(m_text.m_str, empty_str) && !m_unk0x50) {
			int total = TEXT_ENCODING::LegacyLength(m_text.m_str);
			if (m_len < total) {
				for (;;) {
					int pos = m_len;
					m_len = pos + 1;
					if (!TEXT_ENCODING::IsLegacySpaceAt(m_text.m_str, pos)) {
						break;
					}
					if (m_len >= total) {
						break;
					}
					unsigned char next;
					if (TEXT_ENCODING::LegacyGlyphAt(m_text.m_str, m_len, &next) && next == 10) {
						sawNewline = 1;
					}
				}
				if (sawNewline) {
					if (m_len < total) {
						--m_len;
					}
					m_unk0x50 = 150;
					ChangeAnimation(2); // ANI_GO
					return 0;
				}
				ChangeAnimation(1); // ANI_STOP_MOVE
				SPRITE::m_flag &= ~0x200;
				return 0;
			}
			if (m_ani) {
				ChangeAnimation(0); // ANI_STAND
			}
		}
		return 0;
	}
	}
	return FRAME::Action(p_action, p_a, p_b, p_c);
}

// STUB: ALIEN 0x4495d0
int STEXT::CalcTextProperty()
{
	TEXT_ENCODING::METRICS metrics = TEXT_ENCODING::Measure(m_text.m_str);
	m_rows = metrics.m_rows;
	m_cols = metrics.m_columns;
	m_len = metrics.m_units;
	return m_len;
}
