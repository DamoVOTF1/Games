// Weapons, and the items monsters and bosses drop.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace collapse
{
	enum class WeaponKind : uint8_t { Tool, Melee, Bow, Staff };
	WeaponKind WeaponKindNamed(const std::string& Name);

	struct WeaponDef
	{
		std::string Id;
		std::string Label;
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
		int Price[TierCount] = {};    // gold
		int GemPrice[TierCount] = {};
		float ClassWeapon = 1.f; // how much likelier a weapon for your class is

		static GearRules Read(const Tuning& Tune);
		int FindWeapon(const std::string& Id) const;
		/** Rolls a drop. Things already Found only come up again once their tier has run out.
		    Weapons of the Favourite kind come up more often; Tool means no favourite. */
		int RollDrop(float Floor, const std::vector<int>& Found, WeaponKind Favourite, Random& Rng) const;
	};
}
