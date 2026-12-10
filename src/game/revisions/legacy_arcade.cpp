#include "game/revisions/engine_revisions.h"

const GAME_DESCRIPTOR& CrazyLunchRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_CRAZY_LUNCH,
		.m_className = "CrazyLunch",
		.m_title = "Crazy Lunch",
		.m_appMetaId = "com.sigmateam.crazylunch",
		.m_weapRecordBytes = 632,
		.m_uiBaseWidth = 800,
		.m_uiBaseHeight = 600,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "crazy-lunch",
		.m_configName = "CrazyLunch.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 12,
		.m_objSchema = GAME_OBJ_AS1,
		.m_sfxSchema = GAME_SFX_AS1,
		.m_scriptDialect = GAME_SCRIPT_CRAZY_LUNCH,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_AS1,
		.m_runtimeEnabled = true,
		.m_menuScriptWidth = 0,
		.m_menuScriptHeight = 0,
		.m_menuRules = GAME_MENU_AS1,
		.m_unitCountLayers = 0,
		.m_gamebarNumbersAreWidths = false,
	};
	return revision;
}

const GAME_DESCRIPTOR& ChaksTempleRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_CHACKS_TEMPLE,
		.m_className = "ChacksTemple",
		.m_title = "Chak's Temple",
		.m_appMetaId = "com.sigmateam.chackstemple",
		.m_weapRecordBytes = 612,
		.m_uiBaseWidth = 1024,
		.m_uiBaseHeight = 768,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "chacks-temple",
		.m_configName = "ChakTemple.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 0,
		.m_objSchema = GAME_OBJ_AS1,
		.m_sfxSchema = GAME_SFX_ZS1,
		.m_scriptDialect = GAME_SCRIPT_AS1,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_AS1,
		.m_runtimeEnabled = false,
		.m_menuScriptWidth = 0,
		.m_menuScriptHeight = 0,
		.m_menuRules = GAME_MENU_AS1,
		.m_unitCountLayers = 0,
		.m_gamebarNumbersAreWidths = true,
		.m_configAlias = "ChacksTemple.cfg",
	};
	return revision;
}
