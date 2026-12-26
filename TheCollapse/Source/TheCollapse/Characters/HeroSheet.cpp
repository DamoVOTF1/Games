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
		R.Gear = GearRules::Read(Tune);
		R.Skills = SkillRules::Read(Tune);
		for (const std::string& Section : Tune.Sections("Characters", "Hero."))
		{
			HeroStart H;
			H.Id = Section.substr(Section.find('.') + 1);
			H.Label = Tune.Text("Characters", Section, "Label");
			H.Name = Tune.Text("Characters", Section, "Name");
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
			C.Weapon = R.Gear.FindWeapon(Tune.Text("Classes", Section, "Weapon"));
			C.Kind = WeaponKindNamed(Tune.Text("Classes", Section, "Kind"));
			C.Mastery = Tune.Number("Classes", Section, "Mastery");
			C.SpellPower = Tune.Number("Classes", Section, "SpellPower");
			for (int I = 0; I < AttributeCount; ++I)
			{
				C.Bonus[I] = Tune.Whole("Classes", Section, AttributeName(I));
			}
			R.Classes.push_back(C);
		}
		for (const std::string& Section : Tune.Sections("Spells", "Spell."))
		{
			SpellDef S;
			S.Id = Section.substr(Section.find('.') + 1);
			S.Label = Tune.Text("Spells", Section, "Label");
			const std::string Kind = Tune.Text("Spells", Section, "Kind");
			S.Kind = Kind == "Light" ? SpellKind::Light : Kind == "Heal" ? SpellKind::Heal : Kind == "Burst" ? SpellKind::Burst : SpellKind::Bolt;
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
		for (int I = 0; I < AttributeCount; ++I)
		{
			Extra[I] = static_cast<int>(std::lround(Charm(Rules, static_cast<Effect>(I))));
		}
		const float Strength = static_cast<float>(Get(Attribute::Strength));
		const float Constitution = static_cast<float>(Get(Attribute::Constitution));
		const float Intelligence = static_cast<float>(Get(Attribute::Intelligence));
		const float Dexterity = static_cast<float>(Get(Attribute::Dexterity));

		Now.Id = Body.Id;
		Now.Label = Class == 0 ? Body.Label : Job.Label;
		Now.Radius = Body.Radius;
		Now.Speed = Body.Speed * (1.f + Purse.Bonus("Boots") + Charm(Rules, Effect::Speed));
		Now.Health = (Tune.Number(Area, "Constitution", "HealthBase") + Constitution * Tune.Number(Area, "Constitution", "HealthPerPoint")) *
			(1.f + Purse.Bonus("Armour") + Charm(Rules, Effect::Health));
		const int InHand = Weapons[Held];
		if (InHand >= 0)
		{
			const WeaponDef& Weapon = Rules.Gear.Weapons[InHand];
			Now.Damage = WeaponDamage(Rules, Purse, InHand);
			Now.Range = Weapon.Range;
			Now.Interval = Weapon.Interval;
			Now.Projectile = Weapon.Projectile;
			Now.Blast = Weapon.Blast;
		}

		Digging = (Tune.Number(Area, "Strength", "DigBase") + Strength * Tune.Number(Area, "Strength", "DigPerPoint")) * (1.f + Purse.Bonus("Pick"));
		MaxMana = Intelligence * Tune.Number(Area, "Intelligence", "ManaPerPoint");
		ManaBack = Intelligence * Tune.Number(Area, "Intelligence", "ManaBackPerPoint");
		MaxSprint = Tune.Number(Area, "Dexterity", "SprintBase") + Dexterity * Tune.Number(Area, "Dexterity", "SprintPerPoint");
		JumpWait = std::max(Tune.Number(Area, "Dexterity", "JumpWaitShortest"),
			Tune.Number(Area, "Dexterity", "JumpWaitBase") - Dexterity * Tune.Number(Area, "Dexterity", "JumpWaitLessPerPoint"));
		Skills.resize(Rules.Skills.All.size());
		SpellIn.resize(Rules.Spells.size(), 0.f);
	}

	float HeroSheet::Charm(const HeroRules& Rules, Effect Which) const
	{
		float Total = 0.f;
		for (const int Item : Charms)
		{
			Total += Rules.Gear.Items[Item].Effects[static_cast<int>(Which)];
		}
		return Total;
	}

	float HeroSheet::WeaponDamage(const HeroRules& Rules, const Economy& Purse, int Weapon) const
	{
		const WeaponDef& W = Rules.Gear.Weapons[Weapon];
		if (W.Kind == WeaponKind::Tool)
		{
			return W.Damage;
		}
		const Attribute Behind = W.Kind == WeaponKind::Bow ? Attribute::Dexterity : W.Kind == WeaponKind::Staff ? Attribute::Intelligence : Attribute::Strength;
		const ClassDef& Job = Rules.Classes[Class];
		return (W.Damage + W.DamagePerPoint * static_cast<float>(Get(Behind))) *
			(1.f + Purse.Bonus("Weapon") + Charm(Rules, Effect::Damage) + (Job.Kind == W.Kind ? Job.Mastery : 0.f));
	}

	float HeroSheet::Worth(const HeroRules& Rules, const Economy& Purse, int Slot) const
	{
		return Weapons[Slot] < 0 ? -1.f : WeaponDamage(Rules, Purse, Weapons[Slot]) / Rules.Gear.Weapons[Weapons[Slot]].Interval;
	}

	bool HeroSheet::Has(const HeroRules& Rules, int Item) const
	{
		const int Weapon = Rules.Gear.Items[Item].Weapon;
		return Weapon >= 0 ? std::find(Weapons, Weapons + WeaponSlots, Weapon) != Weapons + WeaponSlots
			: std::find(Charms.begin(), Charms.end(), Item) != Charms.end();
	}

	int HeroSheet::TakeWeapon(const HeroRules& Rules, const Economy& Purse, int Weapon)
	{
		int Slot = 0;
		float Weakest = 1e18f;
		for (int I = 0; I < WeaponSlots; ++I)
		{
			if (Weapons[I] == Weapon)
			{
				return I;
			}
			if (Worth(Rules, Purse, I) < Weakest)
			{
				Weakest = Worth(Rules, Purse, I);
				Slot = I;
			}
		}
		Weapons[Slot] = Weapon;
		return Slot;
	}

	int HeroSheet::XpToLevel(const Tuning& Tune) const
	{
		return static_cast<int>(std::lround(Tune.Number("Characters", "Levelling", "FirstLevelXp") *
			std::pow(Tune.Number("Characters", "Levelling", "Growth"), static_cast<float>(Level - 1))));
	}

	float HeroSheet::SpellPower(const HeroRules& Rules, const SpellDef& Spell, const Economy& Purse) const
	{
		const float Plain = Spell.Power + Spell.PowerPerPoint * static_cast<float>(Get(Attribute::Intelligence));
		return Spell.Kind == SpellKind::Light ? Plain : Plain * Rules.Classes[Class].SpellPower *
			(1.f + Purse.Bonus("Weapon") + Charm(Rules, Effect::SpellPower));
	}
}
