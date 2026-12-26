// A hero's stats, class, level, spells and gear, and what they add up to.
#pragma once

#include "Characters/Gear.h"
#include "Characters/Roster.h"
#include "Characters/Skills.h"
#include "Economy/Economy.h"

namespace collapse
{
	enum class Attribute : uint8_t { Strength, Constitution, Intelligence, Dexterity };
	constexpr int AttributeCount = 4;
	const char* AttributeName(int Which);

	/** Someone you can start as: the numbers from a [Hero.*] section. */
	struct HeroStart
	{
		std::string Id;
		std::string Label;
		std::string Name; // what the boss cards call them
		int Points[AttributeCount] = {};
		float Speed = 1.f;
		float Radius = 0.3f;
	};

	struct ClassDef
	{
		std::string Id;
		std::string Label;
		std::string About;
		int Bonus[AttributeCount] = {};
		int Weapon = -1;     // one you are given, an index into GearRules::Weapons, or -1
		WeaponKind Kind = WeaponKind::Tool;
		float Mastery = 0.f; // extra damage with that kind of weapon
		float SpellPower = 1.f;
	};

	enum class SpellKind : uint8_t { Bolt, Burst, Light, Heal };

	struct SpellDef
	{
		std::string Id;
		std::string Label;
		SpellKind Kind = SpellKind::Bolt;
		int Intelligence = 0;
		float Mana = 0.f;
		float Wait = 0.f;
		float Power = 0.f;
		float PowerPerPoint = 0.f;
		float Speed = 0.f;
		float Radius = 0.f;
	};

	/** Everything a hero can be, from Characters.ini, Classes.ini, Spells.ini, Weapons.ini and Items.ini. */
	struct HeroRules
	{
		std::vector<HeroStart> Starts;
		std::vector<ClassDef> Classes; // the first one is what everyone is before choosing
		std::vector<SpellDef> Spells;
		GearRules Gear;
		SkillRules Skills;

		static HeroRules Read(const Tuning& Tune);
	};

	constexpr int WeaponSlots = 4;

	/** One player's hero. */
	struct HeroSheet
	{
		int Start = 0;
		int Class = 0; // index into HeroRules::Classes; 0 = not chosen yet
		int Points[AttributeCount] = {};
		int Level = 1;
		int Xp = 0;
		int Unspent = 0;
		int Weapons[WeaponSlots] = {-1, -1, -1, -1}; // indexes into GearRules::Weapons
		int Held = 0;                                // which slot is in use
		std::vector<int> Charms;                     // indexes into GearRules::Items
		std::vector<int> Found;                      // every item so far, even ones since replaced

		std::vector<SkillProgress> Skills;           // one for each of SkillRules::All

		float Mana = 0.f;
		float SprintLeft = 0.f;
		bool Winded = false; // sprinted to nothing; has to get some back first
		float UltimateIn = 0.f; // seconds until the next one
		std::vector<float> SpellIn; // seconds until each spell is ready

		// Worked out from the above by Refresh.
		Stats Now;
		int Extra[AttributeCount] = {}; // points from charms
		float Digging = 0.f;
		float MaxMana = 0.f;
		float ManaBack = 0.f;
		float MaxSprint = 0.f;
		float JumpWait = 0.f;

		/** Points in a stat, including those from charms. */
		int Get(Attribute Which) const { return Points[static_cast<int>(Which)] + Extra[static_cast<int>(Which)]; }
		/** Total of one effect over all charms. */
		float Charm(const HeroRules& Rules, Effect Which) const;
		/** Damage per hit with a weapon, all bonuses included. */
		float WeaponDamage(const HeroRules& Rules, const Economy& Purse, int Weapon) const;
		WeaponKind HeldKind(const HeroRules& Rules) const { return Weapons[Held] >= 0 ? Rules.Gear.Weapons[Weapons[Held]].Kind : WeaponKind::Tool; }
		/** Damage a second with what is in a slot, or -1 if it is empty. */
		float Worth(const HeroRules& Rules, const Economy& Purse, int Slot) const;
		/** True if this exact item is carried now. */
		bool Has(const HeroRules& Rules, int Item) const;
		/** Puts a weapon in a free slot, or in place of the weakest one. Returns the slot. */
		int TakeWeapon(const HeroRules& Rules, const Economy& Purse, int Weapon);
		/** Works out the numbers above, including shop upgrades. */
		void Refresh(const Tuning& Tune, const HeroRules& Rules, const Economy& Purse);
		int XpToLevel(const Tuning& Tune) const;
		float SpellPower(const HeroRules& Rules, const SpellDef& Spell, const Economy& Purse) const;
	};
}
