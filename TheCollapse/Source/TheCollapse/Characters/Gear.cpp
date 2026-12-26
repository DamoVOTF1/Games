#include "Characters/Gear.h"

#include <algorithm>

namespace collapse
{
	const char* TierName(Tier Which)
	{
		static const char* const Names[TierCount] = {"Common", "Rare", "Unique", "Legendary"};
		return Names[static_cast<int>(Which)];
	}

	WeaponKind WeaponKindNamed(const std::string& Name)
	{
		return Name == "Melee" ? WeaponKind::Melee : Name == "Bow" ? WeaponKind::Bow : Name == "Staff" ? WeaponKind::Staff : WeaponKind::Tool;
	}

	GearRules GearRules::Read(const Tuning& Tune)
	{
		static const char* const EffectNames[EffectCount] = {
			"Strength", "Constitution", "Intelligence", "Dexterity",
			"Health", "Damage", "Speed", "SpellPower", "Gold", "Xp", "LifeOnKill", "ManaOnKill", "Light", "SecondWind"};
		GearRules R;
		for (const std::string& Section : Tune.Sections("Weapons", "Weapon."))
		{
			WeaponDef W;
			W.Id = Section.substr(Section.find('.') + 1);
			W.Label = Tune.Text("Weapons", Section, "Label");
			W.Kind = WeaponKindNamed(Tune.Text("Weapons", Section, "Kind"));
			W.Damage = Tune.Number("Weapons", Section, "Damage");
			W.DamagePerPoint = Tune.Number("Weapons", Section, "DamagePerPoint");
			W.Range = Tune.Number("Weapons", Section, "Range");
			W.Interval = Tune.Number("Weapons", Section, "Interval");
			W.Projectile = Tune.Number("Weapons", Section, "Projectile");
			W.Blast = Tune.Number("Weapons", Section, "Blast");
			R.Weapons.push_back(W);
		}
		R.ClassWeapon = Tune.Number("Items", "Drops", "ClassWeapon");
		for (int I = 0; I < TierCount; ++I)
		{
			const std::string Section = std::string("Tier.") + TierName(static_cast<Tier>(I));
			R.Chance[I] = Tune.Number("Items", Section, "Chance");
			R.PerFloor[I] = Tune.Number("Items", Section, "PerFloor");
			R.Price[I] = Tune.Whole("Items", Section, "Price");
			R.GemPrice[I] = Tune.Whole("Items", Section, "GemPrice");
		}
		for (const std::string& Section : Tune.Sections("Items", "Item."))
		{
			ItemDef Item;
			Item.Id = Section.substr(Section.find('.') + 1);
			Item.Label = Tune.Text("Items", Section, "Label");
			Item.About = Tune.Text("Items", Section, "About");
			const std::string Rank = Tune.Text("Items", Section, "Tier");
			for (int I = 0; I < TierCount; ++I)
			{
				Item.Rank = Rank == TierName(static_cast<Tier>(I)) ? static_cast<Tier>(I) : Item.Rank;
			}
			if (Tune.Has("Items", Section, "Weapon"))
			{
				Item.Weapon = R.FindWeapon(Tune.Text("Items", Section, "Weapon"));
			}
			for (int I = 0; I < EffectCount; ++I)
			{
				Item.Effects[I] = Tune.Has("Items", Section, EffectNames[I]) ? Tune.Number("Items", Section, EffectNames[I]) : 0.f;
			}
			R.Items.push_back(Item);
		}
		return R;
	}

	int GearRules::FindWeapon(const std::string& Id) const
	{
		for (int I = 0; I < static_cast<int>(Weapons.size()); ++I)
		{
			if (Weapons[I].Id == Id)
			{
				return I;
			}
		}
		return -1;
	}

	int GearRules::RollDrop(float Floor, const std::vector<int>& Found, WeaponKind Favourite, Random& Rng) const
	{
		float Total = 0.f;
		float Weights[TierCount];
		for (int I = 0; I < TierCount; ++I)
		{
			Weights[I] = std::max(0.f, Chance[I] + PerFloor[I] * (Floor - 1.f));
			Total += Weights[I];
		}
		float Roll = Rng.Unit() * Total;
		int Rank = 0;
		while (Rank < TierCount - 1 && Roll >= Weights[Rank])
		{
			Roll -= Weights[Rank];
			++Rank;
		}
		std::vector<int> Fresh;
		std::vector<int> Any;
		for (int I = 0; I < static_cast<int>(Items.size()); ++I)
		{
			if (static_cast<int>(Items[I].Rank) == Rank)
			{
				Any.push_back(I);
				if (std::find(Found.begin(), Found.end(), I) == Found.end())
				{
					Fresh.push_back(I);
				}
			}
		}
		const std::vector<int>& From = Fresh.empty() ? Any : Fresh;
		const auto Weight = [&](int Item)
		{
			const int Weapon = Items[Item].Weapon;
			return Weapon >= 0 && Favourite != WeaponKind::Tool && Weapons[Weapon].Kind == Favourite ? ClassWeapon : 1.f;
		};
		float Left = 0.f;
		for (const int Item : From)
		{
			Left += Weight(Item);
		}
		Left *= Rng.Unit();
		for (const int Item : From)
		{
			Left -= Weight(Item);
			if (Left < 0.f)
			{
				return Item;
			}
		}
		return From.empty() ? -1 : From.back();
	}
}
