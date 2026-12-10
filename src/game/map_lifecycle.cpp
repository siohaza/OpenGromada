#include "game/map.h"
#include "sprite/ex_sprite_data.h"

#include <string_view>
#include "audio/sound.h"
#include "game/const.h"
#include "game/constant.h"
#include "game/engine.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/player_arcade.h"
#include "game/player_game.h"
#include "game/settings.h"
#include "gfx/graph.h"
#include "gfx/texture.h"
#include "platform/cursor.h"
#include "platform/paths.h"
#include "platform/portable_config.h"
#include "platform/render.h"
#include "platform/timing.h"
#include "sprite/sprite.h"
#include "ui/mouse.h"
#include "util/myerror.h"
#include "util/profile.h"
#include "util/registry.h"
#include "video/vid.h"
#include "world/hash_map.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

static bool IsConfigArgument(const STRING& p_argument)
{
	const size_t length = strlen(p_argument.m_str);
	return length >= 4 && SDL_strcasecmp(p_argument.m_str + length - 4, ".cfg") == 0;
}

// STUB: ALIEN 0x408ff0
MAP::MAP(STRING& p_argv, SETTINGS* p_settings)
{
	m_logic.BindExternalDispatch([this](int command) { ExecFunc(command); });
	RealCurrentTime = Platform_Ticks();
	PrevRealCurrentTime = RealCurrentTime - 10;
	for (int i = 0; i < 256; ++i) {
		ANGLE::SinTable2[i] = (ANGLE::SinTable[i] * 4096.0f) * 0.00017262212f;
		ANGLE::CosTable2[i] = (ANGLE::CosTable[i] * 4096.0f) * 0.00017262212f;
	}

	m_flag = (p_settings->m_flag & 1) | 0x111080;
	m_groundz = 0;
	m_tempGroundz = 0;
	m_w = 640.0f;
	m_h = 480.0f;
	m_curArmy = 0;
	m_shiftX = 0.0f;
	m_weapon = 0;
	m_noWeapon = 0;
	m_noVid = 0;
	m_noTact = 0;
	m_shiftY = 1.0f;
	m_speed = 1.0f;
	m_unk0x30 = RealCurrentTime;
	m_fps = 0;
	m_fpsCnt = 0;
	m_shiftFlag = 1;
	memset(m_vids, 0, sizeof(m_vids));
	m_player[0] = 0;
	m_player[1] = 0;
	m_player[2] = 0;
	m_player[3] = 0;
	m_window = 0;
	m_quit = 0;
	m_terrainCamera = 0;
	m_menuFrameActive = 0;
	m_menuFrameSavedW = 0;
	m_menuFrameSavedH = 0;
	ResetGroundZ();

	::Error = new MYERROR(1);

	// Keep the profile identity stable if the executable is renamed.
	STRING className(GameDesc->m_className);
	MYERROR::Log(::Error, "GAME: %s data detected", GameDesc->m_className);

	STRING base(Platform_BasePath());
	PROFILE profile;
	if (*Game_ConfigName()) {
		STRING configPath =
			Platform_IsAbsolutePath(Game_ConfigName()) ? STRING(Game_ConfigName()) : base + Game_ConfigName();
		profile.Load(configPath);
	}

	Strings = new PROFILE;
	if (Strings) {
		Strings->Load(base + "Strings.ini");
	}

	m_title = profile.GetString(
		// STRING: ALIEN 0x4824b8
		STRING("common"),
		// STRING: ALIEN 0x4824c0
		STRING("Title"),
		STRING(GameDesc->m_title)
	);

	Registry = new REGISTRY;
	if (Registry) {
		Registry->m_path = profile.GetString(
			STRING("common"),
			// STRING: ALIEN 0x4824b0
			STRING("RegPath"),
			// STRING: ALIEN 0x48249c
			STRING("SOFTWARE\\Gromada\\") + className
		);
	}

	if (profile.GetInt(
			// STRING: ALIEN 0x48248c
			STRING("graph"),
			// STRING: ALIEN 0x482494
			STRING("VSync"),
			1
		)) {
		p_settings->m_flag |= 2;
	}
	if (profile.GetInt(
			// STRING: ALIEN 0x482470
			STRING("game"),
			// STRING: ALIEN 0x482478
			STRING("StartDialogIsFull"),
			0
		)) {
		p_settings->m_flag |= 4;
	}
	const int configVersion = PortableConfig_GetInt("meta", "ConfigVersion", 0);
	const bool importLegacyConfig = configVersion < PORTABLE_CONFIG_VERSION;
	STRING legacyDisplayPath = Registry->m_path;
	if (importLegacyConfig && !SDL_strcasecmp(Registry->m_path.m_str, "SOFTWARE\\Gromada\\AlienShooter")) {
		static const char* const oldPaths[] = {
			"SOFTWARE\\Gromada\\AlienShooter-portable",
			"SOFTWARE\\Gromada\\",
		};
		int newestPolicy = Registry_GetIntExact(legacyDisplayPath, STRING("DisplayPolicyVersion"), -1);
		for (const char* oldPath : oldPaths) {
			int policy = Registry_GetIntExact(STRING(oldPath), STRING("DisplayPolicyVersion"), -1);
			if (policy > newestPolicy) {
				legacyDisplayPath = oldPath;
				newestPolicy = policy;
			}
		}
	}
	auto displaySetting = [importLegacyConfig, &legacyDisplayPath](const char* p_name, int p_default) {
		int fallback =
			importLegacyConfig ? Registry_GetIntExact(legacyDisplayPath, STRING(p_name), p_default) : p_default;
		return PortableConfig_GetInt("display", p_name, fallback);
	};
	p_settings->m_device = displaySetting(
		// STRING: ALIEN 0x482468
		"Device",
		p_settings->m_device
	);
	p_settings->m_screenX = displaySetting(
		// STRING: ALIEN 0x482460
		"ScreenX",
		p_settings->m_screenX
	);
	p_settings->m_screenY = displaySetting(
		// STRING: ALIEN 0x482458
		"ScreenY",
		p_settings->m_screenY
	);
	p_settings->m_screenBpp = displaySetting(
		// STRING: ALIEN 0x482454
		"BPP",
		p_settings->m_screenBpp
	);
	p_settings->m_fullscreen = displaySetting(
		// STRING: ALIEN 0x482448
		"FullScreen",
		p_settings->m_fullscreen
	);
	p_settings->m_renderWidth = displaySetting("RenderWidth", p_settings->m_renderWidth);
	p_settings->m_nativeResolution = displaySetting("NativeResolution", p_settings->m_nativeResolution);
	p_settings->m_uiScale = displaySetting("UIScale", p_settings->m_uiScale);
	p_settings->m_desktopResolution = displaySetting("AutomaticResolution", p_settings->m_desktopResolution);
	p_settings->m_displayPolicyVersion = displaySetting("DisplayPolicyVersion", p_settings->m_displayPolicyVersion);
	if (displaySetting("VSync", (p_settings->m_flag & 2) != 0)) {
		p_settings->m_flag |= 2;
	}
	else {
		p_settings->m_flag &= ~2u;
	}
	int legacyWindowX =
		importLegacyConfig ? Registry_GetIntExact(legacyDisplayPath, STRING("WindowPositionX"), SDL_WINDOWPOS_UNDEFINED)
						   : SDL_WINDOWPOS_UNDEFINED;
	int legacyWindowY =
		importLegacyConfig ? Registry_GetIntExact(legacyDisplayPath, STRING("WindowPositionY"), SDL_WINDOWPOS_UNDEFINED)
						   : SDL_WINDOWPOS_UNDEFINED;
	int windowX = PortableConfig_GetInt("window", "PositionX", legacyWindowX);
	int windowY = PortableConfig_GetInt("window", "PositionY", legacyWindowY);
	if (importLegacyConfig) {
		// GRAPH::Init writes the schema marker even in fullscreen, so carry the
		// old window position into the same first flush before it becomes inert.
		PortableConfig_SetInt("window", "PositionX", windowX);
		PortableConfig_SetInt("window", "PositionY", windowY);
	}
	Settings_MigrateLegacyDisplay(p_settings);
	Settings_ApplyCommandLine(p_settings);
	strcpy(p_settings->m_appName, m_title);

	GRAPH* graph = new GRAPH(p_settings);
	Graph = graph;

	Map = this;
	if (Graph->Init()) {
		return;
	}
	m_window = graph->m_window;

	if (SDL_GetWindowFlags((SDL_Window*) m_window) & SDL_WINDOW_INPUT_FOCUS) {
		m_flag |= 8;
	}

	Platform_SetCursor(0);

	if (!(graph->m_flags & 0x80)) {
		Platform_RenderRestoreWindowPosition(windowX, windowY);
	}
	SDL_SetWindowTitle((SDL_Window*) m_window, m_title);

	int fontSizeY = profile.GetInt(
		STRING("graph"),
		// STRING: ALIEN 0x4823e4
		STRING("FontSizeY"),
		8
	);
	int fontSizeX = profile.GetInt(
		STRING("graph"),
		// STRING: ALIEN 0x4823d8
		STRING("FontSizeX"),
		0
	);
	graph->CreateDebugFont(
		profile.GetString(
			STRING("graph"),
			// STRING: ALIEN 0x4823c8
			STRING("Font"),
			// STRING: ALIEN 0x4823d0
			STRING("Arial")
		),
		fontSizeX,
		fontSizeY
	);

	RESOURCE resource;
	m_resName = Game_ResourceName();
	if (resource.OpenForRead(m_resName, 0x41544144 /* 'DATA' */)) {
		if (::Error) {
			MYERROR::Error(::Error, "MAP", 7, "resource file", 0);
		}
		return;
	}

	Sound = new SOUND(
		&resource,
		Registry->GetInt(
			// STRING: ALIEN 0x47f714
			STRING("SoundHighQuality"),
			0
		)
	);
	if (!resource.Good()) {
		return;
	}

	Const = new CONSTANT(&resource);
	if (!resource.Good()) {
		return;
	}
	Const->m_debugMode = profile.GetInt(
		STRING("game"),
		// STRING: ALIEN 0x482394
		STRING("DebugMode"),
		0
	);
	m_flag = (m_flag & 0xfffdffff) | ((profile.GetInt(
										   STRING("game"),
										   // STRING: ALIEN 0x48238c
										   STRING("DrawFPS"),
										   0
									   ) &
									   1)
									  << 17);
	m_flag = (m_flag & 0xfffbffff) | ((profile.GetInt(
										   STRING("game"),
										   // STRING: ALIEN 0x482378
										   STRING("DrawPresentation"),
										   1
									   ) &
									   1)
									  << 18);

	LoadVid(&resource, Game_RequiredVids());
	if (!resource.Good() || !EmptyVid) {
		return;
	}

	EmptyVid->m_exData = (VID_EXDATA*) m_weapon;
	Hash = new HASH_MAP(m_w, m_h, m_vids, m_noVid);
	resource.Close();

	Mouse = new MOUSE(EmptyVid, graph->GetWidth() * 0.5f, graph->GetHeight() * 0.5f, 0.0f, ANGLE((unsigned char) 0), 0);
	Mouse->Enable();

	auto controlKey = [](const char* p_name, const char* p_default) {
		const char* value = PortableConfig_GetString("control", p_name);
		return INPUT_AS::GetKeyByName(STRING(value && *value ? value : p_default));
	};
	g_keyScrollLeft = controlKey("Left", "A");
	g_keyScrollRight = controlKey("Right", "D");
	g_keyScrollUp = controlKey("Up", "W");
	g_keyScrollDown = controlKey("Down", "S");
	g_relativeControl = PortableConfig_GetInt("control", "Relative", 0);
	INPUT_AS::firstKey1 = controlKey("First", "LBUTTON");
	INPUT_AS::secondKey1 = controlKey("Second", "RBUTTON");
	INPUT_AS::prevKey1 = controlKey("Prev", "Q");
	INPUT_AS::nextKey1 = controlKey("Next", "E");

	if (GameDesc->m_rtsControls) {

		m_player[0] = new PLAYER_GAME(1, 0);
		m_player[2] = new PLAYER_GAME(0, 2);
		m_player[1] = new PLAYER_GAME(2, 1);
		m_player[3] = new PLAYER_GAME(0, 3);
	}
	else {
		m_player[0] = new PLAYER_ARCADE(1, 0);
		m_player[2] = new PLAYER_ARCADE(0, 2);
		m_player[1] = new PLAYER_ARCADE(2, 1);
		m_player[3] = new PLAYER_ARCADE(0, 3);
	}

	m_shiftX2 = m_w;
	m_shiftX1 = 0.0f;
	m_shiftY1 = 0.0f;
	m_shiftY2 = m_h;

	if (!strcmp(p_argv, empty_str) || IsConfigArgument(p_argv)) {
		m_scriptName = Game_StartMap();
	}
	else {
		m_scriptName = p_argv;
	}
	m_flag |= 4;
}

// FUNCTION: ALIEN 0x40b4b0
void MAP::DeletePointerToSprite(SPRITE* p_sprite)
{
	for (int i = 0; i < 4; ++i) {
		m_player[i]->DeletePointerToSprite(p_sprite);
	}
	m_logic.DeletePointerToObject(p_sprite);
	m_groups.DeletePointerToSprite(p_sprite);

	if (p_sprite->m_noRef > 1) {
		if (Hash->m_list.m_n) {
			SPRITE* sprite = (SPRITE*) Hash->m_list.m_data[Hash->m_list.m_n - 1];
			for (int idx = Hash->m_list.m_n - 1; sprite; sprite = (SPRITE*) Hash->m_list.m_data[idx]) {
				sprite->DeletePointerToSprite(p_sprite);
				if (idx > Hash->m_list.m_n) {
					idx = Hash->m_list.m_n;
				}
				if (--idx < 0) {
					break;
				}
			}
		}
	}

	for (int layer = 0; layer < MAP::LayerCount(); ++layer) {
		if (p_sprite->m_noRef > 1) {
			int idx;
			SPRITE* sprite = FirstSprite(layer, &idx);
			while (sprite) {
				sprite->DeletePointerToSprite(p_sprite);
				sprite = 0;
				for (--idx; idx >= 0; --idx) {
					if (m_layers[layer].m_data[idx]) {
						sprite = m_layers[layer].m_data[idx];
						break;
					}
				}
			}
		}
	}
}

void MAP::DeleteLayerSprites()
{
	ENGINE::globaldeleting = 1;
	for (int layer = 0; layer < MAP::LayerCount(); ++layer) {
		int index;
		SPRITE* sprite = FirstSprite(layer, &index);
		while (sprite) {
			sprite->ScalarDeletingDestructor(1);
			sprite = nullptr;
			for (--index; index >= 0; --index) {
				if (m_layers[layer].m_data[index]) {
					sprite = m_layers[layer].m_data[index];
					break;
				}
			}
		}
	}
	ENGINE::globaldeleting = 0;
}

// FUNCTION: ALIEN 0x40c570
void MAP::Release()
{

	if (Graph && GameDesc->m_nativeMoviePlayback)
		Graph->StopMovie();
	ClearTerrainCamera();
	m_menu.ClearScriptCanvas();
	m_gameplayMap = false;
	for (int i = 0; i < m_noVid; ++i) {
		if (VidExists(i) && m_vids[i]->GetEntitiesNumberTotal() != 0) {
			MYERROR::Log(
				::Error,
				// STRING: ALIEN 0x4825f0
				"NoVid[%3i]=%i %i %i %i %s Layer=%i %s",
				i,
				m_vids[i]->m_entitiesNumber[0],
				m_vids[i]->m_entitiesNumber[1],
				m_vids[i]->m_entitiesNumber[2],
				m_vids[i]->m_entitiesNumber[3],
				m_vids[i]->m_name,
				m_vids[i]->m_layer,
				m_vids[i]->m_fname
			);
		}
	}
	m_relation.Release();
	m_speed = 1.0f;
	m_fps = 0;
	m_fpsCnt = 0;
	((GRAPH*) Graph)->SetWind(25, ANGLE(200));
	((GRAPH*) Graph)->SetEnvironment(-1);
	if (m_flag & 0x200) {
		Mouse->Enable();
		m_resource.Close();
	}
	if (m_flag & 0x100) {
		int end = -1;
		m_resource.Write(&end, 4);
		m_resource.PostAppend();
		m_resource.Close();
	}
	m_flag &= 0xfffffcff;
	m_shiftFlag = 1;
	MYERROR::Log(
		::Error,
		// STRING: ALIEN 0x4825e0
		"Player release"
	);
	for (int p = 0; p < 4; ++p) {
		if (m_player[p]) {
			m_player[p]->Release();
		}
	}
	MYERROR::Log(
		::Error,
		// STRING: ALIEN 0x4825d0
		"Sprite release"
	);
	DeleteLayerSprites();
	for (int layer = 0; layer < MAP::LayerCount(); ++layer) {
		int idx;
		if (FirstSprite(layer, &idx)) {
			SPRITE* sprite = FirstSprite(layer, &idx);
			MYERROR::Error(
				::Error,
				"SPRITE %i",
				10,
				// STRING: ALIEN 0x4825b4
				"Sprite exist after delete",
				idx,
				sprite->m_vid ? sprite->m_vid->m_idx : -1
			);
		}
	}
	if (m_groups.First() && ::Error) {
		MYERROR::Error(
			::Error,
			"MAP",
			10,
			// STRING: ALIEN 0x482580
			"Incorrect delete groups in DeleteAll()",
			0
		);
	}
	MYERROR::Log(
		::Error,
		// STRING: ALIEN 0x482570
		"Menu   release"
	);
	if (m_menu.m_n) {
		SPRITE* first = (SPRITE*) m_menu.m_data[0];
		MYERROR::Error(
			::Error,
			"SPRITE %i",
			10,
			// STRING: ALIEN 0x482550
			"Menu sprite exist after delete",
			0,
			first->m_vid ? first->m_vid->m_idx : -1
		);
		m_menu.DeleteAll();
	}
	unsigned int fps = CurrentTime - m_unk0x30 ? 1000 * m_noTact / (CurrentTime - m_unk0x30) : 0;
	MYERROR::Log(
		::Error,
		// STRING: ALIEN 0x482540
		"Average fps=%i",
		fps
	);
	MYERROR::Log(
		::Error,
		// STRING: ALIEN 0x482530
		"Script release"
	);
	m_logic.Release();
	m_noTact = 0;
	DeleteExtraVid();
	for (int v = 0; v < m_noVid; ++v) {
		if (m_vids[v]) {
			m_vids[v]->ResetSprites();
		}
	}
	for (unsigned int e = 0; e < 64; ++e) {
		EvFunctionNumber[e] = e + 1000000;
	}
}
