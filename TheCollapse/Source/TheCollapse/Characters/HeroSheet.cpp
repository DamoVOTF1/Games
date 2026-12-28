#include "Characters/HeroSheet.h"
#include "Rules/Exact.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace collapse
{
	const char* AttributeName(int Which)
	{
		static const char* const Names[AttributeCount] = {"Strength", "Constitution", "Intelligence", "Dexterity"};
		return Names[Which];
	}

	SpellKind SpellKindNamed(const std::string& Name)
	{
		static const char* const Names[] = {"Bolt", "Burst", "Chain", "Rain", "Storm", "Heal", "Shield", "Safe", "Haste", "Blink", "Tunnel", "Slow", "Light", "Find", "Arrows", "Hop", "Anywhere", "Start", "Leave"};
		return static_cast<SpellKind>(std::find(std::begin(Names), std::end(Names) - 1, Name) - std::begin(Names));
	}

	/** The parts of a list with commas in between. */
	static std::vector<std::string> Listed(const std::string& Text)
	{
		std::vector<std::string> Out;
		std::istringstream Parts(Text);
		for (std::string Part; std::getline(Parts, Part, ',');)
		{
			Out.push_back(Part);
		}
		return Out;
	}

	HeroRules HeroRules::Read(const Tuning& Tune)
	{
		HeroRules R;
		R.Narrators = Listed(Tune.Text("Gameplay", "Intro", "Narrators"));
		R.Gear = GearRules::Read(Tune);
		R.Skills = SkillRules::Read(Tune);
		for (const std::string& Section : Tune.Sections("Characters", "Hero."))
		{
			HeroStart H;
			H.Id = Section.substr(Section.find('.') + 1);
			H.Label = Tune.Text("Characters", Section, "Label");
			H.Wakes = Listed(Tune.Text("Characters", Section, "Wakes"));
			H.Warms = Tune.Text("Characters", Section, "Warms");
			H.Burns = Tune.Text("Characters", Section, "Burns");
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
			C.Gift = R.Gear.FindItem(Tune.Text("Classes", Section, "Gift"));
			const std::vector<std::string> Spells = Tune.Sections("Spells", "Spell.");
			const auto Taught = std::find(Spells.begin(), Spells.end(), "Spell." + Tune.Text("Classes", Section, "Teaches"));
			C.Spell = Taught == Spells.end() ? -1 : static_cast<int>(Taught - Spells.begin());
			for (const std::string& Step : Listed(Tune.Text("Classes", Section, "Learns")))
			{
				const size_t Colon = Step.find(':');
				const auto Which = Colon == std::string::npos ? Spells.end() : std::find(Spells.begin(), Spells.end(), "Spell." + Step.substr(Colon + 1));
				if (Which != Spells.end())
				{
					C.Learns.push_back({std::atoi(Step.c_str()), static_cast<int>(Which - Spells.begin())});
				}
			}
			C.Kind = WeaponKindNamed(Tune.Text("Classes", Section, "Kind"));
			C.Mastery = Tune.Number("Classes", Section, "Mastery");
			C.SpellPower = Tune.Number("Classes", Section, "SpellPower");
			C.Secret = Tune.Whole("Classes", Section, "Secret") != 0;
			C.Fists = Tune.Number("Classes", Section, "Fists");
			R.Brawler = C.Id == Tune.Text("Skills", "Unarmed", "Class") ? static_cast<int>(R.Classes.size()) : R.Brawler;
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
			S.About = Tune.Text("Spells", Section, "About");
			S.Kind = SpellKindNamed(Tune.Text("Spells", Section, "Kind"));
			S.Rank = TierNamed(Tune.Text("Spells", Section, "Tier"));
			S.Intelligence = Tune.Whole("Spells", Section, "Intelligence");
			S.Mana = Tune.Number("Spells", Section, "Mana");
			S.Wait = Tune.Number("Spells", Section, "Wait");
			S.Power = Tune.Number("Spells", Section, "Power");
			S.PowerPerPoint = Tune.Number("Spells", Section, "PowerPerPoint");
			// Each kind has only some of these.
			const auto Extra = [&](const char* Key, float Without) { return Tune.Has("Spells", Section, Key) ? Tune.Number("Spells", Section, Key) : Without; };
			S.Speed = Extra("Speed", 10.f);
			S.Radius = Extra("Radius", 0.f);
			S.Reach = Extra("Reach", 0.f);
			S.Spread = Extra("Spread", 0.f);
			S.Count = static_cast<int>(Extra("Count", 1.f));
			S.Delay = Extra("Delay", 0.f);
			S.Span = Extra("Span", 0.f);
			S.Chill = Extra("Chill", 0.f);
			S.Drain = Extra("Drain", 0.f);
			S.Burn = Extra("Burn", 0.f);
			S.Push = Extra("Push", 0.f);
			S.Breaks = Extra("Breaks", 0.f);
			S.Scorch = Extra("Scorch", 0.f);
			R.Spells.push_back(S);
		}
		return R;
	}

	void HeroSheet::Refresh(const Tuning& Tune, const HeroRules& Rules)
	{
		const char* Area = "Characters";
		const HeroStart& Body = Rules.Starts[Start];
		const ClassDef& Job = Rules.Classes[Class];
		Honed.resize(Rules.Gear.Items.size(), 0);
		ItemSkills = 0;
		int PlainHealth = 0;
		std::fill(Extra, Extra + AttributeCount, 0);
		const auto Use = [&](int Item)
		{
			if (Item < 0)
			{
				return;
			}
			const ItemDef& What = Rules.Gear.Items[Item];
			PlainHealth += What.Health;
			for (int I = 0; I < AttributeCount; ++I)
			{
				Extra[I] += What.Points[I];
			}
			Extra[What.Best()] += What.Weapon < 0 ? Honed[Item] : 0;
			for (const ItemSkill Own : What.Skills)
			{
				ItemSkills |= uint64_t{1} << static_cast<int>(Own);
			}
		};
		std::for_each(Worn, Worn + WornPlaces, Use);
		Use(InHand(Rules).Item);
		const float Strength = static_cast<float>(Get(Attribute::Strength));
		const float Constitution = static_cast<float>(Get(Attribute::Constitution));
		const float Intelligence = static_cast<float>(Get(Attribute::Intelligence));
		const float Dexterity = static_cast<float>(Get(Attribute::Dexterity));

		Now.Id = Body.Id;
		Now.Label = Class == 0 ? Body.Label : Job.Label;
		Now.Radius = Body.Radius;
		Now.Speed = Body.Speed * (1.f + (Can(ItemSkill::BitJittery) ? Tune.Number("ItemSkills", "ItemSkill.BitJittery", "Speed") : 0.f));
		Now.Health = Tune.Number(Area, "Constitution", "HealthBase") + Constitution * Tune.Number(Area, "Constitution", "HealthPerPoint") + static_cast<float>(PlainHealth);
		const WeaponDef& Weapon = InHand(Rules);
		Now.Damage = WeaponDamage(Rules, Weapons[Held] >= 0 ? Weapons[Held] : Rules.Gear.Fists);
		Now.Range = Weapon.Range;
		Now.Interval = Weapon.Interval;
		Now.Projectile = Weapon.Projectile;
		Now.Blast = Weapon.Blast;
		if (Empty && Weapon.Kind == WeaponKind::Bow)
		{
			// Out of breath, so it takes a good while to pull it back.
			Now.Interval *= Tune.Number("Weapons", "Empty", "Tired");
		}
		else if (Empty)
		{
			// Nothing left to shoot with, but it is still a stick.
			const char* Club = "Empty";
			Now.Damage = (Weapon.Damage + Weapon.DamagePerPoint * Strength) * Tune.Number("Weapons", Club, "Share");
			Now.Range = Tune.Number("Weapons", Club, "Range");
			Now.Interval = Tune.Number("Weapons", Club, "Interval");
			Now.Projectile = Now.Blast = 0.f;
		}

		Digging = (Tune.Number(Area, "Strength", "DigBase") + Strength * Tune.Number(Area, "Strength", "DigPerPoint"));
		MaxMana = Intelligence * Tune.Number(Area, "Intelligence", "ManaPerPoint");
		ManaBack = Intelligence * Tune.Number(Area, "Intelligence", "ManaBackPerPoint");
		HealthBack = Tune.Number(Area, "Strength", "HealthBack") + std::max(0.f, Strength - Tune.Number(Area, "Strength", "HealthBackFrom")) * Tune.Number(Area, "Strength", "HealthBackPerPoint");
		HealthBack *= Can(ItemSkill::WorkingFromHome) ? Tune.Number("ItemSkills", "ItemSkill.WorkingFromHome", "Times") : 1.f;
		MaxSprint = Tune.Number(Area, "Dexterity", "SprintBase") + Dexterity * Tune.Number(Area, "Dexterity", "SprintPerPoint");
		SprintBack = Tune.Number("Gameplay", "Sprint", "Recovery") + Dexterity * Tune.Number(Area, "Dexterity", "SprintBackPerPoint");
		const Attribute Stomach[2] = {Attribute::Constitution, Attribute::Intelligence};
		for (int I = 0; I < 2; ++I)
		{
			PotionWait[I] = std::max(Tune.Number("Items", "Potions", "LeastWait"),
				Tune.Number("Items", "Potions", "Wait") - static_cast<float>(Get(Stomach[I])) * Tune.Number("Items", "Potions", "LessPerPoint"));
			PotionWait[I] *= Can(ItemSkill::GetWellSoon) ? 1.f - Tune.Number("ItemSkills", "ItemSkill.GetWellSoon", "Share") : 1.f;
		}
		const int Guts = Get(Attribute::Constitution);
		PotionCharges = 1 + (Guts >= Tune.Whole("Items", "Potions", "SecondAt") ? 1 : 0) + (Guts >= Tune.Whole("Items", "Potions", "ThirdAt") ? 1 : 0);
		JumpCost = std::max(Tune.Number(Area, "Dexterity", "JumpCostLeast"),
			Tune.Number(Area, "Dexterity", "JumpCost") - Dexterity * Tune.Number(Area, "Dexterity", "JumpCostLessPerPoint"));
		Skills.resize(Rules.Skills.All.size());
		SpellIn.resize(Rules.Spells.size(), 0.f);
		Known.resize(Rules.Spells.size(), false);
		Scrolls.resize(Rules.Spells.size(), 0);
		Potions.resize(Rules.Gear.Items.size(), 0);
	}

	HeroSheet HeroSheet::Wearing(const Tuning& Tune, const HeroRules& Rules, int Item, int& Old) const
	{
		HeroSheet Then = *this;
		Then.Empty = false;
		Then.Bag.assign(1, Item);
		Then.Equip(Rules, 0);
		Then.Refresh(Tune, Rules);
		Old = Then.Bag.empty() ? -1 : Then.Bag[0];
		return Then;
	}

	float HeroSheet::WeaponDamage(const HeroRules& Rules, int Weapon) const
	{
		const WeaponDef& W = Rules.Gear.Weapons[Weapon];
		if (Weapon == Rules.Gear.Fists)
		{
			const float PerPoint = Rules.Classes[Class].Fists;
			const int Levels = std::max(0, Punched - Rules.Skills.BareShows + 1);
			return PerPoint > 0.f ? PerPoint * static_cast<float>(Get(Attribute::Strength)) : W.Damage + Rules.Skills.BarePerLevel * static_cast<float>(Levels);
		}
		if (W.Kind == WeaponKind::Tool)
		{
			return W.Damage;
		}
		const Attribute Behind = W.Kind == WeaponKind::Bow ? Attribute::Dexterity : W.Kind == WeaponKind::Staff ? Attribute::Intelligence : Attribute::Strength;
		const ClassDef& Job = Rules.Classes[Class];
		return (W.Damage + W.DamagePerPoint * static_cast<float>(Get(Behind))) *
			(1.f + (Job.Kind == W.Kind ? Job.Mastery : 0.f)) *
			(1.f + (W.Item >= 0 && W.Item < static_cast<int>(Honed.size()) ? Rules.Gear.HoneDamage * static_cast<float>(Honed[W.Item]) : 0.f));
	}

	float HeroSheet::Worth(const HeroRules& Rules, int Slot) const
	{
		return Weapons[Slot] < 0 ? -1.f : WeaponDamage(Rules, Weapons[Slot]) / Rules.Gear.Weapons[Weapons[Slot]].Interval;
	}

	bool HeroSheet::Beats(const HeroRules& Rules, int New, int Old) const
	{
		if (New < 0 || New == Old || Weapons[New] < 0 || (Weapons[Old] < 0 && LikesFists(Rules)))
		{
			return false;
		}
		const bool Suits = Class <= 0 || Rules.Gear.Weapons[Weapons[New]].Kind == Rules.Classes[Class].Kind;
		return Weapons[Old] < 0 || (Suits && Worth(Rules, New) > Worth(Rules, Old));
	}

	bool HeroSheet::Carries(const HeroRules& Rules, int Item) const
	{
		const int Weapon = Rules.Gear.Items[Item].Weapon;
		return (Weapon >= 0 && std::find(Weapons, Weapons + QuickSlots, Weapon) != Weapons + QuickSlots) ||
			std::find(Worn, Worn + WornPlaces, Item) != Worn + WornPlaces || std::find(Bag.begin(), Bag.end(), Item) != Bag.end();
	}

	bool HeroSheet::Has(const HeroRules& Rules, int Item) const
	{
		const ItemDef& What = Rules.Gear.Items[Item];
		if (What.Spell >= 0)
		{
			return !What.Scroll && (Known[What.Spell] || std::find(Bag.begin(), Bag.end(), Item) != Bag.end()); // there is always a use for another scroll
		}
		return Carries(Rules, Item);
	}

	int HeroSheet::FreeSlot() const
	{
		for (int I = 0; I < QuickSlots; ++I)
		{
			if (Weapons[I] < 0 && !Taken(I))
			{
				return I;
			}
		}
		return -1;
	}

	int HeroSheet::FreeSpellKey() const
	{
		for (int I = WeaponsFirst; I < QuickSlots; ++I)
		{
			if (Weapons[I] < 0 && !Taken(I))
			{
				return SpellSlots + I;
			}
		}
		const int* Free = std::find(Spells, Spells + SpellSlots, -1);
		return Free == Spells + SpellSlots ? -1 : static_cast<int>(Free - Spells);
	}

	int HeroSheet::TakeWeapon(const HeroRules& Rules, int Weapon)
	{
		const bool Keep = Weapons[Held] < 0 && LikesFists(Rules);
		int Slot = -1;
		for (int I = 0; I < QuickSlots; ++I)
		{
			if (Weapons[I] == Weapon)
			{
				return I;
			}
			Slot = I < WeaponsFirst && !Taken(I) && !(Keep && I == Held) && (Slot < 0 || Worth(Rules, I) < Worth(Rules, Slot)) ? I : Slot;
		}
		if (Slot < 0)
		{
			Bag.push_back(Rules.Gear.Weapons[Weapon].Item); // no room for one
			return -1;
		}
		const int Old = Weapons[Slot];
		Weapons[Slot] = Weapon;
		if (Old < 0)
		{
			return Slot;
		}
		HeroSheet Before = *this;
		Before.Weapons[Slot] = Old;
		// What is in your hand only makes way for something your class would sooner have.
		const bool Suits = Slot != Held || Class <= 0 || Rules.Gear.Weapons[Weapon].Kind == Rules.Classes[Class].Kind;
		const bool Better = Suits && Worth(Rules, Slot) > Before.Worth(Rules, Slot);
		Weapons[Slot] = Better ? Weapon : Old;
		Bag.push_back(Rules.Gear.Weapons[Better ? Old : Weapon].Item);
		return Better ? Slot : -1;
	}

	bool HeroSheet::PutOn(const HeroRules& Rules, int Item)
	{
		const auto Rank = [&](int Which) { return Which < 0 ? -1 : static_cast<int>(Rules.Gear.Items[Which].Rank); };
		int Place = -1;
		for (int I = 0; I < WornPlaces; ++I)
		{
			if (SlotOfPlace(I) == Rules.Gear.Items[Item].Slot && (Place < 0 || Rank(Worn[I]) < Rank(Worn[Place])))
			{
				Place = I;
			}
		}
		if (Place < 0 || Rank(Worn[Place]) >= Rank(Item))
		{
			Bag.push_back(Item);
			return false;
		}
		if (Worn[Place] >= 0)
		{
			Bag.push_back(Worn[Place]);
		}
		Worn[Place] = Item;
		return true;
	}

	void HeroSheet::Equip(const HeroRules& Rules, int BagIndex)
	{
		if (BagIndex < 0 || BagIndex >= static_cast<int>(Bag.size()))
		{
			return;
		}
		const int Item = Bag[BagIndex];
		int Old = -1;
		if (const int Weapon = Rules.Gear.Items[Item].Weapon; Weapon >= 0)
		{
			// A key with something else on it only gives it up if there is no other.
			for (int I = 0; I < QuickSlots && Taken(Held); ++I)
			{
				Held = Taken(I) ? Held : I;
			}
			SpellAt(Held) = Drinks[Held] = -1;
			Old = Weapons[Held] < 0 ? -1 : Rules.Gear.Weapons[Weapons[Held]].Item;
			Weapons[Held] = Weapon;
		}
		else
		{
			// Of two rings, the one that has been on longest: the other moves up.
			const int Place = static_cast<int>(std::find_if(Worn, Worn + WornPlaces, [&](const int& At) { return SlotOfPlace(static_cast<int>(&At - Worn)) == Rules.Gear.Items[Item].Slot; }) - Worn);
			if (Place + 1 < WornPlaces && SlotOfPlace(Place + 1) == SlotOfPlace(Place) && Worn[Place] >= 0)
			{
				std::swap(Worn[Place], Worn[Place + 1]);
			}
			Old = Worn[Place];
			Worn[Place] = Item;
		}
		Bag.erase(Bag.begin() + BagIndex);
		if (Old >= 0)
		{
			Bag.insert(Bag.begin() + BagIndex, Old);
		}
	}

	bool HeroSheet::CanLearn(const HeroRules& Rules, int Item) const
	{
		const ItemDef& What = Rules.Gear.Items[Item];
		return What.Spell >= 0 && !What.Scroll && Get(Attribute::Intelligence) >= Rules.Spells[What.Spell].Intelligence;
	}

	int HeroSheet::NextPotion(const HeroRules& Rules, ItemSlot Sort, float Missing) const
	{
		int Best = -1;
		for (int I = 0; I < static_cast<int>(Potions.size()); ++I)
		{
			const ItemDef& This = Rules.Gear.Items[I];
			if (Potions[I] <= 0 || This.Slot != Sort)
			{
				continue;
			}
			const float Had = Best < 0 ? 0.f : Rules.Gear.Items[Best].Gives;
			// Enough and smaller, or not enough and bigger.
			const bool Enough = Had >= Missing - 0.02f;
			Best = Best < 0 || (Enough ? This.Gives < Had && This.Gives >= Missing - 0.02f : This.Gives > Had) ? I : Best;
		}
		return Best;
	}

	int HeroSheet::PotionReady(int Sort) const
	{
		for (int I = 0; I < PotionCharges; ++I)
		{
			if (PotionIn[Sort][I] <= 0.f)
			{
				return I;
			}
		}
		return -1;
	}

	int HeroSheet::PotionCount(const HeroRules& Rules, ItemSlot Sort) const
	{
		int Total = 0;
		for (size_t I = 0; I < Potions.size(); ++I)
		{
			Total += Rules.Gear.Items[I].Slot == Sort ? Potions[I] : 0;
		}
		return Total;
	}

	int HeroSheet::TakeSpell(const HeroRules& Rules, int Spell, bool Scroll)
	{
		if (Scroll)
		{
			++Scrolls[Spell];
		}
		else
		{
			Known[Spell] = true;
		}
		if (SlotOf(Spell) < 0)
		{
			// An empty slot, or else the one with the least in it.
			const auto Rank = [&](int Which) { return Which < 0 ? -1 : static_cast<int>(Rules.Spells[Which].Rank); };
			int Slot = FreeSpellKey();
			for (int I = 0; I < SpellKeys && Slot < 0; ++I)
			{
				const bool Mine = I >= SpellSlots + WeaponsFirst || I < SpellSlots; // the first four are for the player to fill
				if (Mine && Spells[I] >= 0 && Rank(Spells[I]) <= Rank(Spell) && std::none_of(Spells, Spells + SpellKeys, [&](const int& Other)
					{
						const auto At = &Other - Spells;
						return (At >= SpellSlots + WeaponsFirst || At < SpellSlots) && Other >= 0 && Rank(Other) < Rank(Spells[I]);
					}))
				{
					Slot = I;
				}
			}
			if (Slot >= 0)
			{
				Spells[Slot] = Spell;
			}
		}
		return SlotOf(Spell);
	}

	void HeroSheet::UseScroll(const HeroRules& Rules, int Spell)
	{
		if (--Scrolls[Spell] > 0 || Known[Spell] || SlotOf(Spell) < 0)
		{
			return;
		}
		if (const int Slot = SlotOf(Spell); Slot >= SpellSlots && Slot < SpellSlots + WeaponsFirst)
		{
			Spells[Slot] = -1; // nothing goes on the first four keys by itself
			return;
		}
		// Room again for the best of whatever had to make way.
		int Best = -1;
		for (int I = 0; I < static_cast<int>(Known.size()); ++I)
		{
			const bool Waiting = (Known[I] || Scrolls[I] > 0) && SlotOf(I) < 0;
			Best = Waiting && (Best < 0 || Rules.Spells[I].Rank > Rules.Spells[Best].Rank) ? I : Best;
		}
		Spells[SlotOf(Spell)] = Best;
	}

	int HeroSheet::SlotOf(int Spell) const
	{
		const int* Slot = std::find(Spells, Spells + SpellKeys, Spell);
		return Slot == Spells + SpellKeys ? -1 : static_cast<int>(Slot - Spells);
	}

	bool HeroSheet::KnowsMagic() const
	{
		return std::find(Known.begin(), Known.end(), true) != Known.end();
	}

	bool HeroSheet::UsesMana(const HeroRules& Rules) const
	{
		return KnowsMagic() || std::any_of(Weapons, Weapons + QuickSlots, [&](int Weapon) { return Weapon >= 0 && Rules.Gear.Weapons[Weapon].Kind == WeaponKind::Staff; });
	}

	bool HeroSheet::CanCastUnaided(const HeroRules& Rules, int Spell) const
	{
		return Known[Spell] && Get(Attribute::Intelligence) >= Rules.Spells[Spell].Intelligence && Mana >= Rules.Spells[Spell].Mana;
	}

	int HeroSheet::XpToLevel(const Tuning& Tune) const
	{
		return static_cast<int>(std::lround(Tune.Number("Characters", "Levelling", "FirstLevelXp") *
			Exact::Pow(Tune.Number("Characters", "Levelling", "Growth"), static_cast<float>(Level - 1))));
	}

	float HeroSheet::SpellPower(const HeroRules& Rules, const SpellDef& Spell) const
	{
		const float Plain = Spell.Power + Spell.PowerPerPoint * static_cast<float>(Get(Attribute::Intelligence));
		const bool Stronger = Spell.Kind <= SpellKind::Storm || Spell.Kind == SpellKind::Shield;
		return !Stronger ? Plain : Plain * Rules.Classes[Class].SpellPower;
	}
}
