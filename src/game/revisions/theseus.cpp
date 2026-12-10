#include "game/revisions/engine_revisions.h"

const GAME_DESCRIPTOR& TheseusRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_THESEUS,
		.m_className = "Theseus",
		.m_title = "Theseus - Return of the Hero",
		.m_appMetaId = "com.sigmateam.theseus",
		.m_weapRecordBytes = 612,
		.m_uiBaseWidth = 640,
		.m_uiBaseHeight = 480,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "theseus",
		.m_configName = "Theseus.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 11,
		.m_objSchema = GAME_OBJ_AS1,
		.m_sfxSchema = GAME_SFX_THESEUS,
		.m_scriptDialect = GAME_SCRIPT_THESEUS,
		.m_hudLayout = GAME_HUD_THESEUS,
		.m_layerRules = GAME_LAYERS_AS1,
		.m_runtimeEnabled = true,
		.m_menuScriptWidth = 0,
		.m_menuScriptHeight = 0,
		.m_menuRules = GAME_MENU_AS1,
		.m_unitCountLayers = 17,
	};
	return revision;
}
