#include "game/revisions/engine_revisions.h"

#include "platform/ini.h"
#include "platform/paths.h"

#include <cstdio>

namespace
{
const GAME_DESCRIPTOR* SelectAlienShooterEdition(const INI_FILE& p_config);
}

const GAME_DESCRIPTOR& AlienShooterRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_AS1,
		.m_className = "AlienShooter",
		.m_title = "Alien Shooter",
		.m_appMetaId = "com.sigmateam.alienshooter",
		.m_weapRecordBytes = 612,
		.m_uiBaseWidth = 640,
		.m_uiBaseHeight = 480,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "as1",
		.m_configName = "AlienShooter.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 10,
		.m_objSchema = GAME_OBJ_AS1,
		.m_sfxSchema = GAME_SFX_AS1,
		.m_scriptDialect = GAME_SCRIPT_AS1,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_AS1,
		.m_runtimeEnabled = true,
		.m_revisionId = "as1",
		.m_selectEdition = SelectAlienShooterEdition,
	};
	return revision;
}

const GAME_DESCRIPTOR& LastHopeRevision()
{
	static const GAME_DESCRIPTOR revision{
		.m_id = GAME_LAST_HOPE,
		.m_className = "AlienShooterLastHope",
		.m_title = "Alien Shooter - Last Hope",
		.m_appMetaId = "com.sigmateam.alienshooterlasthope",
		.m_weapRecordBytes = 612,
		.m_uiBaseWidth = 640,
		.m_uiBaseHeight = 480,
		.m_fixedFrameWidth = 0,
		.m_fixedFrameHeight = 0,
		.m_profileId = "last-hope",
		.m_configName = "LastHope.cfg",
		.m_resourceName = "objects.res",
		.m_engineVersion = 10,
		.m_objSchema = GAME_OBJ_AS1,
		.m_sfxSchema = GAME_SFX_AS1,
		.m_scriptDialect = GAME_SCRIPT_AS1,
		.m_hudLayout = GAME_HUD_AS1,
		.m_layerRules = GAME_LAYERS_AS1,
		.m_runtimeEnabled = false,
	};
	return revision;
}

const GAME_DESCRIPTOR& AlienShooterGogRevision()
{
	static const GAME_DESCRIPTOR revision = [] {
		auto result = AlienShooterRevision();
		result.m_revisionId = "as1";
		result.m_defaultEdition = &AlienShooterRevision();
		result.m_selectEdition = nullptr;
		return result;
	}();
	return revision;
}

const GAME_DESCRIPTOR& AlienShooterSteamRevision()
{
	static const GAME_DESCRIPTOR revision = [] {
		auto result = AlienShooterRevision();
		result.m_revisionId = "as1-steam";
		result.m_defaultEdition = &AlienShooterRevision();
		result.m_steamEdition = true;
		result.m_selectEdition = nullptr;
		return result;
	}();
	return revision;
}

namespace
{
const GAME_DESCRIPTOR* SelectAlienShooterEdition(const INI_FILE& p_config)
{
	if (p_config.GetInt("common", "Steam", -1) != -1)
		return &AlienShooterSteamRevision();
	const std::string path = std::string(Platform_BasePath()) + "goggame-1207658898.info";
	FILE* marker = Platform_FOpen(path.c_str(), "rb");
	if (!marker)
		return nullptr;
	fclose(marker);
	return &AlienShooterGogRevision();
}
}
