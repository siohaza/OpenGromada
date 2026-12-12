
#include "game/game_descriptor.h"
#include "game/gromada_scene.h"
#include "game/map.h"
#include "game/map_steam.h"
#include "game/settings.h"
#include "platform/gamepad.h"
#include "platform/paths.h"
#include "platform/render.h"
#include "platform/store.h"
#include "util/string.h"
#include "version.h"
#include "video/movie_player.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <cstdlib>
#include <string.h>

namespace
{

bool CheckGameData()
{
	FILE* file = Platform_FOpen(Game_ResourceName(), "rb");
	if (file) {
		fclose(file);
		return true;
	}

	char message[2048];
	snprintf(
		message,
		sizeof(message),
		"Game data was not found.\n\n" "Expected %s and the Maps directory under:\n%s\n" "Select a complete matching installation with:\n\n" "OpenGromada --data-path=\"/path/to/game\"\n\n",
		Game_ResourceName(),
		Platform_BasePath()
	);
	fprintf(stderr, "%s\n", message);
	fflush(stderr);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sigma Game Data Not Found", message, 0);
	return false;
}

} // namespace

// STUB: ALIEN 0x404f00
int main(int argc, char** argv)
{
	if (argc == 2 && !strcmp(argv[1], "--check-movies")) {
		const bool available = MoviePlayer::Available();
		puts(available ? "Movie playback available" : "Movie playback unavailable");
		return available ? 0 : 1;
	}

	STRING commandLine;
	Settings_ParseCommandLine(argc, argv, &commandLine);
	if (!Game_Detect()) {
		const char* message = Game_DetectionError();
		fprintf(stderr, "%s\n", message);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Game Data Detection", message, nullptr);
		SDL_Quit();
		return 1;
	}
	if (!Game_RuntimeAvailable()) {
		if (GameDesc->m_runtimeEnabled && GameDesc->m_nativeMoviePlayback) {
			fprintf(
				stderr,
				"Profile '%s' requires movie playback, unavailable in this build. Install FFmpeg 6+ development " "libraries and configure with -DALIEN_MOVIES=ON.\n",
				GameDesc->m_profileId
			);
		}
		else {
			fprintf(
				stderr,
				"Profile '%s' was identified, but its runtime is not yet enabled.\n",
				GameDesc->m_profileId
			);
		}
		SDL_Quit();
		return 1;
	}

	SDL_SetAppMetadata(GameDesc->m_title, OPENGROMADA_VERSION, "io.github.siohaza.OpenGromada");
	if (!CheckGameData()) {
		SDL_Quit();
		return 1;
	}
	Platform_GamepadInit();
	Platform_StoreInit();

	int result = 0;
	if (GameDesc->m_id == GAME_GROMADA) {
		result = std::getenv("OPENGROMADA_GROMADA_SCENE") ? GromadaSceneRun() : GromadaMapMain(commandLine.m_str);
	}
	else if ((Map = new MAP_STEAM(commandLine, &Settings)) != nullptr) {
		if (Map->m_flag & 4) {
			fprintf(stderr, "Map: %s\n", Map->m_scriptName.m_str);
			const int testFrames = Settings_TestFrames();
			int frame = 0;
			while (!Map->Tact() && !Platform_RenderFailed()) {
				if (testFrames && ++frame >= testFrames)
					break;
			}
		}
		else {
			result = 1;
		}
		if (Map->m_logic.m_runtimeFault) {
			result = 1;
		}
		if (Platform_RenderFailed()) {
			result = 1;
		}
		delete Map;
		Map = 0;
	}
	else {
		result = 1;
	}
	Platform_StoreShutdown();
	Platform_GamepadShutdown();
	SDL_Quit();
	return result;
}
