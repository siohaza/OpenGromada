#include "game/revisions/engine_revisions.h"

const GAME_DESCRIPTOR& ZombieShooterRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_ZS1,
		.m_className = "ZombieShooter",
		.m_title = "Zombie Shooter",
		.m_appMetaId = "com.sigmateam.zombieshooter",
		.m_weapRecordBytes = 640,
		.m_uiBaseWidth = 1024,
		.m_uiBaseHeight = 768,
		.m_fixedFrameWidth = 1280,
		.m_fixedFrameHeight = 720,
		.m_profileId = "zs1",
		.m_configName = "ZombieShooter.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 15,
		.m_objSchema = GAME_OBJ_ZS1,
		.m_sfxSchema = GAME_SFX_ZS1,
		.m_scriptDialect = GAME_SCRIPT_ZS1,
		.m_hudLayout = GAME_HUD_ZS1,
		.m_layerRules = GAME_LAYERS_ZS1,
		.m_runtimeEnabled = true,
		.m_menuScriptWidth = 1024,
		.m_menuScriptHeight = 768,
		.m_menuRules = GAME_MENU_ZS1,
		.m_unitCountLayers = 20,
		.m_nativeMapVersion = 13,
		.m_layerCount = 21,
		.m_walkLayerCount = 20,
		.m_indexedSpriteQueries = true,
		.m_spriteNameStorage = SpriteNameStorage::AllClasses,
		.m_suppressDestroyScriptsOnCleanup = true,
		.m_randomSpeedRanges = true,
		.m_extendedDeathAnimations = true,
		.m_wearableArmor = true,
		.m_secondaryArmorExemptVid = 1987,
		.m_wanderWhenHit = false,
		.m_armyChangeCallbackVid = -1,
		.m_repeatAnimationScript = true,
	};
	return revision;
}
