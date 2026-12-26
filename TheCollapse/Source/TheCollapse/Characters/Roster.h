// Combat numbers for anything that fights, and the enemies and bosses from the tuning files.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace collapse
{
	enum class BossStyle : uint8_t { Golem, Brood, Charger, Hollow, Furnace, Shade, Couch };

	struct Stats
	{
		std::string Id;    // "Male", "Wolf", "Golem": also the name used in Models.ini
		std::string Label; // shown to the player
		float Health = 1.f;
		float Damage = 1.f;
		float Range = 1.f;
		float Interval = 1.f;
		float Speed = 1.f;
		float Radius = 0.3f;
		float Projectile = 0.f;
		float Blast = 0.f;

		// Enemies and bosses
		Biome Home = Biome::Stone; // enemies only
		float Share = 1.f;
		float Aggro = 0.f;
		int Xp = 0;
		float Chill = 0.f; // seconds of each that whoever it hits is left with
		float Burn = 0.f;
		float Windup = 0.f; // seconds of showing its teeth before a bite

		// Bosses. The last few mean something different for each style.
		BossStyle Style = BossStyle::Golem;
		std::string About;   // for the card that comes up when the fight starts
		int Lives = 0;       // how many times it gets back up
		std::string Summons; // an enemy, or empty for any that live here
		float Guard = 1.f;   // share of ordinary damage that gets through
		float SpecialEvery = 0.f;
		float SpecialTime = 0.f;
		float SpecialPower = 0.f;
		float Weakness = 0.f;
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
		std::vector<Stats> Enemies;
		std::vector<Stats> Bosses;

		static Roster Read(const Tuning& Tune);
		/** Picks an enemy that lives in Theme, weighted by Share. Returns an index into Enemies. */
		/** One of those that live there. Only means just that one, whatever else does. */
		int PickEnemy(Biome Theme, Random& Rng, const std::string& Only = {}) const;
		int FindEnemy(const std::string& Id) const;
	};
}
