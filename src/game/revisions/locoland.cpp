#include "game/revisions/engine_revisions.h"
#include "platform/ini.h"

#include <cstring>

const GAME_DESCRIPTOR& LocolandRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_LOCOLAND,
		.m_className = "Locoland",
		.m_title = "Locoland / Steamland",
		.m_appMetaId = "com.sigmateam.locoland",
		.m_weapRecordBytes = 68,
		.m_uiBaseWidth = 640,
		.m_uiBaseHeight = 480,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "locoland",
		.m_configName = "Locoland.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 0,
		.m_objSchema = GAME_OBJ_LOCOLAND,
		.m_sfxSchema = GAME_SFX_AS1,
		.m_scriptDialect = GAME_SCRIPT_LOCOLAND,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_LOCOLAND,
		.m_runtimeEnabled = true,
		.m_menuScriptWidth = 0,
		.m_menuScriptHeight = 0,
		.m_menuRules = GAME_MENU_AS1,
		.m_unitCountLayers = 0,
		.m_gamebarNumbersAreWidths = true,
		.m_configAlias = "steam.cfg",
		.m_mapObjTrailingBytes = true,
		.m_unitRecordsHaveShortList = true,
		.m_lifetimeInWeapon = true,
		.m_weaponHasKeyframes = false,
		.m_rtsControls = true,
		.m_nativeMapVersion = 10,
		.m_shortZeroSoftwareFrame = true,
		.m_nativeScriptTextFiles = true,
		.m_enemySearchRules = GAME_ENEMY_SEARCH_HASH,
		.m_nativeMoviePlayback = true,
		.m_expandProfileReferences = true,
		.m_cliAlias = "steamland",
	};
	return revision;
}
