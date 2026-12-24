// Stat blocks for heroes, enemies and bosses, read from the tuning files.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace collapse
{
	struct Stats
	{
		std::string Id;    // "Delver", "Wolf", "Golem": also the name used in Models.ini
		std::string Label; // shown to the player
		float Health = 1.f;
		float Damage = 1.f;
		float Range = 1.f;
		float Interval = 1.f;
		float Speed = 1.f;
		float Radius = 0.3f;
		float Projectile = 0.f;

		// Heroes
		float Digging = 0.f;
		float HealPower = 0.f;
		float HealEvery = 0.f;

		// Enemies and bosses
		Biome Home = Biome::Stone;
		float Share = 1.f;
		float Aggro = 0.f;
		int Xp = 0;

		// Bosses
		float SlamRadius = 0.f;
		float SlamDamage = 0.f;
		float SlamWindup = 0.f;
		float SlamEvery = 0.f;
		bool SlamAtHero = false;
		int VolleyShots = 0;
		float VolleyEvery = 0.f;
		int SummonCount = 0;
		float SummonEvery = 0.f;
		float EnrageAt = 0.f;
		float EnrageSpeed = 1.f;
	};

	struct Roster
	{
		std::vector<Stats> Heroes;
		std::vector<Stats> Enemies;
		std::vector<Stats> Bosses;

		static Roster Read(const Tuning& Tune);
		/** Picks an enemy that lives in Theme, weighted by Share. Returns an index into Enemies. */
		int PickEnemy(Biome Theme, Random& Rng) const;
		int BossFor(Biome Theme) const;
	};
}
