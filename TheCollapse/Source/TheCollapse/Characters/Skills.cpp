#include "Characters/Skills.h"
#include "Rules/Exact.h"

#include <cmath>

namespace collapse
{
	SkillRules SkillRules::Read(const Tuning& Tune)
	{
		const char* Area = "Skills";
		SkillRules R;
		R.FirstKills = Tune.Number(Area, "Levels", "FirstKills");
		R.Growth = Tune.Number(Area, "Levels", "Growth");
		R.BossWorth = Tune.Whole(Area, "Levels", "BossWorth");
		R.MostDamage = Tune.Number(Area, "Levels", "MostDamage");
		R.Curve = Tune.Number(Area, "Levels", "Curve");
		R.Grows = Tune.Whole(Area, "Levels", "Grows");
		R.GrowsAgain = Tune.Whole(Area, "Levels", "GrowsAgain");
		R.Ultimate = Tune.Whole(Area, "Levels", "Ultimate");
		R.ReachPerLook = Tune.Number(Area, "Levels", "ReachPerLook");
		R.UltimateEvery = Tune.Number(Area, "Levels", "UltimateEvery");
		R.HoldTime = Tune.Number(Area, "Levels", "HoldTime");
		R.StandTime = Tune.Number(Area, "Levels", "StandTime");
		R.BareShows = Tune.Whole(Area, "Unarmed", "Shows");
		R.BareBrawler = Tune.Whole(Area, "Unarmed", "Brawler");
		R.BarePerLevel = Tune.Number(Area, "Unarmed", "PerLevel");
		R.BareLabel = Tune.Text(Area, "Unarmed", "Label");
		R.BareAbout = Tune.Text(Area, "Unarmed", "About");
		R.BrawlerAbout = Tune.Text(Area, "Unarmed", "BrawlerAbout");
		for (const std::string& Section : Tune.Sections(Area, "Skill."))
		{
			SkillDef S;
			S.Id = Section.substr(Section.find('.') + 1);
			const std::string When = Tune.Text(Area, Section, "When");
			S.When = When == "Leap" ? SkillWhen::Leap : When == "Run" ? SkillWhen::Run : When == "Held" ? SkillWhen::Held
				: When == "Retreat" ? SkillWhen::Retreat : When == "Still" ? SkillWhen::Still : SkillWhen::Air;
			S.Melee = Tune.Text(Area, Section, "Melee");
			S.Bow = Tune.Text(Area, Section, "Bow");
			S.Staff = Tune.Text(Area, Section, "Staff");
			S.Final = Tune.Text(Area, Section, "Final");
			S.About = Tune.Text(Area, Section, "About");
			S.Power = Tune.Number(Area, Section, "Power");
			const std::string Shape = Tune.Text(Area, Section, "Shape");
			S.Shape = Shape == "Line" ? SkillShape::Line : Shape == "Fan" ? SkillShape::Fan : SkillShape::Ring;
			S.Size = Tune.Number(Area, Section, "Size");
			S.Share = Tune.Number(Area, Section, "Share");
			R.All.push_back(S);
		}
		return R;
	}

	int SkillRules::Find(SkillWhen When) const
	{
		for (size_t I = 0; I < All.size(); ++I)
		{
			if (All[I].When == When)
			{
				return static_cast<int>(I);
			}
		}
		return -1;
	}

	int SkillRules::KillsFor(int Level) const
	{
		return Level >= Ultimate ? 0 : static_cast<int>(std::lround(FirstKills * Exact::Pow(Growth, static_cast<float>(Level - 1))));
	}

	float SkillRules::Times(int Level) const
	{
		return Level <= 0 ? 1.f : 1.f + MostDamage * Exact::Pow(static_cast<float>(Level) / static_cast<float>(Ultimate), Curve);
	}
}
