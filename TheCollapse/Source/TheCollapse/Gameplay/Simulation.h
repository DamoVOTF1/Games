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

#include <map>
#include <string>
#include <vector>

namespace collapse
{
	enum class Phase : uint8_t { Title, Playing, Rest, Won, Lost };
	enum class UnitKind : uint8_t { Hero, Enemy, Boss, Friend }; // nobody fights a friend
	enum class Posture : uint8_t { Up, Seated, Down };

	/** What the player is doing this frame. */
	/** Things done with the mouse on a screen, or that need more than a key. They go to the simulation like any other key, so that everybody's
	    game does the same. */
	enum class Order : uint8_t { None, SpendPoint, ChooseClass, TurnBrawler, BuyWare, BuyBack, BuyFromKeeper, SellFromBag, SellWeapon, EquipFromBag, ReadBook,
		HoldWeapon, MoveThing, Lay, ClearAnvil, Weld, Hone, Team, LeaveTeam, Quit,
		Trade, TradeItem, TradeBack, TradeGold, TradeGems, TradeAgree, TradeStop };

	struct Wish
	{
		Order What = Order::None;
		int16_t A = 0; // whatever the function of the same name takes. MoveThing has both of its places in here, one after the other
		int16_t B = 0;
		int16_t C = 0;
		int16_t D = 0;
	};

	struct PlayerInput
	{
		Vec Move;            // map direction, any length
		Vec Aim;             // map position under the cursor
		bool Stand = false;  // held: stay put, whatever Move says
		bool Dig = false;    // held: swing the pickaxe at rock and monsters
		bool Attack = false; // the weapon key is down: one attack a press, and holding it does something too
		int Weapon = -1;     // which of the six keys was pressed, or -1. Takes the weapon there, or uses whatever else is
		bool Sprint = false; // held
		bool Jump = false;
		bool Potion = false;     // of health
		bool ManaPotion = false;
		int Spell = -1; // an index into HeroSheet::Spells, or -1
		bool Use = false;  // buys what you are standing at
		bool Skip = false; // puts away a boss card
		Wish Wants;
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
		float SlamIn = 0.f;

		Posture Pose = Posture::Up;
		int Lives = 0; // times it will still get back up

		// Bosses only. Each style uses these in its own way: see Bosses.cpp.
		int Stage = 0;
		float SpecialIn = 0.f;
		float SpecialFor = 0.f;
		float StunFor = 0.f;
		float Heat = 0.f;
		float Calm = 0.f;
		float Spin = 0.f;    // which way its first arm of fire points, in radians
		float ArmsOut = 0.f; // how long they are
		int Arms = 0;        // and how many
		int Turns = 0;       // of whatever it does several times running
		int Stolen = 0;      // gold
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

		float BurnFor = 0.f;   // on fire, and how much that hurts every second
		float BurnHurts = 0.f;
		// Spells on it. The first is anybody; the rest are heroes.
		float ChillFor = 0.f;
		float Sandy = 0.f; // how much slower a hero is for the sand in their boots, as a share
		int WalkedOn = -1; // the last cell they were in
		float FrozenFor = 0.f; // not moving at all
		float MarkedFor = 0.f; // the player can see it wherever it is
		float HasteFor = 0.f;
		float ArrowsFor = 0.f; // something has been done to their arrows, and which spell did it
		int Arrows = -1;
		float BurnIn = 0.f;    // a monster on fire: until it next hurts
		float SafeFor = 0.f;
		float Owed = 0.f;     // damage put off until later, and how fast it comes
		float OwedEach = 0.f;
		float Mending = 0.f;  // health still to come from potions, and how much of it a second
		float MendsAt = 0.f;
		float RushFor = 0.f;  // hurrying after a kill, and by what share
		float Rush = 0.f;
		float WasntIn = 0.f;  // until it can have been somebody else again
		float ShieldFor = 0.f;
		float ShieldLeft = 0.f; // damage it will still take

		float Size = 1.f;     // next to others of its kind
		bool Away = false;    // a hero who is somewhere else, or was dead before this floor
		int After = 0;        // which hero a monster is minding, or lately hurt it
		int BurntBy = 0;
		float Helped = 0.f;   // seconds that somebody has been bringing a dead hero round, and who
		int HelpedBy = -1;
		int Guest = -1;       // dead, and only here to talk: which of Simulation::Late
		int Swag = -1;        // an item it has taken off you
		float ClampFor = 0.f; // a hero with something on their boot

		float StillFor = 0.f; // seconds since a hero last did anything
		// For animation only: seconds since the last swing and the last hit taken.
		float SinceSwing = 9.f;
		float SinceHurt = 9.f;
		float BiteIn = 0.f;    // showing its teeth: seconds until it bites whatever is still there
		float SinceDig = 9.f;
		// For those who live in a room.
		int Room = -1;       // which of the map's chambers
		int Trait = -1;      // what is the matter with it, if it is the one in charge: an index into Roster::Traits
		bool Dozing = false; // asleep
		float Stir = 0.f;    // how nearly awake
		bool Sprinting = false;
		bool Hurrying = false; // putting their back into the digging
	};

	/** What something in the air looks like, if it is not what they usually throw. */
	enum class ShotLook : uint8_t { Usual, Ticket, Snowball, Penguin };

	struct Shot
	{
		int Id = 0;
		Vec Pos;
		Vec Vel;
		float Damage = 0.f;
		float Life = 0.f;
		float Blast = 0.f; // hurts everything this close to where it lands
		bool FromHero = false;
		int By = 0;         // which of them
		bool Magic = false;
		int Skill = -1;     // which skill a kill counts towards
		int SkillLook = -1; // as in Unit
		int Spell = -1;     // the spell it came from, if it did
		int Coated = -1;    // or the one that has been put on it
		bool Mild = false;  // from something common: see CommonMost in Spells.ini
		Vec From;
		float Chill = 0.f;  // what a monster's leaves you with
		float Burn = 0.f;
		// For what comes back to whoever threw it.
		bool Comes = false;
		ShotLook Look = ShotLook::Usual;
		int Carries = -1;           // whoever it is that has been thrown
		float CarriesHealth = 0.f;
		int Fine = 0;               // gold it costs you
		bool Back = false;       // on its way home
		float Turning = 0.f;     // seconds since it turned round
		std::vector<int> Struck; // who has had it already, this way
	};

	/** Part of a spell, on its way down. */
	struct Strike
	{
		int Id = 0;
		int Spell = 0;
		int By = 0;
		Vec Pos;
		float LandsIn = 0.f;
		float Damage = 0.f;
	};

	/** Something nasty on the floor of a boss room. */
	enum class PatchKind : uint8_t { Coal, Line, Web };
	struct Patch
	{
		PatchKind Kind = PatchKind::Coal;
		Vec Pos;
		Vec Way{1.f, 0.f}; // which way a line runs
		float Radius = 1.f;
		float Wait = 0.f;  // seconds until it lands
		float Life = 0.f;  // and that it stays after that
		float Hurts = 0.f; // health a second
	};

	struct Slam
	{
		int Id = 0;
		Vec Pos;
		float Radius = 0.f;
		float Inner = 0.f; // nothing happens closer in than this
		float LandsIn = 0.f;
		float Windup = 1.f;
		float Damage = 0.f;
	};

	/** Something lying on the ground. */
	struct Loot
	{
		int Id = 0;
		Vec Pos;
		int Item = -1; // an index into GearRules::Items, -1 for a map of the floor, or Money
		float Age = 0.f;
		static constexpr int Money = -2;
		int Gold = 0;  // what somebody had on them when they died
		int Gems = 0;
		int Whose = -1;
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
		EnemyHurt, HeroHurt, HeroDown, Healed, Refilled, SpellCast, Exploded, BlockHit, BlockBroken,
		GoldFound, GemFound, XpGained, LevelUp, ItemDropped, ItemFound, MapFound, RoomShut, GateSealed, GateOpened, SlamLanded,
		BossFell, BossRose, ChildFreed,
		Swung, Shot,   // an attack by a hero; Amount is the kind of weapon
		Bought, TooDear,
		DoorOpened,
		Cried,  // Amount is the kind of monster
		Burrowed, ChestOpened, Clanged, BellySlide, IcicleLanded, GoldBurnt, KettleBlew, RivalDug, SplitUp, Ticketed,
		Caught, // what was thrown has come back
		SkillLearnt, SkillGrew, Unleashed, // Amount is the skill
		WentHome, // Amount is the id of whoever left
		Knocked, // Amount is how far it reaches
		Struck, Zapped, Blocked, Blinked, // the first two have the spell as Amount, or -1 for an item, and Zapped and Blinked come From somewhere
		Saved, // a hero who should have died, and did not
		StoneLanded, // a bit of the roof
		CavedIn,     // all of it
		Snarled,     // a monster about to hit you; Amount is the kind
		RoomEntered, // Amount is whose it is
		Roused,      // somebody has woken up, or got angrier; Amount is the kind of monster
		Shattered,   // gone, with nothing left behind; Amount is its id
		Hatched,
		Robbed,      // Amount is how much gold
		PoorThing,   // something harmless has died; Amount is the kind
		Shrugged,    // a blow that did nothing, because of who else is there
		Hammered,    // Dave, at his work
		Welded, Ascended, Honed, // on the anvil; Amount is the item, and the second is for one from above
		GuestSpoke,  // Amount is the id of whoever it was
		Asked, TeamedUp, // Amount is the other player
		Helping, Revived, Traded,
		Landed, // a spell's shot, or a staff's, that does not explode. Amount is the spell or -1, and it was going From's way
		Worked, // somebody has worked out a spell; Amount is which
		Spoke        // one of the lines at the start: 0 is the hero, 1 the narrator
	};

	/** What somebody was hurt with. */
	enum class Blow : uint8_t { Hand, Arrow, Magic, Thrown, Fire };

	/** Something that just happened, for floating numbers, sound and camera shake. */
	struct Event
	{
		EventKind Kind;
		Vec Pos;
		int Amount = 0;
		float Damage = 0.f; // when somebody is hurt
		Vec From;           // or, for a slam, where its patch of floor starts and ends
		Blow With = Blow::Hand;
		int By = 0; // whose turn it was
	};

	/** A bit of the roof on its way down. Only for show: it does nobody any harm. */
	struct Stone
	{
		Vec Pos;
		float LandsIn = 0.f;
		float Size = 1.f;
	};

	/** What a run is like for one of the players: their money, what they have been told, what they have on the go. A Simulation always is one of
	    these, whoever's turn it is, and keeps the others. See Become. */
	struct Personal
	{
		std::vector<int> Anvil; // indexes into GearRules::Items
		int Welded = -1;        // what has just come off it
		Economy Purse;
		std::string PlayerName; // empty if nobody knows
		int Kills = 0;
		int BossesBeaten = 0;
		int TimeBonus = 0; // gold paid for the seconds left on the last floor
		int LastItem = -1; // the latest thing picked up, an index into GearRules::Items
		int LastSlot = -1; // the slot it went into, counting the six keys and then the ones for spells, or one of the four below
		static constexpr int PutOn = -1, InBag = -2, WithHealth = -3, WithMana = -4;
		float LastItemFor = 0.f;
		int LastSkill = -1; // the latest skill to be learnt or go up
		float LastSkillFor = 0.f;
		float FlareFor = 0.f; // seconds of magical light left
		bool FoundLockedExit = false;
		bool HasMap = false; // a boss dropped the map of this floor, and it was picked up
		std::string Saying; // what somebody is saying out loud
		std::string SayingId; // and what it is called: its part of Gameplay.ini, and its sound
		float SayingFor = 0.f;
		std::string Banner; // latest announcement
		float BannerFor = 0.f;
		std::string LostReason;
		int RoomCard = -1;   // the chamber whose name is up, an index into Map.Chambers
		float RoomFor = 0.f; // seconds left of it, during which nothing hurts you. The clock goes on
		float RegretIn = 0.f;
		float WrongWayIn = 0.f;
		std::vector<int> Slain; // how many of each kind of monster on this run
		float WarmFor = 0.f; // above 0 while a fire is doing the player good
		float GuideFor = 0.f; // seconds the arrow stays up without a break, for somebody who is lost
		float GoldFireFor = 0.f; // seconds that your money will go on burning
		std::map<std::string, int> LastHeard; // which run each remark was last made in
		float ArrowTime = 0.f;   // seconds into the arrow coming and going
		float AssistIn = 0.f;    // seconds until an item will help again
		int Line = 0;            // which of the lines at the start comes next
		float LineIn = 0.f;
		int Stubborn = 0;         // hits on black stone, running
		float StubbornIn = 0.f;  // seconds until the narrator would mention it again
		float ShoutIn = 0.f;     // and until you would shout about the lava again
		float EtherealIn = 0.f;  // seconds until the pickaxe is mentioned again
		float EmptyIn = 0.f;    // the same, for having nothing left to shoot with
		bool Guided = false;    // the arrow shows from anywhere on this floor
		bool SeenArrow = false; // it has shown by itself
		bool Warmed = false;    // has been by the fire here
		int LastSaid[2] = {-1, -1}; // by the hero and the narrator, so that two runs in a row do not start with the same words
		bool SavedHere = false;  // cheated death on this floor already
		int Swings = 0;          // for items that count them
		int Shoots = 0;
		int Pauses = 0;
		int Counted = 0;         // kills, for the same
		int GoldFireBy = -1;
		float GoldFireIn = 0.f;
		float GoldFireShare = 0.f;
		float DoorFor = 0.f; // seconds of leaning on a front door
		int SpentNow[AttributeCount] = {}; // points put into each stat since there were last none left
		std::vector<std::string> Judged;   // what has been said about it
		std::string Verdict;               // and what is about to be
		struct Sale { int Item = -1; int Gold = 0; };
		std::vector<Sale> Sold;     // what you have sold this one, the latest first
		int Party = -1;       // the same number as everybody you are with, or -1
		int Asked = -1;       // who has asked you to be in theirs, and how long that is good for
		float AskedFor = 0.f;
		int TradeWith = -1;     // who you have opened your bag to, in the rest area
		std::vector<int> Puts;  // what you would give them, indexes into GearRules::Items. A potion can be in there more than once
		int PutsGold = 0;
		int PutsGems = 0;
		bool Agreed = false;
		int PutsChanged = 0;    // goes up every time what you would give does
	};

	class Simulation : public Personal
	{
	public:
		explicit Simulation(const Tuning& InTune);

		/** Start is an index into HeroRules::Starts. */
		void StartRun(uint32_t Seed, int Start);
		void Step(float Dt, const PlayerInput& Input) { Step(Dt, &Input, 1); }
		/** One for each of the heroes, in order. */
		void Step(float Dt, const PlayerInput* Inputs, int Count);
		struct Newcomer
		{
			std::string Name;
			int Start = 0;
		};
		/** Several players in one dungeon, each of them on their own to begin with. See Together.cpp and Dungeon.cpp. */
		void StartTogether(uint32_t Seed, const std::vector<Newcomer>& Who);
		void NextFloor();
		/** The training room instead of a run. See Lesson.cpp. */
		void StartLesson(uint32_t Seed, int Start);
		/** What a pupil has to do next, and how far they have got with it. */
		struct LessonStep
		{
			std::string Id;
			std::string Goal;
			std::string Say;
			std::string Task;
			std::string Gives;
			float Many = 1.f;
		};
		bool InLesson() const { return Lesson >= 0 && Lesson < static_cast<int>(Lessons.size()); }

		/** True while there is something to walk around in. */
		bool Walking() const { return State == Phase::Playing || State == Phase::Rest; }
		/** Which of the Wares the player is standing at, or -1. */
		int WareAt() const;
		/** Close enough to the shopkeeper to talk business. */
		bool AtKeeper() const;

		// ---- Dave, who has an anvil. Three things of one tier make one of the next, and gems make one thing better.
		bool AtForge() const;
		/** Whether he can do anything with it: anything you have but potions and scrolls. */
		bool Workable(int Item) const;
		/** Puts something on the anvil, or takes it off again. No if it is not the same tier as what is there. */
		bool Lay(int Item);
		std::vector<int> WeldsInto() const;
		bool Weld();
		int HoneCost(int Item) const; // gems
		bool CanHone(int Item) const;
		bool Hone(int Item);
		bool HasForge = false;
		Vec ForgeAt;

		// ---- Those you have killed, who come and sit by the fire.
		struct Departed
		{
			bool Boss = false;
			int Type = 0;
			int Times = 0;
			int Said = 0;       // how many of their lines
			bool Fresh = false; // since the last fire
		};
		std::vector<Departed> Late;
		int Talker = -1; // the id of whoever is speaking
		std::string Talk;
		std::string TalkId;
		float TalkFor = 0.f;
		bool CanBuyWare(int Which) const;
		bool BuyWare(int Which);
		/** Buys an item the shopkeeper always has, an index into GearRules::Items. */
		int KeeperLeft(int Item) const; // how many of it he still has
		bool CanBuyFromKeeper(int Item) const;
		bool BuyFromKeeper(int Item);
		/** What something costs the player, after any discount. */
		int Cost(int Gold) const;
		int SellPrice(int Item) const;
		/** What share of the price the shopkeeper pays, which goes by Dexterity. */
		float SellShare() const;
		/** Sells what is in one of the weapon slots. */
		void SellWeapon(int Slot);
		/** As if picked up. */
		void GiveItem(Unit& U, int Item);
		/** Index into HeroSheet::Bag, for both of these. */
		void SellFromBag(int Which);
		/** Gets something back that you sold him, for what he gave you for it. It goes in the bag. */
		bool CanBuyBack(int Which) const { return Which >= 0 && Which < static_cast<int>(Sold.size()) && Purse.Gold >= Sold[Which].Gold; }
		bool BuyBack(int Which);
		/** Learns the spell from a book in the bag, and that is the end of the book. Not if it is beyond you. */
		bool ReadBook(int Which);
		void EquipFromBag(int Which);
		/** Takes the weapon in this slot in hand. */
		void HoldWeapon(int Slot);
		/** Breath enough for a jump. */
		bool CanJump() const { return Leader().JumpFor <= 0.f && Sheet().SprintLeft >= Sheet().JumpCost; }
		/** Somewhere a thing of the hero's can be. Book is every spell there is, whether or not it is on a key. */
		/** Quick is the six keys, Spell the ones for spells only, and Drink the two for potions only. */
		enum class Place : uint8_t { Bag, Quick, Worn, Spell, Book, Drink };
		struct ThingAt
		{
			Place Where = Place::Bag;
			int Index = -1;
		};
		/** Moves something from one place to another, and what was there back the other way. False if it does not go there. */
		bool MoveThing(ThingAt From, ThingAt To);

		/** Puts one unspent point into a stat. */
		/** The stat with this name, or -1. A lesson about one takes a point in that and nothing else. */
		static int StatOf(const std::string& Goal);
		bool SpendPoint(Attribute Which);
		bool CanChooseClass() const;
		/** Class is an index into HeroRules::Classes; 0 is not a choice. */
		bool ChooseClass(int Class);
		/** For those who have killed enough with their hands, whatever class they are in already. */
		bool CanBrawl() const;
		bool TurnBrawler();
		// Read by the view. Only the simulation changes these.
		Phase State = Phase::Title;
		Roster Cast;
		HeroRules Rules;
		std::vector<HeroSheet> Sheets; // one for each player; just one for now
		FloorPlan Plan;
		FloorMap Map;
		std::vector<Unit> Units; // heroes first, then everything hostile
		std::vector<Shot> Shots;
		std::vector<Slam> Slams;
		std::vector<Patch> Patches;
		std::vector<Strike> Strikes;
		std::vector<Loot> Drops;
		std::vector<Ware> Wares;
		std::vector<int> KeeperHas; // indexes into GearRules::Items
		std::vector<int> Stock;     // and how many there are of each
		bool HasShop = false; // somewhere on this map
		Vec ShopAt;
		int MapNumber = 0;    // goes up whenever the player is somewhere new
		int Controlled = 0; // which unit the player is steering
		int FloorCount = 0;
		float RunTime = 0.f; // seconds of play since the start of the run

		std::vector<LessonStep> Lessons;
		int Lesson = -1;           // which of them the pupil is on, or -1 when this is not a lesson
		float LessonDone = 0.f;    // how much of its Many
		float LessonRest = 0.f;    // seconds since it was all done and said
		bool LessonOver = false;   // out of the door
		float TimeLeft = 0.f;
		static constexpr float ForGood = 1e6f; // for things that last until the floor is over
		float SlowFor = 0.f;  // seconds of everything but the player going slowly
		std::vector<Stone> Stones;
		std::vector<int> RoomOrder; // whose rooms are still to come
		std::vector<int> BossOrder; // the bosses nobody has met on this run, next one first
		std::vector<std::string> KnownBosses; // met on earlier runs, by Id. The others come first
		int CardBoss = -1;   // whose card is up, an index into Roster::Bosses. The world waits meanwhile
		float CardFor = 0.f; // seconds it stays up
		int GateRoom = -1;   // the arena whose gate shut last, an index into Map.Arenas
		float GateFor = 0.f; // seconds until it is all the way up. The world waits for this as well, and then the card comes

		const Unit& Leader() const { return Units[Controlled]; }

		// ---- More than one player. Everything that says "the player" means whoever's turn it is.
		/** Makes it this one's turn: everything in Personal is theirs until it is somebody else's. */
		void Become(int Hero);
		/** Theirs, whoever's turn it is. */
		const Personal& Of(int Hero) const { return Hero == Controlled || Hero >= static_cast<int>(Kept.size()) ? *this : Kept[Hero]; }
		Personal& Of(int Hero) { return Hero == Controlled || Hero >= static_cast<int>(Kept.size()) ? *this : Kept[Hero]; }
		std::vector<Personal> Kept;
		static constexpr int MostHeroes = 8;
		bool Together = false; // more than one can be here, and nobody waits for anybody
		bool Fallen = false;   // the roof is down, and that is the end of this floor for whoever was left
		std::vector<int> Through; // heroes who went through the door during the last step
		/** Somebody on their way from one place to another, with everything they have. */
		struct Traveller
		{
			Unit Body;
			HeroSheet Sheet;
			Personal Mine;
		};
		Traveller Depart(int Hero);
		void Arrive(int Hero, const Traveller& Who);
		void OpenRest(int First);    // the cave between floors, for whoever comes. First is the one who gets there first
		/** Hears who else has been killed since, and finds them a seat. */
		void Catch(const std::vector<Departed>& More);
		void CaveIn(const std::string& Reason);
		void OpenFloor(int Number);  // the next floor, with everybody who is not away
		bool IsHere(int Hero) const { return Hero < Heroes && !Units[Hero].Away; }
		bool IsUp(int Hero) const { return IsHere(Hero) && Units[Hero].Alive; }
		int HowManyUp() const;
		int HowManyIn(int Room) const;
		/** The arena with a fight going on in it that everybody else has to watch, or -1. */
		int FightRoom() const;
		/** Whether the player is only watching just now. */
		bool Watching() const { return Together && FightRoom() >= 0 && Map.ArenaAt(Leader().Pos) != FightRoom(); }
		/** The living members of the player's party who are near enough to count, with the player first. In a boss room it is everybody in there. */
		std::vector<int> Company() const;
		/** What a monster's health and damage are multiplied by, for so many people. */
		float Tougher(const char* What, int People) const;
		/** Asks whoever is nearest to join up, or says yes to somebody who has asked. */
		bool Team();
		void LeaveTeam();

		// ---- Swapping things, where nothing can hurt you. Both have to open up to each other, and both have to agree to what is there.
		/** Whoever is near enough to trade with, or -1. Somebody who has opened up to you comes first. */
		int Trader() const;
		bool StartTrade(int Who);
		/** Whether the other one has opened up as well. */
		bool IsTrading() const { return TradeWith >= 0 && Of(TradeWith).TradeWith == Controlled; }
		/** Whether there is another of these to put in. */
		bool CanPut(int Item) const;
		bool PutIn(int Item);
		bool TakeBack(int Index);
		void PutMoney(int Gold, int Gems);
		/** Says yes, or takes it back. Seen is the PutsChanged of the other one that you were looking at. */
		bool Agree(int Seen);
		void StopTrade();
		static constexpr int MostPuts = 8;
		/** Somebody near who is not with you already, or -1. */
		int Stranger() const;
		bool SameTeam(int A, int B) const { return A == B || (Of(A).Party >= 0 && Of(A).Party == Of(B).Party); }
		int Parties = 0;
		const std::string& NameOfHero(int Hero) const { return Of(Hero).PlayerName.empty() ? Rules.Starts[Sheets[Hero].Start].Name : Of(Hero).PlayerName; }
		/** Does as asked, for the player. False if it cannot be done. */
		bool Obey(const Wish& What);
		/** Works out again what everybody can do, from what they have. */
		void WorkOut();
		/** Where the dice are, for checking that somebody else's are there too. */
		uint32_t Dice() const;
		void TellAll(const std::string& Text, float Seconds);
		/** Shows what this player has seen of the map, and makes it their turn. */
		void ShowTo(int Hero);
		bool Knows(int CellIndex) const { return Together ? (Map.Cells[CellIndex].SeenBy & Sights(Controlled)) != 0 : Map.Cells[CellIndex].Seen; }
		uint8_t Sights(int Hero) const;
		/** What to call the player. */
		const std::string& HeroName() const { return PlayerName.empty() ? Rules.Starts[Sheet().Start].Name : PlayerName; }
		const HeroSheet& Sheet() const { return Sheets[Leader().Type]; }
		const Stats& StatsOf(const Unit& U) const;
		bool Airborne(const Unit& U) const { return U.JumpFor > 0.f; }
		/** Either way: with what the player knows, or with a scroll. Spell is an index into HeroRules::Spells. */
		bool CanCast(int Spell) const;
		int HeroCount() const { return Heroes; }
		int XpToLevel() const { return Sheet().XpToLevel(Tune); }
		/** How fast everything but the player is going: 1, or less while it is slowed. */
		float WorldSpeed() const { return SlowFor > 0.f ? Tune.Number("Spells", "Effects", "SlowSpeed") : 1.f; }
		bool Collapsing() const;
		/** How hard the ground is shaking, from 0 to 1. It comes in bursts, and at the very end it does not stop. */
		float Tremor() const;
		/** True while a gate is shut behind the player. */
		bool ShutIn() const;
		/** Seconds until the fight with whoever you have just been shut in with, or 0. */
		float FightIn() const;
		/** The one in charge of a chamber, if it is still alive. */
		const Unit* EliteOf(int Room) const;
		/** What to call somebody, with whatever is the matter with them. */
		std::string NameOf(const Unit& U) const;
		/** A last word on the sheep and the puppies, or nothing. */
		std::string Guilt() const;
		/** The time a floor has left does not run out during a fight with a boss, if Gameplay.ini says so. */
		bool ClockStopped() const { return (Together ? FightRoom() >= 0 : ShutIn()) && Tune.Number("Gameplay", "Boss", "StopsClock") > 0.f; }
		bool ExitOpen() const;
		/** True when the goal is in compass range; Direction then points to it. The goal is the
		    exit gate, or the nearest boss once the player has found the exit locked. */
		bool Compass(Vec& Direction, float* Distance = nullptr) const;
		/** How brightly the arrow shows just now, 0 to 1. */
		float CompassGlow() const;
		/** Pickaxe hits a plain block on this floor takes. */
		int HitsToBreak() const { return FloorMap::HitsToBreak(Tune, Plan, Sheet().Digging); }
		/** The block the player would hit when aiming at Aim, or -1. It may be too hard to dig. */
		int DigTarget(const Unit& U, Vec Aim) const;

		/** Returns and clears what happened since the last call. */
		std::vector<Event> TakeEvents();
		/** Whether the weapon in your hand is not, because you have thrown it. */
		bool Thrown() const;
		Unit MakeHostile(UnitKind Kind, int Type, Vec Where);
		void MakeOdd(Unit& U);
		/** Whether there is anything of somebody to be seen, if the light is on them. */
		bool OnShow(const Unit& U) const;
		/** How much of your light has bats in front of it. */
		float Gloom() const;
		/** Returns and clears the cells whose look changed since the last call. */
		std::vector<int> TakeChangedCells();


		void Say(const std::string& Id);
		/** Says it if nobody else is talking and it has not been heard for a few runs. */
		bool SayOnce(const std::string& Id);
		void OpenForge(Vec Where);
		void Take(HeroSheet& Hero, int Item);
		void Mourn(const Unit& U);
		void SeatTheLate(Vec Fire);
		void HearTheLate(float Dt);
		std::string LateId(const Departed& D) const;
		bool Told(const Departed& D, int Which) const;
		void RunDave(Unit& U, float Dt);
		float TalkIn = 0.f;
		float HammerIn = 0.f;
		int Blows = 0;
		bool Stale(const std::string& Id) const;
		int Runs = 0;
		void Hurt(Unit& U, float Amount, bool Exact = false);
		void HurtOne(Unit& U, float Amount, bool Exact, float Takes);
		/** Wakes up whoever is asleep nearby, if there is enough of it. */
		void Noise(float Loud);
		void RefreshHero(Unit& U);

	private:
		friend struct Peek; // the tests, now and then
		friend struct Fields;
		/** Somebody's turn, for as long as this lasts. */
		struct Turn
		{
			Turn(Simulation& InSim, int Hero) : Sim(InSim), Was(InSim.Controlled) { Sim.Become(Hero); }
			~Turn() { Sim.Become(Was); }
			Simulation& Sim;
			int Was;
		};
		HeroSheet NewHero(int Start) const;
		void AddHero(const HeroSheet& Sheet);
		void BeginRun(uint32_t Seed);
		void ReadKeeper();
		/** One hero, as they arrive on a new map. */
		void Settle(int Hero);
		void Scatter();
		int Opener = 0; // who the shop in the rest area has to suit
		int MarkFor(Unit& U) const;
		bool AnyCan(ItemSkill Which) const;
		void Tick(float Dt, bool Waiting, bool Resting);
		void Perish(Unit& U, const std::string& Reason);
		void Reset(int Room);
		/** Brings the dead round, where one of their own is standing over them. */
		void RunRescues(float Dt, int Ring);
		void DropPurse(const Unit& U);
		bool Swap();
		bool Holds(const HeroSheet& Hero, int Item, int Many) const;
		void MindTrades();
		void Warm(float Dt);
		void Show(int CellIndex, int Hero);
		const Tuning& Tune;
		Random Rng;
		int Heroes = 0;
		int NextId = 1;
		float ThinkIn = 0.f;
		float FloorTime = 0.f;   // seconds spent on this floor
		Random Crumbs;           // where bits of the roof fall, kept apart so that it changes nothing else
		float NextStone = 0.f;
		bool Mild = false; // what is being done right now is, as in Shot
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
		void Announce(const std::string& Text, float Seconds);
		void Emit(EventKind Kind, Vec Pos, int Amount = 0);
		/** Warnings, falling stones and the end of the floor. Was is how long there was left before this step. */
		void CrumbleAway(float Was, float Dt);
		/** Waking up, and being told where you are. */
		void Speak(float Dt);
		/** Notices when the bow or the staff has nothing left to shoot, and when it has again. */
		void CheckPool(Unit& U);
		/** Somebody who has not seen an arrow for long enough is shown one. */
		void HelpTheLost();
		/** Going through the door, or trying to. */
		void TryDoor(Vec Was);
		/** A number from ItemSkills.ini. */
		float SkillNumber(ItemSkill Which, const char* Key) const { return Tune.Number("ItemSkills", std::string("ItemSkill.") + ItemSkillName(Which), Key); }
		void LookAround();
		void Think();
		void Drive(Unit& U, Vec Wanted, float Dt);
		void Slide(Unit& U, Vec Delta) const;
		/** Where to go instead when there is furniture in the way. */
		Vec Around(const Unit& U, Vec Wanted) const;
		void SeparateUnits();
		void RunPlayer(Unit& U, const PlayerInput& Input, float Dt);
		int NextBoss(std::vector<int>& Here);
		int BossesOn(int Number);
		void FurnishDen(Vec Middle);
		/** A number that only this boss has, from its own part of Bosses.ini. */
		float Own(const Unit& U, const char* Key) const;
		/** How much faster than usual it does things. */
		float Haste(const Unit& U) const;
		void StartSlam(const Unit& U, Vec Where, float Radius, float Inner = 0.f, float Later = 0.f);
		void Chase(Unit& U, const Unit& Hero, float Dt);
		/** Stays about Keeps blocks from the hero, and goes round them. */
		void Circle(Unit& U, const Unit& Hero, float Keeps, float Dt);
		void RunGolem(Unit& U, const Unit& Hero, float Dt);
		void RunBrood(Unit& U, const Unit& Hero, float Dt);
		void RunCharger(Unit& U, Unit& Hero, float Dt);
		void RunHollow(Unit& U, const Unit& Hero, float Dt);
		void RunFurnace(Unit& U, Unit& Hero, float Dt);
		void RunCouch(Unit& U, Unit& Hero, float Dt);
		void RunShade(Unit& U, Unit& Hero, float Dt);
		/** Eggs and reflections. Returns false for anybody else. */
		bool RunMinion(Unit& U, float Dt);
		void Shatter(Unit& U, bool Hits);
		void RunPatches(float Dt);
		// Oddities.cpp
		float Quirk(const Unit& U, const char* Key) const;
		Unit* Mark();
		void Cry(const Unit& U);
		void Fight(Unit& U, float Dt);
		static Vec TurnTo(Vec From, Vec To, float Most);
		bool RunOdd(Unit& U, float Dt);
		void RunMole(Unit& U, Unit& Hero, float Dt);
		void RunBats(Unit& U, Unit& Hero, float Dt);
		bool RunMimic(Unit& U, Unit& Hero);
		void OpenChest(Unit& U);
		void Leave(Vec Where, int Item);
		bool RunSnatcher(Unit& U, Unit& Hero, float Dt);
		bool RunSnowman(Unit& U, Unit& Hero, float Dt);
		bool RunPenguin(Unit& U, Unit& Hero, float Dt);
		bool RunYeti(Unit& U, Unit& Hero, float Dt);
		void RunIcicle(Unit& U, Unit& Hero, float Dt);
		bool RunBurner(Unit& U, Unit& Hero, float Dt);
		void BurnGold(float Dt);
		bool RunKettle(Unit& U, Unit& Hero, float Dt);
		bool RunPriest(Unit& U, Unit& Hero, float Dt);
		void RunGhost(Unit& U, Unit& Hero, float Dt);
		bool RunRival(Unit& U, float Dt);
		bool OddTakes(Unit& U, float Amount);
		void OddDeath(Unit& U);
		Vec BlowAt;           // where whatever is in the air hits somebody
		// Rooms.cpp
		/** Whether something you are buying slips through for nothing. */
		bool Unscanned();
		void HitWall(Unit& U, int CellIndex);
		void Breach(int CellIndex);
		/** Opens a front door that is not locked, if somebody is walking into it. */
		void PushDoor(const Unit& U, Vec Move, float Dt);
		/** Magic at P, on any runes within Reach of it. */
		void Dispel(Vec P, float Reach, float Times);
		void FillRooms();
		void RunRooms(float Dt);
		void Rouse(Unit& U);
		bool RoomTakes(Unit& U, float& Amount);
		void RoomDeath(const Unit& U);
		bool RunRoomer(Unit& U, float Dt);
		void Regret(const Unit& U);
		void FinishFloor();
		void Lose(const std::string& Reason);

		// Combat.cpp
		/** With is used in place of whatever is in hand. True if something close by was hit. */
		bool Attack(Unit& U, Vec Direction, int Skill = -1, const WeaponDef* With = nullptr);
		/** What an attack made right now would count as, or -1 for nothing special. */
		int SkillNow(const Unit& U, Vec Move, float Still) const;
		void Swing(Unit& U, int Skill);
		/** One swing of the pickaxe. Block is a cell in reach, or -1. */
		void SwingPickaxe(Unit& U, int Block, int Skill);
		void Unleash(Unit& U, int Skill, Vec Direction, float Damage);
		void Practise(int Skill, int Worth);
		void Dig(Unit& U, int CellIndex);
		void Fire(const Unit& U, Vec Direction, float Speed);
		void CastSpell(Unit& U, int Spell, Vec Aim);
		/** What a spell does, however it came about. */
		void Conjure(Unit& U, int Spell, Vec Aim);
		void Drink(Unit& U, ItemSlot Sort);
		/** What the weapon in hand does to something it has hit, besides hurting it. */
		void AlsoOnHit(Unit& Target, float Damage, bool Shot);
		void Freeze(Unit& U, float Seconds) const;
		void FreezeAround(Vec Where, float Reach, float Seconds);
		/** Where a spell aimed at Aim ends up: in the open, with nothing in between. */
		Vec Spot(const Unit& U, Vec Aim, float Reach) const;
		void Zap(Unit& U, const SpellDef& S, int Spell, float Damage);
		void Blink(Unit& U, Vec Goal);
		void LandStrikes(float Dt);
		void Explode(const Shot& B);
		/** What a spell that goes off does besides hurting: fire, cold, a push, and holes in the walls. */
		void AlsoBlasts(Unit& U, const SpellDef& S, Vec At, float Radius, float Damage);
		void BreakRound(Vec At, float Radius);
		void WorkOutSpells(Unit& U);
		void MoveShots(float RealDt);
		void TurnRound(Shot& B);
		void LandSlams(float Dt);
		/** Leaves somebody cold or on fire. Damage is what the blow did. */
		void Coat(Unit& U, const SpellDef& With, float Damage);
		void Smoulder(Unit& U, float Dt);
		void Afflict(Unit& U, float Chill, float Burn, float Damage);
		/** Exact = no armour or other rules between the amount and the health lost. */
		void KillHostile(Unit& U);
		void KillHero(Unit& U);
		Blow Hitting = Blow::Hand; // what anyone hurt just now is being hurt with
		void GainXp(int Amount);
		void NextLesson();
		/** Whether the tutorial has yet to come to digging this, and needs it to be there when it does. */
		bool KeptForLater(Tile Kind) const;
		void JudgePoints();
		void CountPunched();
		void Join(int Class);
		bool Bare = false; // whether what is going on is somebody being hit with a hand
		void RunLesson(float Dt, const PlayerInput& Input, Vec Was);
		Vec GaryAt;
		bool WasInAir = false;
		size_t Heard = 0; // how many of the Events a lesson has already counted
		void FreeChild(int CellIndex);
		void DropLoot(const Unit& From, bool First = true);
		void PickUpLoot(float Dt);

		float GoldTimes() const { return 1.f + (Sheet().Can(ItemSkill::DoublePoints) ? SkillNumber(ItemSkill::DoublePoints, "Gold") : 0.f); }

		// Behaviour.cpp
		Vec Follow(const Unit& U, const std::vector<int>& Field) const;
		const Unit* NearestFoe(const Unit& U, float Within) const;
		void RunEnemy(Unit& U, float Dt);
		void RunFriend(Unit& U, float Dt);
		void RunGates(float Dt);
		/** Sees to it that nobody is standing where the way out of a boss room was. */
		void ClearGate(int Room);

		// Bosses.cpp
		void RunBoss(Unit& U, float Dt);
		bool RunHatchling(Unit& U, float Dt);
		Unit* BossIn(int Room);
		float BossTakes(Unit& U, float Amount);
		bool DigBoss(const Unit& U);
		void Mended(const Unit& U);
	};
}
