#ifndef GROMADA_AI_H
#define GROMADA_AI_H

#include <vector>

#include "game/man.h"
#include "sprite/sprite.h"

constexpr unsigned int GROMADA_VID_ENEMY = 0x01000000u;
constexpr unsigned int GROMADA_VID_PLAYER = 0x02000000u;
constexpr unsigned int GROMADA_VID_OBSTACLE = 0x04000000u;

class GROMADA_MAN : public MAN {
public:
	GROMADA_MAN(VID* p_vid, float p_x, float p_y, float p_z, ANGLE p_dir, bool p_enemy, bool p_player, int p_shotVid);

	void Tact() override;

	bool GromadaEnemy() const { return m_enemy; }
	bool GromadaPlayer() const { return m_player; }

private:
	bool m_enemy = false;
	bool m_player = false;
	int m_shotVid = -1;
	int m_fireCooldown = 0;
};

class GROMADA_BULLET : public SPRITE {
public:
	GROMADA_BULLET(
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
	);

	void Tact() override;

private:
	void Finish();

	float m_vx = 0.0f;
	float m_vy = 0.0f;
	int m_life = 0;
	int m_damage = 0;
	bool m_enemy = false;
	SPRITE* m_owner = nullptr;
	bool m_finished = false;
};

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
);

void GromadaResetUnits();

void GromadaSpawnBullet(SPRITE* p_owner, int p_dir, int p_vid, int p_speed, int p_damage, bool p_enemy);

SPRITE* GromadaPlayerSprite();
void GromadaUnitStats(int* p_shots, int* p_hits, int* p_kills);
void GromadaTotalStats(int* p_shots, int* p_hits, int* p_kills);
int GromadaEnemyShots();

#endif
