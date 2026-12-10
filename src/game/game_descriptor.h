
#pragma once

#include <span>
#include <string>

class INI_FILE;

enum GAME_ID {
	GAME_AS1 = 0,
	GAME_ZS1 = 1,
	GAME_THESEUS,
	GAME_CRAZY_LUNCH,
	GAME_LAST_HOPE,
	GAME_CHACKS_TEMPLE,
	GAME_LOCOLAND,
	GAME_GROMADA,
	GAME_KHON_HUNTER,
};

enum GAME_OBJ_SCHEMA {
	GAME_OBJ_AS1,
	GAME_OBJ_ZS1,
	GAME_OBJ_LOCOLAND,
	GAME_OBJ_KHON_HUNTER,
};
enum GAME_SFX_SCHEMA {
	GAME_SFX_AS1,
	GAME_SFX_THESEUS,
	GAME_SFX_ZS1,
	GAME_SFX_KHON_HUNTER,
};
enum GAME_SCRIPT_DIALECT {
	GAME_SCRIPT_AS1,
	GAME_SCRIPT_THESEUS,
	GAME_SCRIPT_CRAZY_LUNCH,
	GAME_SCRIPT_ZS1,
	GAME_SCRIPT_LOCOLAND,
	GAME_SCRIPT_GROMADA,
	GAME_SCRIPT_KHON_HUNTER
};
enum GAME_HUD_LAYOUT {
	GAME_HUD_AS1,
	GAME_HUD_ZS1,
	GAME_HUD_THESEUS
};
enum GAME_LAYER_RULES {
	GAME_LAYERS_AS1,
	GAME_LAYERS_ZS1,
	GAME_LAYERS_LOCOLAND
};
enum GAME_MENU_RULES {
	GAME_MENU_AS1,
	GAME_MENU_ZS1
};
enum class SpriteNameStorage {
	None,
	AllClasses
};

enum GAME_ENEMY_SEARCH_RULES {
	GAME_ENEMY_SEARCH_FLAGMAN,
	GAME_ENEMY_SEARCH_HASH
};

struct GAME_DESCRIPTOR {
	GAME_ID m_id;
	const char* m_className;
	const char* m_title;
	const char* m_appMetaId;
	int m_weapRecordBytes;
	int m_uiBaseWidth;
	int m_uiBaseHeight;
	int m_fixedFrameWidth;
	int m_fixedFrameHeight;
	const char* m_profileId;
	const char* m_configName;
	const char* m_resourceName;
	int m_engineVersion;
	GAME_OBJ_SCHEMA m_objSchema;
	GAME_SFX_SCHEMA m_sfxSchema;
	GAME_SCRIPT_DIALECT m_scriptDialect;
	GAME_HUD_LAYOUT m_hudLayout;
	GAME_LAYER_RULES m_layerRules;
	bool m_runtimeEnabled;

	int m_menuScriptWidth = 0;
	int m_menuScriptHeight = 0;
	GAME_MENU_RULES m_menuRules = GAME_MENU_AS1;

	int m_unitCountLayers = 0;

	bool m_gamebarNumbersAreWidths = true;
	const char* m_configAlias = nullptr;

	bool m_mapObjTrailingBytes = false;

	bool m_unitRecordsHaveShortList = false;
	bool m_lifetimeInWeapon = false;
	bool m_weaponHasKeyframes = true;
	bool m_rtsControls = false;
	int m_nativeMapVersion = 12;

	bool m_shortZeroSoftwareFrame = false;

	bool m_nativeScriptTextFiles = false;

	int m_vidIndexBytes = 4;
	bool m_requiresConstants = true;

	GAME_ENEMY_SEARCH_RULES m_enemySearchRules = GAME_ENEMY_SEARCH_FLAGMAN;

	bool m_nativeMoviePlayback = false;

	bool m_expandProfileReferences = false;

	int m_layerCount = 17;
	int m_walkLayerCount = 16;
	bool m_indexedSpriteQueries = false;
	SpriteNameStorage m_spriteNameStorage = SpriteNameStorage::None;
	bool m_suppressDestroyScriptsOnCleanup = false;
	bool m_randomSpeedRanges = false;
	bool m_extendedDeathAnimations = false;
	bool m_wearableArmor = false;
	int m_secondaryArmorExemptVid = -1;
	bool m_wanderWhenHit = true;
	int m_armyChangeCallbackVid = 104;
	bool m_repeatAnimationScript = false;

	const char* m_revisionId = nullptr;
	const char* m_cliAlias = nullptr;
	const char* m_defaultMap = "maps\\logo.map";
	int m_maximumMapVersion = 13;
	bool m_steamEdition = false;
	const GAME_DESCRIPTOR* m_defaultEdition = nullptr;
	const GAME_DESCRIPTOR* (*m_selectEdition)(const INI_FILE&) = nullptr;

	int ObjectParameterBytes() const
	{
		switch (m_objSchema) {
		case GAME_OBJ_AS1:
			return 688;
		case GAME_OBJ_ZS1:
			return 696;
		case GAME_OBJ_LOCOLAND:
			return 620;
		case GAME_OBJ_KHON_HUNTER:
			return 245;
		}
		return 0;
	}

	bool HasRuntimeLocalInitializers() const { return m_scriptDialect == GAME_SCRIPT_ZS1; }

	bool HasSfxVolume() const { return m_sfxSchema == GAME_SFX_ZS1; }

	unsigned int SfxLoopTimeoutMs() const { return m_sfxSchema == GAME_SFX_AS1 ? 100u : 200u; }

	bool SupportsVidExchangeQuery() const
	{
		return m_scriptDialect == GAME_SCRIPT_THESEUS || m_scriptDialect == GAME_SCRIPT_ZS1;
	}

	bool UsesLegacyEmptyReturnCondition() const
	{
		return m_scriptDialect == GAME_SCRIPT_THESEUS || m_scriptDialect == GAME_SCRIPT_ZS1 ||
			   m_scriptDialect == GAME_SCRIPT_AS1;
	}

	int StateBarAmmoTextOffsetY() const { return m_scriptDialect == GAME_SCRIPT_THESEUS ? 7 : 3; }

	int MinimumGamebarWidth() const { return m_hudLayout == GAME_HUD_THESEUS ? 800 : 0; }
};

extern const GAME_DESCRIPTOR* GameDesc;

bool Game_SetCliOverride(const char* p_name);
std::string Game_Choices();
const char* Game_RevisionId();
void Game_SetConfigOverride(const char* p_name);
const char* Game_ConfigName();
const char* Game_ResourceName();
const char* Game_StartMap();
std::span<const int> Game_RequiredVids();
std::string Game_FindMapScript(const char* p_mapName);

bool Game_Detect();
const char* Game_DetectionError();
bool Game_RuntimeAvailable();
