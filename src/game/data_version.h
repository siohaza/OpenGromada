#ifndef GAME_DATA_VERSION_H
#define GAME_DATA_VERSION_H

#include "game/game_descriptor.h"

inline bool GameData_IsSteam()
{
	return GameDesc->m_steamEdition;
}

#endif
