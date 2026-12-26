// A hero's stats, class, level, spells and gear, and what they add up to.
#pragma once

#include "Characters/Gear.h"
#include "Characters/Roster.h"
#include "Characters/Skills.h"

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
		std::vector<std::string> Wakes; // the first thing they say is one of these, from the Say sections of Gameplay.ini
		std::string Warms; // and this is by a fire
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
		int Spell = -1;      // one you are taught, an index into HeroRules::Spells, or -1
		WeaponKind Kind = WeaponKind::Tool;
		float Mastery = 0.f; // extra damage with that kind of weapon
		float SpellPower = 1.f;
	};

	enum class SpellKind : uint8_t { Bolt, Burst, Chain, Rain, Storm, Heal, Shield, Safe, Haste, Blink, Tunnel, Slow, Light, Find, Hop, Anywhere, Start, Leave };
	SpellKind SpellKindNamed(const std::string& Name);

	struct SpellDef
	{
		std::string Id;
		std::string Label;
		std::string About;
		SpellKind Kind = SpellKind::Bolt;
		Tier Rank = Tier::Common;
		int Intelligence = 0;
		float Mana = 0.f;
		float Wait = 0.f;
		float Power = 0.f;
		float PowerPerPoint = 0.f;
		float Speed = 0.f;
		float Radius = 0.f;
		float Reach = 0.f;
		float Spread = 0.f;
		int Count = 1;
		float Delay = 0.f;
		float Span = 0.f;
		float Chill = 0.f;
		float Drain = 0.f;
	};

	/** Everything a hero can be, from Characters.ini, Classes.ini, Spells.ini, Weapons.ini and Items.ini. */
	struct HeroRules
	{
		std::vector<HeroStart> Starts;
		std::vector<std::string> Narrators; // what he may say to somebody who has just woken up
		std::vector<ClassDef> Classes; // the first one is what everyone is before choosing
		std::vector<SpellDef> Spells;
		GearRules Gear;
		SkillRules Skills;

		static HeroRules Read(const Tuning& Tune);
	};

	constexpr int WeaponSlots = 4;
	constexpr int SpellSlots = 6;
	constexpr int SpellKeys = SpellSlots + WeaponSlots; // a spell can take the place of a weapon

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
		int Spells[SpellKeys] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1}; // the ones on the keys: indexes into HeroRules::Spells. The last
		                                                                  // four are on the keys of the weapons
		std::vector<bool> Known;                     // for each spell, whether a book has taught it
		std::vector<int> Scrolls;                    // and how many scrolls of it there are
		int Worn[WornPlaces] = {-1, -1, -1, -1, -1, -1, -1, -1, -1}; // indexes into GearRules::Items
		std::vector<int> Bag;                        // the same, for what is carried but not in use
		std::vector<int> Potions;                    // how many of each item, if it is a potion
		std::vector<int> Found;                      // every item so far, even ones since replaced

		std::vector<SkillProgress> Skills;           // one for each of SkillRules::All

		float Mana = 0.f;
		float SprintLeft = 0.f;
		bool Winded = false; // sprinted to nothing; has to get some back first
		bool Empty = false;  // too little mana or stamina to shoot what is in hand, so it is something to hit with
		float UltimateIn = 0.f; // seconds until the next one
		std::vector<float> SpellIn; // seconds until each spell is ready
		float PotionIn[2] = {};     // and until the next potion, of health and of mana

		// Worked out from the above by Refresh.
		Stats Now;
		int Extra[AttributeCount] = {}; // points from items
		uint32_t ItemSkills = 0;         // a bit for each ItemSkill in use
		float Digging = 0.f;
		float MaxMana = 0.f;
		float ManaBack = 0.f;
		float MaxSprint = 0.f;
		float SprintBack = 0.f; // seconds of it back for each second without
		float JumpCost = 0.f;   // and seconds of it that a jump takes
		float PotionWait[2] = {}; // seconds between potions, of health and of mana

		/** Points in a stat, including those from items. */
		int Get(Attribute Which) const { return Points[static_cast<int>(Which)] + Extra[static_cast<int>(Which)]; }
		/** True if something worn, or the weapon in hand, does this. */
		bool Can(ItemSkill Which) const { return (ItemSkills >> static_cast<int>(Which) & 1u) != 0; }
		/** Damage per hit with a weapon, all bonuses included. */
		float WeaponDamage(const HeroRules& Rules, int Weapon) const;
		const WeaponDef& InHand(const HeroRules& Rules) const { return Rules.Gear.Weapons[Weapons[Held] >= 0 ? Weapons[Held] : Rules.Gear.Fists]; }
		WeaponKind HeldKind(const HeroRules& Rules) const { return InHand(Rules).Kind; }
		/** Mana for a staff, and stamina for a bow. */
		float& PoolOf(WeaponKind Kind) { return Kind == WeaponKind::Staff ? Mana : SprintLeft; }
		/** True if there is not enough left for a shot with what is in hand. */
		bool TooEmptyToShoot(const HeroRules& Rules) const { return InHand(Rules).Cost > (HeldKind(Rules) == WeaponKind::Staff ? Mana : SprintLeft); }
		/** True if there is anything to do with mana: a spell, or a staff. */
		bool UsesMana(const HeroRules& Rules) const;
		/** The spell on the key of a weapon slot, or -1. There is never a weapon there as well. */
		int& SpellAt(int WeaponSlot) { return Spells[SpellSlots + WeaponSlot]; }
		int SpellAt(int WeaponSlot) const { return Spells[SpellSlots + WeaponSlot]; }
		/** A weapon slot with nothing at all in it, or -1. */
		int FreeSlot() const;
		/** Damage a second with what is in a slot, or -1 if it is empty. */
		float Worth(const HeroRules& Rules, int Slot) const;
		/** True if this exact item is carried now. */
		bool Has(const HeroRules& Rules, int Item) const;
		/** Puts a weapon in a free slot, or in place of the weakest one if it is better, which goes in the bag. Returns the
		    slot, or -1 if it is the new one that goes in the bag. */
		int TakeWeapon(const HeroRules& Rules, int Weapon);
		/** Puts something on if there is nothing there, or something of a lower tier. Otherwise it goes in the bag. */
		bool PutOn(const HeroRules& Rules, int Item);
		/** Swaps something in the bag with whatever is in its place. A weapon goes in the hand. */
		void Equip(const HeroRules& Rules, int BagIndex);
		/** The potion to drink next: the smallest that makes up for Missing, a share, or else the biggest. -1 if there are none. */
		int NextPotion(const HeroRules& Rules, ItemSlot Sort, float Missing) const;
		int PotionCount(const HeroRules& Rules, ItemSlot Sort) const;
		/** Learns a spell, or takes a scroll of it. Returns the slot it is in, or -1 if better ones fill them all. */
		int TakeSpell(const HeroRules& Rules, int Spell, bool Scroll);
		/** Reads a scroll. The spell leaves its slot if that was all there was of it. */
		void UseScroll(const HeroRules& Rules, int Spell);
		/** The slot a spell is in, or -1. */
		int SlotOf(int Spell) const;
		/** True if a book has taught any spell at all. */
		bool KnowsMagic() const;
		/** Clever enough, and with the mana, to cast a spell that has been learnt. */
		bool CanCastUnaided(const HeroRules& Rules, int Spell) const;
		/** Works out the numbers above, from everything else. */
		void Refresh(const Tuning& Tune, const HeroRules& Rules);
		int XpToLevel(const Tuning& Tune) const;
		float SpellPower(const HeroRules& Rules, const SpellDef& Spell) const;
	};
}
