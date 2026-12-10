#include "sprite/sprite_state.h"

#include "game/game_descriptor.h"
#include "game/map.h"
#include "sprite/ex_sprite_data.h"
#include "util/resource.h"
#include "util/sprite_ids.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace
{

bool SpriteRecordError(STREAM* p_stream, const char* p_reason)
{
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream)) {
		return resource->Fail(p_reason);
	}
	if (Map) {
		Map->m_logic.RuntimeError(p_reason);
	}
	return false;
}

bool ReadSpriteWord(STREAM* p_stream, uint32_t& p_value, int p_size = 4)
{
	unsigned char bytes[4] = {};
	if (!p_stream || p_stream->Read(bytes, p_size)) {
		return SpriteRecordError(p_stream, "truncated SPRITE state record");
	}
	p_value = 0;
	for (int i = 0; i < p_size; ++i) {
		p_value |= uint32_t(bytes[i]) << (8 * i);
	}
	return true;
}

bool WriteSpriteWord(STREAM* p_stream, uint32_t p_value)
{
	unsigned char bytes[4];
	for (int i = 0; i < 4; ++i) {
		bytes[i] = (unsigned char) (p_value >> (8 * i));
	}
	return (p_stream && !p_stream->Write(bytes, 4)) || SpriteRecordError(p_stream, "cannot write SPRITE state record");
}

bool ReadSpriteCount(STREAM* p_stream, uint32_t& p_count, int p_countSize, int p_itemSize)
{
	if (!ReadSpriteWord(p_stream, p_count, p_countSize)) {
		return false;
	}
	if (p_count > uint32_t(p_countSize == 2 ? SHRT_MAX : INT_MAX / p_itemSize)) {
		return SpriteRecordError(p_stream, "invalid SPRITE action/list count");
	}
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream);
		resource && p_count > uint32_t(resource->Remaining() / p_itemSize)) {
		return resource->Fail("SPRITE actions/list exceed record boundary");
	}
	return true;
}

bool ReadSpriteActions(STREAM* p_stream, std::vector<ACT>& p_actions, bool p_compact)
{
	uint32_t count = 0;
	if (!ReadSpriteCount(p_stream, count, p_compact ? 2 : 4, p_compact ? 12 : 16)) {
		return false;
	}
	p_actions.reserve(std::min(count, 512u));
	for (uint32_t i = 0; i < count; ++i) {
		int words[4] = {};
		for (int j = 0; j < (p_compact ? 3 : 4); ++j) {
			uint32_t word = 0;
			if (!ReadSpriteWord(p_stream, word)) {
				return false;
			}
			words[j] = std::bit_cast<int32_t>(word);
		}
		p_actions.emplace_back(words[0], words[1], words[2], words[3]);
	}
	return true;
}

bool ReadSpriteName(STREAM* p_stream, STRING& p_name)
{
	if (auto* resource = dynamic_cast<RESOURCE*>(p_stream)) {
		return resource->ReadString(p_name);
	}
	std::string text;
	uint32_t byte = 0;
	while (ReadSpriteWord(p_stream, byte, 1)) {
		if (!byte || byte == '\n') {
			p_name = text.c_str();
			return true;
		}
		if (byte != '\r') {
			text += (char) byte;
		}
	}
	return false;
}

}

bool SpriteHasLegacyStoredName(const VID*, int p_version)
{
	if (p_version < 13)
		return false;
	return GameDesc->m_spriteNameStorage == SpriteNameStorage::AllClasses;
}

bool SpriteActionHasTarget(int p_command)
{
	return p_command == 32 || p_command == 34 || p_command == 74 || p_command == 75 || p_command == 150 ||
		   p_command == 151 || p_command == 152;
}

void StoreSpriteActions(LIST_ACT& p_actions, const std::vector<ACT>& p_records)
{
	p_actions.Expand((int) p_records.size());
	for (size_t i = 0; i < p_records.size(); ++i) {
		p_actions.m_data[i] = p_records[i];
	}
	p_actions.m_n = (int) p_records.size();
}

bool ReadOldSpriteActions(STREAM* p_stream, LIST_ACT& p_actions)
{
	std::vector<ACT> actions;
	if (!ReadSpriteActions(p_stream, actions, true)) {
		return false;
	}
	StoreSpriteActions(p_actions, actions);
	return true;
}

bool SPRITE_STATE::Read(STREAM* p_stream, bool p_hasItems, bool p_hasName)
{
	SPRITE_STATE state;
	if (!ReadSpriteActions(p_stream, state.m_actions, false)) {
		return false;
	}
	if (p_hasItems) {
		uint32_t count = 0;
		if (!ReadSpriteCount(p_stream, count, 4, 4)) {
			return false;
		}
		state.m_items.reserve(std::min(count, 512u));
		for (uint32_t i = 0; i < count; ++i) {
			uint32_t word = 0;
			if (!ReadSpriteWord(p_stream, word)) {
				return false;
			}
			state.m_items.push_back(std::bit_cast<int32_t>(word));
		}
	}
	if (p_hasName && !ReadSpriteName(p_stream, state.m_name)) {
		return false;
	}
	*this = std::move(state);
	return true;
}

bool WriteSpriteState(
	STREAM* p_stream,
	const LIST_ACT& p_actions,
	const LIST_INT* p_items,
	SPRITE_SAVE_IDS* p_ids,
	bool p_hasItems,
	const char* p_name,
	bool p_appendStop
)
{
	int actionCount = p_actions.m_n;
	if (actionCount < 0 || actionCount > INT_MAX / 16 || (actionCount && !p_actions.m_data)) {
		return SpriteRecordError(p_stream, "invalid SPRITE action storage");
	}
	if (actionCount == 1 && p_actions.m_data[0].m_cmd == STOP_ACTION_STACK) {
		actionCount = 0;
	}
	const bool appendStop = p_appendStop && actionCount > 0;
	if (actionCount + appendStop > INT_MAX / 16) {
		return SpriteRecordError(p_stream, "invalid SPRITE action storage");
	}
	if (!WriteSpriteWord(p_stream, (uint32_t) (actionCount + appendStop))) {
		return false;
	}
	for (int i = 0; i < actionCount; ++i) {
		const ACT& act = p_actions.m_data[i];
		uint32_t first = (uint32_t) act.m_a;
		if (SpriteActionHasTarget(act.m_cmd)) {
			if (!p_ids) {
				return SpriteRecordError(p_stream, "missing SPRITE target identities");
			}
			first = p_ids->Encode((const void*) act.m_a);
		}
		if (!WriteSpriteWord(p_stream, (uint32_t) act.m_cmd) || !WriteSpriteWord(p_stream, first) ||
			!WriteSpriteWord(p_stream, (uint32_t) act.m_b) || !WriteSpriteWord(p_stream, (uint32_t) act.m_c)) {
			return false;
		}
	}
	if (appendStop && (!WriteSpriteWord(p_stream, STOP_ACTION_STACK) || !WriteSpriteWord(p_stream, 0) ||
					   !WriteSpriteWord(p_stream, 0) || !WriteSpriteWord(p_stream, 0))) {
		return false;
	}
	if (p_hasItems) {
		const int count = p_items ? p_items->m_n : 0;
		if (count < 0 || count > INT_MAX / 4 || (count && !p_items->m_data)) {
			return SpriteRecordError(p_stream, "invalid SPRITE list storage");
		}
		if (!WriteSpriteWord(p_stream, (uint32_t) count)) {
			return false;
		}
		for (int i = 0; i < count; ++i) {
			if (!WriteSpriteWord(p_stream, (uint32_t) p_items->m_data[i])) {
				return false;
			}
		}
	}
	if (p_name) {
		const size_t bytes = std::strlen(p_name) + 1;
		if (bytes > INT_MAX || p_stream->Write(p_name, (int) bytes)) {
			return SpriteRecordError(p_stream, "cannot write SPRITE name");
		}
	}
	return true;
}
