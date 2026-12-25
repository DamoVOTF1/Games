// A hero's stats, class, level and spells, and what they add up to.
#pragma once

#include "Characters/Roster.h"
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
		int Points[AttributeCount] = {};
		float Speed = 1.f;
		float Radius = 0.3f;
	};

	struct ClassDef
	{
		std::string Id;
		std::string Label;
		std::string About;
		std::string Weapon; // what the model holds
		int Bonus[AttributeCount] = {};
		int DamageFrom = 0; // which attribute
		float Damage = 0.f;
		float DamagePerPoint = 0.f;
		float Range = 1.f;
		float Interval = 1.f;
		float Projectile = 0.f;
		float SpellPower = 1.f;
	};

	enum class SpellKind : uint8_t { Bolt, Light, Heal };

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

	/** Everything a hero can be, from Characters.ini, Classes.ini and Spells.ini. */
	struct HeroRules
	{
		std::vector<HeroStart> Starts;
		std::vector<ClassDef> Classes; // the first one is what everyone is before choosing
		std::vector<SpellDef> Spells;

		static HeroRules Read(const Tuning& Tune);
	};

	/** One player's hero. */
	struct HeroSheet
	{
		int Start = 0;
		int Class = 0; // index into HeroRules::Classes; 0 = not chosen yet
		int Points[AttributeCount] = {};
		int Level = 1;
		int Xp = 0;
		int Unspent = 0;

		float Mana = 0.f;
		float SprintLeft = 0.f;
		bool Winded = false; // sprinted to nothing; has to get some back first
		std::vector<float> SpellIn; // seconds until each spell is ready

		// Worked out from the above by Refresh.
		Stats Now;
		float Digging = 0.f;
		float MaxMana = 0.f;
		float ManaBack = 0.f;
		float MaxSprint = 0.f;
		float JumpWait = 0.f;

		int Get(Attribute Which) const { return Points[static_cast<int>(Which)]; }
		/** Works out the numbers above, including shop upgrades. */
		void Refresh(const Tuning& Tune, const HeroRules& Rules, const Economy& Purse);
		int XpToLevel(const Tuning& Tune) const;
		float SpellPower(const HeroRules& Rules, const SpellDef& Spell, const Economy& Purse) const;
	};
}
