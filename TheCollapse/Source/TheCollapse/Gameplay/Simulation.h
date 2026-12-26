// The whole game, without graphics. Unreal feeds it input and draws what it holds;
// Tests/ runs it with no engine at all.
//   Simulation.cpp  the run: floors, clock, levelling, sight, movement
//   Combat.cpp      attacks, digging, spells, shots, damage, loot and rewards
//   Behaviour.cpp   what enemies decide to do, and boss gates
//   Bosses.cpp      how each boss fights
#pragma once

#include "Characters/HeroSheet.h"
#include "Characters/Roster.h"
#include "Economy/Economy.h"
#include "MapDesign/FloorMap.h"

#include <string>
#include <vector>

namespace collapse
{
	enum class Phase : uint8_t { Title, Playing, Rest, Won, Lost };
	enum class UnitKind : uint8_t { Hero, Enemy, Boss, Friend }; // nobody fights a friend
	enum class Posture : uint8_t { Up, Seated, Down };

	/** What the player is doing this frame. */
	struct PlayerInput
	{
		Vec Move;            // map direction, any length
		Vec Aim;             // map position under the cursor
		bool Dig = false;    // held: swing the pickaxe
		bool Attack = false; // the weapon key is down: one attack a press, and holding it does something too
		int Weapon = -1;     // slot to switch to, or -1
		bool Sprint = false; // held
		bool Jump = false;
		bool Potion = false;
		int Spell = -1; // index into HeroRules::Spells, or -1
		bool Use = false;  // buys what you are standing at
		bool Skip = false; // puts away a boss card
	};

	struct Unit
	{
		int Id = 0;
		UnitKind Kind = UnitKind::Hero;
		int Type = 0; // heroes: index into Sheets; others: index into the matching Roster list
		Vec Pos;
		Vec Vel;
		Vec Facing{1.f, 0.f};
		float Health = 1.f;
		float MaxHealth = 1.f;
		float Power = 1.f; // damage multiplier
		bool Alive = true;
		bool Awake = false;
		int Arena = -1; // bosses and their summons: the room they belong to

		float AttackIn = 0.f;
		float JumpFor = 0.f; // seconds left in the air
		float JumpIn = 0.f;  // seconds until the next jump
		float SlamIn = 0.f;
		float VolleyIn = 0.f;
		float SummonIn = 0.f;

		Posture Pose = Posture::Up;
		int Lives = 0; // times it will still get back up

		// Bosses only. Each style uses these in its own way: see Bosses.cpp.
		int Stage = 0;
		float SpecialIn = 0.f;
		float SpecialFor = 0.f;
		float StunFor = 0.f;
		float Heat = 0.f;
		float Calm = 0.f;
		Vec Way;
		bool Primed = false;
		bool Hidden = false; // out of sight and out of reach

		// The attack key, and what the attack under way counts as.
		bool Holding = false;
		bool Wants = false;    // pressed, but the last attack is not over yet
		bool Leaping = false;  // this jump came off a sprint
		float HeldFor = 0.f;
		int Skill = -1;        // of the last attack, learnt or not: an index into SkillRules::All
		int SkillLook = -1;    // how grand it looked, or -1 if not learnt

		float StillFor = 0.f; // seconds since a hero last did anything
		// For animation only: seconds since the last swing and the last hit taken.
		float SinceSwing = 9.f;
		float SinceHurt = 9.f;
		float SinceDig = 9.f;
		bool Sprinting = false;
	};

	struct Shot
	{
		int Id = 0;
		Vec Pos;
		Vec Vel;
		float Damage = 0.f;
		float Life = 0.f;
		float Blast = 0.f; // hurts everything this close to where it lands
		bool FromHero = false;
		bool Magic = false;
		int Skill = -1;     // which skill a kill counts towards
		int SkillLook = -1; // as in Unit
	};

	struct Slam
	{
		int Id = 0;
		Vec Pos;
		float Radius = 0.f;
		float LandsIn = 0.f;
		float Windup = 1.f;
		float Damage = 0.f;
	};

	/** Something lying on the ground. */
	struct Loot
	{
		int Id = 0;
		Vec Pos;
		int Item = -1; // an index into GearRules::Items, or -1 for a map of the floor
		float Age = 0.f;
	};

	/** Something for sale on a shop table. */
	struct Ware
	{
		int Id = 0;
		int Item = 0; // an index into GearRules::Items
		int Gold = 0;
		int Gems = 0;
		Vec Pos;
		bool Sold = false;
	};

	enum class EventKind : uint8_t
	{
		EnemyHurt, HeroHurt, HeroDown, Healed, SpellCast, Exploded, BlockHit, BlockBroken,
		GoldFound, GemFound, XpGained, LevelUp, ItemDropped, ItemFound, MapFound, GateSealed, GateOpened, SlamLanded,
		BossFell, BossRose, ChildFreed,
		Swung, Shot,   // an attack by a hero; Amount is the kind of weapon
		Bought, TooDear,
		SkillLearnt, SkillGrew, Unleashed, // Amount is the skill
		WentHome // Amount is the id of whoever left
	};

	/** Something that just happened, for floating numbers, sound and camera shake. */
	struct Event
	{
		EventKind Kind;
		Vec Pos;
		int Amount = 0;
	};

	class Simulation
	{
	public:
		explicit Simulation(const Tuning& InTune);

		/** Start is an index into HeroRules::Starts. */
		void StartRun(uint32_t Seed, int Start);
		void Step(float Dt, const PlayerInput& Input);
		void NextFloor();

		/** True while there is something to walk around in. */
		bool Walking() const { return State == Phase::Playing || State == Phase::Rest; }
		/** Which of the Wares the player is standing at, or -1. */
		int WareAt() const;
		/** Close enough to the shopkeeper to talk business. */
		bool AtKeeper() const;
		bool CanBuyWare(int Which) const;
		bool BuyWare(int Which);
		/** One of Economy::Shop. */
		bool BuyFromKeeper(int Which);

		/** Puts one unspent point into a stat. */
		bool SpendPoint(Attribute Which);
		bool CanChooseClass() const;
		/** Class is an index into HeroRules::Classes; 0 is not a choice. */
		bool ChooseClass(int Class);
		/** Light from charms, in extra blocks. */
		float ExtraLight() const { return Sheet().Charm(Rules, Effect::Light); }

		// Read by the view. Only the simulation changes these.
		Phase State = Phase::Title;
		Roster Cast;
		HeroRules Rules;
		std::vector<HeroSheet> Sheets; // one for each player; just one for now
		FloorPlan Plan;
		FloorMap Map;
		Economy Purse;
		std::string PlayerName; // empty if nobody knows
		std::vector<Unit> Units; // heroes first, then everything hostile
		std::vector<Shot> Shots;
		std::vector<Slam> Slams;
		std::vector<Loot> Drops;
		std::vector<Ware> Wares;
		bool HasShop = false; // somewhere on this map
		Vec ShopAt;
		int MapNumber = 0;    // goes up whenever the player is somewhere new
		int Controlled = 0; // which unit the player is steering
		int FloorCount = 0;
		int Kills = 0;
		int TimeBonus = 0; // gold paid for the seconds left on the last floor
		float TimeLeft = 0.f;
		int LastItem = -1; // the latest thing picked up, an index into GearRules::Items
		int LastSlot = -1; // the weapon slot it went into, or -1 for a charm
		float LastItemFor = 0.f;
		int LastSkill = -1; // the latest skill to be learnt or go up
		float LastSkillFor = 0.f;
		float FlareFor = 0.f; // seconds of magical light left
		bool FoundLockedExit = false;
		bool HasMap = false; // a boss dropped the map of this floor, and it was picked up
		std::string Banner; // latest announcement
		float BannerFor = 0.f;
		std::string LostReason;
		std::vector<int> BossOrder; // which bosses are still to come, next one first
		int CardBoss = -1;   // whose card is up, an index into Roster::Bosses. The world waits meanwhile
		float CardFor = 0.f; // seconds it stays up

		const Unit& Leader() const { return Units[Controlled]; }
		/** What to call the player. */
		const std::string& HeroName() const { return PlayerName.empty() ? Rules.Starts[Sheet().Start].Name : PlayerName; }
		const HeroSheet& Sheet() const { return Sheets[Leader().Type]; }
		const Stats& StatsOf(const Unit& U) const;
		bool Airborne(const Unit& U) const { return U.JumpFor > 0.f; }
		bool CanCast(int Spell) const;
		int HeroCount() const { return Heroes; }
		int XpToLevel() const { return Sheet().XpToLevel(Tune); }
		bool Collapsing() const;
		bool ExitOpen() const;
		/** True when the goal is in compass range; Direction then points to it. The goal is the
		    exit gate, or the nearest boss once the player has found the exit locked. */
		bool Compass(Vec& Direction) const;
		/** Pickaxe hits a plain block on this floor takes. */
		int HitsToBreak() const { return FloorMap::HitsToBreak(Tune, Plan, Sheet().Digging); }
		/** The block the player would hit when aiming at Aim, or -1. It may be too hard to dig. */
		int DigTarget(const Unit& U, Vec Aim) const;

		/** Returns and clears what happened since the last call. */
		std::vector<Event> TakeEvents();
		/** Returns and clears the cells whose look changed since the last call. */
		std::vector<int> TakeChangedCells();

	private:
		const Tuning& Tune;
		Random Rng;
		int Heroes = 0;
		int NextId = 1;
		float ThinkIn = 0.f;
		int Using = -1; // the skill behind the damage being done right now
		std::vector<int> ToHeroes; // walking steps to the nearest hero
		std::vector<Unit> Arrivals; // summoned during a step, added at its end
		std::vector<Event> Events;
		std::vector<int> Changed;

		// Simulation.cpp
		void EnterFloor(int Number);
		void EnterRest();
		/** Empties the map of everything but the heroes and puts them at its start. */
		void Arrive();
		void OpenShop(Vec Table);
		Unit MakeHostile(UnitKind Kind, int Type, Vec Where);
		void RefreshHero(Unit& U);
		void Announce(const std::string& Text, float Seconds);
		void Emit(EventKind Kind, Vec Pos, int Amount = 0);
		void LookAround();
		void Think();
		void Drive(Unit& U, Vec Wanted, float Dt);
		void Slide(Unit& U, Vec Delta) const;
		/** Where to go instead when there is furniture in the way. */
		Vec Around(const Unit& U, Vec Wanted) const;
		void SeparateUnits();
		void RunPlayer(Unit& U, const PlayerInput& Input, float Dt);
		int NextBoss(std::vector<int>& Here);
		void FurnishDen(Unit& Boss);
		void FinishFloor();
		void Lose(const std::string& Reason);

		// Combat.cpp
		bool Attack(Unit& U, Vec Direction, int Skill = -1);
		/** What an attack made right now would count as, or -1 for nothing special. */
		int SkillNow(const Unit& U, Vec Move, float Still) const;
		void Swing(Unit& U, int Skill);
		void Unleash(Unit& U, int Skill, Vec Direction, float Damage);
		void Practise(int Skill, int Worth);
		void Dig(Unit& U, int CellIndex);
		void Fire(const Unit& U, Vec Direction, float Speed);
		void CastSpell(Unit& U, int Spell, Vec Direction);
		void Explode(const Shot& B);
		void MoveShots(float Dt);
		void LandSlams(float Dt);
		/** Exact = no armour or other rules between the amount and the health lost. */
		void Hurt(Unit& U, float Amount, bool Exact = false);
		void KillHostile(Unit& U);
		void KillHero(Unit& U);
		void GainXp(int Amount);
		void FreeChild(int CellIndex);
		void DropLoot(const Unit& From);
		void PickUpLoot(float Dt);
		void GiveItem(Unit& U, int Item);
		float GoldTimes() const { return 1.f + Sheet().Charm(Rules, Effect::Gold); }

		// Behaviour.cpp
		Vec Follow(const Unit& U, const std::vector<int>& Field) const;
		const Unit* NearestFoe(const Unit& U, float Within) const;
		void RunEnemy(Unit& U, float Dt);
		void RunFriend(Unit& U, float Dt);
		void RunGates(float Dt);

		// Bosses.cpp
		void RunBoss(Unit& U, float Dt);
		void FightOn(Unit& U, Unit& Hero, float Dt);
		bool RunGolem(Unit& U, const Unit& Hero);
		bool RunBrood(Unit& U, const Unit& Hero, float Dt);
		bool RunCharger(Unit& U, Unit& Hero, float Dt);
		bool RunHollow(Unit& U, const Unit& Hero);
		bool RunFurnace(Unit& U, float Dt);
		bool RunShade(Unit& U, Unit& Hero, float Dt);
		bool RunCouch(Unit& U, Unit& Hero, float Dt);
		bool RunHatchling(Unit& U, float Dt);
		Unit* BossIn(int Room);
		float BossTakes(Unit& U, float Amount);
		bool DigBoss(const Unit& U);
		void Mended(const Unit& U);
		void StartSlam(const Unit& U, Vec Where, float Radius);
	};
}
