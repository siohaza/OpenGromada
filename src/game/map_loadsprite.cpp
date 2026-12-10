#include "game/game_descriptor.h"
#include "game/map.h"
#include "game/map_format.h"
#include "util/myerror.h"
#include "video/vid.h"

// FUNCTION: ALIEN 0x40f0a0
SPRITE* MAP::LoadSprite(RESOURCE* p_resource, int p_version)
{
	MAP_SPRITE_RECORD record;
	if (!record.Read(*p_resource, p_version) || record.token == -1) {
		return (SPRITE*) -1;
	}
	return CreateLoadedSprite(record, m_relation);
}

SPRITE* MAP::CreateLoadedSprite(const MAP_SPRITE_RECORD& record, RELATION& p_relation)
{
	SPRITE* sprite = nullptr;
	const int nvid = record.vidIndex;
	if (nvid >= 0 && nvid < m_noVid && m_vids[nvid]) {
		sprite = CreateSprite(m_vids[nvid], record.x, record.y, record.z, ANGLE((unsigned char) record.direction), 0);
	}
	else if (::Error) {
		MYERROR::Error(::Error, "MAP", 3, "sprite, this vid not exist", nvid);
	}
	p_relation.Insert((void*) (decomp_intptr) record.token, sprite);
	if (sprite) {
		sprite->ChangeArmy(record.army);
	}
	return sprite;
}

bool MAP::LoadPlayerReferences(RESOURCE& p_resource)
{
	MAP_PLAYER_REFERENCES players;
	if (!players.Read(p_resource)) {
		return false;
	}
	SPRITE* flagmen[LEGACY_MAP_PLAYER_COUNT];
	for (int i = 0; i < LEGACY_MAP_PLAYER_COUNT; ++i) {
		const int32_t token = players.tokens[i];
		if (token == -1) {
			return p_resource.Fail("invalid PLAY sprite reference");
		}
		flagmen[i] = (SPRITE*) m_relation.Decode((const void*) (decomp_intptr) token);
	}
	for (int i = 0; i < LEGACY_MAP_PLAYER_COUNT; ++i) {
		m_player[i]->PLAYER::SetFlagman(flagmen[i]);
	}
	return true;
}

// FUNCTION: ALIEN 0x40ef30
SPRITE* MAP::ReadPointer(STREAM* p_stream)
{
	// The stream holds a 32-bit identity token, not a live pointer. Reading it
	// straight into a pointer variable left the top four bytes uninitialised.
	unsigned char bytes[4] = {};
	if (!p_stream || p_stream->Read(bytes, 4)) {
		if (auto* resource = dynamic_cast<RESOURCE*>(p_stream))
			resource->Fail("truncated sprite identity");
		else
			m_logic.RuntimeError("truncated sprite identity");
		return (SPRITE*) -1;
	}
	uint32_t token = uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 | uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
	if (token == UINT32_MAX) {
		return (SPRITE*) -1;
	}

	return (SPRITE*) m_relation.Decode((const void*) (decomp_intptr) std::bit_cast<int32_t>(token));
}

// FUNCTION: ALIEN 0x40ef70
SPRITE* MAP::OldLoadSprite(RESOURCE* p_resource)
{
	SPRITE* sprite = 0;
	int token = -1;
	if (p_resource->ReadWords(&token, 4))
		return (SPRITE*) -1;
	if (token == -1) {
		return (SPRITE*) -1;
	}
	short nvid = 0, x = 0, y = 0, z = 0;
	unsigned char direction = 0, unused = 0;
	if (p_resource->ReadWords(&nvid, 2, 2) || p_resource->ReadWords(&x, 2, 2) || p_resource->ReadWords(&y, 2, 2) ||
		p_resource->ReadWords(&z, 2, 2) || p_resource->Read(&direction, 1) || p_resource->Read(&unused, 1))
		return (SPRITE*) -1;
	if (VidExists(nvid)) {
		sprite = CreateSprite(m_vids[nvid], (float) x, (float) y, (float) z, ANGLE((char) direction), 0);
	}
	else if (::Error) {
		MYERROR::Error(
			::Error,
			"MAP",
			3,
			// STRING: ALIEN 0x4828d0
			"sprite, this vid not exist",
			nvid
		);
	}
	m_relation.Insert((void*) (decomp_intptr) token, sprite);
	return sprite;
}
