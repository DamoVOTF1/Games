// Weapons, and the items bosses drop.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace collapse
{
	enum class WeaponKind : uint8_t { Melee, Bow, Staff };

	struct WeaponDef
	{
		std::string Id;
		std::string Label;
		std::string Look; // what the model holds
		std::string Tint;
		WeaponKind Kind = WeaponKind::Melee;
		float Damage = 0.f;
		float DamagePerPoint = 0.f;
		float Range = 1.f;
		float Interval = 1.f;
		float Projectile = 0.f;
		float Blast = 0.f;
	};

	enum class Tier : uint8_t { Common, Rare, Unique, Legendary };
	constexpr int TierCount = 4;
	const char* TierName(Tier Which);

	/** What a charm can do. The first four match Attribute. */
	enum class Effect : uint8_t
	{
		Strength, Constitution, Intelligence, Dexterity,
		Health, Damage, Speed, SpellPower, Gold, Xp, LifeOnKill, ManaOnKill, Light, SecondWind
	};
	constexpr int EffectCount = 14;

	struct ItemDef
	{
		std::string Id;
		std::string Label;
		std::string About;
		Tier Rank = Tier::Common;
		int Weapon = -1; // index into GearRules::Weapons, or -1 for a charm
		float Effects[EffectCount] = {};
	};

	/** Everything in Weapons.ini and Items.ini. */
	struct GearRules
	{
		std::vector<WeaponDef> Weapons;
		std::vector<ItemDef> Items;
		float Chance[TierCount] = {};
		float PerFloor[TierCount] = {};

		static GearRules Read(const Tuning& Tune);
		int FindWeapon(const std::string& Id) const;
		/** Rolls a boss drop. Things already Found only come up again once their tier has run out. */
		int RollDrop(int Floor, const std::vector<int>& Found, Random& Rng) const;
	};
}
