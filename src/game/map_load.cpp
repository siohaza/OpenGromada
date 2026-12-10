#include "game/map.h"
#include "game/const.h"
#include "game/engine.h"
#include "game/game_descriptor.h"
#include "game/gametime.h"
#include "game/map_format.h"
#include "gfx/graph.h"
#include "gfx/texture.h"
#include "platform/paths.h"
#include "platform/render.h"
#include "platform/timing.h"
#include "sprite/sprite.h"
#include "ui/mouse.h"
#include "util/game_random.h"
#include "util/myerror.h"
#include "video/vid.h"
#include "world/hash_map.h"

#include <SDL3/SDL.h>
#include <cmath>
#include <vector>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// GLOBAL: ALIEN 0x48208c
static const char* EventFunctionName[] = {

	"main",
	// STRING: ALIEN 0x4822d0
	"TrainNotAmmo",
	// STRING: ALIEN 0x4822c0
	"TrainNotPower",
	// STRING: ALIEN 0x4822b4
	"TrainDamage",
	// STRING: ALIEN 0x4822a4
	"TrainCreated",
	// STRING: ALIEN 0x482298
	"TrainSplit",
	// STRING: ALIEN 0x482288
	"TrainDestroy",
	// STRING: ALIEN 0x482274
	"TrainDestroyPower",
	// STRING: ALIEN 0x482268
	"TrainArrive",
	// STRING: ALIEN 0x482254
	"???TrainNotArrive",
	// STRING: ALIEN 0x482244
	"TrainAttacked",
	// STRING: ALIEN 0x482238
	"DepoDestroy",
	// STRING: ALIEN 0x48222c
	"DepoBirth",
	// STRING: ALIEN 0x48221c
	"DepoAttacked",
	// STRING: ALIEN 0x482210
	"DepoFree",
	// STRING: ALIEN 0x482200
	"BuildingCapture",
	// STRING: ALIEN 0x4821f0
	"MasterDestroy",
	// STRING: ALIEN 0x4821ec
	"???",
	// STRING: ALIEN 0x4821d4
	"???SuperWeaponWounded",
	// STRING: ALIEN 0x4821c8
	"MineBlast",
	// STRING: ALIEN 0x4821bc
	"MineRemove",
	// STRING: ALIEN 0x4821b0
	"EnemyLinked",
	// STRING: ALIEN 0x4821a4
	"TrainClash",
	// STRING: ALIEN 0x482198
	"UnitCreated",
	// STRING: ALIEN 0x48218c
	"UnitDestroy",
	empty_str
};

static bool IsGameplayMapName(const STRING& p_name, float p_width, float p_height)
{
	const char* leaf = p_name.m_str;
	for (const char* p = p_name.m_str; *p; ++p) {
		if (*p == '/' || *p == '\\') {
			leaf = p + 1;
		}
	}
	if (GameDesc->m_rtsControls) {

		return (leaf[0] == 'l' || leaf[0] == 'L') && leaf[1] >= '0' && leaf[1] <= '2' && leaf[2] >= '0' &&
			   leaf[2] <= '9' && (leaf[3] == 0 || SDL_strcasecmp(leaf + 3, ".map") == 0) &&
			   (leaf[1] != '0' || leaf[2] != '0') && (leaf[1] != '2' || leaf[2] == '0');
	}
	if (SDL_strncasecmp(leaf, "Level_", 6) != 0) {
		return SDL_strncasecmp(leaf, "survive_", 8) == 0;
	}
	const bool level06 = SDL_strcasecmp(leaf, "Level_06") == 0 || SDL_strcasecmp(leaf, "Level_06.map") == 0;
	if ((p_width > 640.0f || p_height > 480.0f) || !level06) {
		return true;
	}

	const char* parent = p_name.m_str;
	const char* separator = leaf > p_name.m_str ? leaf - 1 : leaf;
	for (const char* p = p_name.m_str; p < separator; ++p) {
		if (*p == '/' || *p == '\\') {
			parent = p + 1;
		}
	}
	const size_t parentLength = (size_t) (separator - parent);
	return !(
		(parentLength == 5 && SDL_strncasecmp(parent, "ADDON", 5) == 0) ||
		(parentLength == 6 && SDL_strncasecmp(parent, "ADDON2", 6) == 0)
	);
}

static void RefreshPointerAfterFrameResize(MAP* p_map)
{
	float x = 0.0f;
	float y = 0.0f;
	SDL_GetMouseState(&x, &y);
	Platform_RenderWindowToFrame(&x, &y);
	SDL_Event event = {};
	event.type = SDL_EVENT_MOUSE_MOTION;
	event.motion.x = x;
	event.motion.y = y;
	p_map->m_input.ProcessEvent(event);
}

static bool ValidateMapHashStorage(RESOURCE& resource, const MAP_HEADER& header, VID** vids, int count)
{
	float maxHeight = 0;
	for (int i = 0; i < count; ++i) {
		const VID* vid = vids[i];
		if (!vid || !(vid->m_flag & 0x40))
			continue;
		if (!std::isfinite(vid->m_footprintWidth) || !std::isfinite(vid->m_footprintHeight) ||
			vid->m_footprintWidth < 0 || vid->m_footprintHeight < 0 || vid->m_footprintWidth > 65536 ||
			vid->m_footprintHeight > 65536) {
			return resource.Fail("MAP hash footprint exceeds supported bounds");
		}
		maxHeight = std::fmax(maxHeight, vid->m_footprintHeight);
	}

	unsigned cellHeight = 1;
	while (cellHeight < maxHeight * 0.5f)
		cellHeight *= 2;
	unsigned columns = 1;
	while (columns < (header.width - 1) / cellHeight + 1)
		columns *= 2;
	const unsigned rows = (unsigned) ((header.height - 1) / cellHeight + 3);
	return uint64_t(columns) * rows <= 8388608 || resource.Fail("MAP spatial hash is too large");
}

// STUB: ALIEN 0x40c960
int MAP::Load(STRING p_name)
{
	RESOURCE res;
	struct LoadFailure {
		RESOURCE& resource;
		LOGIC& logic;
		~LoadFailure()
		{
			if (!resource.Good())
				logic.RuntimeError("MAP load failed; see resource diagnostic");
		}
	} failure{res, m_logic};
	auto section = [&](int type) {
		if (!res.GoBegin(type))
			return true;
		res.Fail("missing required MAP section");
		return false;
	};
	m_flag |= 0x20;
	if (!strcmp(p_name, empty_str)) {
		return 0;
	}

	if (m_w != 0.0f || m_h != 0.0f) {
		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x482848
					"Release previous map"
				);
		}
		Release();
	}

	if (!m_resource.m_file && !m_resource.OpenForRead(p_name, 0x4f4d4544 /* 'DEMO' */)) {
		p_name.Read_res(&m_resource);
		m_flag |= 0x200;
	}

	if (res.OpenForRead(p_name, 0x2050414d /* 'MAP ' */)) {
		res.Fail("cannot open MAP container");
		MYERROR::Window(
			::Error,
			// STRING: ALIEN 0x482820 (approx; the invalid-map message)
			"!!!ERROR!!!LOAD: Invalid map file %s",
			p_name.m_str
		);
		return 0;
	}

	Mouse->Disable();
	m_prevMap = m_mapName;
	m_mapName = p_name;
	unsigned int seed;
	if (m_flag & 0x200) {
		if (m_resource.ReadWords(&seed, 4)) {
			res.Fail("truncated MAP replay seed");
			return 0;
		}
	}
	else {
		seed = Platform_Ticks();
	}
	GameSrand(seed);

	if (GameDesc->m_scriptDialect == GAME_SCRIPT_GROMADA) {
		m_logic.SetGromadaDialect(true);
	}

	if (Const->m_debugMode) {
		((GRAPH*) Graph)
			->DrawDebugText(
				// STRING: ALIEN 0x482810
				"Load extra vid"
			);
	}
	LoadVid(&res);
	if (!res.Good())
		return 0;

	int buf = 0;
	bool loaded = false;
	MAP_HEADER header;
	if (res.GoBegin(0x48505247 /* 'GRPH' */)) {
		if (!res.Good())
			return 0;

		if (!section(0x44414548 /* 'HEAD' */)) {
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 11, "HEAD", 0);
			}
			return 0;
		}
		if (!header.Read(res, true) || !ValidateMapHashStorage(res, header, m_vids, m_noVid))
			return 0;
		if (!((GRAPH*) Graph)->OldLoadParameters(&res) || !res.Good())
			return 0;
		m_w = header.width;
		m_h = header.height;
		m_shiftX = header.shiftX;
		m_shiftY = header.shiftY;
		CurrentTime = header.time;
		m_unk0x30 = CurrentTime;
		PrevCurrentTime = CurrentTime;
		buf = header.version;
		if (Hash) {
			Hash->~HASH_MAP();
			operator delete(Hash);
		}
		Hash = new HASH_MAP(m_w, m_h, m_vids, m_noVid);
		m_shiftX2 = m_w;
		m_shiftX1 = 0.0f;
		m_shiftY2 = m_h;
		m_shiftY1 = 0.0f;
		m_menuFrameActive = 0;
		m_gameplayMap = IsGameplayMapName(p_name, m_w, m_h);
		int frameChanged = ((GRAPH_CORE*) Graph)->ConfigureFrameForMap(m_w, m_h, m_gameplayMap);
		for (int player = 0; player < 4; ++player) {
			if (m_player[player]) {
				m_player[player]->RefreshUILayout();
			}
		}
		if (frameChanged > 0) {
			SetShiftCoor(Graph->m_width * 0.5f + m_shiftX, Graph->m_height * 0.5f + m_shiftY, 0);
			RefreshPointerAfterFrameResize(this);
		}
		ResetGroundZ();
		if (!res.GoBegin(0x44495247 /* 'GRID' */)) {
			if (m_groundz) {
				operator delete(m_groundz);
			}
			m_groundz = 0;
			int loaded = res.SubLoad((void**) &m_groundz, 0);
			int expected = 2 * ((int) (m_w + 7.0f) / 8) * ((int) (m_h + 7.0f) / 8);
			if (loaded != expected) {
				if (::Error) {
					MYERROR::Error(
						::Error,
						"MAP",
						4,
						// STRING: ALIEN 0x482800
						"grid",
						loaded
					);
				}
				ResetGroundZ();
			}
		}
		if (!res.Good())
			return 0;
		if (section(0x20525053 /* 'SPR ' */)) {
			while (res.Good() && OldLoadSprite(&res) != (SPRITE*) -1)
				;
			if (!res.Good())
				return 0;
			RailMap.CreateAdditionalDots();
			if (section(0x44525053 /* 'SPRD' */)) {
				for (SPRITE* s2 = ReadPointer(&res); res.Good() && s2 != (SPRITE*) -1; s2 = ReadPointer(&res)) {
					if (s2) {
						s2->Action(200, (decomp_intptr) &res, buf, 0);
					}
					if (!res.Good())
						return 0;
					if (res.GoNextSub(0x44525053 /* 'SPRD' */)) {
						res.Fail("missing SPRD terminator");
						return 0;
					}
				}
				loaded = true;
			}
			else if (::Error) {
				MYERROR::Error(
					::Error,
					"MAP",
					11,
					// STRING: ALIEN 0x4826f4
					"SPRD",
					0
				);
			}
		}
		else if (::Error) {
			MYERROR::Error(
				::Error,
				"MAP",
				11,
				// STRING: ALIEN 0x48277c
				"SPR ",
				0
			);
		}
	}
	else {

		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x4827e8
					"Load graph parameters"
				);
		}
		if (((GRAPH*) Graph)->LoadParameters(&res) || !res.Good())
			return 0;
		if (!section(0x44414548 /* 'HEAD' */)) {
			if (::Error) {
				MYERROR::Error(
					::Error,
					"MAP",
					11,
					// STRING: ALIEN 0x482808
					"HEAD",
					0
				);
			}
			return 0;
		}
		const int maximumVersion = GameDesc->m_maximumMapVersion;
		if (!header.Read(res, false, maximumVersion) || !ValidateMapHashStorage(res, header, m_vids, m_noVid))
			return 0;
		m_w = header.width;
		m_h = header.height;
		m_shiftX = header.shiftX;
		m_shiftY = header.shiftY;
		CurrentTime = header.time;
		buf = header.version;
		PrevCurrentTime = 1;
		CurrentTime = 10;
		if (!(m_flag & 0x200) && m_resource.m_file) {
			m_flag |= 0x100;
			m_resource.PreAppend(0x4f4d4544 /* 'DEMO' */, 0);
			m_resource.Write(p_name.m_str, strlen(p_name.m_str) + 1);
			m_resource.Write(&seed, 4);
			m_resource.Write(&CurrentTime, 4);
		}
		if (m_flag & 0x200) {
			if (m_resource.ReadWords(&CurrentTime, 4)) {
				res.Fail("truncated MAP replay clock");
				return 0;
			}
		}
		m_unk0x30 = CurrentTime;
		MYERROR::Log(
			::Error,
			// STRING: ALIEN 0x4827a8
			"CurrentTime   =%-15u   sizeof(SPRITE)=%-8i Map version   =%i",
			CurrentTime,
			112,
			buf
		);

		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x482790
					"Create new hash table"
				);
		}
		if (Hash) {
			Hash->~HASH_MAP();
			operator delete(Hash);
		}
		Hash = new HASH_MAP(m_w, m_h, m_vids, m_noVid);
		m_shiftX1 = 0.0f;
		m_shiftX2 = m_w;
		m_shiftY1 = 0.0f;
		m_shiftY2 = m_h;
		m_menuFrameActive = 0;
		m_gameplayMap = IsGameplayMapName(p_name, m_w, m_h);
		int frameChanged = ((GRAPH_CORE*) Graph)->ConfigureFrameForMap(m_w, m_h, m_gameplayMap);
		for (int player = 0; player < 4; ++player) {
			if (m_player[player]) {
				m_player[player]->RefreshUILayout();
			}
		}
		SetShiftCoor(Graph->m_width * 0.5f + m_shiftX, Graph->m_height * 0.5f + m_shiftY, 0);
		if (frameChanged > 0) {
			RefreshPointerAfterFrameResize(this);
		}

		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x482784
					"Load gridZ"
				);
		}
		ResetGroundZ();
		if (!res.GoBegin(0x44495247 /* 'GRID' */)) {
			if (m_groundz) {
				operator delete(m_groundz);
			}
			m_groundz = 0;
			int loaded = res.SubLoad((void**) &m_groundz, 0);
			if (loaded != 2 * m_groundW * m_groundH) {
				if (::Error) {
					MYERROR::Error(::Error, "MAP", 4, "grid", loaded);
				}
				ResetGroundZ();
			}
		}

		if (!res.Good())
			return 0;
		if (!section(0x20525053 /* 'SPR ' */)) {
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 11, "SPR ", 0);
			}
			return 0;
		}
		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x482764
					"Load hardware terrain"
				);
		}
		int loadedLayer = 0;
		SPRITE* s2 = LoadSprite(&res, buf);
		while (res.Good() && s2 != (SPRITE*) -1) {
			if (s2 && Const->m_debugMode && loadedLayer != s2->m_vid->m_layer) {
				loadedLayer = s2->m_vid->m_layer;
				if (!loadedLayer) {
					((GRAPH*) Graph)->DrawDebugText("Load hardware terrain");
				}
				else if (loadedLayer == 1) {
					((GRAPH*) Graph)
						->DrawDebugText(
							// STRING: ALIEN 0x482748
							"Build sprites in terrain"
						);
				}
				else if (loadedLayer == 2) {
					((GRAPH*) Graph)
						->DrawDebugText(
							// STRING: ALIEN 0x482724
							"Build sprites with alpha in terrain"
						);
				}
				else {
					((GRAPH*) Graph)
						->DrawDebugText(
							// STRING: ALIEN 0x482714
							"Load sprites"
						);
				}
			}
			((GRAPH*) Graph)->DrawLoadBar(m_vids[0]);
			s2 = LoadSprite(&res, buf);
		}
		if (!res.Good() || (buf > MAX_LEGACY_MAP_VERSION && !res.RequireEnd()))
			return 0;
		RailMap.CreateAdditionalDots();

		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x4826fc
					"Load data for sprite"
				);
		}
		if (!section(0x44525053 /* 'SPRD' */)) {
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 11, "SPRD", 0);
			}
			return 0;
		}
		for (SPRITE* sd = ReadPointer(&res); res.Good() && sd != (SPRITE*) -1; sd = ReadPointer(&res)) {
			((GRAPH*) Graph)->DrawLoadBar(m_vids[0]);
			if (sd) {
				sd->Action(81, (decomp_intptr) &res, buf, 0);
			}
			if (!res.Good())
				return 0;
			if (res.GoNextSub(0x44525053 /* 'SPRD' */)) {
				res.Fail("missing SPRD terminator");
				return 0;
			}
		}
		if (!res.Good())
			return 0;
		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x4826e0
					"Load players info"
				);
		}
		if (!section(0x59414c50 /* 'PLAY' */)) {
			if (::Error) {
				MYERROR::Error(
					::Error,
					"MAP",
					11,
					// STRING: ALIEN 0x4826d8
					"PLAY",
					0
				);
			}
			return 0;
		}
		if (!LoadPlayerReferences(res))
			return 0;

		if (Const->m_debugMode) {
			((GRAPH*) Graph)
				->DrawDebugText(
					// STRING: ALIEN 0x4826c4
					"Load groups info"
				);
		}
		if (!section(0x554f5247 /* 'GROU' */)) {
			if (::Error) {
				MYERROR::Error(
					::Error,
					"MAP",
					11,
					// STRING: ALIEN 0x4826bc
					"GROU",
					0
				);
			}
			return 0;
		}
		m_groups.Load(&res);
		loaded = true;
	}

	if (!res.Good() || !loaded) {
		return 0;
	}

	FinalizeTerrainCamera(IsGameplayMapName(p_name, m_w, m_h) ? 1 : 0);
	m_flag &= ~0x20;
	res.Close();
	m_relation.Release();
	MYERROR::Log(::Error, "Vid    release %i %i", TextureMemoryInUse, VID::MemoryInUse);

	if (Const->m_debugMode) {
		((GRAPH*) Graph)
			->DrawDebugText(
				// STRING: ALIEN 0x4826a8
				"Load script file"
			);
	}

	const std::string script = Game_FindMapScript(p_name.m_str);
	if (!script.empty()) {
		m_logic.Load(STRING(script.c_str()));
	}
	else {
		STRING base;
		p_name.BeforeLast((char**) &base, ".");
		m_logic.Load(base + ".lgc");
	}

	if (Const->m_debugMode) {
		((GRAPH*) Graph)
			->DrawDebugText(
				// STRING: ALIEN 0x482674
				"Connect script function with VID"
			);
	}
	for (int function = 0; function < m_logic.m_variables.m_n; ++function) {
		NAMED_LIST_STRUCT_LOGICVAR& entry = m_logic.m_variables.m_data[function];
		if (entry.m_var.m_flag != 3) {
			continue;
		}
		STRING name(entry.m_name.m_str);
		for (int event = 0; *EventFunctionName[event]; ++event) {
			if (!strcmp(name.m_str, EventFunctionName[event])) {
				EvFunctionNumber[event] = function;
			}
		}
		const char* text = name.m_str;
		if (text[0] != 'F' || !isdigit(text[1]) || !isdigit(text[2]) || !isdigit(text[3])) {
			continue;
		}

		int cursor = 1;
		int vid = 0;
		while (isdigit(text[cursor])) {
			vid = vid * 10 + text[cursor] - '0';
			++cursor;
		}
		if (text[cursor] != '_') {
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 4, "'_' and n_animation in event function", 0);
			}
			continue;
		}

		const char* suffix = text + cursor + 1;
		int animation = -1;
		int arity = 1;
		if (!strncmp(suffix, "DAMAGE", 6)) {
			animation = 18;
			arity = 3;
		}
		else if (!strncmp(suffix, "DESTROY", 7)) {
			animation = 17;
			arity = 1;
		}
		else if (!strncmp(suffix, "COLLISION", 9)) {
			animation = 19;
			arity = 2;
		}
		else if (isdigit(suffix[0])) {
			animation = suffix[1] ? 10 * (suffix[0] - '0') + suffix[1] - '0' : suffix[0] - '0';
			arity = 1;
		}
		else {
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 4, "n_animation in event function", 0);
			}
			continue;
		}

		if (entry.m_var.m_extra != arity) {
			STRING part(
				// STRING: ALIEN 0x48264c
				"no parameters in functions '",
				text
			);
			STRING message(part.m_str, "'");
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 4, message.m_str, entry.m_var.m_extra);
			}
			continue;
		}
		if (vid < 0 || vid >= m_noVid || !m_vids[vid]) {
			continue;
		}
		const int slotLimit = 17;
		if (animation < 0 || animation >= slotLimit) {
			STRING part("n_animation in functions '", text);
			STRING message(part.m_str, "'");
			if (::Error) {
				MYERROR::Error(::Error, "MAP", 4, message.m_str, animation);
			}
			continue;
		}
		m_vids[vid]->m_unk0x408[animation] = function;
	}

	if (m_flag & 0x200) {
		m_logic.LoadVar(&m_resource);
	}
	else if (m_flag & 0x100) {
		m_logic.SaveVar(&m_resource);
	}
	RealCurrentTime = Platform_Ticks();

	if (Const->m_debugMode) {
		((GRAPH*) Graph)
			->DrawDebugText(
				// STRING: ALIEN 0x482618
				"Run scripts for create sprites"
			);
	}
	if (!(m_flag & 1)) {
		for (int layer = 0; layer < MAP::LayerCount(); ++layer) {
			int iter = m_layers[layer].m_n;
			for (SPRITE* sprite = NextSprite(layer, &iter); sprite; sprite = NextSprite(layer, &iter)) {
				int fn = sprite->m_vid->m_unk0x408[14];
				if (fn >= 0) {
					ScriptRun(fn, sprite, 0, 0);
				}
			}
		}
	}
	for (int layer = 0; layer < MAP::LayerCount(); ++layer) {
		int iter = m_layers[layer].m_n;
		for (SPRITE* sprite = NextSprite(layer, &iter); sprite; sprite = NextSprite(layer, &iter)) {
			if (sprite->m_vid->m_sprClass == 21) {
				((ENGINE*) sprite)->CheckPrevNextEngine();
			}
		}
	}

	if (!(m_flag & 0x200)) {
		Mouse->Enable();
	}
	if (Const->m_debugMode) {
		((GRAPH*) Graph)->DrawDebugText("");
	}
	return 0;
}
