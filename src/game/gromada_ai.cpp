#include "game/gromada_ai.h"

void GromadaSoundPlaySfx(int p_sfx);

#include "game/map.h"
#include "video/vid.h"
#include "world/hash_map.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{

std::vector<SPRITE*> g_sprites;
std::vector<GROMADA_BULLET*> g_bullets;
SPRITE* g_player = nullptr;
int g_shots = 0;
int g_hits = 0;
int g_kills = 0;
int g_totalShots = 0;
int g_totalHits = 0;
int g_totalKills = 0;
int g_enemyShots = 0;
int g_totalEnemyShots = 0;

bool GromadaCanPlace(float p_x, float p_y, const SPRITE* p_self)
{
	if (!Hash || p_x < 0.0f || p_y < 0.0f || p_x >= Map->m_w || p_y >= Map->m_h)
		return false;
	const float radius = 8.0f;
	SPRITE* sprite = Hash->FirstInBox(p_x - radius, p_y - radius, p_x + radius, p_y + radius);
	while (sprite) {
		if (sprite != p_self && sprite->m_vid && sprite->m_ani < 0xf && sprite->m_unk0x54 > 0 &&
			(sprite->m_vid->m_unk0x0c & GROMADA_VID_OBSTACLE) && std::fabs(sprite->m_x - p_x) <= radius &&
			std::fabs(sprite->m_y - p_y) <= radius) {
			return false;
		}
		sprite = Hash->NextInBox();
	}
	return true;
}

void GromadaRemoveBullet(GROMADA_BULLET* p_bullet)
{
	auto found = std::find(g_bullets.begin(), g_bullets.end(), p_bullet);
	if (found != g_bullets.end())
		g_bullets.erase(found);
}

}

GROMADA_MAN::GROMADA_MAN(
	VID* p_vid,
	float p_x,
	float p_y,
	float p_z,
	ANGLE p_dir,
	bool p_enemy,
	bool p_player,
	int p_shotVid
)
	: MAN(p_vid, p_x, p_y, p_z, p_dir, nullptr), m_enemy(p_enemy), m_player(p_player), m_shotVid(p_shotVid)
{
	if (m_enemy)
		m_fireCooldown = 20 + (p_vid ? p_vid->m_idx % 30 : 0);
}

void GROMADA_MAN::Tact()
{
	if (!m_enemy || m_ani >= 0xf)
		return;
	SPRITE* target = GromadaPlayerSprite();
	if (!target || target->m_unk0x54 <= 0 || target->m_ani >= 0xf)
		return;

	const float dx = target->m_x - m_x;
	const float dy = target->m_y - m_y;
	const int distance = int(std::fabs(dx) + std::fabs(dy));
	if (distance > 520)
		return;

	const ANGLE aim(dx, dy);
	m_dir = aim.m_dir;

	if (distance > 150) {
		const int stepX = dx > 0.0f ? 1 : (dx < 0.0f ? -1 : 0);
		const int stepY = dy > 0.0f ? 1 : (dy < 0.0f ? -1 : 0);
		if (stepX && GromadaCanPlace(m_x + float(stepX), m_y, this)) {
			Hash->ChangeCoor(this, m_x + float(stepX), m_y);
			m_x += float(stepX);
		}
		if (stepY && GromadaCanPlace(m_x, m_y + float(stepY), this)) {
			Hash->ChangeCoor(this, m_x, m_y + float(stepY));
			m_y += float(stepY);
		}
	}

	if (m_fireCooldown > 0)
		--m_fireCooldown;
	if (m_fireCooldown <= 0 && m_shotVid >= 0) {
		GromadaSpawnBullet(this, m_dir, m_shotVid, 6, 10, true);
		m_fireCooldown = 45 + (m_vid ? m_vid->m_idx % 20 : 0);
	}
}

GROMADA_BULLET::GROMADA_BULLET(
	VID* p_vid,
	float p_x,
	float p_y,
	float p_z,
	ANGLE p_dir,
	float p_vx,
	float p_vy,
	int p_life,
	int p_damage,
	bool p_enemy,
	SPRITE* p_owner
)
	: SPRITE(p_vid, p_x, p_y, p_z, p_dir, nullptr), m_vx(p_vx), m_vy(p_vy), m_life(p_life), m_damage(p_damage),
	  m_enemy(p_enemy), m_owner(p_owner)
{
}

void GROMADA_BULLET::Tact()
{
	if (m_finished)
		return;
	if (!Hash)
		return Finish();
	Hash->ChangeCoor(this, m_x + m_vx, m_y + m_vy);
	m_x += m_vx;
	m_y += m_vy;
	if (--m_life <= 0 || m_x < 0.0f || m_y < 0.0f || m_x >= Map->m_w || m_y >= Map->m_h) {
		return Finish();
	}

	const unsigned int targetMask = m_enemy ? GROMADA_VID_PLAYER : GROMADA_VID_ENEMY;
	const float radius = 24.0f;
	SPRITE* sprite = Hash->FirstInBox(m_x - radius, m_y - radius, m_x + radius, m_y + radius);
	while (sprite) {
		if (sprite != this && sprite != m_owner && sprite->m_vid && sprite->m_ani < 0xf && sprite->m_unk0x54 > 0 &&
			(sprite->m_vid->m_unk0x0c & targetMask) && std::fabs(sprite->m_x - m_x) <= radius &&
			std::fabs(sprite->m_y - m_y) <= radius) {
			const int before = sprite->m_unk0x54;
			sprite->Action(85, m_damage, (decomp_intptr) m_owner, 0);
			++g_hits;
			if (before > 0 && sprite->m_ani >= 0xf && targetMask == GROMADA_VID_ENEMY)
				++g_kills;
			return Finish();
		}
		sprite = Hash->NextInBox();
	}
}

void GROMADA_BULLET::Finish()
{
	if (m_finished)
		return;
	m_finished = true;
	GromadaRemoveBullet(this);
	ScalarDeletingDestructor(1);
}

SPRITE* GromadaCreateMapSprite(
	VID* p_vid,
	float p_x,
	float p_y,
	float p_z,
	ANGLE p_dir,
	bool p_unit,
	bool p_enemy,
	bool p_player,
	int p_shotVid
)
{
	SPRITE* sprite = nullptr;
	if (p_unit) {
		sprite = new GROMADA_MAN(p_vid, p_x, p_y, p_z, p_dir, p_enemy, p_player, p_shotVid);
	}
	else {
		sprite = new SPRITE(p_vid, p_x, p_y, p_z, p_dir, nullptr);
	}
	if (sprite)
		g_sprites.push_back(sprite);
	if (p_player)
		g_player = sprite;
	return sprite;
}

void GromadaResetUnits()
{
	for (GROMADA_BULLET* bullet : g_bullets) {
		if (bullet)
			bullet->ScalarDeletingDestructor(1);
	}
	g_bullets.clear();
	for (SPRITE* sprite : g_sprites) {
		if (sprite)
			sprite->ScalarDeletingDestructor(1);
	}
	g_sprites.clear();
	g_player = nullptr;
	g_totalShots += g_shots;
	g_totalHits += g_hits;
	g_totalKills += g_kills;
	g_totalEnemyShots += g_enemyShots;
	g_enemyShots = 0;
	g_shots = 0;
	g_hits = 0;
	g_kills = 0;
}

void GromadaSpawnBullet(SPRITE* p_owner, int p_dir, int p_vid, int p_speed, int p_damage, bool p_enemy)
{
	if (!p_owner || p_speed <= 0 || p_vid < 0 || p_vid >= Map->m_noVid || !Map->m_vids[p_vid])
		return;
	const float vx = ANGLE::CosTable[p_dir & 255] * float(p_speed);
	const float vy = ANGLE::SinTable[p_dir & 255] * float(p_speed);
	auto* bullet = new GROMADA_BULLET(
		Map->m_vids[p_vid],
		p_owner->m_x + vx * 3.0f,
		p_owner->m_y + vy * 3.0f,
		p_owner->m_z,
		ANGLE((unsigned char) (p_dir & 255)),
		vx,
		vy,
		90,
		p_damage,
		p_enemy,
		p_owner
	);
	g_bullets.push_back(bullet);
	GromadaSoundPlaySfx(p_enemy ? 3 : 2);
	if (p_enemy) {
		++g_enemyShots;
	}
	else {
		++g_shots;
	}
}

SPRITE* GromadaPlayerSprite()
{
	return g_player;
}

void GromadaUnitStats(int* p_shots, int* p_hits, int* p_kills)
{
	if (p_shots)
		*p_shots = g_shots;
	if (p_hits)
		*p_hits = g_hits;
	if (p_kills)
		*p_kills = g_kills;
}

void GromadaTotalStats(int* p_shots, int* p_hits, int* p_kills)
{
	if (p_shots)
		*p_shots = g_totalShots + g_shots;
	if (p_hits)
		*p_hits = g_totalHits + g_hits;
	if (p_kills)
		*p_kills = g_totalKills + g_kills;
}

int GromadaEnemyShots()
{
	return g_totalEnemyShots + g_enemyShots;
}
