// Attacks a hero learns by killing things in a particular way. Nothing in the game says how: please keep it that way.
#pragma once

#include "Characters/Gear.h"

namespace collapse
{
	/** What you have to be doing for an attack to count. */
	enum class SkillWhen : uint8_t { Air, Leap, Run, Held, Retreat, Still };
	enum class SkillShape : uint8_t { Ring, Line, Fan };

	struct SkillDef
	{
		std::string Id;
		SkillWhen When = SkillWhen::Air;
		std::string Melee;
		std::string Bow;
		std::string Staff;
		std::string Final; // what it is called once it is an ultimate
		std::string About; // what somebody thought of it
		float Power = 1.f;
		SkillShape Shape = SkillShape::Ring;
		float Size = 1.f;
		float Share = 1.f;

		const std::string& Name(WeaponKind Kind) const { return Kind == WeaponKind::Bow ? Bow : Kind == WeaponKind::Staff ? Staff : Melee; }
	};

	/** How far one hero has got with one skill. Level 0 = not learnt. */
	struct SkillProgress
	{
		int Level = 0;
		int Kills = 0; // since the last level
	};

	/** Everything in Skills.ini. */
	struct SkillRules
	{
		std::vector<SkillDef> All;
		float FirstKills = 5.f;
		float Growth = 1.f;
		int BossWorth = 1;
		float MostDamage = 0.f;
		float Curve = 1.f;
		int Grows = 3;
		int GrowsAgain = 6;
		int Ultimate = 10;
		float ReachPerLook = 0.f;
		float UltimateEvery = 0.f;
		float HoldTime = 1.f;
		float StandTime = 1.f;
		// Bare hands, where the level is the number of kills.
		int BareShows = 10;
		int BareBrawler = 15;
		float BarePerLevel = 0.f;
		std::string BareLabel;
		std::string BareAbout;
		std::string BrawlerAbout;

		static SkillRules Read(const Tuning& Tune);
		int Find(SkillWhen When) const;
		/** Kills to get from this level to the next, or 0 at the last one. */
		int KillsFor(int Level) const;
		/** What a skill multiplies damage by, from its level alone. */
		float Times(int Level) const;
		/** 0 to 3: how grand it looks. 3 is the ultimate. */
		int Look(int Level) const { return Level >= Ultimate ? 3 : Level >= GrowsAgain ? 2 : Level >= Grows ? 1 : 0; }
	};
}
