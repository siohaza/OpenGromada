#include "game/revisions/engine_revisions.h"

const GAME_DESCRIPTOR& GromadaRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_GROMADA,
		.m_className = "Gromada",
		.m_title = "Gromada",
		.m_appMetaId = nullptr,
		.m_weapRecordBytes = 0,
		.m_uiBaseWidth = 640,
		.m_uiBaseHeight = 480,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "gromada",
		.m_configName = "fw.ini",
		.m_resourceName = "fw.res",
		.m_engineVersion = 0,
		.m_objSchema = GAME_OBJ_LOCOLAND,
		.m_sfxSchema = GAME_SFX_AS1,
		.m_scriptDialect = GAME_SCRIPT_GROMADA,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_LOCOLAND,
		.m_runtimeEnabled = true,
		.m_nativeMapVersion = 3,
		.m_defaultMap = "maps\\levels\\01.map",
	};
	return revision;
}
