#include "Characters/Gear.h"

#include <algorithm>
#include <iterator>
#include <cmath>
#include <sstream>

namespace collapse
{
	const char* TierName(Tier Which)
	{
		static const char* const Names[TierCount] = {"Common", "Uncommon", "Rare", "Unique", "Legendary", "God-Tier"};
		return Names[static_cast<int>(Which)];
	}

	Tier TierNamed(const std::string& Name)
	{
		int Rank = 0;
		for (int I = 0; I < TierCount; ++I)
		{
			Rank = Name == TierName(static_cast<Tier>(I)) ? I : Rank;
		}
		return static_cast<Tier>(Rank);
	}

	WeaponKind WeaponKindNamed(const std::string& Name)
	{
		return Name == "Melee" ? WeaponKind::Melee : Name == "Bow" ? WeaponKind::Bow : Name == "Staff" ? WeaponKind::Staff : WeaponKind::Tool;
	}

	ItemSlot SlotOfPlace(int Place)
	{
		static const ItemSlot Places[WornPlaces] = {ItemSlot::Head, ItemSlot::Chest, ItemSlot::Gloves, ItemSlot::Bracers, ItemSlot::Legs,
			ItemSlot::Boots, ItemSlot::Ring, ItemSlot::Ring, ItemSlot::Necklace};
		return Places[Place];
	}

	const char* SlotName(ItemSlot Which)
	{
		static const char* const Names[] = {"Weapon", "Head", "Chest", "Gloves", "Bracers", "Legs", "Boots", "Ring", "Necklace", "HealthPotion", "ManaPotion", "Magic"};
		return Names[static_cast<int>(Which)];
	}

	const char* ItemSkillName(ItemSkill Which)
	{
		static const char* const Names[ItemSkillCount] = {
			"KnockThrough", "CompulsoryPurchase", "ReplyAll", "ReadReceipt", "UnexpectedItem", "AssistanceRequired", "NotToday", "ToldYouSo",
			"FeelTheBenefit", "RoomToGrow", "EveryTenth", "DoublePoints", "SnoozeButton", "TakesItsCut", "GrowFonder", "ShockingBehaviour",
			"FiveMoreMinutes", "PersonalSpace", "KeepDigging", "HoldingItAllUp", "SlipsOut", "Toasty", "GetYouBack", "BitJittery",
			"TomorrowsProblem", "NoRush", "Diversion", "RushHour", "SuctionCup", "WasntMe", "WorkingFromHome", "FirstImpression", "GetWellSoon", "ForgotToScan",
			"BecauseISaidSo", "YouLookThin", "ThreesACrowd", "ItsNotYou", "PauseLive", "SkipTheBoringBits", "StraightFromTheOven", "SecondHelping"};
		return Names[static_cast<int>(Which)];
	}

	GearRules GearRules::Read(const Tuning& Tune)
	{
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
			W.Interval = Tune.Number("Weapons", Section, "Interval") / Tune.Number("Gameplay", "Pace", "Attacks");
			W.Projectile = Tune.Number("Weapons", Section, "Projectile");
			W.Blast = Tune.Number("Weapons", Section, "Blast");
			W.Cost = W.Projectile > 0.f ? Tune.Number("Weapons", Section, "Cost") * (W.Kind == WeaponKind::Bow ? Tune.Number("Characters", "Dexterity", "ShotCost") : 1.f) : 0.f;
			W.Returns = Tune.Has("Weapons", Section, "Returns") && Tune.Whole("Weapons", Section, "Returns") != 0;
			R.Weapons.push_back(W);
		}
		R.Pickaxe = R.FindWeapon("Pickaxe");
		R.Fists = R.FindWeapon("Fists");
		R.AtOnce = Tune.Number("Items", "Potions", "AtOnce");
		R.RestOver = Tune.Number("Items", "Potions", "RestOver");
		R.ClassWeapon = Tune.Number("Items", "Drops", "ClassWeapon");
		R.Book = Tune.Number("Items", "Drops", "Book");
		R.Scroll = Tune.Number("Items", "Drops", "Scroll");
		R.Potion = Tune.Number("Items", "Drops", "Potion");
		R.ScrollPrice = Tune.Number("Items", "Shop", "ScrollPrice");
		R.HoneMost = Tune.Whole("Items", "Forge", "Most");
		R.HoneDamage = Tune.Number("Items", "Forge", "Damage");
		for (int I = 0; I < ItemSkillCount; ++I)
		{
			const std::string Section = std::string("ItemSkill.") + ItemSkillName(static_cast<ItemSkill>(I));
			R.Skills[I] = {Tune.Text("ItemSkills", Section, "Label"), Tune.Text("ItemSkills", Section, "About")};
		}
		const std::vector<std::string> Spells = Tune.Sections("Spells", "Spell.");
		for (int I = 0; I < TierCount; ++I)
		{
			const std::string Section = std::string("Tier.") + TierName(static_cast<Tier>(I));
			R.Chance[I] = Tune.Number("Items", Section, "Chance");
			R.PerFloor[I] = Tune.Number("Items", Section, "PerFloor");
			R.Price[I] = Tune.Whole("Items", Section, "Price");
			R.GemPrice[I] = Tune.Whole("Items", Section, "GemPrice");
			R.HoneGems[I] = Tune.Whole("Items", Section, "Hone");
		}
		for (const std::string& Section : Tune.Sections("Items", "Item."))
		{
			ItemDef Item;
			Item.Slot = ItemSlot::Weapon; // looked for from here on
			Item.Id = Section.substr(Section.find('.') + 1);
			Item.Label = Tune.Text("Items", Section, "Label");
			Item.Scroll = Tune.Has("Items", Section, "Casts");
			if (Item.Scroll || Tune.Has("Items", Section, "Teaches"))
			{
				const auto Found = std::find(Spells.begin(), Spells.end(), "Spell." + Tune.Text("Items", Section, Item.Scroll ? "Casts" : "Teaches"));
				Item.Spell = Found == Spells.end() ? 0 : static_cast<int>(Found - Spells.begin());
				Item.Slot = ItemSlot::Magic;
				Item.About = Tune.Text("Spells", Spells[Item.Spell], "About");
				const int Rank = static_cast<int>(TierNamed(Tune.Text("Spells", Spells[Item.Spell], "Tier")));
				Item.Rank = Tune.Has("Items", Section, "Tier") ? TierNamed(Tune.Text("Items", Section, "Tier")) : static_cast<Tier>(Item.Scroll ? std::max(0, Rank - 1) : Rank);
				Item.Once = Tune.Has("Items", Section, "Once") && Tune.Whole("Items", Section, "Once") != 0;
			}
			else
			{
				Item.Rank = TierNamed(Tune.Text("Items", Section, "Tier"));
				const std::string Where = Tune.Text("Items", Section, "Slot");
				while (Item.Slot != ItemSlot::Magic && Where != SlotName(Item.Slot))
				{
					Item.Slot = static_cast<ItemSlot>(static_cast<int>(Item.Slot) + 1);
				}
			}
			const auto Extra = [&](const char* Key, int Without) { return Tune.Has("Items", Section, Key) ? Tune.Whole("Items", Section, Key) : Without; };
			static const char* const Stats[4] = {"Strength", "Constitution", "Intelligence", "Dexterity"};
			for (int I = 0; I < 4; ++I)
			{
				Item.Points[I] = Extra(Stats[I], 0);
			}
			Item.Health = Extra("Health", 0);
			Item.Price = Extra("Price", -1);
			Item.GemPrice = Extra("GemPrice", 0);
			Item.Sells = Extra("Sells", -1);
			Item.Gives = Tune.Has("Items", Section, "Gives") ? Tune.Number("Items", Section, "Gives") : 0.f;
			Item.Discount = Tune.Has("Items", Section, "Discount") ? Tune.Number("Items", Section, "Discount") : 0.f;
			if (Tune.Has("Items", Section, "Skills"))
			{
				std::istringstream Names(Tune.Text("Items", Section, "Skills"));
				for (std::string Name; std::getline(Names, Name, ',');)
				{
					for (int I = 0; I < ItemSkillCount; ++I)
					{
						if (Name == ItemSkillName(static_cast<ItemSkill>(I)))
						{
							Item.Skills.push_back(static_cast<ItemSkill>(I));
						}
					}
				}
			}
			if (Item.Slot == ItemSlot::Weapon)
			{
				Item.Weapon = R.FindWeapon(Item.Id);
				if (Item.Weapon >= 0)
				{
					R.Weapons[Item.Weapon].Item = static_cast<int>(R.Items.size());
				}
			}
			Item.Look = Item.Weapon >= 0 ? R.Weapons[Item.Weapon].Id : Item.Spell < 0 ? Item.Id : Item.Scroll ? "Scroll" : "Book";
			R.Items.push_back(Item);
		}
		return R;
	}

	int ItemDef::Best() const
	{
		const int* const Most = std::max_element(std::begin(Points), std::end(Points));
		return *Most > 0 ? static_cast<int>(Most - std::begin(Points)) : 1; // Constitution, if it has nothing better to do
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

	int GearRules::FindItem(const std::string& Id) const
	{
		for (int I = 0; I < static_cast<int>(Items.size()); ++I)
		{
			if (Items[I].Id == Id)
			{
				return I;
			}
		}
		return -1;
	}

	int GearRules::GoldPrice(int Item) const
	{
		const ItemDef& I = Items[Item];
		return I.Price >= 0 ? I.Price : static_cast<int>(std::lround(static_cast<float>(Price[static_cast<int>(I.Rank)]) * (I.Scroll ? ScrollPrice : 1.f)));
	}

	int GearRules::GemsPrice(int Item) const
	{
		const ItemDef& I = Items[Item];
		return I.Price >= 0 ? I.GemPrice : static_cast<int>(std::lround(static_cast<float>(GemPrice[static_cast<int>(I.Rank)]) * (I.Scroll ? ScrollPrice : 1.f)));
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
				const bool Had = std::find(Found.begin(), Found.end(), I) != Found.end();
				if (Had && Items[I].Once)
				{
					continue; // there was only ever the one
				}
				Any.push_back(I);
				if (!Had)
				{
					Fresh.push_back(I);
				}
			}
		}
		const std::vector<int>& From = Fresh.empty() ? Any : Fresh;
		const auto Weight = [&](int Item)
		{
			const ItemDef& I = Items[Item];
			if (I.Scroll)
			{
				return Scroll;
			}
			if (I.Slot == ItemSlot::HealthPotion || I.Slot == ItemSlot::ManaPotion)
			{
				return Potion;
			}
			const WeaponKind Kind = I.Weapon >= 0 ? Weapons[I.Weapon].Kind : I.Spell >= 0 ? WeaponKind::Staff : WeaponKind::Tool;
			return (I.Spell >= 0 ? Book : 1.f) * (Kind != WeaponKind::Tool && Kind == Favourite ? ClassWeapon : 1.f);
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
