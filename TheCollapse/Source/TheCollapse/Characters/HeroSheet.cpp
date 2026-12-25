#include "Characters/HeroSheet.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	const char* AttributeName(int Which)
	{
		static const char* const Names[AttributeCount] = {"Strength", "Constitution", "Intelligence", "Dexterity"};
		return Names[Which];
	}

	HeroRules HeroRules::Read(const Tuning& Tune)
	{
		HeroRules R;
		for (const std::string& Section : Tune.Sections("Characters", "Hero."))
		{
			HeroStart H;
			H.Id = Section.substr(Section.find('.') + 1);
			H.Label = Tune.Text("Characters", Section, "Label");
			H.Speed = Tune.Number("Characters", Section, "Speed");
			H.Radius = Tune.Number("Characters", Section, "Radius");
			for (int I = 0; I < AttributeCount; ++I)
			{
				H.Points[I] = Tune.Whole("Characters", Section, AttributeName(I));
			}
			R.Starts.push_back(H);
		}
		for (const std::string& Section : Tune.Sections("Classes", "Class."))
		{
			ClassDef C;
			C.Id = Section.substr(Section.find('.') + 1);
			C.Label = Tune.Text("Classes", Section, "Label");
			C.About = Tune.Text("Classes", Section, "About");
			C.Weapon = Tune.Text("Classes", Section, "Weapon");
			C.Damage = Tune.Number("Classes", Section, "Damage");
			C.DamagePerPoint = Tune.Number("Classes", Section, "DamagePerPoint");
			C.Range = Tune.Number("Classes", Section, "Range");
			C.Interval = Tune.Number("Classes", Section, "Interval");
			C.Projectile = Tune.Number("Classes", Section, "Projectile");
			C.SpellPower = Tune.Number("Classes", Section, "SpellPower");
			const std::string From = Tune.Text("Classes", Section, "DamageFrom");
			for (int I = 0; I < AttributeCount; ++I)
			{
				C.Bonus[I] = Tune.Whole("Classes", Section, AttributeName(I));
				C.DamageFrom = From == AttributeName(I) ? I : C.DamageFrom;
			}
			R.Classes.push_back(C);
		}
		for (const std::string& Section : Tune.Sections("Spells", "Spell."))
		{
			SpellDef S;
			S.Id = Section.substr(Section.find('.') + 1);
			S.Label = Tune.Text("Spells", Section, "Label");
			const std::string Kind = Tune.Text("Spells", Section, "Kind");
			S.Kind = Kind == "Light" ? SpellKind::Light : Kind == "Heal" ? SpellKind::Heal : SpellKind::Bolt;
			S.Intelligence = Tune.Whole("Spells", Section, "Intelligence");
			S.Mana = Tune.Number("Spells", Section, "Mana");
			S.Wait = Tune.Number("Spells", Section, "Wait");
			S.Power = Tune.Number("Spells", Section, "Power");
			S.PowerPerPoint = Tune.Number("Spells", Section, "PowerPerPoint");
			S.Speed = Tune.Number("Spells", Section, "Speed");
			S.Radius = Tune.Number("Spells", Section, "Radius");
			R.Spells.push_back(S);
		}
		return R;
	}

	void HeroSheet::Refresh(const Tuning& Tune, const HeroRules& Rules, const Economy& Purse)
	{
		const char* Area = "Characters";
		const HeroStart& Body = Rules.Starts[Start];
		const ClassDef& Job = Rules.Classes[Class];
		const float Strength = static_cast<float>(Get(Attribute::Strength));
		const float Constitution = static_cast<float>(Get(Attribute::Constitution));
		const float Intelligence = static_cast<float>(Get(Attribute::Intelligence));
		const float Dexterity = static_cast<float>(Get(Attribute::Dexterity));

		Now.Id = Body.Id;
		Now.Label = Class == 0 ? Body.Label : Job.Label;
		Now.Radius = Body.Radius;
		Now.Speed = Body.Speed * (1.f + Purse.Bonus("Boots"));
		Now.Health = (Tune.Number(Area, "Constitution", "HealthBase") + Constitution * Tune.Number(Area, "Constitution", "HealthPerPoint")) *
			(1.f + Purse.Bonus("Armour"));
		Now.Damage = (Job.Damage + Job.DamagePerPoint * static_cast<float>(Points[Job.DamageFrom])) * (1.f + Purse.Bonus("Weapon"));
		Now.Range = Job.Range;
		Now.Interval = Job.Interval;
		Now.Projectile = Job.Projectile;

		Digging = (Tune.Number(Area, "Strength", "DigBase") + Strength * Tune.Number(Area, "Strength", "DigPerPoint")) * (1.f + Purse.Bonus("Pick"));
		MaxMana = Intelligence * Tune.Number(Area, "Intelligence", "ManaPerPoint");
		ManaBack = Intelligence * Tune.Number(Area, "Intelligence", "ManaBackPerPoint");
		MaxSprint = Tune.Number(Area, "Dexterity", "SprintBase") + Dexterity * Tune.Number(Area, "Dexterity", "SprintPerPoint");
		JumpWait = std::max(Tune.Number(Area, "Dexterity", "JumpWaitShortest"),
			Tune.Number(Area, "Dexterity", "JumpWaitBase") - Dexterity * Tune.Number(Area, "Dexterity", "JumpWaitLessPerPoint"));
		SpellIn.resize(Rules.Spells.size(), 0.f);
	}

	int HeroSheet::XpToLevel(const Tuning& Tune) const
	{
		return static_cast<int>(std::lround(Tune.Number("Characters", "Levelling", "FirstLevelXp") *
			std::pow(Tune.Number("Characters", "Levelling", "Growth"), static_cast<float>(Level - 1))));
	}

	float HeroSheet::SpellPower(const HeroRules& Rules, const SpellDef& Spell, const Economy& Purse) const
	{
		const float Plain = Spell.Power + Spell.PowerPerPoint * static_cast<float>(Get(Attribute::Intelligence));
		return Spell.Kind == SpellKind::Light ? Plain : Plain * Rules.Classes[Class].SpellPower * (1.f + Purse.Bonus("Weapon"));
	}
}
