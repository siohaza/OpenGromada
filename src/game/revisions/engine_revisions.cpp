#include "game/revisions/engine_revisions.h"

std::span<const GAME_DESCRIPTOR* const> BuiltInRevisions()
{
	static const GAME_DESCRIPTOR* const revisions[] = {
		&AlienShooterRevision(),
		&ZombieShooterRevision(),
		&TheseusRevision(),
		&CrazyLunchRevision(),
		&LastHopeRevision(),
		&ChaksTempleRevision(),
		&LocolandRevision(),
		&GromadaRevision(),
		&KhonHunterRevision(),
		&AlienShooterGogRevision(),
		&AlienShooterSteamRevision(),
	};
	return revisions;
}
