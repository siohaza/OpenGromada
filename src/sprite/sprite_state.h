#pragma once

#include "sprite/act.h"
#include "util/string.h"

#include <vector>

class LIST_INT;
class SPRITE_SAVE_IDS;
class STREAM;
class VID;

inline constexpr decomp_intptr SAVE_SPRITE_APPEND_STOP = 1;

struct SPRITE_STATE {
	std::vector<ACT> m_actions;
	std::vector<int> m_items;
	STRING m_name;

	bool Read(STREAM* p_stream, bool p_hasItems, bool p_hasName);
};

bool SpriteActionHasTarget(int p_command);
bool SpriteHasLegacyStoredName(const VID* p_vid, int p_version);
bool ReadOldSpriteActions(STREAM* p_stream, LIST_ACT& p_actions);
void StoreSpriteActions(LIST_ACT& p_actions, const std::vector<ACT>& p_records);

bool WriteSpriteState(
	STREAM* p_stream,
	const LIST_ACT& p_actions,
	const LIST_INT* p_items,
	SPRITE_SAVE_IDS* p_ids,
	bool p_hasItems,
	const char* p_name,
	bool p_appendStop = false
);
