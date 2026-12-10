#pragma once

#include "game/game_descriptor.h"

const GAME_DESCRIPTOR& AlienShooterRevision();
const GAME_DESCRIPTOR& AlienShooterGogRevision();
const GAME_DESCRIPTOR& AlienShooterSteamRevision();
const GAME_DESCRIPTOR& ZombieShooterRevision();
const GAME_DESCRIPTOR& TheseusRevision();
const GAME_DESCRIPTOR& CrazyLunchRevision();
const GAME_DESCRIPTOR& LastHopeRevision();
const GAME_DESCRIPTOR& ChaksTempleRevision();
const GAME_DESCRIPTOR& LocolandRevision();
const GAME_DESCRIPTOR& GromadaRevision();
const GAME_DESCRIPTOR& KhonHunterRevision();

std::span<const GAME_DESCRIPTOR* const> BuiltInRevisions();
