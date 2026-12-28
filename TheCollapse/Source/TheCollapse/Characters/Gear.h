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
		bool Returns = false; // thrown, and comes back
		float Cost = 0.f; // what a shot takes: mana for a staff, stamina for a bow
		int Item = -1; // the item it is, an index into GearRules::Items
	};

	enum class Tier : uint8_t { Common, Uncommon, Rare, Unique, Legendary, God }; // God only comes off an anvil
	constexpr int TierCount = 6;
	const char* TierName(Tier Which);
	Tier TierNamed(const std::string& Name);

	/** Where an item goes. Magic is a book or a scroll. */
	enum class ItemSlot : uint8_t { Weapon, Head, Chest, Gloves, Bracers, Legs, Boots, Ring, Necklace, HealthPotion, ManaPotion, Magic };
	/** Everywhere something can be worn: one place for each of Head to Necklace, and a second ring. */
	constexpr int WornPlaces = 9;
	ItemSlot SlotOfPlace(int Place);
	const char* SlotName(ItemSlot Which);

	/** What unique and legendary items do. The numbers are in ItemSkills.ini, under the same names. */
	enum class ItemSkill : uint8_t
	{
		KnockThrough, CompulsoryPurchase, ReplyAll, ReadReceipt, UnexpectedItem, AssistanceRequired, NotToday, ToldYouSo,
		FeelTheBenefit, RoomToGrow, EveryTenth, DoublePoints, SnoozeButton, TakesItsCut, GrowFonder, ShockingBehaviour,
		FiveMoreMinutes, PersonalSpace, KeepDigging, HoldingItAllUp, SlipsOut, Toasty, GetYouBack, BitJittery,
		TomorrowsProblem, NoRush, Diversion, RushHour, SuctionCup, WasntMe, WorkingFromHome, FirstImpression, GetWellSoon, ForgotToScan,
		BecauseISaidSo, YouLookThin, ThreesACrowd, ItsNotYou, PauseLive, SkipTheBoringBits, StraightFromTheOven, SecondHelping
	};
	constexpr int ItemSkillCount = 42;
	const char* ItemSkillName(ItemSkill Which);

	struct ItemSkillDef
	{
		std::string Label;
		std::string About;
	};

	struct ItemDef
	{
		std::string Id;
		std::string Label;
		std::string About;
		Tier Rank = Tier::Common;
		std::string Look; // which picture and model it has
		ItemSlot Slot = ItemSlot::Head;
		int Points[4] = {}; // Strength to Dexterity
		int Health = 0;
		float Gives = 0.f;    // the share a potion gives back
		float Discount = 0.f; // off everything in the shops
		int Price = -1;       // its own, or -1 for that of its tier
		int GemPrice = 0;
		int Sells = -1;
		std::vector<ItemSkill> Skills;
		int Weapon = -1; // index into GearRules::Weapons, or -1
		int Spell = -1;  // index into HeroRules::Spells for a book or a scroll, or -1
		bool Scroll = false; // casts it once rather than teaching it
		bool Once = false;   // there is only one of it in a run
		/** The stat that gets better when it is worked on: whichever it gives most of. */
		int Best() const;
	};

	/** Everything in Weapons.ini and Items.ini. */
	struct GearRules
	{
		std::vector<WeaponDef> Weapons;
		std::vector<ItemDef> Items;
		ItemSkillDef Skills[ItemSkillCount];
		float Chance[TierCount] = {};
		float PerFloor[TierCount] = {};
		int Price[TierCount] = {};    // gold
		int GemPrice[TierCount] = {};
		int HoneGems[TierCount] = {}; // what the first improvement costs
		int HoneMost = 0;             // and how many there can be
		float HoneDamage = 0.f;       // the share of its damage that each adds to a weapon
		float ClassWeapon = 1.f; // how much likelier a weapon for your class is
		float Book = 1.f;        // how likely next to other items of the same tier
		float Scroll = 1.f;
		float Potion = 1.f;
		float ScrollPrice = 1.f;
		int Pickaxe = -1; // indexes into Weapons of the two that are not found
		int Fists = -1;
		float AtOnce = 1.f;   // the share of a health potion that works straight away
		float RestOver = 1.f; // and the seconds the rest of it takes

		static GearRules Read(const Tuning& Tune);
		int FindWeapon(const std::string& Id) const;
		int FindItem(const std::string& Id) const;
		/** What it costs in gold and in gems, before any discount. */
		int GoldPrice(int Item) const;
		int GemsPrice(int Item) const;
		/** Rolls a drop. Things already Found only come up again once their tier has run out.
		    Weapons of the Favourite kind come up more often; Tool means no favourite. */
		int RollDrop(float Floor, const std::vector<int>& Found, WeaponKind Favourite, Random& Rng) const;
	};
}
