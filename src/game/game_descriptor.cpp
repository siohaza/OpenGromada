#include "game/game_descriptor.h"

#include "game/map.h"
#include "game/map_format.h"
#include "game/revisions/engine_revisions.h"
#include "platform/ini.h"
#include "platform/paths.h"
#include "video/movie_player.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <charconv>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace
{

const GAME_DESCRIPTOR* g_cliOverride = nullptr;
bool g_cliEdition = false;
std::string g_configOverride;
std::string g_config;
std::string g_resource = "objects.res";
std::string g_startMap = "maps\\logo.map";
std::string g_error;
std::vector<int> g_requiredVids;

struct RECORD {
	size_t m_offset;
	size_t m_size;
};
struct SECTION {
	std::vector<RECORD> m_records;
};
struct RESOURCE_VIEW {
	std::vector<unsigned char> m_bytes;
	std::map<std::string, SECTION> m_sections;
};

uint32_t Little32(const std::vector<unsigned char>& p_bytes, size_t p_offset)
{
	return uint32_t(p_bytes[p_offset]) | (uint32_t(p_bytes[p_offset + 1]) << 8) |
		   (uint32_t(p_bytes[p_offset + 2]) << 16) | (uint32_t(p_bytes[p_offset + 3]) << 24);
}

bool Fail(const std::string& p_reason, const std::string& p_section = "DATA", size_t p_record = 0, size_t p_offset = 0)
{
	char position[128];
	snprintf(
		position,
		sizeof(position),
		" section '%s', record %zu, byte %zu: ",
		p_section.c_str(),
		p_record,
		p_offset
	);
	g_error = "Resource '" + g_resource + "'" + position + p_reason;
	return false;
}

bool ReadResource(RESOURCE_VIEW& p_view)
{
	std::string path =
		Platform_IsAbsolutePath(g_resource.c_str()) ? g_resource : std::string(Platform_BasePath()) + g_resource;
	FILE* file = Platform_FOpen(path.c_str(), "rb");
	if (!file) {
		return Fail("file not found under the selected data directory");
	}
	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		return Fail("cannot determine file size");
	}
	long size = ftell(file);

	if (size < 12 || size > INT_MAX || size > 256 * 1024 * 1024) {
		fclose(file);
		return Fail("invalid or unsupported resource size");
	}
	rewind(file);
	p_view.m_bytes.resize((size_t) size);
	bool read = fread(p_view.m_bytes.data(), 1, (size_t) size, file) == (size_t) size;
	fclose(file);
	if (!read) {
		return Fail("short read");
	}
	const auto& bytes = p_view.m_bytes;
	if (memcmp(bytes.data(), "RES ", 4) != 0) {
		return Fail(
			memcmp(bytes.data(), "RIFF", 4) == 0 ? "RIFF DATA has no established legacy table adapter"
												 : "expected RES container"
		);
	}
	if (memcmp(bytes.data() + 8, "DATA", 4) != 0) {
		return Fail("expected DATA container", "DATA", 0, 8);
	}
	size_t declaredEnd = size_t(Little32(bytes, 4)) + 8;
	if (declaredEnd < 12 || declaredEnd > bytes.size()) {
		return Fail("declared container exceeds file bounds", "DATA", 0, 4);
	}

	size_t end = bytes.size();
	size_t padding = 0;
	size_t totalRecords = 0;
	for (size_t offset = 12; offset < end;) {
		if (p_view.m_sections.size() >= 1024) {
			return Fail("too many sections for the legacy table reader", "DATA", 0, offset);
		}
		if (end - offset < 8) {
			return Fail("truncated section header", "DATA", 0, offset);
		}
		std::string type((const char*) bytes.data() + offset, 4);
		size_t length = Little32(bytes, offset + 4);
		size_t begin = offset + 8;
		if (length > end - begin) {
			return Fail("section exceeds container bounds", type, 0, offset + 4);
		}
		size_t sectionEnd = begin + length;
		if (p_view.m_sections.count(type)) {
			return Fail("duplicate resource section", type, 0, offset);
		}
		SECTION& section = p_view.m_sections[type];
		if (length < 4) {
			return Fail("truncated section options/count", type, 0, begin);
		}
		uint32_t options = Little32(bytes, begin);
		uint32_t count = options;
		begin += 4;
		if (options & 0x80000000u) {
			if (sectionEnd - begin < 8) {
				return Fail("truncated extended section header", type, 0, begin);
			}
			if ((options & 0x100u) || Little32(bytes, begin) != 0) {
				return Fail("compressed tables require an established decoder", type, 0, begin - 4);
			}
			if ((options & 0xffu) != 0) {
				return Fail("unsupported section version", type, 0, begin - 4);
			}
			count = Little32(bytes, begin + 4);
			begin += 8;
		}
		if (count > (sectionEnd - begin) / 4) {
			return Fail("record count exceeds section bounds", type, 0, begin);
		}
		if (count > 65536 - totalRecords) {
			return Fail("too many records for the legacy table reader", type, 0, begin);
		}
		totalRecords += count;
		for (uint32_t index = 0; index < count; ++index) {
			if (sectionEnd - begin < 4) {
				return Fail("truncated record length", type, index, begin);
			}
			size_t recordLength = Little32(bytes, begin);
			begin += 4;
			if (recordLength > sectionEnd - begin) {
				return Fail("record exceeds section bounds", type, index, begin - 4);
			}
			section.m_records.push_back({begin, recordLength});
			begin += recordLength;
		}
		if (begin != sectionEnd) {
			return Fail("unaccounted bytes after the declared records", type, count, begin);
		}
		offset = sectionEnd;
		if ((length & 1) && offset < end) {
			++offset;
			++padding;
		}
	}
	if (declaredEnd != end && declaredEnd + padding != end) {
		return Fail("outer size disagrees with sections and their alignment", "DATA", 0, 4);
	}
	for (const char* type : {"OBJ ", "WEAP", "SFX "}) {
		auto it = p_view.m_sections.find(type);
		if (it == p_view.m_sections.end() || it->second.m_records.empty()) {
			return Fail("required nonempty section is missing", type);
		}
	}
	return true;
}

bool SkipString(const std::vector<unsigned char>& p_bytes, size_t& p_cursor, size_t p_end)
{
	while (p_cursor < p_end) {
		const unsigned char c = p_bytes[p_cursor++];
		if (c == 0) {
			return true;
		}
	}
	return false;
}

struct RESOURCE_LAYOUT {
	size_t m_objectIndexBytes;
	size_t m_objectBytes;
	size_t m_weaponBytes;
	size_t m_sfxPrefixBytes;
	int m_sfxStrings;
	size_t m_cnstBytes;
};

bool MatchResourceLayout(const RESOURCE_VIEW& p_view, const RESOURCE_LAYOUT& p_layout, const char* p_profile = nullptr)
{
	const auto& bytes = p_view.m_bytes;
	for (const char* type : {"OBJ ", "WEAP", "CNST", "SFX "}) {
		const bool required = strcmp(type, "CNST") != 0 || p_layout.m_cnstBytes != 0;
		auto section = p_view.m_sections.find(type);
		if (!required && section == p_view.m_sections.end()) {
			continue;
		}
		if (section == p_view.m_sections.end() || section->second.m_records.empty()) {
			if (p_profile) {
				return Fail(std::string("does not match profile '") + p_profile + "'", type);
			}
			return false;
		}
		const auto& records = section->second.m_records;
		for (size_t index = 0; index < records.size(); ++index) {
			const RECORD& record = records[index];
			size_t cursor = record.m_offset;
			size_t end = cursor + record.m_size;
			bool valid = true;
			if (!strcmp(type, "OBJ ")) {
				const size_t indexBytes = p_layout.m_objectIndexBytes;
				const size_t fixed = p_layout.m_objectBytes;
				valid = record.m_size >= indexBytes + fixed + 2;
				if (valid) {
					cursor += indexBytes;
					valid = SkipString(bytes, cursor, end) && fixed <= end - cursor;
					if (valid) {
						cursor += fixed;
						valid = SkipString(bytes, cursor, end) && cursor == end;
					}
				}
			}
			else if (!strcmp(type, "WEAP")) {
				valid = record.m_size == p_layout.m_weaponBytes;
			}
			else if (!strcmp(type, "CNST")) {
				valid = records.size() == 1 && record.m_size == p_layout.m_cnstBytes;
			}
			else {
				const size_t prefix = p_layout.m_sfxPrefixBytes;
				const int strings = p_layout.m_sfxStrings;
				valid = record.m_size >= prefix;

				if (valid) {
					valid = bytes[cursor + (prefix >= 5 ? 4 : 0)] <= 100;
				}
				if (valid && prefix == 9) {
					int32_t volume = (int32_t) Little32(bytes, cursor + 5);
					valid = volume >= -1000 && volume <= 1000;
				}
				if (valid) {
					cursor += prefix;
					for (int i = 0; i < strings && valid; ++i) {
						valid = SkipString(bytes, cursor, end);
					}
					valid = valid && cursor == end;
				}
			}
			if (!valid) {
				if (p_profile) {
					return Fail(
						std::string("does not match profile '") + p_profile + "'",
						type,
						index,
						record.m_offset
					);
				}
				return false;
			}
		}
	}
	return true;
}

bool MatchSchema(const RESOURCE_VIEW& p_view, const GAME_DESCRIPTOR& p_game, bool p_explain)
{
	const auto sound = p_game.m_sfxSchema;
	const size_t soundPrefix = sound == GAME_SFX_AS1 || sound == GAME_SFX_KHON_HUNTER ? 1
							   : p_game.HasSfxVolume()                                ? 9
																					  : 5;
	const int soundStrings = sound == GAME_SFX_KHON_HUNTER ? 1 : (sound == GAME_SFX_AS1 ? 8 : 16);
	const RESOURCE_LAYOUT layout{
		.m_objectIndexBytes = (size_t) p_game.m_vidIndexBytes,
		.m_objectBytes = (size_t) p_game.ObjectParameterBytes(),
		.m_weaponBytes = (size_t) p_game.m_weapRecordBytes,
		.m_sfxPrefixBytes = soundPrefix,
		.m_sfxStrings = soundStrings,
		.m_cnstBytes = p_game.m_requiresConstants ? 104u : 0u,
	};
	return MatchResourceLayout(p_view, layout, p_explain ? p_game.m_profileId : nullptr);
}

bool ReadRequiredVids(const INI_FILE& p_config)
{
	const char* value = p_config.Get("graph", "RequiredVids");
	if (!value)
		return true;
	std::vector<int> ids;
	std::string_view list(value);
	while (!list.empty()) {
		const size_t comma = list.find(',');
		const std::string_view entry = list.substr(0, comma);
		const size_t first = entry.find_first_not_of(" \t\r\n");
		if (first != std::string_view::npos) {
			const size_t last = entry.find_last_not_of(" \t\r\n");
			int id = -1;
			const auto [end, error] = std::from_chars(entry.data() + first, entry.data() + last + 1, id);
			if (error != std::errc{} || end != entry.data() + last + 1 || !MAP::ValidVidIndex(id)) {
				g_error = "Configuration [graph] RequiredVids contains an invalid VID: '" + std::string(entry) + "'.";
				return false;
			}
			if (std::find(ids.begin(), ids.end(), id) == ids.end())
				ids.push_back(id);
		}
		if (comma == std::string_view::npos)
			break;
		list.remove_prefix(comma + 1);
	}
	g_requiredVids = std::move(ids);
	return true;
}

bool HasAsset(const std::string& p_path)
{
	FILE* file = Platform_FOpen(p_path.c_str(), "rb");
	if (!file)
		return false;
	fclose(file);
	return true;
}

std::string Normalize(const char* p_name)
{
	std::string result;
	for (const unsigned char* p = (const unsigned char*) p_name; p && *p; ++p) {
		if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) {
			result += (char) *p;
		}
		else if (*p >= 'A' && *p <= 'Z') {
			result += (char) (*p + ('a' - 'A'));
		}
	}
	return result;
}

const GAME_DESCRIPTOR* ByName(const char* p_name)
{
	std::string name = Normalize(p_name);
	if (name.empty())
		return nullptr;
	if (name == "khonkaadoo")
		return &LocolandRevision();
	for (const auto* game : BuiltInRevisions()) {
		if (game->m_revisionId && name == Normalize(game->m_revisionId))
			return game;
		if (!game->m_defaultEdition && (name == Normalize(game->m_profileId) || name == Normalize(game->m_className) ||
										name == Normalize(game->m_title) || name == Normalize(game->m_cliAlias))) {
			return game;
		}
	}
	return nullptr;
}

bool ConfigExists(const std::string& p_name)
{
	std::string path = Platform_IsAbsolutePath(p_name.c_str()) ? p_name : std::string(Platform_BasePath()) + p_name;
	return HasAsset(path);
}

bool SelectConfig(const GAME_DESCRIPTOR* p_explicitGame)
{
	if (!g_configOverride.empty()) {
		if (ConfigExists(g_configOverride)) {
			g_config = g_configOverride;
			return true;
		}
		g_error = "Explicit configuration '" + g_configOverride + "' was not found.";
		return false;
	}
	if (ConfigExists("game.cfg")) {
		g_config = "game.cfg";
		return true;
	}

	std::vector<const char*> configs;
	auto addConfigs = [&](const GAME_DESCRIPTOR& game) {
		for (const char* name : {game.m_configName, game.m_configAlias}) {
			if (name &&
				std::ranges::none_of(configs, [name](const char* known) { return !SDL_strcasecmp(known, name); }) &&
				ConfigExists(name))
				configs.push_back(name);
		}
	};
	if (p_explicitGame)
		addConfigs(*p_explicitGame);
	if (configs.empty()) {
		for (const auto* game : BuiltInRevisions())
			addConfigs(*game);
	}
	if (configs.size() > 1) {
		g_error = "Multiple title configurations found. Select one with --config.\nCandidates:";
		for (const char* name : configs)
			g_error += std::string(" ") + name;
		return false;
	}
	if (!configs.empty())
		g_config = configs.front();
	return true;
}

bool ReadEngineVersion(const INI_FILE& p_config, int& p_version)
{
	const char* declared = p_config.Get("game", "EngineVersion");
	if (!declared)
		declared = p_config.Get("common", "EngineVersion");
	if (!declared)
		declared = p_config.Get("", "EngineVersion");
	if (!declared)
		return true;

	std::string_view value(declared);
	value = value.substr(0, value.find_first_of(";#"));
	const size_t last = value.find_last_not_of(" \t");
	value = value.substr(0, last == std::string_view::npos ? 0 : last + 1);
	const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), p_version);
	if (error != std::errc{} || end != value.data() + value.size() || p_version <= 0) {
		g_error = "Invalid configuration EngineVersion '" + std::string(declared) + "'.";
		return false;
	}
	if (p_version == 20 || p_version == 21) {
		g_error = "Configuration EngineVersion=" + std::to_string(p_version) + " requires an Alien Shooter 2" +
				  (p_version == 21 ? " Remastered" : "") + " runtime.";
		return false;
	}
	if (!std::ranges::any_of(BuiltInRevisions(), [p_version](const GAME_DESCRIPTOR* game) {
			return game->m_engineVersion == p_version;
		})) {
		g_error = "Unsupported configuration EngineVersion=" + std::to_string(p_version) + ".";
		return false;
	}
	return true;
}

const GAME_DESCRIPTOR* ConfigPackage(const INI_FILE& p_config)
{
	const char* package = p_config.Get("common", "Package");
	if (package && *package) {
		for (const auto* game : BuiltInRevisions()) {
			if (!game->m_defaultEdition && game->m_appMetaId && !SDL_strcasecmp(package, game->m_appMetaId))
				return game;
		}
	}
	return nullptr;
}

bool ConfigNamesRevision(const GAME_DESCRIPTOR& p_game)
{
	const size_t separator = g_config.find_last_of("/\\");
	const char* leaf = separator == std::string::npos ? g_config.c_str() : g_config.c_str() + separator + 1;
	return !SDL_strcasecmp(leaf, p_game.m_configName) ||
		   (p_game.m_configAlias && !SDL_strcasecmp(leaf, p_game.m_configAlias));
}

const GAME_DESCRIPTOR* ConfigFilenameProfile()
{
	const GAME_DESCRIPTOR* match = nullptr;
	for (const auto* game : BuiltInRevisions()) {
		if (!game->m_defaultEdition && ConfigNamesRevision(*game)) {
			if (match)
				return nullptr;
			match = game;
		}
	}
	return match;
}

const GAME_DESCRIPTOR* DefaultEdition(const GAME_DESCRIPTOR* p_game)
{
	return p_game && p_game->m_defaultEdition ? p_game->m_defaultEdition : p_game;
}

std::string MapScriptBase(std::string_view p_path)
{
	const auto separator = p_path.find_last_of("/\\");
	const auto extension = p_path.find_last_of('.');
	return std::string(p_path.substr(
		0,
		extension != std::string_view::npos && (separator == std::string_view::npos || extension > separator)
			? extension
			: p_path.size()
	));
}

void NarrowByStartupFiles(std::vector<const GAME_DESCRIPTOR*>& p_candidates, const char* p_override)
{
	if (p_candidates.size() < 2)
		return;
	const char* path = p_override ? p_override : p_candidates.front()->m_defaultMap;
	if (!p_override &&
		std::ranges::any_of(p_candidates, [path](const auto* game) { return strcmp(path, game->m_defaultMap) != 0; }))
		return;

	if (HasAsset(path)) {
		RESOURCE map;
		MAP_HEADER header;
		if (!map.OpenForRead(STRING(path), 0x2050414d)) {
			const bool old = map.GoBegin(0x48505247) != 0;
			if (map.Good() && !map.GoBegin(0x44414548) && header.Read(map, old, INT_MAX)) {
				std::erase_if(p_candidates, [&](const auto* game) {
					return header.version > game->m_maximumMapVersion;
				});
			}
		}
	}
}

const GAME_DESCRIPTOR* DetectResourceProfile(
	const INI_FILE& p_config,
	int p_version,
	const char* p_resource,
	const char* p_startMap
)
{
	const GAME_DESCRIPTOR& gromada = GromadaRevision();
	if (ConfigNamesRevision(gromada) && HasAsset(gromada.m_resourceName))
		return &gromada;

	std::vector<const GAME_DESCRIPTOR*> candidates;
	std::map<std::string, RESOURCE_VIEW> resources;
	std::string readError;
	for (const auto* game : BuiltInRevisions()) {
		if (game->m_defaultEdition || (p_version && game->m_engineVersion != p_version))
			continue;
		g_resource = p_resource ? p_resource : game->m_resourceName;
		auto [entry, added] = resources.try_emplace(g_resource);
		if (added && !ReadResource(entry->second)) {
			if (readError.empty() || HasAsset(g_resource))
				readError = g_error;
			entry->second = {};
		}
		if (!entry->second.m_sections.empty() && MatchSchema(entry->second, *game, false))
			candidates.push_back(game);
	}
	if (std::ranges::any_of(candidates, [](const auto* game) { return ConfigNamesRevision(*game); })) {
		std::erase_if(candidates, [](const auto* game) { return !ConfigNamesRevision(*game); });
	}
	NarrowByStartupFiles(candidates, p_startMap);
	if (candidates.size() > 1) {
		std::vector<const GAME_DESCRIPTOR*> confirmed;
		for (const auto* game : candidates) {
			if (game->m_selectEdition) {
				if (const auto* edition = game->m_selectEdition(p_config))
					confirmed.push_back(edition);
			}
		}
		if (!confirmed.empty())
			candidates = std::move(confirmed);
	}
	if (candidates.size() == 1) {
		const auto* game = candidates.front();
		g_error.clear();
		if (game->m_selectEdition) {
			if (const auto* edition = game->m_selectEdition(p_config))
				return edition;
		}
		return game;
	}
	if (!candidates.empty()) {
		g_error =
			"Ambiguous game data. Select a title with --game or supply its configuration with --config.\nCandidates:";
		for (const auto* game : candidates)
			g_error += std::string(" ") + game->m_profileId;
		return nullptr;
	}
	if (std::ranges::none_of(resources, [](const auto& item) { return !item.second.m_sections.empty(); }) &&
		!readError.empty()) {
		g_error = readError;
		return nullptr;
	}
	if (p_version) {
		g_error = "No resource schema for EngineVersion=" + std::to_string(p_version) + " matches the available data.";
	}
	else
		g_error = "No implemented resource schema matches these tables.";
	return nullptr;
}

}

const GAME_DESCRIPTOR* GameDesc = &AlienShooterRevision();

bool Game_SetCliOverride(const char* p_name)
{
	const GAME_DESCRIPTOR* game = ByName(p_name);
	if (!game) {
		return false;
	}
	g_cliOverride = game;
	g_cliEdition = game->m_revisionId && Normalize(game->m_revisionId) == Normalize(p_name);
	return true;
}

std::string Game_Choices()
{
	std::string choices;
	for (const auto* game : BuiltInRevisions()) {
		const char* id = game->m_revisionId ? game->m_revisionId : game->m_profileId;
		if (game->m_defaultEdition && !strcmp(id, game->m_defaultEdition->m_profileId))
			continue;
		if (!choices.empty())
			choices += ", ";
		choices += id;
	}
	return choices;
}

const char* Game_RevisionId()
{
	return GameDesc->m_revisionId ? GameDesc->m_revisionId : GameDesc->m_profileId;
}
void Game_SetConfigOverride(const char* p_name)
{
	g_configOverride = p_name ? p_name : "";
}

const char* Game_ConfigName()
{
	return g_config.c_str();
}
const char* Game_ResourceName()
{
	return g_resource.c_str();
}
const char* Game_StartMap()
{
	return g_startMap.c_str();
}

std::span<const int> Game_RequiredVids()
{
	return g_requiredVids;
}

std::string Game_FindMapScript(const char* p_mapName)
{
	const std::string path(p_mapName);
	const std::string base = MapScriptBase(path);
	const std::string compiled = base + ".lgd";
	const std::string source = base + ".lgc";
	if (HasAsset(source))
		return source;
	return HasAsset(compiled) ? compiled : std::string{};
}

bool Game_Detect()
{
	g_error.clear();
	g_requiredVids.clear();
	g_config.clear();
	g_resource = "objects.res";
	g_startMap = "maps\\logo.map";

	const auto* explicitGame = g_cliOverride;
	if (!SelectConfig(explicitGame))
		return false;

	INI_FILE config;
	if (!g_config.empty()) {
		const std::string path =
			Platform_IsAbsolutePath(g_config.c_str()) ? g_config : std::string(Platform_BasePath()) + g_config;
		if (!config.Load(path.c_str())) {
			g_error = "Could not read configuration '" + g_config + "'.";
			return false;
		}
	}
	int version = 0;
	if (!ReadEngineVersion(config, version))
		return false;

	const auto* package = ConfigPackage(config);
	const char* titleValue = config.Get("common", "Title");
	const auto* title = ByName(titleValue);
	const bool titlePinsEdition =
		title && title->m_revisionId && Normalize(titleValue) == Normalize(title->m_revisionId);
	if (titlePinsEdition && g_cliEdition && title != explicitGame &&
		DefaultEdition(title) == DefaultEdition(explicitGame)) {
		g_error = "Configuration identifies revision '" + std::string(title->m_revisionId) +
				  "' and contradicts revision '" + explicitGame->m_revisionId + "'.";
		return false;
	}
	if (package && title && DefaultEdition(package) != DefaultEdition(title)) {
		g_error =
			"Configuration package '" + std::string(package->m_title) + "' contradicts title '" + title->m_title + "'.";
		return false;
	}
	const auto* configGame = title ? title : package;
	if (configGame && explicitGame && DefaultEdition(configGame) != DefaultEdition(explicitGame)) {
		g_error = "Configuration identifies " + std::string(configGame->m_title) + " and contradicts profile '" +
				  explicitGame->m_profileId + "'.";
		return false;
	}
	const GAME_DESCRIPTOR* pick = explicitGame ? explicitGame : (configGame ? configGame : ConfigFilenameProfile());
	if (pick && version && version != pick->m_engineVersion) {
		g_error = "Configuration EngineVersion=" + std::to_string(version) + " contradicts profile '" +
				  pick->m_profileId + "'. Check the selected configuration.";
		return false;
	}
	const char* resourceName = config.Get("game", "Resource");
	if (resourceName && !*resourceName)
		resourceName = nullptr;
	const char* startMap = config.Get("game", "StartMap");
	if (startMap && !*startMap)
		startMap = nullptr;
	if (!ReadRequiredVids(config))
		return false;
	if (pick) {
		const auto* base = DefaultEdition(pick);
		const auto* edition = base->m_selectEdition ? base->m_selectEdition(config) : nullptr;
		if (edition) {
			const auto* requested = g_cliEdition ? explicitGame : titlePinsEdition ? title : nullptr;
			const bool sameRevision = requested && edition && requested->m_revisionId && edition->m_revisionId &&
									  Normalize(requested->m_revisionId) == Normalize(edition->m_revisionId);
			const bool sameFamily = requested && edition && DefaultEdition(requested) == DefaultEdition(edition);
			if (requested && requested != edition && !sameRevision && !sameFamily) {
				g_error = "Configuration identifies revision '" + std::string(edition->m_revisionId) +
						  "' and contradicts revision '" + requested->m_revisionId + "'.";
				return false;
			}
			pick = edition;
		}
		else if (titlePinsEdition && !g_cliEdition)
			pick = title;
		g_resource = resourceName ? resourceName : pick->m_resourceName;
		if (pick->m_id != GAME_GROMADA) {
			RESOURCE_VIEW resource;
			if (!ReadResource(resource) || !MatchSchema(resource, *pick, true))
				return false;
		}
	}
	else {
		pick = DetectResourceProfile(config, version, resourceName, startMap);
		if (!pick)
			return false;
	}

	g_resource = resourceName ? resourceName : pick->m_resourceName;
	g_startMap = startMap ? startMap : pick->m_defaultMap;
	GameDesc = pick;
	Platform_SetPrefApp(pick->m_className);
	return true;
}

const char* Game_DetectionError()
{
	return g_error.c_str();
}

bool Game_RuntimeAvailable()
{
	if (!GameDesc)
		return false;
	return GameDesc->m_runtimeEnabled && (!GameDesc->m_nativeMoviePlayback || MoviePlayer::Available());
}
