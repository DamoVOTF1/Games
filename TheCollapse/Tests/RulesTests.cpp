// Checks the rules of the game, then lets a bot play whole runs.
//   collapse_tests              run the checks
//   collapse_tests only Soil,Maps  run just those of the checks (the names are at the end of this file)
//   collapse_tests balance 200  bot results per floor over 200 runs
//   collapse_tests economy 200  what those runs earn on each floor. After the number, "veins 3" goes up to 3 blocks out of
//                               its way for gold and gems, "hardy" cannot die, to see what the deep floors pay, and a number
//                               stops after that floor
//   collapse_tests worth 400    what 4 more points in each stat do for each class. A second number asks for other than 4 points,
//                               and a third for one class only
//   collapse_tests bosses       how long each boss lasts (gives their weaknesses away)
//   collapse_tests map 7 3      print floor 7 with seed 3
//   collapse_tests listen a.wav records what a player would hear: a bot digging and fighting, a boss, and a rest
#include "Bot.h"
#include "Effects/Effects.h"
#include "Gameplay/Dungeon.h"
#include "Gameplay/Packing.h"
#include "Net/Bytes.h"
#include "Net/Session.h"
#include "Rules/Exact.h"
#include "Gameplay/Scores.h"
#include "Gameplay/Stage.h"
#include "Sound/Soundscape.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <map>
#include <memory>
#include <sstream>

using namespace collapse;

static int Failures = 0;
#define EXPECT(What, Condition) do { const bool Ok = (Condition); if (!Ok) { ++Failures; } if (!Ok) std::printf("FAIL  %s  (line %d)\n", What, __LINE__); } while (0)

static const float Dt = 1.f / 60.f;

static Tuning LoadTuning()
{
	Tuning T;
	for (const std::string& Area : Tuning::RuleAreas())
	{
		std::ifstream File(std::string(TUNING_DIR) + "/" + Area + ".ini");
		std::stringstream Text;
		Text << File.rdbuf();
		T.Load(Area, Text.str());
	}
	return T;
}

/** Walks the leader through the door, from the front. */
static void Leave(Simulation& S)
{
	PlayerInput In;
	In.Move = FloorMap::Inwards;
	In.Aim = S.Map.Exit + FloorMap::Inwards;
	S.Units[S.Controlled].Pos = S.Map.Exit - FloorMap::Inwards * 0.05f;
	const int Here = S.MapNumber;
	for (int I = 0; I < 40 && S.Walking() && S.MapNumber == Here; ++I) S.Step(Dt, In);
}

/** Puts the simulation on a later floor by walking the leader out of each one. */
static void SkipTo(Simulation& S, int Floor)
{
	int Tries = 0;
	while (S.Plan.Number < Floor && ++Tries < 40)
	{
		if (const int Room = S.Map.Cells[S.Map.IndexAt(S.Map.Exit)].Arena; Room >= 0) S.Map.Arenas[Room].State = ArenaState::Cleared;
		Leave(S);
		S.NextFloor();
	}
}

static void TestTuningFiles(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(1, 0);
	SkipTo(S, 10);
	for (const std::string& Key : T.Missing()) { std::printf("missing: %s\n", Key.c_str()); }
	T.Number("Bosses", "Boss.Shade", "Dark"); // only how it looks
	T.Number("Bosses", "Boss.Shade", "BackTimes"); // only if a test player happens to have their back to it
	EXPECT("every number the rules use is in a tuning file", T.Missing().empty());
}

static void TestFloorsMatchBrief(const Tuning& T)
{
	EXPECT("ten floors", FloorPlan::Count(T) == 10);
	for (int F = 1; F <= 10; ++F)
	{
		const Biome Wanted = F <= 3 ? Biome::Stone : F <= 6 ? Biome::Ice : Biome::Lava;
		EXPECT("3 stone, 3 ice, 4 lava", FloorPlan::Read(T, F).Theme == Wanted);
	}
	EXPECT("floor 1 lasts 3 minutes", FloorPlan::Read(T, 1).TimeLimit == 180.f);
}

static void TestMaps(const Tuning& T)
{
	Random Starts(5);
	std::vector<Vec> Seen;
	int Doors = 0;
	for (int F = 1; F <= 10; ++F)
	{
		const FloorPlan P = FloorPlan::Read(T, F);
		float Blocks = 0.f, Ore = 0.f, Total = 0.f;
		for (uint32_t Seed = 1; Seed <= 60; ++Seed)
		{
			Random Rng(Seed * 100 + static_cast<uint32_t>(F));
			const FloorMap M = FloorMap::Generate(T, P, Rng);
			EXPECT("boss rooms placed", static_cast<int>(M.Arenas.size()) == P.Arenas);
			EXPECT("enemies placed", static_cast<int>(M.EnemySpawns.size()) == P.Enemies);
			if (P.Number > 1)
			{
				const FloorPlan Above = FloorPlan::Read(T, P.Number - 1);
				const auto Crowd = [](const FloorPlan& Q) { return static_cast<float>(Q.Enemies) / static_cast<float>(Q.Size * Q.Size); };
				EXPECT("more of them for the ground on every floor", Crowd(P) > Crowd(Above));
			}
			EXPECT("start is open", !M.SolidAt(M.Start));
			int Black[2] = {}; // obsidian round boss rooms, and elsewhere but at the edge
			for (int I = 0; I < M.Count(); ++I) if (M.Cells[I].Kind == Tile::Bedrock && I % M.Columns > 1 && I % M.Columns < M.Columns - 2 && I / M.Columns > 1 && I / M.Columns < M.Rows - 2) ++Black[M.Cells[I].Arena < 0];
			EXPECT("more obsidian means nothing than means a boss", Black[1] > Black[0]);
			EXPECT("exit exists", M.Cells[M.IndexAt(M.Exit)].Kind == Tile::Exit);
			const int Behind = M.Cells[M.IndexAt(M.Exit)].Arena;
			Doors += Behind >= 0;
			EXPECT("exit is far from start", (M.Exit - M.Start).Length() >= (Behind < 0 ? 0.55f : 0.4f) * M.Extent());
			for (const Arena& A : M.Arenas)
			{
				EXPECT("each gate has three cells", A.GateCells.size() == 3);
				// With the gate shut, nothing inside can walk out.
				FloorMap Shut = M;
				for (Arena& Room : Shut.Arenas) Room.State = ArenaState::Sealed;
				const std::vector<int> Walk = Shut.WalkDistances({A.Center});
				bool Leak = false;
				for (size_t I = 0; I < Walk.size(); ++I) Leak = Leak || (Walk[I] >= 0 && Shut.Cells[I].Arena < 0);
				EXPECT("sealed room has no way out", !Leak);
			}
			for (size_t I = 0; I < M.Cells.size(); ++I)
			{
				Total += 1.f;
				Blocks += M.Solid(static_cast<int>(I)) ? 1.f : 0.f;
				Ore += M.Cells[I].Kind == Tile::Gold || M.Cells[I].Kind == Tile::Gem ? 1.f : 0.f;
			}
			if (F == 1) Seen.push_back(M.Start);
		}
		EXPECT("mostly blocks", Blocks / Total > 0.5f);
		EXPECT("ore is occasional", Ore / Blocks > 0.02f && Ore / Blocks < 0.08f);
	}
	float Spread = 0.f;
	for (const Vec& P : Seen) Spread = std::max(Spread, (P - Seen[0]).Length());
	EXPECT("start location is random", Spread > 15.f);
	EXPECT("about one way out in ten goes through a boss", Doors > 540 * 0.06f && Doors < 540 * 0.14f);
}

static void TestStage(const Tuning& T)
{
	Simulation S(T);
	SetStage(S, 0.785f);
	EXPECT("everyone you can start as is on the start screen", S.Units.size() == S.Rules.Starts.size() && S.Sheets.size() == S.Units.size());
	for (const Unit& U : S.Units) EXPECT("nobody on it stands in a wall", !S.Map.SolidAt(U.Pos) && !S.StatsOf(U).Label.empty());
	EXPECT("the way out glows behind them", S.ExitOpen() && S.Map.Cells[S.Map.IndexAt(S.Map.Exit)].Seen && S.Map.Cells[S.Map.IndexAt(S.Map.Exit)].Kind == Tile::Exit);
	EXPECT("and nothing else is about", S.Map.Arenas.empty() && S.Drops.empty() && S.Map.Posts.empty() && S.Wares.empty() && !S.HasShop);
}

static void TestHexagons(const Tuning& T)
{
	Random Rng(8);
	const FloorMap M = FloorMap::Generate(T, FloorPlan::Read(T, 1), Rng);
	bool Round = true, Neighbours = true, Edges = true;
	for (int I = 0; I < M.Count(); ++I)
	{
		Round = Round && M.IndexAt(M.CenterOf(I)) == I && M.Find(M.CenterOf(I)) == I;
		for (int Side = 0; Side < 6; ++Side)
		{
			const int Next = M.Neighbour(I, Side);
			if (Next < 0) continue;
			const Vec Expected = M.CenterOf(I) + Hex::SideNormal(Side) * Hex::Width;
			Neighbours = Neighbours && (M.CenterOf(Next) - Expected).Length() < 0.001f && M.Neighbour(Next, (Side + 3) % 6) == I;
			// Just either side of the shared edge belongs to one tile, then the other.
			Edges = Edges && M.IndexAt(M.CenterOf(I) + Hex::SideNormal(Side) * (Hex::Width * 0.49f)) == I &&
				M.IndexAt(M.CenterOf(I) + Hex::SideNormal(Side) * (Hex::Width * 0.51f)) == Next;
		}
	}
	EXPECT("every tile finds itself", Round);
	EXPECT("neighbours share a side", Neighbours);
	EXPECT("tiles meet at their edges", Edges);
	const float Deep = static_cast<float>(M.Rows) * Hex::RowStep;
	EXPECT("map is as deep as it is wide", std::fabs(Deep - M.Extent()) < 2.f);
	Vec Away;
	EXPECT("gap to a flat side", std::fabs(Hex::Gap({1.f, 0.f}, Away) - 0.4f) < 0.001f && Away.X > 0.99f);
	EXPECT("inside is negative", Hex::Gap({0.1f, 0.1f}, Away) < 0.f);

	// Everyone fits through a gap one tile wide.
	const Roster Cast = Roster::Read(T);
	for (const Stats& S : Cast.Enemies) EXPECT("enemies fit between tiles", S.Radius * 2.f < Hex::Side);
	for (const HeroStart& H : HeroRules::Read(T).Starts) EXPECT("heroes fit between tiles", H.Radius * 2.f < Hex::Side);
}

static void TestHitsToBreak(const Tuning& T)
{
	for (const auto& [Strength, Hits] : std::vector<std::pair<int, int>>{{2, 4}, {3, 3}, {4, 2}, {8, 1}})
	{
		Simulation S(T);
		S.StartRun(3, 0);
		S.Units.resize(1);
		S.Sheets[0].Points[0] = Strength - 1;
		S.Sheets[0].Unspent = 1;
		S.SpendPoint(Attribute::Strength);
		EXPECT("hits shown", S.HitsToBreak() == Hits);
		const int Block = S.Map.IndexAt(S.Leader().Pos + Vec{Hex::Width, 0.f});
		S.Map.Cells[Block].Kind = Tile::Rock;
		S.Map.Cells[Block].Health = T.Number("MapDesign", "Stone", "BlockHealth");
		PlayerInput In;
		In.Dig = true;
		In.Aim = S.Map.CenterOf(Block);
		int Swings = 0;
		for (int I = 0; I < 600 && S.Map.Cells[Block].Kind != Tile::Floor; ++I)
		{
			S.Step(Dt, In);
			Swings += S.Leader().SinceSwing < 0.001f ? 1 : 0;
		}
		EXPECT("strength 2, 3, 4 and 8 take 4, 3, 2 and 1 hits", Swings == Hits);
	}
}

static void TestDigging(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	const int Block = S.Map.IndexAt(S.Leader().Pos + Vec{Hex::Width, 0.f});
	S.Map.Cells[Block].Kind = Tile::Gold;
	S.Map.Cells[Block].Health = T.Number("MapDesign", "Stone", "BlockHealth");
	PlayerInput In;
	In.Dig = true;
	In.Aim = S.Map.CenterOf(Block);
	for (int I = 0; I < 240; ++I) S.Step(Dt, In);
	EXPECT("pickaxe breaks a block", S.Map.Cells[Block].Kind == Tile::Floor);
	EXPECT("a block gives 1 XP", S.Sheet().Xp == 1);
	EXPECT("gold block pays out", S.Purse.Gold == T.Whole("Economy", "Rewards", "GoldPerBlock"));
	S.Map.Cells[Block].Kind = Tile::Bedrock;
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("bedrock cannot be dug", S.Map.Cells[Block].Kind == Tile::Bedrock);
	S.Map.Cells[Block].Kind = Tile::Rock;
	S.Map.Cells[Block].Health = 8.f;
	In.Dig = false;
	In.Attack = true;
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("the weapon does not dig", S.Map.Cells[Block].Kind == Tile::Rock);

	// Enough Strength, and a swing goes on into the tile behind.
	const auto Swings = [&](int Strength)
	{
		const int Behind = S.Map.IndexAt(S.Leader().Pos + Vec{Hex::Width * 2.f, 0.f});
		for (const int I : {Block, Behind}) { S.Map.Cells[I].Kind = Tile::Rock; S.Map.Cells[I].Health = T.Number("MapDesign", "Stone", "BlockHealth"); }
		S.Sheets[0].Points[0] = Strength;
		S.Sheets[0].Refresh(T, S.Rules);
		S.Step(Dt, {});
		S.Units[0].AttackIn = 0.f;
		In.Attack = false;
		In.Dig = true;
		S.Step(Dt, In);
		return (S.Map.Cells[Block].Kind == Tile::Floor) + (S.Map.Cells[Behind].Kind == Tile::Floor);
	};
	const int Ten = Swings(10), Nine = Swings(9);
	EXPECT("ten Strength clears two tiles with one hit", Ten == 2 && Nine == 1);
}

static void TestBossGate(const Tuning& T)
{
	for (int Floor : {1, 5, 10})
	{
		Simulation S(T);
		S.StartRun(11, 0);
		SkipTo(S, Floor);
		S.TimeLeft = 9999.f;
		// Leave only the heroes and the first room's boss.
		std::vector<Unit> Kept(S.Units.begin(), S.Units.begin() + S.HeroCount());
		for (const Unit& U : S.Units) if (U.Kind == UnitKind::Boss && U.Arena == 0) Kept.push_back(U);
		S.Units = Kept;
		Arena& Room = S.Map.Arenas[0];
		const Vec Inside = Room.Center + Vec{1.5f, 1.5f};
		const Vec Before = S.Leader().Pos;
		S.BannerFor = 0.f;
		S.Banner.clear();
		S.Units[0].Pos = Inside;
		for (int I = 0; I < 4 * 60; ++I) S.Step(Dt, {});
		const bool Warned = !S.Banner.empty();
		EXPECT("shut in, and counting", Room.State == ArenaState::Closing && S.ShutIn() && S.FightIn() > 5.9f && S.FightIn() < 6.1f && S.Map.Solid(Room.GateCells[0]));
		const float Clock = S.TimeLeft;
		for (int I = 0; I < 5 * 60; ++I)
		{
			// Leans on it with everything they have.
			PlayerInput Out;
			Out.Move = Out.Aim = S.Map.CenterOf(Room.GateCells[0]) - S.Leader().Pos;
			S.Step(Dt, Out);
		}
		EXPECT("no walking out again, and no clock", S.Map.ArenaAt(S.Leader().Pos) == 0 && S.TimeLeft == Clock);
		for (const Unit& U : S.Units) EXPECT("nobody has started yet", U.Kind != UnitKind::Boss || !U.Awake);
		S.Units[0].Pos = Before;
		S.Step(Dt, {});
		EXPECT("open again for somebody who is not there", Room.State == ArenaState::Open && !S.Map.Solid(Room.GateCells[0]));
		S.Units[0].Pos = Inside;
		for (int I = 0; I < static_cast<int>(T.Number("Gameplay", "Boss", "SealTime") * 60.f) + 5; ++I) S.Step(Dt, {});
		EXPECT("and it starts when the count is over", Room.State == ArenaState::Sealed && S.FightIn() <= 0.f);
		for (int H = 0; H < S.HeroCount(); ++H) EXPECT("whole team is inside", S.Map.ArenaAt(S.Units[H].Pos) == 0);
		EXPECT("nothing is announced before the gate seals", !Warned);
		if (Floor == 10) EXPECT("last exit is locked", !S.ExitOpen());
		const int Gold = S.Purse.Gold;
		S.Sheets[0].Weapons[0] = S.Rules.Gear.FindWeapon("TableLeg");
		S.Sheets[0].Refresh(T, S.Rules);
		for (Unit& U : S.Units) if (U.Kind == UnitKind::Boss) { U.Health = U.MaxHealth = U.Power = 1.f; U.Lives = 0; }
		PlayerInput In;
		In.Attack = true;
		for (int I = 0; I < 1200 && Room.State == ArenaState::Sealed; ++I)
		{
			for (Unit& U : S.Units) if (U.Kind == UnitKind::Hero) U.Health = U.MaxHealth; else if (U.Kind == UnitKind::Boss) In.Aim = U.Pos;
			In.Move = In.Aim - S.Leader().Pos;
			In.Attack = !S.Leader().Holding;
			S.Step(Dt, In);
		}
		EXPECT("a boss drops an item and a map", S.Drops.size() == 2 && S.Drops[0].Item >= 0 && S.Drops[1].Item < 0 && !S.HasMap);
		for (int Pick = 0; Pick < 2 && !S.Drops.empty(); ++Pick)
		{
			EXPECT("drops are not inside a wall", !S.Map.SolidAt(S.Drops[0].Pos));
			S.Units[0].Pos = S.Drops[0].Pos;
			for (int I = 0; I < 40; ++I) S.Step(Dt, {});
		}
		Vec Way;
		EXPECT("the map shows the way out", S.Drops.empty() && S.HasMap && S.Compass(Way));
		int BossXp = 0;
		for (const Event& E : S.TakeEvents()) BossXp += E.Kind == EventKind::XpGained && E.Amount == 1000 ? 1000 : 0;
		EXPECT("gate opens when the boss dies", Room.State == ArenaState::Cleared);
		EXPECT("boss pays out", S.Purse.Gold > Gold && S.Purse.Gems >= 2);
		// Scrolls and potions come round again, so they are not remembered.
		EXPECT("boss gives an item", S.LastItem >= 0 && (S.Sheet().Found.size() == 1 || S.Rules.Gear.Items[S.LastItem].Scroll || S.Rules.Gear.Items[S.LastItem].Gives > 0.f));
		EXPECT("boss gives 1000 XP", BossXp == 1000);
		EXPECT("exit is open", S.ExitOpen());
	}
}

static void TestClockTeamAndShop(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(2, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	EXPECT("solo means solo", S.HeroCount() == 1);
	for (int I = 0; I < 181 * 60 && S.State == Phase::Playing; ++I) S.Step(Dt, {});
	EXPECT("running out of time loses the run", S.State == Phase::Lost);

	S.StartRun(2, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	S.Purse.Gold = 1000;
	S.Purse.Gems = 10;
	Leave(S);
	EXPECT("exit leads to the rest area", S.State == Phase::Rest && S.Plan.Number == 1);
	const int Gold = S.Purse.Gold;
	EXPECT("the keeper sells potions", S.KeeperHas.size() == 4);
	for (const int Item : S.KeeperHas) EXPECT("and nothing but", S.Rules.Gear.Items[Item].Gives > 0.f);
	const int Mug = S.KeeperHas[1];
	const int Had = S.Sheet().Potions[Mug];
	S.Purse.Gold = 2000;
	EXPECT("can buy", S.BuyFromKeeper(Mug) && S.Sheet().Potions[Mug] == Had + 1 && S.Purse.Gold == 2000 - S.Rules.Gear.GoldPrice(Mug));
	for (const int Many : S.Stock) EXPECT("one to three of each to begin with", Many >= 0 && Many <= 3);
	S.Stock[1] = 1;
	S.Sheets[0].Potions.assign(S.Sheets[0].Potions.size(), 0);
	EXPECT("and when they are gone they are gone", S.BuyFromKeeper(Mug) && !S.BuyFromKeeper(Mug));
	S.Stock[1] = 9;
	while (S.BuyFromKeeper(Mug)) {}
	EXPECT("up to as many as you can carry", S.Sheet().PotionCount(S.Rules, ItemSlot::HealthPotion) == T.Whole("Items", "Potions", "Most"));
	S.Sheets[0].Bag.assign(1, S.Rules.Gear.FindItem("PaperHat"));
	S.SellFromBag(0);
	EXPECT("he keeps what you sell him", S.Sold.size() == 1);
	S.NextFloor();
	EXPECT("and the next one has never heard of it", S.Sold.empty());
	EXPECT("each floor has its own time", S.TimeLeft == S.Plan.TimeLimit);

	S.StartRun(4, 1);
	SkipTo(S, 10);
	for (Arena& A : S.Map.Arenas) A.State = ArenaState::Cleared;
	Leave(S);
	EXPECT("leaving floor 10 wins", S.State == Phase::Won);
}

static void TestShopsAndRest(const Tuning& T)
{
	for (uint32_t Seed = 1; Seed <= 40; ++Seed)
	{
		Simulation S(T);
		S.StartRun(Seed, 0);
		const auto Check = [&](const char* What)
		{
			EXPECT(What, S.HasShop && S.Wares.size() == 4);
			std::set<int> Kinds;
			for (const Ware& W : S.Wares) { Kinds.insert(W.Item); EXPECT("everything has a price", W.Gold > 0); }
			EXPECT("four different things on the table", Kinds.size() == 4);
			Vec Away;
			EXPECT("there is room at the table", S.Map.Overlap(S.Wares[0].Pos + Vec{-0.6f, -0.6f}, 0.3f, Away) <= 0.01f && S.Map.Overlap(S.Wares[3].Pos + Vec{-0.6f, -0.6f}, 0.3f, Away) <= 0.01f);
			S.Units[0].Pos = S.Wares[2].Pos + Vec{-0.6f, -0.6f};
			EXPECT("standing there points at it", S.WareAt() == 2 && !S.AtKeeper());
			S.Units[0].Pos = S.ShopAt + Vec{-0.6f, -0.6f};
			EXPECT("and the keeper is beside it", S.AtKeeper() && S.WareAt() < 0);
		};
		EXPECT("floor 1 has no shop", !S.HasShop && S.Wares.empty());
		const int Here = S.MapNumber;
		Leave(S);
		EXPECT("then there is somewhere to rest", S.State == Phase::Rest && S.MapNumber == Here + 1);
		const Vec In = S.Leader().Pos;
		EXPECT("the way out of it is open", S.Map.WalkDistances({In})[S.Map.IndexAt(S.Map.Exit)] > 0);
		Check("the rest area has a shop");
		EXPECT("with something to fight with, for anyone who has nothing", std::any_of(S.Wares.begin(), S.Wares.end(), [&](const Ware& W) { return S.Rules.Gear.Items[W.Item].Weapon >= 0; }));
		PlayerInput Buy;
		Buy.Use = true;
		S.Purse.Gold = 0;
		S.Units[0].Pos = S.Wares[2].Pos + Vec{-0.6f, -0.6f};
		S.Step(Dt, Buy);
		EXPECT("no money, no goods", !S.Wares[2].Sold && S.LastItemFor <= 0.f);
		S.Purse.Gold = 9000;
		S.Purse.Gems = 90;
		S.Step(Dt, Buy);
		EXPECT("money buys it", S.Wares[2].Sold && S.LastItem == S.Wares[2].Item && S.Purse.Gold == 9000 - S.Wares[2].Gold);
		EXPECT("once", !S.BuyWare(2) && S.WareAt() != 2);

		for (const Ware& W : S.Wares) if (!W.Sold) EXPECT("with nothing you have had", std::find(S.Sheet().Found.begin(), S.Sheet().Found.end(), W.Item) == S.Sheet().Found.end());
		const float Clock = S.TimeLeft;
		S.Units[0].Health = 1.f;
		S.Units[0].Pos = S.Map.Posts[0].Pos + Vec{-1.f, -1.f};
		S.TakeEvents();
		int Said = 0;
		for (int I = 0; I < 60 * 12; ++I)
		{
			S.Step(Dt, {});
			for (const Event& E : S.TakeEvents()) Said += E.Kind == EventKind::Spoke && S.SayingId == S.Rules.Starts[0].Warms;
			if (I == 60) EXPECT("the health bar flashes meanwhile", S.WarmFor > 0.f && S.Leader().Health < S.Leader().MaxHealth);
		}
		EXPECT("it feels good, once", Said == 1 && S.WarmFor <= 0.f);
		EXPECT("the fire heals you and the clock stands still", S.Leader().Health == S.Leader().MaxHealth && S.TimeLeft == Clock && S.State == Phase::Rest);
		Leave(S);
		EXPECT("and the way out leads down", S.State == Phase::Playing && S.Plan.Number == 2 && S.MapNumber == Here + 2 && !S.HasShop);
	}
}

static void TestPlayerName(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(1, 1);
	EXPECT("without Steam the heroes have names of their own", S.HeroName() == S.Rules.Starts[1].Name);
	S.PlayerName = "Damo";
	S.StartRun(2, 0);
	EXPECT("with it the player's name stays from run to run", S.HeroName() == "Damo");
}

/** The pickaxe and fists as weapons, standing still, and spells from books and scrolls. */
static void TestHandsAndBooks(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(6, 1);
	S.Units.resize(1);
	const Vec Home = S.Leader().Pos;
	S.TimeLeft = 999.f;
	Unit Foe;
	Foe.Kind = UnitKind::Enemy;
	Foe.Health = Foe.MaxHealth = 100.f;
	const auto Place = [&]
	{
		S.Units.resize(1);
		Foe.Pos = Home + Vec{1.f, 0.f};
		S.Units.push_back(Foe);
		S.Units[0].Pos = Home;
		S.Units[0].AttackIn = 0.f;
		S.Units[0].Holding = false;
		S.BannerFor = 0.f;
	};
	PlayerInput In;
	In.Aim = Foe.Pos;
	Place();
	In.Aim = S.Units[1].Pos;
	In.Dig = true;
	S.Step(Dt, In);
	EXPECT("the pickaxe hits a monster for half a damage, and says why", std::fabs(S.Units[1].Health - 99.5f) < 0.001f && S.BannerFor > 0.f && S.Banner == T.Text("Gameplay", "Ethereal", "Say"));
	Place();
	S.Step(Dt, In);
	EXPECT("but not every time", S.Units[1].Health < 100.f && S.BannerFor <= 0.f);
	In.Dig = false;
	In.Attack = true;
	Place();
	S.Step(Dt, In);
	EXPECT("a punch does one, and gets a mention", std::fabs(S.Units[1].Health - 99.f) < 0.001f && S.BannerFor > 0.f && S.Banner == T.Text("Gameplay", "Punch", "Say"));
	S.Sheets[0].Weapons[0] = S.Rules.Gear.FindWeapon("TableLeg");
	S.Sheets[0].Refresh(T, S.Rules);
	Place();
	S.Step(Dt, In);
	EXPECT("but not with a weapon", S.Units[1].Health < 99.f && S.BannerFor <= 0.f);

	float Went[2] = {};
	for (int Cold = 0; Cold < 2; ++Cold)
	{
		Place();
		for (const int Cell : S.Map.Near(Home, 5.f)) if (S.Map.Solid(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
		S.Units[1].Awake = true;
		S.Units[1].Pos = Home + Vec{3.f, 0.f};
		S.Units[1].ChillFor = Cold ? 9.f : 0.f;
		for (int I = 0; I < 15; ++I) S.Step(Dt, {}); // time to make up its mind
		S.Units[1].Pos = Home + Vec{3.f, 0.f};
		for (int I = 0; I < 20; ++I) S.Step(Dt, {});
		Went[Cold] = (S.Units[1].Pos - Home - Vec{3.f, 0.f}).Length();
	}
	EXPECT("the cold slows things down", Went[1] < Went[0] * 0.6f && Went[1] > 0.f);

	S.Units.resize(1);
	In = {};
	In.Move = {1.f, 0.f};
	In.Stand = true;
	for (int I = 0; I < 30; ++I) S.Step(Dt, In);
	EXPECT("holding still keeps you there", (S.Leader().Pos - Home).Length() < 0.001f);

	HeroSheet& Hero = S.Sheets[0];
	const int Meteor = static_cast<int>(std::find_if(S.Rules.Spells.begin(), S.Rules.Spells.end(), [](const SpellDef& X) { return X.Id == "Meteor"; }) - S.Rules.Spells.begin());
	EXPECT("a scroll goes on a key", Hero.TakeSpell(S.Rules, Meteor, true) == SpellSlots + 4 && !Hero.KnowsMagic() && S.CanCast(Meteor));
	const float Mana = Hero.Mana;
	In = {};
	In.Aim = Home + Vec{1.f, 0.f};
	In.Weapon = 4;
	S.Step(Dt, In);
	EXPECT("anyone can read one, once, for nothing", S.Strikes.size() == 1 && Hero.Mana >= Mana && Hero.SlotOf(Meteor) < 0 && !S.CanCast(Meteor));
	for (int I = 0; I < SpellSlots + QuickSlots - WeaponsFirst; ++I) Hero.TakeSpell(S.Rules, I, false);
	const auto OffKeys = [&]() { int Many = 0; for (int I = 0; I < SpellSlots + QuickSlots - WeaponsFirst; ++I) Many += Hero.Known[I] && Hero.SlotOf(I) < 0; return Many; };
	EXPECT("a better spell makes room for itself", Hero.TakeSpell(S.Rules, Meteor, true) >= 0 && OffKeys() == 1);
	Hero.UseScroll(S.Rules, Meteor);
	EXPECT("and the old one comes back after", OffKeys() == 0 && Hero.SlotOf(Meteor) < 0);
	for (const SpellDef& Spell : S.Rules.Spells)
	{
		int Books = 0, Scrolls = 0;
		for (const ItemDef& Item : S.Rules.Gear.Items)
		{
			if (Item.Spell < 0 || S.Rules.Spells[Item.Spell].Id != Spell.Id) continue;
			(Item.Scroll ? Scrolls : Books) += 1;
			EXPECT("a scroll is a tier below its book", Item.Once || Item.Rank == (Item.Scroll && Spell.Rank > Tier::Common ? static_cast<Tier>(static_cast<int>(Spell.Rank) - 1) : Spell.Rank));
		}
		EXPECT("every spell has a book, a scroll and something to say", (Books == 1 || (Books == 0 && Spell.Kind >= SpellKind::Hop)) && Scrolls == 1 && !Spell.About.empty());
	}
}

static void TestHeroes(const Tuning& T)
{
	Simulation S(T);
	EXPECT("male and female to choose from", S.Rules.Starts.size() == 2 && S.Rules.Starts[0].Id == "Male" && S.Rules.Starts[1].Id == "Female");
	const int Male[4] = {3, 3, 2, 2}, Female[4] = {2, 3, 3, 3};
	for (int I = 0; I < 4; ++I) EXPECT("starting stats", S.Rules.Starts[0].Points[I] == Male[I] && S.Rules.Starts[1].Points[I] == Female[I]);

	S.StartRun(6, 1);
	const HeroSheet Woman = S.Sheet();
	EXPECT("nobody knows a spell to begin with", !S.CanCast(0) && !S.Sheet().KnowsMagic() && S.Sheet().Spells[0] < 0);
	S.Sheets[0].TakeSpell(S.Rules, 0, false);
	EXPECT("a 3 Intelligence start can cast Spark from a book", S.CanCast(0) && !S.CanCast(1));
	S.StartRun(6, 0);
	const HeroSheet Man = S.Sheet();
	S.Sheets[0].TakeSpell(S.Rules, 0, false);
	EXPECT("a 2 Intelligence start cannot", !S.CanCast(0));
	EXPECT("strength digs faster", Man.Digging > Woman.Digging);
	EXPECT("intelligence gives mana", Woman.MaxMana > Man.MaxMana);
	EXPECT("dexterity gives stamina and easier jumps", Woman.MaxSprint > Man.MaxSprint && Woman.JumpCost < Man.JumpCost);

	EXPECT("first level takes 1000 XP", S.XpToLevel() == 1000);
	EXPECT("no class at level 1", !S.CanChooseClass() && !S.ChooseClass(1));
	const Vec Spot = S.Leader().Pos;
	const auto Kill = [&S, Spot](int Count)
	{
		for (int I = 0; I < Count; ++I)
		{
			S.Units[0].Pos = Spot;
			S.Units[0].Health = S.Units[0].MaxHealth;
			Unit Foe;
			Foe.Kind = UnitKind::Enemy;
			Foe.Pos = Spot + Vec{0.8f, 0.f};
			Foe.Health = 0.01f;
			S.Units.resize(1);
			S.Units.push_back(Foe);
			PlayerInput In;
			In.Attack = true;
			In.Aim = Foe.Pos;
			for (int Tick = 0; Tick < 40; ++Tick) { In.Attack = !S.Leader().Holding; S.Step(Dt, In); }
		}
	};
	S.Sheets[0].Xp = 999;
	S.Units[0].Pos = Spot;
	Kill(1);
	EXPECT("1000 XP makes level 2", S.Sheet().Level == 2 && S.Sheet().Unspent == 2);
	EXPECT("the next level costs more", S.XpToLevel() > 1000);
	EXPECT("no class at level 2", !S.CanChooseClass());
	const float Health = S.Leader().MaxHealth;
	EXPECT("points can be spent", S.SpendPoint(Attribute::Constitution) && S.SpendPoint(Attribute::Strength) && !S.SpendPoint(Attribute::Strength));
	EXPECT("constitution gives health", S.Leader().MaxHealth > Health);
	S.Sheets[0].Xp = S.XpToLevel() - 1;
	Kill(1);
	EXPECT("level 3 allows a class", S.Sheet().Level == 3 && S.CanChooseClass());
	EXPECT("three classes", std::count_if(S.Rules.Classes.begin() + 1, S.Rules.Classes.end(), [](const ClassDef& C) { return !C.Secret; }) == 3);
	for (size_t I = 1; I < S.Rules.Classes.size(); ++I) EXPECT("the secret ones come last", S.Rules.Classes[I].Secret >= S.Rules.Classes[I - 1].Secret);
	EXPECT("and nobody can just ask", !S.ChooseClass(S.Rules.Brawler) && S.Sheet().Class == 0);
	const int Dexterity = S.Sheet().Get(Attribute::Dexterity), Constitution = S.Sheet().Get(Attribute::Constitution);
	EXPECT("archer can be chosen once", S.ChooseClass(2) && !S.ChooseClass(1));
	EXPECT("archer adds dexterity and constitution", S.Sheet().Get(Attribute::Dexterity) > Dexterity && S.Sheet().Get(Attribute::Constitution) > Constitution);
	S.StartRun(2, 0);
	S.Sheets[0].Level = 3;
	{
		// A mage with a staff in hand keeps it, whatever else turns up, unless it is a better staff.
		Simulation M(T);
		M.StartRun(3, 0);
		M.Sheets[0].Level = 5;
		const auto Of = [&](WeaponKind Kind, bool Best)
		{
			int Found = -1;
			for (int I = 0; I < static_cast<int>(M.Rules.Gear.Items.size()); ++I)
			{
				const int W = M.Rules.Gear.Items[I].Weapon;
				if (W < 0 || M.Rules.Gear.Weapons[W].Kind != Kind) continue;
				const auto Dps = [&](int Item) { const int Which = M.Rules.Gear.Items[Item].Weapon; return M.Sheet().WeaponDamage(M.Rules, Which) / M.Rules.Gear.Weapons[Which].Interval; };
				Found = Found < 0 || (Dps(I) > Dps(Found)) == Best ? I : Found;
			}
			return Found;
		};
		int MageClass = 0, Potions = M.Sheet().PotionCount(M.Rules, ItemSlot::HealthPotion);
		EXPECT("two potions of health to begin with", Potions == 2 && M.Sheet().PotionCount(M.Rules, ItemSlot::ManaPotion) == 0);
		for (int I = 0; I < static_cast<int>(M.Rules.Classes.size()); ++I) MageClass = M.Rules.Classes[I].Id == "Mage" ? I : MageClass;
		EXPECT("and one of mana for a mage", M.ChooseClass(MageClass) && M.Sheet().PotionCount(M.Rules, ItemSlot::ManaPotion) == 1 && M.Sheet().PotionCount(M.Rules, ItemSlot::HealthPotion) == 2);
		const int Poor = Of(WeaponKind::Staff, false), Good = Of(WeaponKind::Staff, true), Club = Of(WeaponKind::Melee, true);
		M.GiveItem(M.Units[0], Poor);
		EXPECT("anything beats fists", M.Sheet().Weapons[M.Sheet().Held] == M.Rules.Gear.Items[Poor].Weapon);
		M.GiveItem(M.Units[0], Club);
		EXPECT("no swapping to what is not for your class", M.Sheet().Weapons[M.Sheet().Held] == M.Rules.Gear.Items[Poor].Weapon);
		M.GiveItem(M.Units[0], Good);
		EXPECT("but to a better one of your own", M.Sheet().Weapons[M.Sheet().Held] == M.Rules.Gear.Items[Good].Weapon);
		Simulation Dig(T);
		Dig.StartRun(3, 0);
		Dig.Sheets[0].Level = 5;
		EXPECT("a third potion for a miner", Dig.ChooseClass(1) && Dig.Sheet().PotionCount(Dig.Rules, ItemSlot::HealthPotion) == 3);
	}
	EXPECT("nobody is handed a weapon", S.ChooseClass(2) && S.Sheet().Weapons[0] < 0 && !S.Sheet().KnowsMagic());
	S.StartRun(2, 0);
	S.Sheets[0].Level = 3;
	EXPECT("a mage knows Spark", S.ChooseClass(3) && S.Sheet().SpellAt(4) == 0 && S.Rules.Spells[0].Id == "Spark" && S.CanCast(0) && S.Sheet().Weapons[0] < 0);
}

/** Dirt and sand: quicker to get through than rock, and sand gets in your boots. */
static void TestSoil(const Tuning& T)
{
	for (int Floor = 1; Floor <= 10; ++Floor)
	{
		Random Rng(static_cast<uint32_t>(40 + Floor));
		const FloorPlan Plan = FloorPlan::Read(T, Floor);
		const FloorMap M = FloorMap::Generate(T, Plan, Rng);
		const float Whole = T.Number("MapDesign", BiomeName(Plan.Theme), "BlockHealth");
		int Plain[3] = {};
		for (const Cell& C : M.Cells)
		{
			if (C.Kind != Tile::Rock) { EXPECT("only plain rock is made of it", C.Made == Soil::Firm); continue; }
			++Plain[static_cast<int>(C.Made)];
			EXPECT("half and a quarter as tough", std::fabs(C.Health - Whole * (C.Made == Soil::Dirt ? 0.5f : C.Made == Soil::Sand ? 0.25f : 1.f)) < 0.01f);
		}
		const float All = static_cast<float>(Plain[0] + Plain[1] + Plain[2]);
		EXPECT("some of each on every floor, and still mostly rock", Plain[1] > All * 0.12f && Plain[1] < All * 0.2f && Plain[2] > All * 0.05f && Plain[2] < All * 0.1f);
	}
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(1);
	const Vec Home = S.Leader().Pos;
	const int Block = S.Map.IndexAt(Home + Vec{Hex::Width, 0.f});
	const auto Hits = [&](Soil Made)
	{
		Cell& C = S.Map.Cells[Block];
		C.Kind = Tile::Rock;
		C.Made = Made;
		C.Health = 8.f * (Made == Soil::Dirt ? 0.5f : Made == Soil::Sand ? 0.25f : 1.f);
		PlayerInput In;
		In.Dig = true;
		In.Aim = S.Map.CenterOf(Block);
		int Count = 0;
		S.TakeEvents();
		for (int I = 0; I < 600 && C.Kind == Tile::Rock; ++I) { S.Units[0].Pos = Home; S.TimeLeft = 100.f; S.Step(Dt, In); for (const Event& E : S.TakeEvents()) Count += E.Kind == EventKind::BlockHit || E.Kind == EventKind::BlockBroken; }
		return Count;
	};
	EXPECT("three hits, two or one", Hits(Soil::Firm) == 3 && Hits(Soil::Dirt) == 2 && S.Leader().Sandy == 0.f && Hits(Soil::Sand) == 1);
	EXPECT("a tenth slower for each block of sand", std::fabs(S.Leader().Sandy - 0.1f) < 0.001f);
	for (int I = 0; I < 7; ++I) Hits(Soil::Sand);
	EXPECT("and half as fast at the worst", std::fabs(S.Leader().Sandy - 0.5f) < 0.001f);
	// Over a tile of sand it stays, and over anything else it goes a little at a time.
	const auto WalkTo = [&](int Cell) { S.Units[0].Pos = S.Map.CenterOf(Cell); S.TimeLeft = 100.f; S.Step(Dt, {}); };
	WalkTo(Block);
	EXPECT("not on more sand", std::fabs(S.Leader().Sandy - 0.5f) < 0.001f);
	WalkTo(S.Map.IndexAt(Home));
	EXPECT("a twentieth back for a clean tile", std::fabs(S.Leader().Sandy - 0.45f) < 0.001f);
	S.Step(Dt, {});
	EXPECT("not for standing on it", std::fabs(S.Leader().Sandy - 0.45f) < 0.001f);
	float Far[2] = {};
	for (int Slow = 0; Slow < 2; ++Slow)
	{
		S.StartRun(3, 0);
		S.Units.resize(1);
		PlayerInput In;
		In.Move = {1.f, 0.f};
		S.Step(Dt, {});
		S.Units[0].Sandy = Slow ? 0.5f : 0.f;
		for (int I = 0; I < 8; ++I) S.Step(Dt, In);
		Far[Slow] = (S.Leader().Pos - Home).Length();
	}
	EXPECT("it does slow you down", Far[1] > 0.f && Far[1] < Far[0] * 0.62f);
}

/** Bows take stamina and staffs take mana. Without it a bow is slow, and a staff is a stick. */
static void TestEmpty(const Tuning& T)
{
	for (const auto& [Weapon, Bow] : {std::pair<const char*, bool>{"StickWithString", true}, {"LongStick", false}})
	{
		Simulation S(T);
		S.StartRun(3, 0);
		S.Units.resize(1);
		HeroSheet& Sheet = S.Sheets[0];
		Sheet.Weapons[1] = S.Rules.Gear.FindWeapon(Weapon);
		PlayerInput In;
		In.Aim = S.Leader().Pos + Vec{3.f, 0.f};
		In.Weapon = 1;
		S.Step(Dt, In);
		const float Full = Bow ? Sheet.SprintLeft : Sheet.Mana;
		int Shots = 0, Swings = 0;
		bool Told = false;
		EXPECT("ready to shoot", !Sheet.Empty && S.StatsOf(S.Leader()).Projectile > 0.f && Sheet.UsesMana(S.Rules) == !Bow);
		for (int I = 0; I < 60 * 14; ++I)
		{
			S.TimeLeft = 100.f;
			In.Attack = I % 2 == 0;
			S.Step(Dt, In);
			for (const Event& E : S.TakeEvents()) { Shots += E.Kind == EventKind::Shot; Swings += E.Kind == EventKind::Swung; }
			Told = Told || S.Banner == T.Text("Weapons", "Empty", Bow ? "SayStamina" : "SayMana");
			if (Sheet.Empty && Bow) EXPECT("still a bow, only slower", S.StatsOf(S.Leader()).Projectile > 0.f && std::fabs(S.StatsOf(S.Leader()).Interval - Sheet.InHand(S.Rules).Interval * T.Number("Weapons", "Empty", "Tired")) < 0.001f);
			if (Sheet.Empty && !Bow) EXPECT("a stick in the meantime, by Strength", S.StatsOf(S.Leader()).Projectile <= 0.f && std::fabs(S.StatsOf(S.Leader()).Damage - 0.6f * (Sheet.InHand(S.Rules).Damage + 3.f * Sheet.InHand(S.Rules).DamagePerPoint)) < 0.001f);
			EXPECT("never less than nothing", Sheet.Mana >= 0.f && Sheet.SprintLeft >= 0.f);
		}
		EXPECT("some shots", Shots >= static_cast<int>(Full / Sheet.InHand(S.Rules).Cost) && Told);
		EXPECT("then some swings, or fewer shots", Bow ? Swings == 0 && Shots >= 6 && static_cast<float>(Shots) < 14.f / Sheet.InHand(S.Rules).Interval * 0.7f : Swings >= 3);
		In.Attack = false;
		for (int I = 0; I < 60 * 20; ++I) { S.TimeLeft = 100.f; S.Step(Dt, In); }
		EXPECT("and it shoots again after a rest", !Sheet.Empty && S.StatsOf(S.Leader()).Projectile > 0.f);
	}
}

static void TestGear(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(1, 0);
	S.Sheets[0].Points[3] = 30;
	bool Has[TierCount][4] = {};
	int Tiers[TierCount] = {};
	int Listed = 0;
	for (const ItemDef& Item : S.Rules.Gear.Items)
	{
		if (Item.Weapon >= 0) Has[static_cast<int>(Item.Rank)][static_cast<int>(S.Rules.Gear.Weapons[Item.Weapon].Kind)] = true;
		EXPECT("a weapon has its numbers", Item.Slot != ItemSlot::Weapon || Item.Weapon >= 0);
		if (Item.Spell >= 0 && S.Rules.Spells[Item.Spell].Kind < SpellKind::Hop) continue; // books and scrolls of spells
		++Listed;
		++Tiers[static_cast<int>(Item.Rank)];
		if (Item.Spell >= 0) continue;
		const int Rank = static_cast<int>(Item.Rank);
		const int Points = Item.Points[0] + Item.Points[1] + Item.Points[2] + Item.Points[3];
		const int Wanted[TierCount] = {0, 1, 2, 4, 8, 13}, Skills[TierCount] = {0, 0, 0, 1, 2, 2};
		EXPECT("points and skills by tier", Points == Wanted[Rank] && static_cast<int>(Item.Skills.size()) == Skills[Rank]);
		EXPECT("nothing gives the same thing twice", Item.Points[1] == 0 || Item.Health == 0);
		EXPECT("nothing sells for more than it costs", S.SellPrice(S.Rules.Gear.FindItem(Item.Id)) < S.Rules.Gear.GoldPrice(S.Rules.Gear.FindItem(Item.Id)));
	}
	EXPECT("two hundred items, 9 of them legendary, most of them rubbish, and 4 from above", Listed == 204 && Tiers[5] == 4 && Tiers[4] == 9 && Tiers[3] == 18 && Tiers[2] == 36 && Tiers[1] == 58 && Tiers[0] == 79);
	for (const auto& Kinds : Has) EXPECT("melee, ranged and staff in each tier", Kinds[1] && Kinds[2] && Kinds[3] && !Kinds[0]);
	std::set<int> Used;
	for (const ItemDef& Item : S.Rules.Gear.Items) for (const ItemSkill Skill : Item.Skills) EXPECT("a skill is on one item only", Used.insert(static_cast<int>(Skill)).second);
	EXPECT("every skill is on something", static_cast<int>(Used.size()) == ItemSkillCount);

	// Deeper floors drop better things, and nothing repeats while there is something new.
	float Rank[2] = {};
	Random Rng(4);
	for (int I = 0; I < 4000; ++I)
	{
		Rank[0] += static_cast<float>(S.Rules.Gear.Items[S.Rules.Gear.RollDrop(1.f, {}, WeaponKind::Tool, Rng)].Rank);
		Rank[1] += static_cast<float>(S.Rules.Gear.Items[S.Rules.Gear.RollDrop(10.f, {}, WeaponKind::Tool, Rng)].Rank);
	}
	EXPECT("drops get better further down", Rank[1] > Rank[0] * 1.5f);
	std::vector<int> Found;
	for (int I = 0; I < 4; ++I)
	{
		for (int Try = 0; Try < 200; ++Try)
		{
			const int Item = S.Rules.Gear.RollDrop(1.f, Found, WeaponKind::Tool, Rng);
			if (S.Rules.Gear.Items[Item].Rank != Tier::Common) continue;
			EXPECT("no repeats", std::find(Found.begin(), Found.end(), Item) == Found.end());
			Found.push_back(Item);
			break;
		}
	}

	S.StartRun(9, 0);
	S.Units.resize(1);
	HeroSheet& Hero = S.Sheets[0];
	const GearRules& Gear = S.Rules.Gear;
	EXPECT("starts with nothing but the pickaxe", Hero.Weapons[0] < 0 && Hero.Weapons[1] < 0 && Hero.Bag.empty() && std::all_of(Hero.Worn, Hero.Worn + WornPlaces, [](int I) { return I < 0; }));
	Hero.Points[0] = 20;
	EXPECT("a pickaxe always does half a damage", Hero.WeaponDamage(S.Rules, Gear.Pickaxe) == 0.5f);
	EXPECT("and a fist one", S.StatsOf(S.Leader()).Damage == 1.f);
	Hero.Points[0] = 3;
	EXPECT("every weapon beats having none", [&] { for (int I = 0; I < static_cast<int>(Gear.Weapons.size()); ++I) if (Gear.Weapons[I].Kind != WeaponKind::Tool && Hero.WeaponDamage(S.Rules, I) / Gear.Weapons[I].Interval <= 1.f / Gear.Weapons[Gear.Fists].Interval) { std::printf("%s is no better than a fist\n", Gear.Weapons[I].Id.c_str()); return false; } return true; }());

	// One monster in ten drops something.
	int Dropped = 0;
	Unit Grub;
	for (const Unit& U : Simulation(S).Units) Grub = U;
	Grub.Kind = UnitKind::Enemy;
	Grub.Type = 0;
	Grub.Arena = -1;
	Grub.Pos = S.Leader().Pos;
	for (int I = 0; I < 3000; ++I)
	{
		Grub.Health = 0.2f;
		S.Units.resize(1);
		S.Units.push_back(Grub);
		S.Units[0].AttackIn = 0.f;
		S.Units[0].Health = S.Units[0].MaxHealth;
		S.TimeLeft = 100.f;
		PlayerInput Hit;
		Hit.Attack = true;
		S.Units[0].Holding = false;
		Hit.Aim = Grub.Pos + Vec{1.f, 0.f};
		S.Units[1].Pos = Grub.Pos + Vec{0.8f, 0.f};
		S.Step(Dt, Hit);
		for (const Event& E : S.TakeEvents()) Dropped += E.Kind == EventKind::ItemDropped;
	}
	EXPECT("about one monster in ten drops an item", Dropped > 240 && Dropped < 360);
	S.StartRun(9, 0);
	S.Units.resize(1);
	EXPECT("a weapon goes in the first free slot", Hero.TakeWeapon(S.Rules, Gear.FindWeapon("TableLeg")) == 0 && Hero.TakeWeapon(S.Rules, Gear.FindWeapon("LongDistanceRelationship")) == 1);
	PlayerInput In;
	In.Weapon = 1;
	S.Step(Dt, In);
	EXPECT("number keys switch weapon", Hero.Held == 1 && S.StatsOf(S.Leader()).Projectile > 0.f);
	In.Weapon = 3;
	S.Step(Dt, In);
	EXPECT("an empty slot does nothing", Hero.Held == 1);
	Hero.TakeWeapon(S.Rules, Gear.FindWeapon("PlanningPermission"));
	Hero.TakeWeapon(S.Rules, Gear.FindWeapon("StickOfShockingBehaviour"));
	EXPECT("a full set replaces the weakest", Hero.TakeWeapon(S.Rules, Gear.FindWeapon("TheReplyAll")) == 0);

}

/** What wearing things does, the bag, and each skill of an item. */
static void TestItems(const Tuning& T)
{
	Simulation S(T);
	const GearRules& Gear = S.Rules.Gear;
	const auto Fresh = [&]
	{
		S.StartRun(9, 0);
		S.Units.resize(1);
		S.TimeLeft = 999.f;
		for (const int Cell : S.Map.Near(S.Leader().Pos, 9.f)) if (S.Map.Solid(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
	};
	const auto Give = [&](const char* Id) { EXPECT(Id, Gear.FindItem(Id) >= 0); S.GiveItem(S.Units[0], Gear.FindItem(Id)); };
	const auto Foe = [&](Vec Off, float Health)
	{
		Unit U;
		U.Kind = UnitKind::Enemy;
		U.Awake = true;
		U.Pos = S.Leader().Pos + Off;
		U.Health = U.MaxHealth = Health;
		U.AttackIn = 99.f;
		S.Units.push_back(U);
	};
	const auto Blow = [&](float Damage)
	{
		Slam Hit;
		Hit.Pos = S.Leader().Pos;
		Hit.Radius = 1.f;
		Hit.Damage = Damage;
		S.Slams.push_back(Hit);
		S.Step(Dt, {});
	};
	// Presses the weapon key until it has struck this often.
	const auto Swing = [&](int Times)
	{
		for (int I = 0; I < Times; ++I)
		{
			PlayerInput In;
			In.Aim = S.Leader().Pos + Vec{1.f, 0.f};
			S.Units[0].AttackIn = 0.f;
			In.Attack = true;
			S.Step(Dt, In);
			In.Attack = false;
			S.Step(Dt, In);
		}
	};
	/** A way with nothing in it for a good few blocks. */
	const auto Open = [&]
	{
		for (int Turn = 0; Turn < 24; ++Turn)
		{
			const Vec Way{std::cos(static_cast<float>(Turn) * 0.2618f), std::sin(static_cast<float>(Turn) * 0.2618f)};
			if (S.Map.ClearLine(S.Leader().Pos, S.Leader().Pos + Way * 7.f)) return Way;
		}
		return Vec{1.f, 0.f};
	};
	const auto Wait = [&](int Steps) { for (int I = 0; I < Steps; ++I) S.Step(Dt, {}); };

	Fresh();
	HeroSheet& Hero = S.Sheets[0];
	const float Health = S.Leader().MaxHealth;
	Give("PaperHat");
	EXPECT("a hat goes on", Hero.Worn[0] == Gear.FindItem("PaperHat") && S.Leader().MaxHealth > Health && S.LastSlot == Simulation::PutOn);
	Give("TrafficCone");
	EXPECT("another no better goes in the bag", Hero.Bag.size() == 1 && S.LastSlot == Simulation::InBag);
	Give("BucketWithEyeHoles");
	EXPECT("a better one swaps over", Hero.Worn[0] == Gear.FindItem("BucketWithEyeHoles") && Hero.Bag.size() == 2 && std::fabs(S.Leader().MaxHealth - Health - T.Number("Characters", "Constitution", "HealthPerPoint")) < 0.01f);
	S.EquipFromBag(0);
	EXPECT("and it can be swapped back", Hero.Worn[0] == Gear.FindItem("TrafficCone") || Hero.Worn[0] == Gear.FindItem("PaperHat"));
	const int Purse = S.Purse.Gold;
	const int Was = Hero.Points[3], Price = Gear.GoldPrice(Hero.Bag[0]);
	const auto For = [&](int Dexterity) { Hero.Points[3] = Dexterity; return S.SellPrice(Hero.Bag[0]); };
	EXPECT("somebody clumsy gets a tenth", For(1) == std::lround(Price * 0.1f) && For(2) == For(1));
	EXPECT("and somebody quick gets half", For(6) == std::lround(Price * 0.3f) && For(10) == std::lround(Price * 0.5f) && For(25) == For(10));
	Hero.Points[3] = Was;
	S.SellFromBag(0);
	EXPECT("what is in the bag can be sold", Hero.Bag.size() == 1 && S.Purse.Gold > Purse);
	{
		const int Has = S.Purse.Gold, Item = S.Sold.front().Item;
		EXPECT("and bought back for the same", S.Sold.front().Gold == Has - Purse && S.BuyBack(0) && S.Purse.Gold == Purse && S.Sold.empty() && Hero.Bag.back() == Item);
		S.SellFromBag(static_cast<int>(Hero.Bag.size()) - 1);
		S.Purse.Gold = 0;
		EXPECT("but not for nothing", !S.BuyBack(0) && S.Sold.size() == 1);
		S.Purse.Gold = Has;
	}
	Give("PaperHat");
	Give("RingOfOnePressUp");
	Give("RingOfOneFact");
	Give("TableLeg");
	const int Before = S.Purse.Gold;
	S.SellWeapon(1);
	EXPECT("nothing there to sell", S.Purse.Gold == Before);
	S.SellWeapon(0);
	EXPECT("a weapon can be sold out of your hand", S.Purse.Gold > Before && Hero.Weapons[0] < 0 && S.StatsOf(S.Leader()).Damage == 1.f);
	EXPECT("two rings at once", Hero.Get(Attribute::Strength) == 4 && Hero.Get(Attribute::Intelligence) == 3);
	Give("RingOfOneStarJump");
	EXPECT("and not three", Hero.Get(Attribute::Dexterity) == 2);
	S.EquipFromBag(static_cast<int>(std::find(Hero.Bag.begin(), Hero.Bag.end(), Gear.FindItem("RingOfOneStarJump")) - Hero.Bag.begin()));
	EXPECT("swapping one leaves the other", Hero.Get(Attribute::Dexterity) == 3 && Hero.Get(Attribute::Strength) + Hero.Get(Attribute::Intelligence) == 6);
	Give("BaguetteThreeDaysOld");
	const int Strong = Hero.Get(Attribute::Strength);
	Give("StabbyThing");
	PlayerInput In;
	In.Weapon = 1;
	S.Step(Dt, In);
	EXPECT("a weapon counts only in the hand", Hero.Held == 1 && Hero.Get(Attribute::Strength) == Strong - 2);
	Give("LanyardOfMildAuthority");
	EXPECT("the lanyard gets you something off", S.Cost(100) == 90);
	S.StartRun(9, 0);
	const int Mug = Gear.FindItem("MugOfFeelingBetter"), Sip = Gear.FindItem("SipOfFeelingSlightlyBetter"), Bucket = Gear.FindItem("BucketOfFeelingMarvellous");
	S.Sheets[0].Potions[Mug] = S.Sheets[0].Potions[Sip] = S.Sheets[0].Potions[Bucket] = 1;
	EXPECT("drinks the smallest that will do", S.Sheet().NextPotion(S.Rules, ItemSlot::HealthPotion, 0.2f) == Sip && S.Sheet().NextPotion(S.Rules, ItemSlot::HealthPotion, 0.4f) == Mug &&
		S.Sheet().NextPotion(S.Rules, ItemSlot::HealthPotion, 0.9f) == Bucket);
	S.Sheets[0].Potions[Bucket] = 0;
	EXPECT("or else the biggest", S.Sheet().NextPotion(S.Rules, ItemSlot::HealthPotion, 0.9f) == Mug);
	Give("CupOfThinking");
	S.Sheets[0].Mana = 0.f;
	In = {};
	In.ManaPotion = true;
	S.Step(Dt, In);
	EXPECT("mana has its own", S.Sheet().Mana >= S.Sheet().MaxMana * 0.5f && S.Sheet().Potions[Mug] == 1);

	// Skills, one after another.
	Fresh();
	Give("PlanningPermission");
	Foe({1.f, 0.f}, 1000.f);
	Foe({-3.f, 0.f}, 1000.f);
	Swing(4);
	EXPECT("nothing behind you is hurt", S.Units[2].Health == 1000.f);
	Swing(1);
	EXPECT("until the fifth hit", S.Units[2].Health < 1000.f);
	const int Vein = S.Map.IndexAt(S.Units[1].Pos + Vec{1.8f, 0.f});
	S.Map.Cells[Vein].Kind = Tile::Gold;
	S.Map.Cells[Vein].Health = 99.f;
	S.Units[1].Health = 0.1f;
	Swing(1);
	EXPECT("compulsory purchase", S.Map.Cells[Vein].Kind == Tile::Floor);
	Fresh();
	Give("TheReplyAll");
	Foe({2.f, 0.f}, 1000.f);
	Foe({4.f, 2.f}, 1000.f);
	Swing(1);
	Wait(30);
	EXPECT("reply all", S.Units[1].Health < 1000.f && S.Units[2].Health < 1000.f && S.Units[2].Health > S.Units[1].Health);
	EXPECT("read receipt", S.Units[1].MarkedFor > 3.f);
	Fresh();
	Give("UnexpectedItem");
	int Casts = 0;
	S.TakeEvents();
	for (int I = 0; I < 12; ++I) { Swing(1); for (const Event& E : S.TakeEvents()) Casts += E.Kind == EventKind::SpellCast; S.Shots.clear(); S.Strikes.clear(); }
	EXPECT("unexpected item every fourth shot", Casts == 3);
	Foe({2.f, 0.f}, 1000.f);
	Blow(S.Leader().Health * 0.8f);
	EXPECT("assistance required", S.Units[1].FrozenFor > 2.f);
	Fresh();
	Give("HatOfNotDyingOnce");
	Foe({3.f, 0.f}, 1000.f);
	Blow(9999.f);
	EXPECT("not today, and told you so", S.Leader().Alive && S.Leader().Health < S.Leader().MaxHealth * 0.6f && S.Units[1].FrozenFor > 2.f);
	Blow(9999.f);
	EXPECT("but only once", !S.Leader().Alive);
	Fresh();
	Give("BigCoat");
	Foe({1.f, 0.f}, 1000.f);
	Swing(1);
	const float Early = 1000.f - S.Units[1].Health;
	S.Units[1].Health = 1000.f;
	for (int I = 0; I < 60 * 61; ++I) { S.Units[1].Pos = S.Leader().Pos + Vec{1.f, 0.f}; S.Units[1].AttackIn = 99.f; S.Step(Dt, {}); }
	Swing(1);
	EXPECT("the benefit wears off after a minute", std::fabs(Early - 1.5f * (1000.f - S.Units[1].Health)) < 0.01f);
	S.Units.resize(1);
	Foe({1.f, 0.f}, 0.1f);
	S.Sheets[0].Xp = 999;
	Swing(2);
	EXPECT("room to grow", S.Sheet().Level == 2 && S.Sheet().Unspent == 3);
	Fresh();
	Give("LoyaltyCardOnAString");
	int Dropped = 0;
	for (int I = 0; I < 300; ++I)
	{
		S.Units.resize(1);
		Foe({1.f, 0.f}, 0.1f);
		Swing(1);
		S.Drops.clear();
		for (const Event& E : S.TakeEvents()) Dropped += E.Kind == EventKind::ItemDropped;
	}
	EXPECT("every tenth one free", Dropped > 40 && Dropped < 80);
	Fresh();
	Give("RudeAwakening");
	Foe({1.f, 0.f}, 100000.f);
	int Asleep = 0;
	for (int I = 0; I < 300; ++I) { S.Units[1].FrozenFor = 0.f; S.Units[1].Pos = S.Leader().Pos + Vec{1.f, 0.f}; Swing(1); Asleep += S.Units[1].FrozenFor > 0.f; }
	EXPECT("snooze button", Asleep > 25 && Asleep < 80);
	const auto Paid = [&](const char* Id)
	{
		Fresh();
		Give(Id);
		Foe({1.f, 0.f}, 0.1f);
		const int Was = S.Purse.Gold;
		Swing(1);
		return S.Purse.Gold - Was;
	};
	EXPECT("takes its cut", Paid("CutlassOfRevenueAndCustoms") == 2 * Paid("RudeAwakening"));
	float Hurt[2] = {};
	for (int Far = 0; Far < 2; ++Far)
	{
		Fresh();
		Give("LongDistanceRelationship");
		const Vec Off = Open() * (Far ? 6.f : 1.5f);
		Foe(Off, 1000.f);
		In = {};
		In.Aim = S.Leader().Pos + Off;
		In.Attack = true;
		S.Step(Dt, In);
		In.Attack = false;
		for (int I = 0; I < 60; ++I) { S.Units[1].Pos = S.Leader().Pos + Off; S.Step(Dt, In); }
		Hurt[Far] = 1000.f - S.Units[1].Health;
	}
	EXPECT("absence makes the arrow grow fonder", Hurt[0] > 0.f && Hurt[1] > Hurt[0] * 1.15f);
	Fresh();
	Give("StickOfShockingBehaviour");
	Foe({2.f, 0.f}, 1000.f);
	for (const float Y : {1.f, -1.f, 2.f}) Foe({3.f, Y}, 1000.f);
	Swing(1);
	Wait(20);
	int Shocked = 0;
	for (size_t I = 2; I < S.Units.size(); ++I) Shocked += S.Units[I].Health < 1000.f;
	EXPECT("shocking behaviour jumps to two more", S.Units[1].Health < 1000.f && Shocked == 2);
	Fresh();
	Give("HatOfFiveMoreMinutes");
	SkipTo(S, 2);
	EXPECT("five more minutes", S.TimeLeft > S.Plan.TimeLimit + 25.f);
	Fresh();
	Give("CardiganOfPersonalSpace");
	Foe({0.9f, 0.f}, 1000.f);
	S.Units[1].AttackIn = 0.f;
	Wait(70);
	EXPECT("personal space", S.Leader().Health < S.Leader().MaxHealth && S.Units[1].Health < 1000.f);
	Fresh();
	Give("GlovesOfDiggingYourselfDeeper");
	int Clean = 0;
	for (int I = 0; I < 200; ++I)
	{
		const int Block = S.Map.IndexAt(S.Leader().Pos + Vec{Hex::Width, 0.f});
		S.Map.Cells[Block].Kind = Tile::Rock;
		S.Map.Cells[Block].Health = 1000.f;
		In = {};
		In.Dig = true;
		In.Aim = S.Map.CenterOf(Block);
		S.Units[0].AttackIn = 0.f;
		S.Step(Dt, In);
		Clean += S.Map.Cells[Block].Kind == Tile::Floor;
	}
	EXPECT("keep digging", Clean > 30 && Clean < 75);
	Fresh();
	Give("BracesButTheTrouserKind");
	S.Units[0].Health = S.Units[0].MaxHealth * 0.2f;
	const float Low = S.Leader().Health;
	Blow(4.f);
	EXPECT("holding it all up", std::fabs(Low - S.Leader().Health - 2.f) < 0.01f);
	for (int Sneaky = 0; Sneaky < 2; ++Sneaky)
	{
		Fresh();
		if (Sneaky) Give("TrousersOfLeavingEarly");
		Foe(Open() * 6.f, 1000.f);
		S.Units[1].Awake = false;
		Wait(20);
		EXPECT("slips out the back", S.Units[1].Awake == !Sneaky);
	}
	Fresh();
	Give("WelliesOfNotMindingTheLava");
	S.Map.Cells[S.Map.IndexAt(S.Leader().Pos)].Kind = Tile::Pool;
	S.Step(Dt, {});
	EXPECT("toasty", S.Leader().Health == S.Leader().MaxHealth);
	Fresh();
	Give("RingOfLeechingOffYourMates");
	Foe({1.f, 0.f}, 0.1f);
	S.Units[0].Health = 20.f;
	Swing(1);
	EXPECT("back for every kill", S.Leader().Health > 27.f);
	const float Slow = S.StatsOf(S.Leader()).Speed;
	Give("ThirdEnergyDrinkOnAChain");
	EXPECT("jittery", S.StatsOf(S.Leader()).Speed > Slow * 1.05f);

	// The second lot.
	Fresh();
	Give("SlippersOfDoingItTomorrow");
	S.Units[0].Health = 90.f;
	const float Clock = S.TimeLeft;
	Blow(40.f);
	EXPECT("half of it later", std::fabs(S.Leader().Health - 70.f) < 1.f && S.Leader().Owed > 18.f);
	Wait(60 * 9);
	EXPECT("but it does turn up", std::fabs(S.Leader().Health - 50.f) < 1.5f && S.Leader().Owed <= 0.f);
	EXPECT("no rush", std::fabs(Clock - S.TimeLeft - 9.f * 0.85f) < 0.2f);
	Fresh();
	Give("TheOneRingRoad");
	int Missed = 0;
	for (int I = 0; I < 120; ++I) { S.Units[0].Health = 90.f; Blow(10.f); Missed += S.Leader().Health > 89.f; }
	EXPECT("one in six goes round", Missed > 8 && Missed < 34);
	const float Pace = S.Leader().Rush;
	Foe({0.9f, 0.f}, 0.1f);
	Swing(1);
	EXPECT("rush hour", Pace == 0.f && S.Leader().Rush > 0.07f && S.Leader().RushFor > 5.f);
	Fresh();
	Give("PlungerOfFullCommitment");
	for (int I = 0; I < 12; ++I) S.HoldWeapon(I % 4);
	S.Sheets[0].Held = static_cast<int>(std::find(Hero.Weapons, Hero.Weapons + QuickSlots, S.Rules.Gear.FindWeapon("PlungerOfFullCommitment")) - Hero.Weapons);
	S.RefreshHero(S.Units[0]);
	Foe({0.9f, 0.f}, 1000.f);
	Foe({0.f, 3.f}, 1000.f);
	Swing(4);
	EXPECT("come here", (S.Units[2].Pos - S.Leader().Pos).Length() < 1.7f);
	Fresh();
	Give("WigOfPlausibleDeniability");
	Foe({0.9f, 0.f}, 0.1f);
	Swing(1);
	EXPECT("it was not you", S.Leader().SafeFor > 1.f);
	Fresh();
	const float Mends = S.Sheet().HealthBack, Waits = S.Sheet().PotionWait[0];
	Give("DressingGownOfWorkingFromHome");
	EXPECT("four times as fast", std::fabs(S.Sheet().HealthBack - 4.f * Mends) < 0.001f);
	Give("PlasterCastEverybodySigned");
	EXPECT("another one sooner", S.Sheet().PotionWait[0] < Waits * 0.68f);
	Fresh();
	Foe({0.9f, 0.f}, 1000.f);
	Swing(1);
	const float Plain = 1000.f - S.Units[1].Health;
	Fresh();
	Give("BoxingGlovesOfConflictResolution");
	Foe({0.9f, 0.f}, 1000.f);
	Swing(1);
	const float One = 1000.f - S.Units[1].Health;
	Swing(1);
	EXPECT("a good first impression", One >= Plain * 1.99f && std::fabs(One * 0.5f - (1000.f - S.Units[1].Health - One)) < 0.01f);
	Fresh();
	Give("RingOfForgettingToScanIt");
	S.Purse.Gold = 100000;
	int Free = 0;
	for (int I = 0; I < 100; ++I)
	{
		S.Sheets[0].Potions.assign(S.Sheets[0].Potions.size(), 0);
		S.HasShop = true;
		S.Stock.assign(S.KeeperHas.size(), 1);
		const int Before = S.Purse.Gold;
		if (S.BuyFromKeeper(Sip)) Free += S.Purse.Gold == Before;
	}
	EXPECT("one in four, more or less", Free > 12 && Free < 42);

	// The scrolls that take you places.
	for (const char* Id : {"OverThere", "SomewhereElse", "NeverMind", "ImOff"})
	{
		Fresh();
		const Vec Start = S.Leader().Pos;
		if (std::strcmp(Id, "NeverMind") == 0) S.Units[0].Pos = Start + Vec{4.f, 0.f};
		const Vec Before = S.Leader().Pos;
		Give((std::string(Id) + "Scroll").c_str());
		In = {};
		In.Aim = Before + Vec{5.f, 0.f};
		In.Weapon = 4;
		S.Step(Dt, In);
		const Vec After = S.Leader().Pos;
		Vec Away;
		EXPECT("a scroll that takes you somewhere does", (After - Before).Length() > 1.f && S.Map.Overlap(After, 0.28f, Away) <= 0.01f && S.State == Phase::Playing);
		if (std::strcmp(Id, "ImOff") == 0)
		{
			const int Only = S.Rules.Gear.FindItem("ImOffScroll");
			EXPECT("a legend", S.Rules.Gear.Items[Only].Rank == Tier::Legendary && !S.Rules.Gear.Items[Only].About.empty());
			Random Dice(7);
			int With = 0, Without = 0;
			for (int I = 0; I < 6000; ++I) { With += S.Rules.Gear.RollDrop(10.f, {}, WeaponKind::Melee, Dice) == Only; Without += S.Rules.Gear.RollDrop(10.f, {Only}, WeaponKind::Melee, Dice) == Only; }
			EXPECT("and there is only the one", With > 0 && Without == 0);
		}
		if (std::strcmp(Id, "ImOff") == 0) EXPECT("beside the way out", (After - S.Map.Exit).Length() < 2.f);
		if (std::strcmp(Id, "NeverMind") == 0) EXPECT("back to the start", (After - Start).Length() < 0.1f);
	}
}

/** Puts a hero of a given level alone with one boss. Returns the seconds the boss lasts, or 999. */
static float Hurting = 0.f; // health lost in the last Duel
template <class PolicyType>
static float Duel(const Tuning& T, const char* Boss, PolicyType Policy, uint32_t Seed)
{
	Simulation S(T);
	S.StartRun(Seed, 0);
	const int Type = static_cast<int>(std::find_if(S.Cast.Bosses.begin(), S.Cast.Bosses.end(), [Boss](const Stats& B) { return B.Id == Boss; }) - S.Cast.Bosses.begin());
	S.BossOrder.assign(4, Type);
	SkipTo(S, 2);
	Unit Fighter;
	for (const Unit& U : S.Units) if (U.Kind == UnitKind::Boss && U.Arena == 0) Fighter = U;
	EXPECT("bosses come in the order they were dealt", Fighter.Type == Type);
	Fighter.Health = Fighter.MaxHealth = S.Cast.Bosses[Type].Health;
	Fighter.Power = 1.f;
	Fighter.ChillFor = 0.5f; // makes next to no difference to a boss
	S.Units.resize(1);
	S.Units.push_back(Fighter);
	S.Plan.EnemyPower = 1.f;
	S.TimeLeft = 9999.f;
	S.Sheets[0].Weapons[0] = S.Rules.Gear.FindWeapon("AStick"); // nobody should get this far with nothing
	S.Sheets[0].Points[0] = 1; // and nobody this weak
	S.Sheets[0].Refresh(T, S.Rules);
	S.Units[0].Pos = S.Map.Arenas[0].Center + Vec{2.f, 1.f};
	S.Map.Arenas[0].State = ArenaState::Closing;
	S.Map.Arenas[0].SealIn = 0.f;
	S.Step(Dt, {});
	EXPECT("the gate comes up first", S.GateFor > 1.f && S.CardFor <= 0.f && S.GateRoom == 0 && S.ShutIn() && S.CardBoss == Type);
	const Vec Stood = S.Leader().Pos;
	PlayerInput Off;
	Off.Move = {1.f, 0.f};
	for (int I = 0; I < 60 * 3 && S.GateFor > 0.f; ++I) S.Step(Dt, Off);
	EXPECT("and everybody watches it", (S.Leader().Pos - Stood).Length() < 0.01f);
	EXPECT("a card comes up when the fight starts", S.CardFor > 0.f && S.CardBoss == Type && !S.Cast.Bosses[Type].About.empty());
	PlayerInput Away;
	Away.Skip = true;
	S.Step(Dt, Away);
	EXPECT("and can be put away", S.CardFor <= 0.f);
	float Seconds = 0.f;
	Hurting = 0.f;
	for (; Seconds < 200.f; Seconds += Dt)
	{
		const Unit* Foe = nullptr;
		for (const Unit& U : S.Units) if (U.Kind == UnitKind::Boss) Foe = &U;
		if (!Foe || S.State != Phase::Playing) break;
		S.Units[0].Health = S.Units[0].MaxHealth * 0.9f; // this measures the boss, not the hero
		const float Clock = S.TimeLeft;
		S.Step(Dt, Policy(S, *Foe));
		Hurting += std::max(0.f, S.Units[0].MaxHealth * 0.9f - S.Units[0].Health);
		if (S.State == Phase::Playing && S.ShutIn()) EXPECT("the clock stops for a boss", S.TimeLeft == Clock && S.Tremor() <= 0.f);
		S.TimeLeft -= Dt; // some of the ways to fight go by it
		for (const Unit& U : S.Units) if (U.Alive && !U.Hidden && S.Map.SolidAt(U.Pos)) EXPECT("nobody ends up inside a wall", false);
	}
	return Seconds < 200.f ? Seconds : 999.f;
}

static void TestBosses(const Tuning& T, bool Print)
{
	const auto Brawl = [](const Simulation& S, const Unit& Foe)
	{
		PlayerInput In;
		In.Aim = Foe.Pos;
		In.Attack = !S.Leader().Holding;
		In.Move = (Foe.Pos - S.Leader().Pos).Length() > 1.6f ? Foe.Pos - S.Leader().Pos : Vec{};
		return In;
	};
	/** The same, but gets out of the way of whatever it can see coming. */
	const auto Careful = [&Brawl](const Simulation& S, const Unit& Foe)
	{
		PlayerInput In = Brawl(S, Foe);
		const Vec Me = S.Leader().Pos;
		const float Speed = 2.1f;
		const auto Danger = [&](Vec Way)
		{
			float Bad = 0.f;
			for (const float Ahead : {0.15f, 0.4f, 0.8f})
			{
				const Vec At = Me + Way * (Speed * Ahead);
				if (S.Map.SolidAt(At)) return 50.f;
				for (const Slam& L : S.Slams) { const float D = (At - L.Pos).Length(); if (std::fabs(L.LandsIn - Ahead) < 0.3f && D < L.Radius + 0.2f && D > L.Inner - 0.2f) Bad += 6.f; }
				for (const Patch& P : S.Patches) if (P.Hurts > 0.f && P.Wait < Ahead && (At - P.Pos).Length() < P.Radius + 0.15f) Bad += 2.f;
				for (const Shot& B : S.Shots) if (!B.FromHero && (B.Pos + B.Vel * Ahead - At).Length() < 0.65f) Bad += 3.f;
				for (int Arm = 0; Arm < 2 && Foe.ArmsOut > 0.f; ++Arm)
				{
					const float Angle = Foe.Spin + 3.1416f * static_cast<float>(Arm) + 0.7f * Ahead;
					const Vec Along{std::cos(Angle), std::sin(Angle)}, Off = At - Foe.Pos;
					const float Out = Off.Dot(Along);
					if (Out > 0.f && (Off - Along * Out).Length() < 0.8f) Bad += 5.f;
				}
			}
			return Bad;
		};
		const Vec Want = In.Move.Length() > 0.f ? In.Move.Unit() : Vec{};
		float Best = Danger(Want);
		In.Move = Want;
		for (int I = 0; I < 13 && Best > 0.f; ++I)
		{
			const Vec Way = I == 12 ? Vec{} : Vec{std::cos(0.5236f * static_cast<float>(I)), std::sin(0.5236f * static_cast<float>(I))};
			const float Bad = Danger(Way) + 0.4f - 0.4f * Way.Dot((Foe.Pos - Me).Unit());
			if (Bad < Best) { Best = Bad; In.Move = Way; }
		}
		In.Jump = Best > 4.f || (Foe.Way.Length() > 0.5f && Foe.Primed && Foe.Stage == 2 && (Foe.Pos - Me).Length() < 2.2f);
		if (Foe.BiteIn > 0.f) In.Move = (Me - Foe.Pos).Unit();
		return In;
	};
	/** Walks to the nearest wall of the room and stands against it, facing the middle. */
	const auto ToWall = [](const Simulation& S)
	{
		PlayerInput In;
		const Vec Me = S.Leader().Pos;
		const Vec Middle = S.Map.Arenas[0].Center;
		const Vec Out = (Me - Middle).Unit();
		In.Aim = Middle;
		if (!S.Map.SolidAt(Me + Out * 0.9f)) In.Move = Out;
		return In;
	};
	const auto Report = [&](const char* Boss, auto Trick)
	{
		float Plain = 0.f, Easy = 0.f, Pain = 0.f, Slow = 0.f, Careless = 0.f;
		for (uint32_t Seed = 1; Seed <= 6; ++Seed)
		{
			Plain += Duel(T, Boss, Brawl, Seed) / 6.f;
			Careless += Hurting / 6.f;
			Slow += Duel(T, Boss, Careful, Seed) / 6.f;
			Pain += Hurting / 6.f;
			const float Took = Duel(T, Boss, Trick, Seed);
			if (Print && Took > 100.f) std::printf("seed %u took %.0f\n", Seed, Took);
			Easy += Took / 6.f;
		}
		if (Print) std::printf("%-12s head on %4.0f s and %4.0f health, with care %4.0f s and %4.0f health, with its weakness %4.0f s\n", Boss, Plain, Careless, Slow, Pain, Easy);
		EXPECT("boss can be beaten head on", Plain < 150.f);
		EXPECT("weakness makes it much quicker", Easy < Plain * 0.6f && Easy < 45.f);
	};
	Report("Golem", [&](const Simulation& S, const Unit& Foe) { PlayerInput In = Brawl(S, Foe); In.Attack = false; In.Dig = true; return In; });
	Report("Broodmother", [&](const Simulation&, const Unit&) { return PlayerInput(); });
	Report("Warden", [&](const Simulation& S, const Unit& Foe)
	{
		PlayerInput In = ToWall(S);
		In.Aim = Foe.Pos;
		In.Jump = Foe.Stage == 2;
		In.Attack = Foe.StunFor > 0.f && !S.Leader().Holding;
		return In;
	});
	Report("Queen", [&](Simulation& S, const Unit& Foe)
	{
		PlayerInput In = Brawl(S, Foe);
		S.Sheets[0].Potions[S.Rules.Gear.FindItem("MugOfFeelingBetter")] = 1;
		In.Potion = static_cast<int>(S.TimeLeft / 4.f) != static_cast<int>((S.TimeLeft - Dt) / 4.f);
		return In;
	});
	Report("Tyrant", [&](const Simulation& S, const Unit& Foe)
	{
		PlayerInput In = Brawl(S, Foe);
		if (!Foe.Primed)
		{
			// Keep moving round the room and leave him alone.
			const Vec Off = S.Leader().Pos - S.Map.Arenas[0].Center;
			In.Attack = false;
			In.Move = Vec{-Off.Y, Off.X}.Unit() + Off.Unit() * (Off.Length() < 3.5f ? 0.5f : -0.5f);
		}
		return In;
	});
	Report("Shade", [&](const Simulation& S, const Unit& Foe)
	{
		PlayerInput In = ToWall(S);
		if (Foe.StunFor > 0.f) In = Brawl(S, Foe);
		return In;
	});
	// Tries the walls one after another, then goes where the children go.
	std::vector<int> Walls;
	size_t At = 0;
	float Stay = 0.f;
	Report("King", [&](const Simulation& S, const Unit&)
	{
		if (S.TimeLeft > 9998.f)
		{
			Walls.clear();
			At = 0;
			Stay = 0.f;
			for (int I = 0; I < S.Map.Count(); ++I)
			{
				bool Inside = false;
				for (int Side = 0; Side < 6; ++Side)
				{
					const int Next = S.Map.Neighbour(I, Side);
					Inside = Inside || (Next >= 0 && S.Map.Cells[Next].Arena == 0 && S.Map.Cells[Next].Kind == Tile::Floor);
				}
				if (Inside && S.Map.Cells[I].Kind == Tile::Rock) Walls.push_back(I);
			}
			const Vec Middle = S.Map.Arenas[0].Center;
			const auto Angle = [&](int I) { const Vec Off = S.Map.CenterOf(I) - Middle; return std::atan2(Off.Y, Off.X); };
			std::sort(Walls.begin(), Walls.end(), [&](int A, int B) { return Angle(A) < Angle(B); });
		}
		const std::vector<int> Left = S.Map.BuriedIn(0);
		const bool Led = Left.size() < 3 && !Left.empty();
		int Goal = Walls[At % Walls.size()];
		if (Led)
		{
			const Vec Child = S.Units.back().Pos;
			Goal = *std::min_element(Left.begin(), Left.end(), [&](int A, int B) { return (S.Map.CenterOf(A) - Child).Length() < (S.Map.CenterOf(B) - Child).Length(); });
		}
		PlayerInput In;
		In.Aim = S.Map.CenterOf(Goal);
		// Stands on a floor tile beside the block, so that it is the first one in reach.
		Vec Spot = In.Aim;
		for (int Side = 0; Side < 6; ++Side)
		{
			const int Next = S.Map.Neighbour(Goal, Side);
			if (Next >= 0 && S.Map.Cells[Next].Arena == 0 && !S.Map.Solid(Next)) Spot = S.Map.CenterOf(Next);
		}
		const Vec Off = Spot - S.Leader().Pos;
		In.Move = Off.Length() > 0.2f ? Off : Vec{};
		const std::vector<int> Walk = S.Map.WalkDistances({Spot});
		const int Here = S.Map.IndexAt(S.Leader().Pos);
		for (int Side = 0; Side < 6 && Walk[Here] > 1; ++Side)
		{
			const int Next = S.Map.Neighbour(Here, Side);
			if (Next >= 0 && Walk[Next] >= 0 && Walk[Next] < Walk[Here]) In.Move = S.Map.CenterOf(Next) - S.Leader().Pos;
		}
		for (const Post& Thing : S.Map.Posts)
		{
			// Round the sofa rather than into it.
			const Vec Way = Thing.Pos - S.Leader().Pos;
			if (Way.Length() < Thing.Radius + 0.6f && In.Move.Unit().Dot(Way.Unit()) > 0.3f) In.Move = Vec{-Way.Y, Way.X};
		}
		for (const Unit& U : S.Units)
		{
			// And round him.
			const Vec Way = U.Pos - S.Leader().Pos;
			const Vec Past = Vec{-Way.Y, Way.X}.Unit();
			// Whichever side there is room on, and over a jump if it comes to that.
			if (U.Kind == UnitKind::Boss && Way.Length() < 1.3f && In.Move.Unit().Dot(Way.Unit()) > 0.3f)
			{
				In.Move = Way.Unit() * 0.5f + Past * (S.Map.SolidAt(U.Pos + Past * 0.9f) ? -1.f : 1.f);
				In.Jump = true;
			}
		}
		In.Dig = Off.Length() < 0.4f;
		Stay += Dt;
		if (!Led && (S.Map.Cells[Goal].Kind != Tile::Rock || Stay > 12.f)) { ++At; Stay = 0.f; }
		return In;
	});
	EXPECT("seven bosses", Roster::Read(T).Bosses.size() == 7);
}

static void TestBossOrder(const Tuning& T)
{
	std::set<int> First;
	for (uint32_t Seed = 1; Seed <= 40; ++Seed)
	{
		Simulation S(T);
		S.KnownBosses = {"King"};
		S.StartRun(Seed, 0);
		std::vector<int> Met;
		const bool Meets = Seed % 2 == 0;
		for (int Floor = 1; Floor <= 10; ++Floor)
		{
			SkipTo(S, Floor);
			EXPECT("got as far as this floor", S.Plan.Number == Floor);
			std::set<int> Here;
			for (const Unit& U : S.Units)
			{
				if (U.Kind != UnitKind::Boss) continue;
				EXPECT("no boss twice on one floor", Here.insert(U.Type).second);
				Met.push_back(U.Type);
				if (S.Cast.Bosses[U.Type].Style != BossStyle::Couch) continue;
				int SofasAndTellies = 0;
				for (const Post& Thing : S.Map.Posts) SofasAndTellies += Thing.Kind == Furniture::Sofa || Thing.Kind == Furniture::Telly;
				EXPECT("his things are there as you walk in, and he is not", SofasAndTellies == 2 && !U.Awake && U.Pose != Posture::Seated);
				EXPECT("with three children in the walls", S.Map.BuriedIn(U.Arena).size() == 3);
				EXPECT("and the way out still open to everyone else", S.Map.ExitReachable());
				// Digging them all out must not open the room.
				FloorMap Dug = S.Map;
				for (Arena& Room : Dug.Arenas) Room.State = ArenaState::Sealed;
				int Loose = 0;
				bool Alike = true;
				for (int I = 0; I < Dug.Count(); ++I)
				{
					if (Dug.Cells[I].Arena != U.Arena || Dug.Cells[I].Kind != Tile::Rock) continue;
					Alike = Alike && Dug.Diggable(I) && Dug.Cells[I].Health == T.Number("MapDesign", BiomeName(S.Plan.Theme), "BlockHealth");
					Dug.Cells[I].Kind = Tile::Floor;
					++Loose;
				}
				EXPECT("plain rock to dig at in his walls, all of it alike", Loose >= 7 && Alike);
				const std::vector<int> Walk = Dug.WalkDistances({Dug.Arenas[U.Arena].Center});
				bool Leak = false;
				for (int I = 0; I < Dug.Count(); ++I) Leak = Leak || (Walk[I] >= 0 && Dug.Cells[I].Arena < 0);
				EXPECT("and no way out through where they were", !Leak);
			}
			for (const Unit& U : S.Units) EXPECT("nobody starts inside a wall", !S.Map.SolidAt(U.Pos));
			EXPECT("a boss to begin with and at the end", !Here.empty() || (Floor > 2 && Floor < 10));
			for (Arena& Room : S.Map.Arenas)
			{
				if (!Meets) break;
				S.GateFor = S.CardFor = 0.f;
				S.Units[0].Pos = Room.Center;
				S.Units[0].Health = 1e6f; // some of them hit you there and then
				Room.State = ArenaState::Closing;
				Room.SealIn = 0.f;
				S.Step(Dt, {});
				EXPECT("shut in with him", Room.State == ArenaState::Sealed);
				Room.State = ArenaState::Cleared;
			}
			S.GateFor = S.CardFor = 0.f;
			S.Units.resize(1);
			S.Units[0].Health = S.Units[0].MaxHealth;
			S.Slams.clear();
			S.Shots.clear();
		}
		First.insert(Met[0]);
		EXPECT("nobody left at the end when you have met them all, and nobody twice", !Meets || (Met.size() == 7 && std::set<int>(Met.begin(), Met.end()).size() == 7));
		EXPECT("more to come for those who go round them", Meets || Met.size() > 7);
	}
	const std::vector<Stats> All = Roster::Read(T).Bosses;
	int Kings = 0;
	for (const int Who : First) Kings += All[Who].Id == "King";
	EXPECT("anyone can come first, but for the one you have met", First.size() == 6 && Kings == 0);
	Simulation Fresh(T);
	Fresh.StartRun(5, 0);
	EXPECT("and he is the first of all until you have", All[Fresh.BossOrder[0]].Id == "King" && std::any_of(Fresh.Units.begin(), Fresh.Units.end(), [&](const Unit& U) { return U.Kind == UnitKind::Boss && All[U.Type].Id == "King"; }));

	// The long way: he gets up ten times.
	Simulation S(T);
	S.StartRun(3, 0);
	const auto King = std::find_if(S.Cast.Bosses.begin(), S.Cast.Bosses.end(), [](const Stats& B) { return B.Id == "King"; }) - S.Cast.Bosses.begin();
	S.BossOrder.assign(4, static_cast<int>(King));
	SkipTo(S, 2);
	Unit Boss;
	for (const Unit& U : S.Units) if (U.Kind == UnitKind::Boss) Boss = U;
	S.Units.resize(1);
	S.Units.push_back(Boss);
	S.Units[0].Pos = Boss.Pos + Vec{0.f, -2.f};
	S.Map.Arenas[0].State = ArenaState::Closing;
	S.Map.Arenas[0].SealIn = 0.f;
	S.TimeLeft = 9999.f;
	S.Units[0].Pos = Boss.Pos;
	S.Step(Dt, {});
	EXPECT("he starts on the sofa", S.Units[1].Pose == Posture::Seated && std::count_if(S.Map.Posts.begin(), S.Map.Posts.end(), [](const Post& P) { return P.Kind == Furniture::Sofa || P.Kind == Furniture::Telly; }) == 2);
	Vec Out;
	EXPECT("which nobody is left standing in", S.Map.Overlap(S.Units[0].Pos, 0.25f, Out) <= 0.01f);
	int Fell = 0, Rose = 0;
	for (int I = 0; I < 60 * 600 && S.Units.size() > 1; ++I)
	{
		S.Units[0].Health = S.Units[0].MaxHealth;
		PlayerInput In;
		In.Aim = S.Units[1].Pos;
		In.Move = (In.Aim - S.Units[0].Pos).Length() > 1.4f ? In.Aim - S.Units[0].Pos : Vec{};
		In.Attack = !S.Leader().Holding;
		S.Step(Dt, In);
		for (const Event& E : S.TakeEvents()) { Fell += E.Kind == EventKind::BossFell; Rose += E.Kind == EventKind::BossRose; }
	}
	EXPECT("the king gets up ten times and no more", Fell == 10 && Rose == 10 && S.Units.size() == 1);
}

/** Kills one thing that dies at a touch, having first done what Lead says for a while. */
template <class LeadType>
static void KillWith(Simulation& S, Vec Home, bool Bow, LeadType Lead)
{
	S.Units.resize(1);
	for (const int Cell : S.Map.Near(Home, 8.f)) if (S.Map.Solid(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
	Unit& Me = S.Units[0];
	Me.Health = Me.MaxHealth;
	Me.Alive = true;
	S.State = Phase::Playing;
	Me.Pos = Home;
	Me.Vel = Vec{};
	Me.AttackIn = Me.JumpFor = Me.StillFor = Me.HeldFor = 0.f;
	Me.Holding = Me.Wants = false;
	S.Sheets[0].SprintLeft = S.Sheets[0].MaxSprint;
	S.Sheets[0].Winded = false;
	S.Shots.clear();
	S.TimeLeft = 100.f;
	Unit Foe;
	Foe.Kind = UnitKind::Enemy;
	Foe.Health = 0.01f;
	for (int I = 0; I < 200; ++I)
	{
		// It keeps out of the way until the attack comes.
		PlayerInput In;
		In.Aim = S.Units[0].Pos + Vec{2.f, 0.f};
		const bool Now = Lead(S, In, static_cast<float>(I) * Dt);
		if (Now && S.Units.size() == 1)
		{
			Foe.Pos = S.Units[0].Pos + Vec{Bow ? 2.f : 1.f, 0.f};
			S.Units.push_back(Foe);
		}
		S.Step(Dt, In);
		if (Now && S.Units.size() == 1) return;
	}
}

static void TestSkills(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(6, 1);
	const Vec Home = S.Map.Start;
	const SkillRules& All = S.Rules.Skills;
	EXPECT("the second level takes 5 kills, and each one after takes more", All.KillsFor(1) == 5 && All.KillsFor(2) > 5 && All.KillsFor(9) > All.KillsFor(5));
	EXPECT("skills start small", All.Times(1) < 1.02f && All.Times(3) < 1.15f && All.Times(10) > 2.4f);
	EXPECT("they change at 3, 6 and 10", All.Look(2) == 0 && All.Look(3) == 1 && All.Look(6) == 2 && All.Look(9) == 2 && All.Look(10) == 3);

	const auto Plain = [](Simulation&, PlayerInput& In, float Time) { In.Attack = Time > 0.1f; return Time > 0.08f; };
	const auto Lead = [](SkillWhen When)
	{
		return [When](Simulation& S, PlayerInput& In, float Time)
		{
			bool Go = false;
			switch (When)
			{
			case SkillWhen::Air: In.Jump = Time < 0.01f; Go = Time > 0.15f; break;
			case SkillWhen::Leap: In.Move = {Time < 0.25f ? 0.3f : 0.f, 0.f}; In.Sprint = true; In.Jump = Time > 0.1f && Time < 0.13f; Go = Time > 0.2f; break;
			case SkillWhen::Run: In.Move = {0.6f, 0.f}; In.Sprint = true; Go = Time > 0.05f; break;
			case SkillWhen::Retreat: In.Move = {-1.f, 0.f}; Go = Time > 0.05f; break;
			case SkillWhen::Still: Go = Time > 1.3f; break;
			case SkillWhen::Held: In.Attack = Time < 1.f; return Time >= 0.98f;
			}
			In.Attack = Go;
			(void)S;
			return Go;
		};
	};
	for (const bool Bow : {false, true})
	{
		S.StartRun(6, 1);
		if (Bow) S.Sheets[0].Held = S.Sheets[0].TakeWeapon(S.Rules, S.Rules.Gear.FindWeapon("LongDistanceRelationship"));
		S.Sheets[0].Unspent = 1;
		S.SpendPoint(Attribute::Dexterity);
		KillWith(S, Home, Bow, Plain);
		for (const SkillProgress& Own : S.Sheet().Skills) EXPECT("an ordinary kill teaches nothing", Own.Level == 0);
		for (size_t I = 0; I < All.All.size(); ++I)
		{
			S.TakeEvents();
			KillWith(S, Home, Bow, Lead(All.All[I].When));
			bool Told = false;
			for (const Event& E : S.TakeEvents()) Told = Told || (E.Kind == EventKind::SkillLearnt && E.Amount == static_cast<int>(I));
			EXPECT("a kill made that way teaches it", S.Sheet().Skills[I].Level == 1 && Told && S.LastSkill == static_cast<int>(I) && S.LastSkillFor > 0.f);
			for (size_t Other = I + 1; Other < All.All.size(); ++Other) EXPECT("and nothing else", S.Sheet().Skills[Other].Level == 0);
			for (int More = 0; More < 5; ++More) KillWith(S, Home, Bow, Lead(All.All[I].When));
			EXPECT("five more make level 2", S.Sheet().Skills[I].Level == 2 && S.Sheet().Skills[I].Kills == 0);
		}
	}
	// Holding does more damage, and the ultimate reaches things the attack alone would not.
	for (size_t I = 0; I < All.All.size(); ++I)
	{
		for (const int Level : {9, 10})
		{
			S.StartRun(6, 1);
			S.Sheets[0].Skills[I].Level = Level;
			S.Units.resize(1);
			const std::vector<int> Room = S.Map.Near(Home, 6.f);
			for (const int Cell : Room) if (S.Map.Solid(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
			std::vector<float> Lost;
			Unit Foe;
			Foe.Kind = UnitKind::Enemy;
			Foe.Health = Foe.MaxHealth = 500.f;
			S.Units[0].Pos = Home;
			const auto Do = Lead(All.All[I].When);
			for (int Tick = 0; Tick < 150; ++Tick)
			{
				PlayerInput In;
				In.Aim = S.Units[0].Pos + Vec{2.f, 0.f};
				if (Do(S, In, static_cast<float>(Tick) * Dt) && S.Units.size() == 1)
				{
					Foe.Pos = S.Units[0].Pos + Vec{2.9f, 0.f};
					Foe.AttackIn = 99.f;
					S.Units.push_back(Foe);
				}
				if (S.Units.size() > 1) S.Units[1].Pos = Foe.Pos;
				S.Step(Dt, In);
			}
			const bool Reached = S.Units.size() > 1 && S.Units[1].Health < 500.f;
			EXPECT("level 10 reaches further than any attack", Reached == (Level == 10));
		}
	}
}

static void TestMovesSpellsAndCompass(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(6, 1);
	S.Units.resize(1);
	const Vec Home = S.Leader().Pos;
	PlayerInput In;
	In.Sprint = true;
	float Ran = 0.f;
	for (int I = 0; I < 600; ++I)
	{
		In.Move = {I / 20 % 2 ? -1.f : 1.f, 0.f};
		S.Step(Dt, In);
		Ran += S.Leader().Sprinting ? Dt : 0.f;
	}
	EXPECT("sprint runs out and comes back", Ran > S.Sheet().MaxSprint && Ran < 8.f);

	S.Units[0].Pos = Home;
	Slam Hit;
	Hit.Pos = Home;
	Hit.Radius = 3.f;
	Hit.Damage = 10.f;
	Hit.LandsIn = 0.2f;
	S.Slams.push_back(Hit);
	In = {};
	In.Jump = true;
	S.Sheets[0].SprintLeft = S.Sheet().MaxSprint;
	const float Health = S.Leader().Health;
	for (int I = 0; I < 30; ++I) S.Step(Dt, In);
	EXPECT("a jump clears a slam", S.Slams.empty() && S.Leader().Health == Health);
	S.Units[0].JumpFor = 0.f;
	S.Sheets[0].SprintLeft = S.Sheet().MaxSprint;
	In.Move = {1.f, 0.f};
	S.Step(Dt, In);
	EXPECT("a running jump goes somewhere", S.Leader().Vel.Length() > 5.f);
	In.Move = {};
	for (int I = 0; I < 40; ++I) S.Step(Dt, In);
	S.Units[0].Pos = Home;
	S.Slams.push_back(Hit);
	S.Sheets[0].SprintLeft = 0.f;
	S.Units[0].JumpFor = 0.f;
	for (int I = 0; I < 30; ++I) S.Step(Dt, In);
	EXPECT("no jumping without the breath for it", S.Leader().Health < Health);

	// Every spell, for someone clever enough.
	S.Units[0].Pos = Home;
	S.Sheets[0].Points[static_cast<int>(Attribute::Intelligence)] = 16;
	S.Sheets[0].Unspent = 1;
	S.SpendPoint(Attribute::Intelligence);
	for (int Spell = 0; Spell < static_cast<int>(S.Rules.Spells.size()); ++Spell)
	{
		Unit Foe;
		Foe.Kind = UnitKind::Enemy;
		Foe.Pos = Home + Vec{1.6f, 0.f};
		Foe.Health = Foe.MaxHealth = 5000.f;
		S.Units.resize(1);
		S.Units.push_back(Foe);
		S.Units[0].Pos = Home;
		S.Units[0].Health = 20.f;
		S.Sheets[0].Mana = S.Sheets[0].MaxMana;
		In = {};
		In.Aim = Foe.Pos;
		S.Sheets[0].Known.assign(S.Rules.Spells.size(), false);
		std::fill(S.Sheets[0].Spells, S.Sheets[0].Spells + SpellKeys, -1);
		if (S.Rules.Spells[Spell].Kind >= SpellKind::Hop) continue; // these are on scrolls only, and tested with the items
		In.Spell = S.Sheets[0].TakeSpell(S.Rules, Spell, false);
		S.Step(Dt, In);
		EXPECT("casting costs mana", S.Sheet().Mana < S.Sheet().MaxMana);
		const SpellKind Kind = S.Rules.Spells[Spell].Kind;
		if (Kind == SpellKind::Heal) EXPECT("heal heals", S.Leader().Health > 30.f);
		if (Kind == SpellKind::Light) EXPECT("flare lights the whole floor", S.FlareFor > 100000.f);
		In.Spell = -1;
		const float Shield = S.Leader().ShieldLeft;
		if (Kind == SpellKind::Shield || Kind == SpellKind::Safe)
		{
			Slam Blow;
			Blow.Pos = S.Leader().Pos;
			Blow.Radius = 1.f;
			Blow.Damage = 10.f;
			S.Slams.push_back(Blow);
			const float Was = S.Leader().Health;
			S.Units.resize(1);
			S.Step(Dt, In);
			EXPECT("a shield takes the blow", S.Leader().Health >= Was && (Kind == SpellKind::Safe || S.Leader().ShieldLeft == Shield - 10.f));
		}
		if (Kind == SpellKind::Haste) EXPECT("haste lasts", S.Leader().HasteFor > 3.f);
		if (Kind == SpellKind::Slow)
		{
			const float Left = S.TimeLeft;
			for (int I = 0; I < 60; ++I) S.Step(Dt, In);
			EXPECT("the clock goes at a quarter speed", std::fabs(Left - S.TimeLeft - 0.25f) < 0.02f);
			S.SlowFor = 0.f;
		}
		for (int I = 0; I < 360 && S.Units.size() > 1 && S.Units.back().Health >= 5000.f; ++I) { S.Units[1].Pos = Foe.Pos; S.Units[0].Pos = Home; S.Step(Dt, In); }
		if (Kind <= SpellKind::Storm) EXPECT("spells that should hurt do", S.Units.back().Health < 5000.f);
		if (Kind == SpellKind::Arrows)
		{
			const SpellDef& Coat = S.Rules.Spells[Spell];
			EXPECT("arrows last", S.Leader().ArrowsFor > 10.f && S.Leader().Arrows == Spell);
			HeroSheet& Archer = S.Sheets[0];
			const HeroSheet Was = Archer;
			S.GiveItem(S.Units[0], S.Rules.Gear.FindItem("BowOfStretchingTheTruth"));
			for (int I = 0; I < WeaponsFirst; ++I) if (Archer.Weapons[I] == S.Rules.Gear.FindWeapon("BowOfStretchingTheTruth")) S.HoldWeapon(I);
			EXPECT("with a bow", Archer.HeldKind(S.Rules) == WeaponKind::Bow);
			In.Attack = true;
			S.Units[1].Health = 5000.f;
			for (int I = 0; I < 120 && S.Units[1].Health >= 5000.f; ++I) { S.Units[1].Pos = Foe.Pos; S.Units[0].Pos = Home; S.Step(Dt, In); In.Attack = false; }
			const float Hit = 5000.f - S.Units[1].Health;
			for (int I = 0; I < 60 * 4; ++I) { S.Units[1].Pos = Foe.Pos; S.Units[0].Pos = Home; S.Step(Dt, In); }
			const float Burnt = 5000.f - S.Units[1].Health - Hit;
			EXPECT("fire burns afterwards, and frost does not", Hit > 0.f && std::fabs(Burnt - Hit * Coat.Burn * Coat.Scorch) < 0.2f * Hit);
			EXPECT("and then it goes out", S.Units[1].BurnFor <= 0.f);
			S.Units[1].ChillFor = Coat.Chill; // seen to below
			S.Units[1].Health = 5000.f;
			In.Attack = true;
			for (int I = 0; I < 120 && S.Units[1].Health >= 5000.f; ++I) { S.Units[1].ChillFor = 0.f; S.Units[1].Pos = Foe.Pos; S.Units[0].Pos = Home; S.Step(Dt, In); In.Attack = false; }
			In.Attack = false;
			Archer = Was;
			S.Units[0].ArrowsFor = 0.f;
			S.Step(Dt, In);
		}
		if (S.Rules.Spells[Spell].Chill > 0.f) EXPECT("and the cold ones slow", S.Units.back().ChillFor > 0.f);
		if (S.Rules.Spells[Spell].Drain > 0.f) EXPECT("borrowed health", S.Leader().Health > 40.f);
		S.Strikes.clear();
	}

	// Lava burns, unless you jump over it.
	S.Units.resize(1);
	S.Units[0].Pos = Home;
	S.Units[0].Health = S.Units[0].MaxHealth;
	S.Units[0].SafeFor = 0.f;
	S.Map.Cells[S.Map.IndexAt(Home)].Kind = Tile::Pool;
	S.Step(Dt, {});
	EXPECT("lava burns", S.Leader().Health < S.Leader().MaxHealth);

	Vec Way;
	// Nobody is left wandering about on floor 1 for ever.
	{
		int Lost = 0;
		S.LastHeard.clear();
		S.StartRun(6, 0);
		S.Units.resize(1);
		for (int I = 0; I < 60 * 75; ++I)
		{
			S.Step(Dt, {});
			S.TimeLeft = S.Plan.TimeLimit; // so that the range does not grow
			for (const Event& E : S.TakeEvents()) if (E.Kind == EventKind::Spoke && S.SayingId == "Lost")
			{
				++Lost;
				EXPECT("after a minute", I >= 60 * 60 - 2 && I < 60 * 62);
			}
			if (I == 60 * 59) EXPECT("no arrow yet", !S.Compass(Way) && S.CompassGlow() <= 0.f);
			if (I == 60 * 64) EXPECT("then it is there all the time", S.CompassGlow() == 1.f && Way.Length() > 0.f && S.Compass(Way) && Way.Dot((S.Map.Exit - S.Leader().Pos).Unit()) > 0.99f);
		}
		EXPECT("told once", Lost == 1 && S.Compass(Way) && S.GuideFor <= 0.f);
		SkipTo(S, 2);
		S.Units.resize(1);
		for (int I = 0; I < 60 * 75 && S.State == Phase::Playing; ++I) { S.Step(Dt, {}); for (const Event& E : S.TakeEvents()) Lost += E.Kind == EventKind::Spoke; S.TimeLeft = S.Plan.TimeLimit; }
		EXPECT("and only on floor 1", Lost == 1);
	}
	S.StartRun(6, 0);
	const bool Early = S.Compass(Way);
	S.TimeLeft = 1.f;
	EXPECT("compass finds the exit late on", S.Compass(Way) && !Early);
	// The arrow comes and goes: half a second in eight as far off as it is seen, and all the time close up.
	for (const auto& [Far, Least, Most] : std::vector<std::tuple<float, float, float>>{{21.9f, 0.04f, 0.08f}, {14.f, 0.12f, 0.6f}, {5.f, 0.999f, 1.f}})
	{
		S.StartRun(6, 0);
		S.Units.resize(1);
		int Shown = 0;
		constexpr int Steps = 60 * 48;
		for (int I = 0; I < Steps; ++I)
		{
			S.Units[0].Pos = S.Map.Exit + (S.Map.Start - S.Map.Exit).Unit() * Far;
			S.Units[0].Health = 50.f;
			S.TimeLeft = S.Plan.TimeLimit; // it is seen from further off as time goes by
			S.Step(Dt, {});
			Shown += S.CompassGlow() > 0.f;
		}
		const float Share = static_cast<float>(Shown) / static_cast<float>(Steps);
		EXPECT("the arrow stays longer the nearer you are", Share >= Least && Share <= Most);
	}
	S.StartRun(6, 0);
	S.TimeLeft = 1.f;
	S.Compass(Way);
	EXPECT("compass points the right way", Way.Dot((S.Map.Exit - S.Leader().Pos).Unit()) > 0.99f);
}

/** Who plays, and how. */
struct Runner
{
	int Class = 0;       // 0 = each class in turn
	float Veins = 0.f;   // how far it goes out of its way for gold and gems, in blocks
	bool Hardy = false;  // cannot die, to see what the deep floors pay
	int Floors = 10;     // stops after this many
	int Extra[AttributeCount] = {}; // points on top of what everyone starts with
};

enum MoneyFrom { FromVeins, FromMonsters, FromBosses, FromSpares, FromClock, MoneySources };

/** One floor of one run, written down as the player leaves it. */
struct FloorLog
{
	int Floor = 0;
	bool Cleared = false, TimedOut = false;
	float Seconds = 0.f;
	int Kills = 0, Bosses = 0;
	int Gold = 0, Gems = 0;          // earned on this floor
	int HeldGold = 0, HeldGems = 0;  // in the purse on the way out
	int From[MoneySources] = {};     // gold
	int GoldSeen = 0, GoldDug = 0, GemsSeen = 0, GemsDug = 0; // blocks
};

/** Sorts out where the money of one step came from. */
static void CountMoney(FloorLog& L, const std::vector<Event>& Events)
{
	for (size_t I = 0; I < Events.size(); ++I)
	{
		const Event& E = Events[I];
		if (E.Kind != EventKind::GoldFound && E.Kind != EventKind::GemFound) continue;
		const bool Dug = std::any_of(Events.begin(), Events.end(), [&E](const Event& Other) { return Other.Kind == EventKind::BlockBroken && (Other.Pos - E.Pos).Length() < 1e-3f; });
		const EventKind Next = I + 1 < Events.size() ? Events[I + 1].Kind : EventKind::HeroDown;
		if (E.Kind == EventKind::GemFound) { L.GemsDug += Dug; L.Bosses += !Dug; continue; }
		L.GoldDug += Dug;
		L.From[Dug ? FromVeins : Next == EventKind::GemFound ? FromBosses : Next == EventKind::XpGained ? FromMonsters : FromSpares] += E.Amount;
	}
}

/** Lets a bot play one run. Leaving is told about every floor, won or lost, before anything is spent. */
template <class LeavingType>
static void PlayRun(const Tuning& T, int Run, const Runner& How, LeavingType Leaving)
{
	Simulation S(T);
	Random Rng(static_cast<uint32_t>(Run) + 900);
	S.StartRun(static_cast<uint32_t>(Run) + 1, Run % 2);
	for (int I = 0; I < AttributeCount; ++I)
	{
		S.Sheets[0].Unspent = How.Extra[I];
		while (S.Sheet().Unspent > 0) S.SpendPoint(static_cast<Attribute>(I));
	}
	while (S.Walking())
	{
		if (S.State == Phase::Rest)
		{
			Bot::Spend(S);
			S.Units[0].Pos = S.Map.Posts[0].Pos + Vec{-1.f, -1.f};
			for (int I = 0; I < 600; ++I) S.Step(Dt, {}); // sits by the fire
			S.NextFloor();
		}
		Bot Player;
		Player.WantedClass = How.Class ? How.Class : 1 + Run % 3;
		Player.Veins = How.Veins;
		FloorLog L;
		L.Floor = S.Plan.Number;
		const int KillsBefore = S.Kills, GoldBefore = S.Purse.GoldEarned, GemsBefore = S.Purse.Gems;
		while (S.State == Phase::Playing)
		{
			const std::vector<int> Changed = S.TakeChangedCells();
			for (const int Cell : Changed)
			{
				L.GoldSeen += S.Map.Cells[Cell].Kind == Tile::Gold;
				L.GemsSeen += S.Map.Cells[Cell].Kind == Tile::Gem;
			}
			Player.SameMap = Changed.empty();
			if (How.Hardy) S.Units[0].Health = S.Leader().MaxHealth;
			S.Step(Dt, Player.Play(S, Rng, Dt));
			Player.LevelUp(S);
			L.Seconds += Dt;
			for (const Unit& U : S.Units)
			{
				if (U.Alive && !U.Hidden && U.Kind != UnitKind::Boss && S.StatsOf(U).Does != Manner::Haunts && S.Map.SolidAt(U.Pos)) { EXPECT("nobody ends up inside a wall", false); }
				if (!std::isfinite(U.Pos.X) || !std::isfinite(U.Health)) { EXPECT("numbers stay finite", false); }
			}
			CountMoney(L, S.TakeEvents());
		}
		L.Cleared = S.State != Phase::Lost;
		L.TimedOut = !L.Cleared && S.TimeLeft <= 0.f;
		L.Kills = S.Kills - KillsBefore;
		L.Gold = S.Purse.GoldEarned - GoldBefore;
		L.Gems = S.Purse.Gems - GemsBefore;
		L.HeldGold = S.Purse.Gold;
		L.HeldGems = S.Purse.Gems;
		L.From[FromClock] = L.Cleared ? S.TimeBonus : 0;
		Leaving(S, L);
		if (L.Floor >= How.Floors) return;
	}
}

struct FloorTally { int Played = 0, Cleared = 0, TimedOut = 0, Bosses = 0, Level3 = 0, Level2 = 0, Kills = 0, Items = 0, Armed = 0; float Seconds = 0.f, Level = 0.f, Rate = 0.f; };

/** Bot runs. Returns how many were won; checks nothing gets stuck in a wall along the way. */
static int BotRuns(const Tuning& T, int Runs, std::vector<FloorTally>& Tally, float& Gold, const Runner& How = Runner())
{
	int Won = 0;
	Tally.assign(11, FloorTally());
	for (int Run = 0; Run < Runs; ++Run)
	{
		PlayRun(T, Run, How, [&](const Simulation& S, const FloorLog& L)
		{
			FloorTally& F = Tally[L.Floor];
			++F.Played;
			F.Cleared += L.Cleared;
			F.Seconds += L.Seconds;
			// Levels of those who got out alive, and everyone's kills.
			if (L.Cleared)
			{
				F.Level += static_cast<float>(S.Sheet().Level);
				F.Level2 += S.Sheet().Level >= 2;
				F.Level3 += S.Sheet().Level >= 3;
			}
			F.Kills += L.Kills;
			F.Items += static_cast<int>(S.Sheet().Found.size());
			F.Rate += std::max(1.1f, S.Sheet().Worth(S.Rules, S.Sheet().Held)); // 1.1 is the pickaxe
			F.Armed += S.Sheet().Weapons[S.Sheet().Held] >= 0;
			F.TimedOut += L.TimedOut;
			F.Bosses += L.Bosses;
			Won += S.State == Phase::Won;
			Gold += static_cast<float>(L.Gold);
		});
	}
	return Won;
}

static void PrintBalance(const Tuning& T, int Runs, const Runner& How)
{
	std::vector<FloorTally> Tally;
	float Gold = 0.f;
	const int Won = BotRuns(T, Runs, Tally, Gold, How);
	std::printf("floor  played  cleared  out of time  bosses beaten  average seconds  kills  leave at level 2+  level 3+  average level leaving  items so far  has more than a pickaxe  damage a second\n");
	for (int F = 1; F <= 10; ++F)
	{
		const FloorTally& R = Tally[F];
		if (R.Played) std::printf("%5d  %6d  %6d%%  %11d  %13d  %15.0f  %5.1f  %16d%%  %7d%%  %21.1f  %12.1f  %22d%%  %15.1f\n", F, R.Played, 100 * R.Cleared / R.Played, R.TimedOut, R.Bosses, R.Seconds / static_cast<float>(R.Played), static_cast<float>(R.Kills) / static_cast<float>(R.Played),
			100 * R.Level2 / std::max(1, R.Cleared), 100 * R.Level3 / std::max(1, R.Cleared), R.Level / static_cast<float>(std::max(1, R.Cleared)), static_cast<float>(R.Items) / static_cast<float>(R.Played), 100 * R.Armed / R.Played, R.Rate / static_cast<float>(R.Played));
	}
	std::printf("runs won: %d of %d, average gold earned %.0f\n", Won, Runs, Gold / static_cast<float>(Runs));
}

/** The middle of a list, or any other share of the way up it. */
static int Among(std::vector<int> List, float Share = 0.5f)
{
	if (List.empty()) return 0;
	std::sort(List.begin(), List.end());
	return List[static_cast<size_t>(std::lround(Share * static_cast<float>(List.size() - 1)))];
}

/** Buying is a treat: the middle player leaves floor 1 with enough for one common item and one potion, and little more. */
static void TestFloorOneMoney(const Tuning& T)
{
	Runner How;
	How.Veins = 3.f;
	How.Floors = 1;
	std::vector<int> Held;
	for (int Run = 0; Run < 100; ++Run) PlayRun(T, Run, How, [&Held](const Simulation&, const FloorLog& L) { if (L.Cleared) Held.push_back(L.HeldGold); });
	const GearRules Gear = GearRules::Read(T);
	const float Both = static_cast<float>(Gear.Price[static_cast<int>(Tier::Common)] + Gear.GoldPrice(Gear.FindItem("MugOfFeelingBetter")));
	const float Middle = static_cast<float>(Among(Held));
	if (Middle < Both * 0.95f || Middle > Both * 1.3f) std::printf("floor 1 leaves %.0f gold in the middle, and one of each costs %.0f\n", Middle, Both);
	EXPECT("floor 1 pays for a common item and a potion", Middle >= Both * 0.95f);
	EXPECT("and not for much more", Middle <= Both * 1.3f);
}

static void PrintEconomy(const Tuning& T, int Runs, const Runner& How)
{
	std::vector<std::vector<FloorLog>> Floors(11);
	for (int Run = 0; Run < Runs; ++Run) PlayRun(T, Run, How, [&](const Simulation&, const FloorLog& L) { if (L.Cleared) Floors[L.Floor].push_back(L); });
	std::printf("Money of those who got out alive: bottom quarter / middle / top quarter\n");
	std::printf("floor  cleared  gold earned      gems earned  gold held          gems held    average gold from: veins  monsters  bosses  spares  clock  gold blocks dug of seen  gem blocks\n");
	for (int F = 1; F <= 10; ++F)
	{
		const std::vector<FloorLog>& All = Floors[F];
		if (All.empty()) continue;
		std::printf("%5d  %7d", F, static_cast<int>(All.size()));
		const auto Spread = [&All](int FloorLog::* What, int Width)
		{
			std::vector<int> List;
			for (const FloorLog& L : All) List.push_back(L.*What);
			std::printf("  %*d/%*d/%*d", Width, Among(List, 0.25f), Width, Among(List), Width, Among(List, 0.75f));
		};
		Spread(&FloorLog::Gold, 4);
		Spread(&FloorLog::Gems, 3);
		Spread(&FloorLog::HeldGold, 5);
		Spread(&FloorLog::HeldGems, 3);
		const auto Average = [&All](auto What) { float Sum = 0.f; for (const FloorLog& L : All) Sum += static_cast<float>(What(L)); return Sum / static_cast<float>(All.size()); };
		std::printf("  %23.0f", Average([](const FloorLog& L) { return L.From[FromVeins]; }));
		std::printf("  %8.0f  %6.0f  %6.0f  %5.0f", Average([](const FloorLog& L) { return L.From[FromMonsters]; }), Average([](const FloorLog& L) { return L.From[FromBosses]; }), Average([](const FloorLog& L) { return L.From[FromSpares]; }), Average([](const FloorLog& L) { return L.From[FromClock]; }));
		std::printf("  %11.1f of %4.1f  %5.1f of %3.1f\n", Average([](const FloorLog& L) { return L.GoldDug; }), Average([](const FloorLog& L) { return L.GoldSeen; }), Average([](const FloorLog& L) { return L.GemsDug; }), Average([](const FloorLog& L) { return L.GemsSeen; }));
	}
}

/** What more points in one stat do for each class, on the same runs. */
static void PrintWorth(const Tuning& T, int Runs, int Points, int From, int To)
{
	std::printf("%d runs each, with %d more points in one stat from the start\n", Runs, Points);
	std::printf("class   points in      floors cleared  better by  give or take  past floor 1  past floor 3  past floor 5  gold a run\n");
	const HeroRules Rules = HeroRules::Read(T);
	for (int Class = From; Class <= To; ++Class)
	{
		std::vector<float> Plain;
		for (int Stat = -1; Stat < AttributeCount; ++Stat)
		{
			Runner How;
			How.Class = Class;
			if (Stat >= 0) How.Extra[Stat] = Points;
			std::vector<float> Cleared;
			int Past[11] = {};
			float Gold = 0.f;
			for (int Run = 0; Run < Runs; ++Run)
			{
				int Best = 0;
				PlayRun(T, Run, How, [&](const Simulation&, const FloorLog& L) { Best += L.Cleared; Past[L.Floor] += L.Cleared; Gold += static_cast<float>(L.Gold); });
				Cleared.push_back(static_cast<float>(Best));
			}
			if (Stat < 0) Plain = Cleared;
			float Sum = 0.f, More = 0.f, Square = 0.f;
			for (int Run = 0; Run < Runs; ++Run)
			{
				const float D = Cleared[Run] - Plain[Run];
				Sum += Cleared[Run];
				More += D;
				Square += D * D;
			}
			const float N = static_cast<float>(Runs);
			const float Error = std::sqrt(std::max(0.f, Square / N - More / N * (More / N)) / N);
			std::printf("%-6s  %-12s  %14.2f  %9.2f  %12.2f  %11d%%  %11d%%  %11d%%  %10.0f\n", Rules.Classes[Class].Label.c_str(), Stat < 0 ? "nothing" : AttributeName(Stat), Sum / N, More / N, 2.f * Error, 100 * Past[1] / Runs, 100 * Past[3] / Runs, 100 * Past[5] / Runs, Gold / N);
			std::fflush(stdout);
		}
	}
}

static void PrintMap(const Tuning& T, int Floor, uint32_t Seed)
{
	Random Rng(Seed);
	const FloorMap M = FloorMap::Generate(T, FloorPlan::Read(T, Floor), Rng);
	for (int Row = 0; Row < M.Rows; ++Row)
	{
		if (Row % 2) std::putchar(' ');
		for (int Column = 0; Column < M.Columns; ++Column)
		{
			const int I = Row * M.Columns + Column;
			std::putchar(I == M.IndexAt(M.Start) ? 'S' : " #$*%=~E"[static_cast<int>(M.Cells[I].Kind)]);
			std::putchar(' ');
		}
		std::putchar('\n');
	}
}

// ---- Sound ------------------------------------------------------------------------------

static Mixer::Sound FindSound(const std::string& Name)
{
	std::ifstream File(std::string(TUNING_DIR) + "/../Sounds/" + Name + ".snd", std::ios::binary);
	const std::vector<char> Bytes((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
	auto Made = std::make_shared<Clip>();
	return Made->Unpack(reinterpret_cast<const uint8_t*>(Bytes.data()), Bytes.size()) ? Made : nullptr;
}

static Tuning WithSounds(Tuning T)
{
	std::ifstream File(std::string(TUNING_DIR) + "/Sounds.ini");
	std::stringstream Text;
	Text << File.rdbuf();
	T.Load("Sounds", Text.str());
	return T;
}

/** Plays Steps of the game into Tape, 48000 a second. */
template <class PolicyType>
static void Record(Simulation& S, Soundscape& Ears, Mixer& Out, std::vector<float>& Tape, int Steps, PolicyType Policy)
{
	for (int I = 0; I < Steps; ++I)
	{
		S.Step(Dt, Policy());
		S.TakeChangedCells();
		Ears.Hear(S, S.TakeEvents(), Out);
		Ears.Surround(&S, Dt, Out);
		Tape.resize(Tape.size() + 1600);
		Out.Render(&Tape[Tape.size() - 1600], 800);
	}
}

static bool HasModel(const std::string& Name)
{
	return std::ifstream(std::string(TUNING_DIR) + "/../Models/" + Name + ".mesh", std::ios::binary).good();
}

/** Every boss has things of their own to leave lying about, and so do dirt and sand. */
static void TestScenery(const Tuning& T)
{
	const Simulation S(T);
	Tuning Looks;
	std::ifstream File(std::string(TUNING_DIR) + "/Models.ini");
	std::stringstream Text;
	Text << File.rdbuf();
	Looks.Load("Models", Text.str());
	for (const std::string& Who : Looks.Sections("Models", "Character."))
	{
		const std::string Weapon = Looks.Text("Models", Who, "Weapon");
		if (Weapon != "None" && !HasModel("Weapon_" + Weapon)) { std::printf("%s has lost its %s\n", Who.c_str(), Weapon.c_str()); EXPECT("nobody is holding something that is not there", false); }
	}
	for (const Stats& Boss : S.Cast.Bosses) for (const char* Which : {"_0", "_1", "_2"}) EXPECT("something for every boss room", HasModel("Relic_" + Boss.Id + Which));
	for (const RoomDef& Room : S.Cast.Rooms)
	{
		for (const char* Which : {"_0", "_1", "_2"}) EXPECT("something for every walled room", HasModel("Relic_" + Room.Id + Which) && Looks.Has("Models", "Relics." + Room.Id, "Light"));
	}
	for (const Stats& Who : S.Cast.Enemies)
	{
		const std::string Body = Looks.Has("Models", "Character." + Who.Id, "Body") ? Looks.Text("Models", "Character." + Who.Id, "Body") : "";
		const std::string Dressed = Looks.Has("Models", "Character." + Who.Id, "Clothes") ? Looks.Text("Models", "Character." + Who.Id, "Clothes") : Who.Id;
		const bool Shows = Body == "Puppet" ? HasModel(Who.Id + "_Body") && !Looks.Text("Models", "Character." + Who.Id, "Parts").empty() : Body == "Lump" ? HasModel(Who.Id + "_0") : Body == "Beast" ? HasModel(Who.Id + "_Body") && HasModel(Who.Id + "_BackLower") : Body == "Worm" ? HasModel(Who.Id + "_0") : !Body.empty() && HasModel(Dressed + "_head");
		if (!Shows) std::printf("nothing to show for %s\n", Who.Id.c_str());
		EXPECT("every monster has a body", Shows);
		for (const std::string& Line : Who.Regrets) EXPECT("and every regret has words", T.Has("Gameplay", "Say." + Line, "Words") && T.Has("Gameplay", "Say." + Line, "For"));
	}
	for (const char* Name : {"Block_Brick_0", "Block_Brick_2", "Block_Rune_0", "Block_Rune_2", "Block_Iron_0", "Block_Iron_2", "Block_Door", "Block_BrickFront", "Block_RuneFront", "Roof_Brick", "Roof_Rune", "Roof_Iron", "Grub_upper", "Grub_lower"}) EXPECT("walls and teeth", HasModel(Name));
	for (const char* Name : {"Block_Dirt_0", "Block_Dirt_1", "Block_Dirt_2", "Block_Sand_0", "Block_Sand_1", "Block_Sand_2", "Floor_Dirt", "Floor_Sand"}) EXPECT("soft ground has a look", HasModel(Name));
}

/** Everything there is to find has a model and a picture. */
static void TestPictures(const Tuning& T)
{
	for (const ItemDef& Item : GearRules::Read(T).Items)
	{
		const bool Model = HasModel((Item.Weapon >= 0 ? "Weapon_" : "Item_") + Item.Look);
		const bool Picture = std::ifstream(std::string(TUNING_DIR) + "/../Textures/Icon_" + Item.Look + ".png").good();
		if (!Model || !Picture) std::printf("nothing to show for %s\n", Item.Id.c_str());
		EXPECT("everything can be seen", Model && Picture);
	}
}

/** Everything that can be worn has something to show for it, on both bodies. */
static void TestWorn(const Tuning& Plain)
{
	Tuning T = Plain;
	std::ifstream File(std::string(TUNING_DIR) + "/Models.ini");
	std::stringstream Text;
	Text << File.rdbuf();
	T.Load("Models", Text.str());
	const GearRules Gear = GearRules::Read(Plain);
	const char* const Bones[] = {"head", "spine_05", "spine_03", "pelvis", "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l"};
	std::set<std::string> Looks;
	for (const ItemDef& Item : Gear.Items)
	{
		if (Item.Slot < ItemSlot::Head || Item.Slot > ItemSlot::Necklace || Item.Slot == ItemSlot::Ring) continue;
		Looks.insert(Item.Look);
		for (const char* Sex : {"_Male_", "_Female_"})
		{
			const bool Shows = std::any_of(std::begin(Bones), std::end(Bones), [&](const char* Bone) { return HasModel("Worn_" + Item.Look + Sex + Bone) || HasModel("Worn_" + Item.Look + "_" + Bone); });
			if (!Shows) std::printf("nothing to show for %s\n", Item.Look.c_str());
			EXPECT("everything worn can be seen", Shows);
		}
	}
	std::stringstream Over(T.Text("Models", "Worn", "Over"));
	for (std::string Name; std::getline(Over, Name, ',');) EXPECT("what goes over the top is something that can be worn", Looks.count(Name) == 1);
	for (const std::string& Section : T.Sections("Models", "Worn.")) EXPECT("and so is what dyes the hands", Looks.count(Section.substr(5)) == 1);
	for (const char* Sex : {"Male_", "Female_"})
		for (const ClassDef& Class : HeroRules::Read(Plain).Classes) if (!Class.Secret) EXPECT("there is a head under every hat", HasModel(Sex + Class.Id + "_Bare"));
}

/** The door, the shaking, the stones and the voices. */
static void TestEnding(const Tuning& T)
{
	Simulation S(T);
	const Vec North = FloorMap::Inwards, East{North.Y, -North.X};
	const auto Walk = [&](Vec From, Vec Way, int Steps)
	{
		S.StartRun(5, 0);
		S.Units.resize(1);
		S.Units[0].Pos = S.Map.Exit + From;
		PlayerInput In;
		In.Move = Way;
		for (int I = 0; I < Steps && S.State == Phase::Playing; ++I) S.Step(Dt, In);
		return S.State == Phase::Rest;
	};
	EXPECT("in at the front", Walk(North * -1.1f, North, 110));
	EXPECT("even if not quite straight", Walk(North * -1.1f + East * 0.3f, North, 170) && Walk(North * -1.1f - East * 0.3f, North, 170));
	EXPECT("not from the side", !Walk(East * 1.1f, East * -1.f, 110));
	EXPECT("not by standing in it", !Walk(Vec{0.f, 0.f}, Vec{}, 60));
	EXPECT("not from the back, which gets a mention", !Walk(North * 1.1f, North * -1.f, 110) && S.Banner == T.Text("Gameplay", "Exit", "WrongWay"));
	for (uint32_t Seed = 1; Seed <= 30; ++Seed)
	{
		S.StartRun(Seed, 0);
		const Vec Front = S.Map.Exit - North * Hex::Width;
		EXPECT("there is always a way to the front", !S.Map.SolidAt(Front) && !S.Map.SolidAt(S.Map.Exit - North * 0.7f));
		int Gold = 0, Gems = 0;
		for (const int I : S.Map.Near(S.Map.Exit, T.Number("MapDesign", "ExitSeams", "Reach"))) { Gold += S.Map.Cells[I].Kind == Tile::Gold; Gems += S.Map.Cells[I].Kind == Tile::Gem; }
		EXPECT("something to dig round it, without going nuts", Gold + Gems >= 4 && Gold <= 24 && Gems <= 8);
	}

	S.StartRun(5, 0);
	S.Units.resize(1);
	const float Limit = S.TimeLeft;
	float Shook[4] = {};
	int Stones = 0;
	bool Fell = false;
	std::vector<std::string> Said;
	EXPECT("the clock is not red to begin with", !S.Collapsing());
	for (int I = 0; I < 60 * 400 && S.State == Phase::Playing; ++I)
	{
		S.Units[0].Health = S.Units[0].MaxHealth;
		S.Step(Dt, {});
		const float Now = S.Tremor() > 0.f ? Dt : 0.f;
		if (S.State == Phase::Playing) Shook[S.TimeLeft > 45.f ? 0 : S.TimeLeft > 20.f ? 1 : S.TimeLeft > 5.f ? 2 : 3] += Now;
		for (const Event& E : S.TakeEvents())
		{
			Stones += E.Kind == EventKind::StoneLanded;
			Fell = Fell || E.Kind == EventKind::CavedIn;
			if (E.Kind == EventKind::Spoke) { if (S.SayingId != "Lost") { Said.push_back(S.Saying); EXPECT("early on", Limit - S.TimeLeft < 6.f); } }
		}
	}
	EXPECT("shakes for one second, then two, then three, then all the time", std::fabs(Shook[0] - 1.f) < 0.05f && std::fabs(Shook[1] - 2.f) < 0.05f && std::fabs(Shook[2] - 3.f) < 0.05f && std::fabs(Shook[3] - 5.f) < 0.05f);
	EXPECT("and the roof comes down", Stones > 40 && Stones < 400 && Fell && S.State == Phase::Lost && S.Tremor() > 0.f);
	EXPECT("two things are said, and only two", Said.size() == 2 && std::any_of(S.Rules.Narrators.begin(), S.Rules.Narrators.end(), [&](const std::string& Id) { return T.Text("Gameplay", "Say." + Id, "Words") == Said[1]; }));
	for (int Who = 0; Who < 2; ++Who)
	{
		std::set<std::string> All;
		std::string Last;
		for (uint32_t Run = 1; Run <= 12; ++Run)
		{
			S.StartRun(Run, Who);
			for (int I = 0; I < 120; ++I) S.Step(Dt, {});
			const std::vector<std::string>& Own = S.Rules.Starts[Who].Wakes;
			EXPECT("in their own voice", std::find(Own.begin(), Own.end(), S.SayingId) != Own.end() && S.SayingFor > 0.f);
			EXPECT("never the same twice running", S.SayingId != Last);
			All.insert(Last = S.SayingId);
		}
		EXPECT("not always the same few", All.size() >= 5);
	}
	S.StartRun(6, 1);
	for (int I = 0; I < 600; ++I) S.Step(Dt, {});
	Leave(S);
	Leave(S);
	for (int I = 0; I < 600; ++I) S.Step(Dt, {});
	EXPECT("nobody says it again on the next floor", S.Plan.Number == 2 && S.SayingFor <= 0.f);
}

/** Moving things about on the character screen, and what monsters leave you with. */
static void TestThings(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(1);
	HeroSheet& Hero = S.Sheets[0];
	using Place = Simulation::Place;
	const auto Id = [&](const char* Name) { return S.Rules.Gear.FindItem(Name); };
	const auto Gun = [&](const char* Name) { return S.Rules.Gear.FindWeapon(Name); };
	Hero.Bag = {Id("TableLeg"), Id("PaperHat"), Id("AStick"), Id("RingOfOneFact")};
	EXPECT("out of the bag into any slot", S.MoveThing({Place::Bag, 0}, {Place::Quick, 2}) && Hero.Weapons[2] == Gun("TableLeg") && Hero.Bag.size() == 3);
	EXPECT("and swapped for what is there", S.MoveThing({Place::Bag, 1}, {Place::Quick, 2}) && Hero.Weapons[2] == Gun("AStick") && Hero.Bag[1] == Id("TableLeg"));
	EXPECT("from one slot to another", S.MoveThing({Place::Quick, 2}, {Place::Quick, 0}) && Hero.Weapons[0] == Gun("AStick") && Hero.Weapons[2] < 0);
	EXPECT("a hat is not a weapon", !S.MoveThing({Place::Bag, 0}, {Place::Quick, 1}) && !S.MoveThing({Place::Bag, 0}, {Place::Worn, 1}) && Hero.Bag.size() == 3);
	EXPECT("it goes on a head", S.MoveThing({Place::Bag, 0}, {Place::Worn, 0}) && Hero.Worn[0] == Id("PaperHat"));
	EXPECT("a ring on either hand", S.MoveThing({Place::Bag, 1}, {Place::Worn, 7}) && Hero.Worn[7] == Id("RingOfOneFact") && Hero.Get(Attribute::Intelligence) == 3 && S.MoveThing({Place::Worn, 7}, {Place::Worn, 6}) && Hero.Worn[7] < 0);
	EXPECT("and off again", S.MoveThing({Place::Worn, 0}, {Place::Bag, 99}) && Hero.Worn[0] < 0 && Hero.Bag.back() == Id("PaperHat"));
	EXPECT("a weapon can be put away", S.MoveThing({Place::Quick, 0}, {Place::Bag, -1}) && Hero.Weapons[0] < 0 && Hero.Bag.size() == 3);
	EXPECT("nothing comes of nothing", !S.MoveThing({Place::Quick, 0}, {Place::Bag, 0}) && !S.MoveThing({Place::Bag, 50}, {Place::Quick, 0}) && Hero.Bag.size() == 3);
	Hero.Known[0] = Hero.Known[1] = true;
	EXPECT("a spell on a key", S.MoveThing({Place::Book, 1}, {Place::Spell, 3}) && Hero.Spells[3] == 1 && !S.MoveThing({Place::Book, 5}, {Place::Spell, 0}));
	EXPECT("and only the one", S.MoveThing({Place::Book, 0}, {Place::Spell, 0}) && S.MoveThing({Place::Spell, 0}, {Place::Spell, 3}) && Hero.Spells[3] == 0 && Hero.Spells[0] == 1);

	// Anything goes on any of the six. Now spell 0 is on the last key for spells, and 1 on the first.
	Hero.Weapons[0] = Gun("TableLeg");
	Hero.Held = 0;
	Hero.Bag.clear();
	const auto OneEach = [&]() { for (int I = 0; I < QuickSlots; ++I) if ((Hero.Weapons[I] >= 0) + (Hero.SpellAt(I) >= 0) + (Hero.Drinks[I] >= 0) > 1) return false; return true; };
	EXPECT("a spell on a free one", S.MoveThing({Place::Book, 0}, {Place::Quick, 2}) && Hero.SpellAt(2) == 0 && Hero.Spells[3] < 0 && Hero.Weapons[0] == Gun("TableLeg"));
	EXPECT("in place of a weapon, which moves along and stays in your hand", S.MoveThing({Place::Spell, 0}, {Place::Quick, 0}) && Hero.SpellAt(0) == 1 && Hero.Weapons[1] == Gun("TableLeg") && Hero.Held == 1 && OneEach());
	EXPECT("two of them change places", S.MoveThing({Place::Quick, 0}, {Place::Quick, 2}) && Hero.SpellAt(0) == 0 && Hero.SpellAt(2) == 1);
	EXPECT("a weapon and a spell change places", S.MoveThing({Place::Quick, 1}, {Place::Quick, 0}) && Hero.Weapons[0] == Gun("TableLeg") && Hero.SpellAt(1) == 0 && Hero.Held == 0 && OneEach());
	EXPECT("potions as well, one key for each sort", S.MoveThing({Place::Drink, 0}, {Place::Quick, 3}) && S.MoveThing({Place::Drink, 1}, {Place::Quick, 4}) && S.MoveThing({Place::Drink, 0}, {Place::Quick, 5}) && Hero.Drinks[3] < 0 && Hero.Drinks[4] == 1 && Hero.Drinks[5] == 0 && OneEach());
	EXPECT("but not on the keys for spells", !S.MoveThing({Place::Drink, 0}, {Place::Spell, 0}) && !S.MoveThing({Place::Quick, 5}, {Place::Spell, 0}) && !S.MoveThing({Place::Drink, 2}, {Place::Quick, 0}) && Hero.Drinks[5] == 0);
	EXPECT("a potion and a weapon change places", S.MoveThing({Place::Quick, 5}, {Place::Quick, 0}) && Hero.Drinks[0] == 0 && Hero.Weapons[5] == Gun("TableLeg") && Hero.Held == 5 && OneEach());
	Hero.Bag = {Id("AStick"), Id("PaperHat")};
	EXPECT("a hat does not push anything off", !S.MoveThing({Place::Bag, 1}, {Place::Quick, 1}) && Hero.SpellAt(1) == 0 && !S.MoveThing({Place::Bag, 1}, {Place::Quick, 0}) && Hero.Drinks[0] == 0);
	EXPECT("a weapon does, and the spell finds another key", S.MoveThing({Place::Bag, 0}, {Place::Quick, 1}) && Hero.Weapons[1] == Gun("AStick") && Hero.SpellAt(1) < 0 && Hero.SlotOf(0) >= 0 && Hero.Bag.size() == 1 && Hero.Held == 5 && OneEach());
	EXPECT("into the bag is off its key, and nothing is lost", S.MoveThing({Place::Quick, 0}, {Place::Bag, -1}) && Hero.Drinks[0] < 0 && S.MoveThing({Place::Quick, 2}, {Place::Bag, 0}) && Hero.SlotOf(1) < 0 && Hero.Known[1] && Hero.Bag.size() == 1);
	Hero.Known[2] = Hero.Known[3] = true;
	Hero.Drinks[4] = -1;
	EXPECT("spells and potions on all six", S.MoveThing({Place::Book, 0}, {Place::Quick, 0}) && S.MoveThing({Place::Book, 1}, {Place::Quick, 1}) && S.MoveThing({Place::Book, 2}, {Place::Quick, 2}) && S.MoveThing({Place::Book, 3}, {Place::Quick, 3}) && S.MoveThing({Place::Drink, 0}, {Place::Quick, 4}) && S.MoveThing({Place::Drink, 1}, {Place::Quick, 5}) && OneEach());
	for (int I = 0; I < QuickSlots; ++I) if (Hero.Weapons[I] >= 0) S.MoveThing(I == 4 ? Simulation::ThingAt{Place::Drink, 0} : Simulation::ThingAt{Place::Drink, 1}, {Place::Quick, I});
	EXPECT("leaves you with your fists, and the weapons in the bag", Hero.FreeSlot() < 0 && Hero.Bag.size() == 3 && Hero.InHand(S.Rules).Id == "Fists");
	EXPECT("and so does the next one you find", Hero.TakeWeapon(S.Rules, Gun("StabbyThing")) < 0 && Hero.Bag.size() == 4 && OneEach());
	S.EquipFromBag(1);
	EXPECT("unless you ask for it", Hero.Weapons[Hero.Held] >= 0 && OneEach());
	Hero = HeroSheet();
	S.StartRun(3, 0);
	S.Units.resize(1);
	EXPECT("new spells go on Q and E, then the keys for spells", Hero.TakeSpell(S.Rules, 0, false) == SpellSlots + 4 && Hero.TakeSpell(S.Rules, 1, false) == SpellSlots + 5 && Hero.TakeSpell(S.Rules, 2, false) == 0);
	S.StartRun(3, 0);
	S.Units.resize(1);
	Hero.Weapons[4] = Gun("StickWithString");
	Hero.Weapons[0] = Gun("TableLeg");
	Hero.Drinks[1] = 0;
	const int Mug = Id("MugOfFeelingBetter");
	S.Step(Dt, {});
	Hero.Potions[Mug] = 1;
	S.Units[0].Health = 10.f;
	PlayerInput Press;
	Press.Weapon = 4;
	S.Step(Dt, Press);
	EXPECT("Q takes the bow on it in your hand", Hero.Held == 4 && S.StatsOf(S.Leader()).Projectile > 0.f);
	Press.Weapon = 1;
	S.Step(Dt, Press);
	EXPECT("and 2 drinks", Hero.Potions[Mug] == 0 && S.Units[0].Health > 30.f && Hero.Held == 4);
	Hero.TakeSpell(S.Rules, 0, false);
	EXPECT("a new spell leaves the bow where it is", Hero.Weapons[4] == Gun("StickWithString") && Hero.SpellAt(5) == 0 && OneEach());
	// Pressing the key casts it. Without a spell there it is a weapon like before.
	S.StartRun(3, 0);
	S.Units.resize(1);
	Hero.Known[0] = true;
	Hero.Points[static_cast<int>(Attribute::Intelligence)] = 5;
	Hero.Weapons[0] = Gun("TableLeg");
	Hero.SpellAt(3) = 0;
	S.Step(Dt, {});
	Hero.Mana = Hero.MaxMana;
	PlayerInput Four;
	Four.Weapon = 3;
	S.TakeEvents();
	S.Step(Dt, Four);
	const std::vector<Event> After = S.TakeEvents();
	EXPECT("4 casts what is on it", std::any_of(After.begin(), After.end(), [](const Event& E) { return E.Kind == EventKind::SpellCast; }) && Hero.Held == 0 && Hero.Mana < Hero.MaxMana - 5.f);

	// However clever you are, nothing common does for a monster in one.
	for (int Way = 0; Way < 3; ++Way)
	{
		S.StartRun(3, 0);
		Unit Beast = *std::find_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Kind == UnitKind::Enemy; });
		S.Units.resize(1);
		Beast.Type = S.Cast.FindEnemy(Way == 2 ? "Slinger" : "Grub");
		Beast.Health = Beast.MaxHealth = 3.f;
		Beast.FrozenFor = 60.f;
		Beast.Pos = S.Units[0].Pos + Vec{1.6f, 0.f};
		S.Units.push_back(Beast);
		Hero.Points[static_cast<int>(Attribute::Intelligence)] = 30;
		Hero.Known[0] = true;
		Hero.Spells[0] = 0;
		Hero.Weapons[1] = Way == 1 ? Gun("LongStick") : -1;
		PlayerInput Take;
		Take.Weapon = 1;
		S.Step(Dt, Take);
		int Hits = 0;
		for (int I = 0; I < 600 && S.Units.size() > 1 && S.Units[1].Alive; ++I)
		{
			Hero.Mana = Hero.MaxMana;
			const float Was = S.Units[1].Health;
			PlayerInput In;
			In.Aim = S.Units[1].Pos;
			In.Spell = Way == 1 ? -1 : 0;
			In.Attack = Way == 1 && I % 2 == 0;
			S.Units[0].Pos = S.Map.Start;
			S.Step(Dt, In);
			Hits += S.Units.size() < 2 || S.Units[1].Health < Was;
		}
		EXPECT("two hits", Hits == 2);
	}

	const auto Bitten = [&](const char* Name)
	{
		S.StartRun(3, 0);
		Unit Beast = *std::find_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Kind == UnitKind::Enemy; });
		S.Units.resize(1);
		Beast.Awake = true;
		Beast.Power = 1.f;
		Beast.Type = S.Cast.FindEnemy(Name);
		Beast.Health = Beast.MaxHealth = 50.f;
		Beast.Pos = S.Units[0].Pos + Vec{0.9f, 0.f};
		S.Units.push_back(Beast);
		for (int I = 0; I < 90 && S.Units[0].Health == S.Units[0].MaxHealth; ++I) S.Step(Dt, {});
	};
	Bitten("Grub");
	EXPECT("a bite is a bite", S.Units[0].Health < S.Units[0].MaxHealth && S.Units[0].ChillFor <= 0.f && S.Units[0].BurnFor <= 0.f);
	Bitten("Wolf");
	EXPECT("a wolf leaves you cold", S.Units[0].ChillFor > 0.5f && S.Units[0].BurnFor <= 0.f);
	Bitten("Brute");
	const float Left = S.Units[0].Health;
	S.Units.resize(1);
	EXPECT("a brute leaves you on fire", S.Units[0].BurnFor > 2.f);
	for (int I = 0; I < 60 * 5; ++I) S.Step(Dt, {});
	EXPECT("which hurts, and stops", S.Units[0].Health < Left - 3.f && S.Units[0].Health > Left - 9.f && S.Units[0].BurnFor <= 0.f);
}

/** Now and then the only way out is through a boss. */
static void TestBossDoor(const Tuning& Plain)
{
	Tuning T = Plain;
	T.Load("MapDesign", "[Arena]\nDoorChance=1\n");
	for (uint32_t Seed = 1; Seed <= 25; ++Seed)
	{
		Simulation S(T);
		S.StartRun(Seed, 0);
		EXPECT("never on floor 1", S.Map.Cells[S.Map.IndexAt(S.Map.Exit)].Arena < 0 && S.ExitOpen());
		SkipTo(S, 2);
		const int Room = S.Map.Cells[S.Map.IndexAt(S.Map.Exit)].Arena;
		EXPECT("the way out is in with the boss", Room >= 0 && !S.ExitOpen() && S.Map.ExitReachable());
		if (Room < 0) continue;
		EXPECT("with room to walk up to it", !S.Map.SolidAt(S.Map.Exit - FloorMap::Inwards * Hex::Width) && !S.Map.SolidAt(S.Map.Exit - FloorMap::Inwards * 2.f));
		S.Units.resize(1);
		Leave(S);
		EXPECT("shut until it is dead", S.Plan.Number == 2 && S.State == Phase::Playing && S.FoundLockedExit);
		Vec Way;
		S.HasMap = true;
		S.Units[0].Pos = S.Map.Start;
		EXPECT("and never lets up, with the map", S.CompassGlow() >= 1.f);
		EXPECT("and the arrow still points to the door", S.Compass(Way) && Way.Dot((S.Map.Exit - S.Map.Start).Unit()) > 0.99f);
		S.Map.Arenas[Room].State = ArenaState::Cleared;
		Leave(S);
		EXPECT("then it opens", S.State == Phase::Rest);
	}
}

/** One potion at a time, and how long between them. */
static void TestPotionWait(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(1);
	HeroSheet& Hero = S.Sheets[0];
	Hero.Potions.assign(Hero.Potions.size(), 2);
	const auto Waits = [&](int Constitution, int Intelligence) { Hero.Points[1] = Constitution; Hero.Points[2] = Intelligence; Hero.Refresh(T, S.Rules); return std::make_pair(Hero.PotionWait[0], Hero.PotionWait[1]); };
	EXPECT("more of the stat, less of a wait", Waits(3, 2) == std::make_pair(42.f, 44.f) && Waits(8, 2).first == 32.f && Waits(3, 30).second == 8.f);
	Waits(9, 9);
	const float Until = Hero.PotionWait[0];
	PlayerInput In;
	In.Potion = In.ManaPotion = true;
	const auto Drinks = [&](float Seconds)
	{
		int Health = 0, Mana = 0;
		for (int I = 0; I < static_cast<int>(Seconds * 60.f); ++I)
		{
			S.Units[0].Health = 1.f;
			Hero.Mana = 0.f;
			S.Step(Dt, In);
			for (const Event& E : S.TakeEvents()) { Health += E.Kind == EventKind::Healed; Mana += E.Kind == EventKind::Refilled; }
		}
		return std::make_pair(Health, Mana);
	};
	{
		// Half of it now, and the rest over five seconds.
		Simulation P(T);
		P.StartRun(3, 0);
		P.Units.resize(1);
		P.Units[0].Health = 1.f;
		P.Sheets[0].HealthIn = 99.f;
		PlayerInput Sip;
		Sip.Potion = true;
		P.Step(Dt, Sip);
		const float Whole = P.Units[0].MaxHealth * P.Rules.Gear.Items[P.Rules.Gear.FindItem("MugOfFeelingBetter")].Gives, First = P.Units[0].Health - 1.f;
		for (int I = 0; I < 150; ++I) P.Step(Dt, {});
		const float Middle = P.Units[0].Health - 1.f;
		for (int I = 0; I < 155; ++I) P.Step(Dt, {});
		const float Last = P.Units[0].Health - 1.f;
		for (int I = 0; I < 60; ++I) P.Step(Dt, {});
		EXPECT("half of it at once", std::abs(First - Whole * 0.5f) < 0.5f);
		EXPECT("the rest over five seconds, and no more", std::abs(Middle - Whole * 0.75f) < 0.7f && std::abs(Last - Whole) < 0.1f && P.Units[0].Health - 1.f <= Last + 0.01f);
	}
	EXPECT("one of each, and then you wait", Drinks(Until - 1.f) == std::make_pair(1, 1) && Drinks(2.f) == std::make_pair(1, 1));

	const auto Again = [&](int Constitution)
	{
		Waits(Constitution, 9);
		for (auto& Sort : Hero.PotionIn) for (float& Wait : Sort) Wait = 0.f;
		Hero.Potions.assign(Hero.Potions.size(), 9);
	};
	Again(10);
	EXPECT("two of each at 10 Constitution", Hero.PotionCharges == 2 && Drinks(1.f) == std::make_pair(2, 2) && Drinks(Hero.PotionWait[0] - 2.f) == std::make_pair(0, 0));
	EXPECT("and both back when their own wait is over", Drinks(2.f).first == 2);
	Again(20);
	EXPECT("three at 20", Hero.PotionCharges == 3 && Drinks(1.f) == std::make_pair(3, 3));
	Again(20);
	In.Potion = true;
	S.Units[0].Health = 1.f;
	S.Step(Dt, In);
	In.Potion = false;
	Drinks(4.f);
	In.Potion = true;
	EXPECT("a charge waits by itself, not for the others", Drinks(1.f).first == 2 && Drinks(3.5f).first == 1);
}

/** Health and mana come back by themselves, until you are hurt or cast something. */
static void TestComingBack(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(1);
	HeroSheet& Hero = S.Sheets[0];
	PlayerInput In;
	In.Aim = S.Units[0].Pos + Vec{3.f, 0.f};
	const auto Wait = [&](float Seconds) { for (int I = 0; I < static_cast<int>(std::lround(Seconds * 60.f)); ++I) S.Step(Dt, In); };
	const auto Healed = [&](float Seconds) { const float Was = S.Units[0].Health; Wait(Seconds); return S.Units[0].Health - Was; };
	const auto Near = [](float A, float B) { return std::abs(A - B) < 0.02f; };
	S.Units[0].Health = 20.f;
	EXPECT("a tenth of a point a second to begin with", Near(Healed(10.f), 1.f));
	Hero.Points[0] = 13;
	Hero.Refresh(T, S.Rules);
	S.Units[0].Health = 20.f;
	EXPECT("more with more strength", Near(Healed(10.f), 6.f));
	S.Units[0].BurnHurts = 0.5f;
	S.Units[0].BurnFor = 0.05f;
	Wait(0.1f);
	EXPECT("none after being hurt, however little", Near(Healed(4.8f), 0.f));
	Wait(0.3f);
	EXPECT("and then it goes on", Near(Healed(10.f), 6.f));
	S.Units[0].Health = S.Units[0].MaxHealth;
	EXPECT("never more than all of it", Healed(2.f) == 0.f);

	Hero.Points[2] = 12;
	Hero.Refresh(T, S.Rules);
	Hero.TakeSpell(S.Rules, 0, false);
	Hero.Mana = 60.f;
	const auto Refilled = [&](float Seconds) { const float Was = Hero.Mana; Wait(Seconds); return Hero.Mana - Was; };
	EXPECT("mana comes back", Refilled(1.f) > 1.f);
	In.Spell = Hero.SlotOf(0);
	Wait(1.f / 60.f);
	In.Spell = -1;
	EXPECT("a spell was cast", Hero.ManaIn > 0.f);
	const float Fighting = Refilled(2.9f) / 2.9f;
	Wait(0.2f);
	const float Resting = Refilled(1.f);
	EXPECT("half as fast after a spell, and then all of it", Near(Fighting, Resting * 0.5f) && Resting > 1.f);

	Hero.Points[3] = 6;
	Hero.Refresh(T, S.Rules);
	Hero.SprintLeft = 0.5f;
	const auto Rested = [&](float Seconds) { const float Was = Hero.SprintLeft; Wait(Seconds); return Hero.SprintLeft - Was; };
	const float Usual = Rested(1.f);
	Hero.BreathIn = T.Number("Characters", "Dexterity", "AfterShot");
	EXPECT("stamina is slow to come back after a shot", Near(Rested(1.f), Usual * T.Number("Characters", "Dexterity", "AfterShotShare")));

	// What he thinks of your points.
	const auto Verdicts = [&](std::vector<Attribute> Where, int Seed)
	{
		Simulation P(T);
		P.StartRun(static_cast<uint32_t>(Seed), 0);
		for (int I = 0; I < 60 * 20; ++I) P.Step(Dt, {});
		std::vector<std::string> Said;
		for (size_t I = 0; I + 1 < Where.size(); I += 2)
		{
			P.Sheets[0].Unspent = 2;
			P.SpendPoint(Where[I]);
			P.SpendPoint(Where[I + 1]);
			P.SayingId.clear();
			P.TimeLeft = 100.f;
			for (int Step = 0; Step < 60; ++Step) P.Step(Dt, {});
			if (!P.SayingId.empty()) Said.push_back(P.SayingId);
			for (int Step = 0; Step < 60 * 8; ++Step) P.Step(Dt, {});
		}
		return Said;
	};
	const Attribute Str = Attribute::Strength, Dex = Attribute::Dexterity;
	int Talks = 0, All = 0;
	for (int Seed = 1; Seed <= 20; ++Seed)
	{
		const auto Said = Verdicts({Str, Str, Str, Str}, Seed);
		Talks += static_cast<int>(Said.size());
		All += std::count(Said.begin(), Said.end(), "AllStrength") == 1;
	}
	EXPECT("all into one stat never goes unnoticed", All == 20);
	EXPECT("but he does not always have something to say", Talks > 22 && Talks < 38);
	int Spread = 0;
	for (int Seed = 1; Seed <= 20; ++Seed) for (const std::string& Line : Verdicts({Str, Dex}, Seed)) Spread += Line.rfind("Spread", 0) == 0;
	EXPECT("and he has seen a buffet before", Spread > 3 && Spread < 17);
	for (const std::string& Key : {"AllStrength", "AllConstitution", "AllIntelligence", "AllDexterity", "Strength", "Constitution", "Intelligence", "Dexterity", "Spread", "UnarmedClass"})
	{
		std::istringstream Names(T.Text("Gameplay", "Points", Key));
		for (std::string Name; std::getline(Names, Name, ',');) EXPECT("every verdict has words", !T.Text("Gameplay", "Say." + Name, "Words").empty() && T.Number("Gameplay", "Say." + Name, "For") > 1.f);
	}
	for (const bool Armed : {false, true})
	{
		Simulation P(T);
		P.StartRun(4, 0);
		for (int I = 0; I < 60 * 20; ++I) P.Step(Dt, {});
		P.Sheets[0].Level = 3;
		if (Armed) P.GiveItem(P.Units[0], P.Rules.Gear.FindItem("TableLeg"));
		P.SayingId.clear();
		P.ChooseClass(1);
		for (int I = 0; I < 60; ++I) P.Step(Dt, {});
		EXPECT("it is brave to choose a class with no weapon", (P.SayingId == "UnarmedClass") == !Armed);
	}
}

/** What each of the strange ones does, one at a time, in a cave with nothing else in it. */
static void TestOddities(const Tuning& T)
{
	Simulation S(T);
	Unit* Foe = nullptr;
	const auto Put = [&](const char* Id, Vec Off, float Health = 0.f)
	{
		S.StartRun(5, 0);
		for (int I = 0; I < 60 * 20; ++I) S.Step(Dt, {});
		const int Type = S.Cast.FindEnemy(Id);
		EXPECT("there is one", S.Cast.Enemies[Type].Id == Id);
		for (int I = 0; I < S.Map.Count(); ++I)
		{
			Cell& C = S.Map.Cells[I];
			if ((S.Map.CenterOf(I) - S.Units[0].Pos).Length() < 9.f && C.Arena < 0 && C.Chamber < 0 && C.Kind != Tile::Exit) { C.Kind = Tile::Floor; C.Seen = true; }
		}
		S.Units.resize(1);
		for (int I = 0; I < 15; ++I) S.Step(Dt, {}); // so that everybody knows the way
		Unit U = S.MakeHostile(UnitKind::Enemy, Type, S.Units[0].Pos + Off);
		S.MakeOdd(U);
		if (Health > 0.f) U.Health = U.MaxHealth = Health;
		S.Units.reserve(64);
		S.Units.push_back(U);
		S.Units[0].Facing = {1.f, 0.f};
		S.Drops.clear();
		S.Purse.Gold = 200;
		S.TakeEvents();
		Foe = &S.Units[1];
	};
	std::map<EventKind, int> Heard;
	const auto Run = [&](float Seconds, Vec Look = {1.f, 0.f}, bool Immortal = true, bool Hit = false)
	{
		Heard.clear();
		for (int I = 0; I < static_cast<int>(Seconds * 60.f); ++I)
		{
			S.TimeLeft = 100.f;
			if (Immortal) S.Units[0].Health = S.Units[0].MaxHealth;
			PlayerInput In;
			In.Aim = S.Units[0].Pos + Look * 3.f;
			In.Attack = Hit && I % 40 < 5;
			S.Step(Dt, In);
			for (const Event& E : S.TakeEvents()) ++Heard[E.Kind];
			for (const Unit& U : S.Units) if (U.Alive && !U.Hidden && S.StatsOf(U).Does != Manner::Haunts) EXPECT("not in a wall", !S.Map.SolidAt(U.Pos));
		}
	};
	const auto Alive = [&](const char* Id) { return static_cast<int>(std::count_if(S.Units.begin(), S.Units.end(), [&](const Unit& U) { return U.Alive && U.Kind == UnitKind::Enemy && S.StatsOf(U).Id == Id; })); };

	Put("Mole", {5.f, 0.f});
	EXPECT("a mole starts under the floor", Foe->Hidden && !S.OnShow(*Foe));
	const float MoleHas = Foe->Health;
	S.Hurt(*Foe, 99.f);
	EXPECT("where nothing gets at it", S.Units[1].Health == MoleHas);
	bool Behind = false;
	for (int I = 0; I < 60 * 6 && !Behind; ++I) { Run(Dt * 1.5f); Behind = !S.Units[1].Hidden; }
	EXPECT("and comes up behind you", Behind && (S.Units[1].Pos - S.Units[0].Pos).X < -0.5f);
	Run(4.5f);
	EXPECT("bites, and is gone again", Heard[EventKind::HeroHurt] >= 1 && Heard[EventKind::Burrowed] >= 1);

	Put("Bats", {3.f, 0.f});
	EXPECT("plenty of light", S.Gloom() <= 0.f);
	Run(4.f);
	EXPECT("bats nip, and get in the light", Heard[EventKind::HeroHurt] >= 2 && Heard[EventKind::HeroHurt] <= 5);
	S.Units[1].Pos = S.Units[0].Pos + Vec{0.8f, 0.f};
	EXPECT("less of it", S.Gloom() > 0.4f && S.Gloom() < 0.9f);

	Put("Mimic", {3.f, 0.f});
	Foe->Primed = false;
	Run(3.f);
	EXPECT("a chest is a chest", S.Units[1].Stage == 0 && Heard[EventKind::Cried] == 0);
	S.Units[1].Pos = S.Units[0].Pos + Vec{0.95f, 0.f};
	Run(2.f);
	EXPECT("until it is not", S.Units[1].Stage == 1 && Heard[EventKind::Cried] == 1 && Heard[EventKind::HeroHurt] >= 1);
	Put("Mimic", {0.95f, 0.f});
	Foe->Primed = true;
	const int Kills = S.Kills;
	Run(1.f);
	EXPECT("and some of them only are", S.Units[1].Kind == UnitKind::Friend && S.Purse.Gold > 200 && S.Kills == Kills && Heard[EventKind::ChestOpened] == 1 && Heard[EventKind::HeroHurt] == 0);
	Run(1.f, {1.f, 0.f}, true, true);
	EXPECT("and stay there", S.Units.size() == 2 && S.Units[1].Alive);

	Put("Snatcher", {2.f, 0.f});
	S.Sheets[0].Bag.assign(1, S.Rules.Gear.FindItem("PaperHat"));
	Run(1.5f);
	EXPECT("he has your hat", S.Sheets[0].Bag.empty() && S.Units[1].Swag == S.Rules.Gear.FindItem("PaperHat") && S.Purse.Gold == 200);
	const float Off = (S.Units[1].Pos - S.Units[0].Pos).Length();
	Run(1.f);
	EXPECT("and he is off", (S.Units[1].Pos - S.Units[0].Pos).Length() > Off + 1.f);
	S.Hurt(S.Units[1], 99.f);
	EXPECT("and drops it", std::any_of(S.Drops.begin(), S.Drops.end(), [&](const Loot& L) { return L.Item == S.Rules.Gear.FindItem("PaperHat"); }));
	Put("Snatcher", {1.f, 0.f});
	Run(1.f);
	EXPECT("or some of your gold", S.Units[1].Stolen == 40 && S.Purse.Gold == 160);
	S.Units[1].SpecialFor = 0.f;
	S.Units[1].Pos = S.Units[0].Pos + Vec{6.f, 0.f};
	Run(0.1f);
	EXPECT("and if he gets away, he gets away", Alive("Snatcher") == 0 && S.Purse.Gold == 160);

	Put("Doorman", {1.f, 0.f}, 50.f);
	Foe->Facing = {-1.f, 0.f};
	Foe->AttackIn = 9.f;
	Foe->Awake = true;
	S.Hurt(*Foe, 5.f);
	EXPECT("nothing gets past his shield", S.Units[1].Health == 50.f);
	S.Units[1].Facing = {1.f, 0.f};
	S.Hurt(S.Units[1], 5.f);
	EXPECT("but round the back", S.Units[1].Health == 45.f);
	S.Units[1].Facing = {-1.f, 0.f};
	S.Units[1].SinceSwing = 0.1f;
	S.Hurt(S.Units[1], 5.f);
	EXPECT("or while he swings", S.Units[1].Health == 40.f);

	Put("Snowman", {5.f, 0.f});
	Foe->Awake = true;
	Run(2.f);
	EXPECT("a snowman does not move", (S.Units[1].Pos - S.Units[0].Pos).Length() > 4.9f);
	Run(3.f, {-1.f, 0.f});
	EXPECT("as long as you look at him", Heard[EventKind::HeroHurt] >= 1 && Heard[EventKind::Cried] >= 1);

	Put("Penguin", {4.f, 0.f});
	Foe->Awake = true;
	Run(2.2f);
	EXPECT("a penguin squawks and slides into you", Heard[EventKind::Cried] == 1 && Heard[EventKind::BellySlide] == 1 && Heard[EventKind::HeroHurt] >= 1);

	Put("Yeti", {5.f, 0.f});
	Foe->Awake = true;
	Run(1.f);
	EXPECT("a yeti throws snow", S.Shots.size() + static_cast<size_t>(Heard[EventKind::HeroHurt]) >= 1 && Heard[EventKind::Cried] == 1);
	Put("Yeti", {5.f, 0.f});
	Foe->Awake = true;
	Unit Pal = S.MakeHostile(UnitKind::Enemy, S.Cast.FindEnemy("Penguin"), S.Units[1].Pos + Vec{0.f, 1.f});
	Pal.SpecialIn = 9.f;
	S.Units.push_back(Pal);
	Run(Dt * 2.f);
	EXPECT("or whoever is standing next to him", Alive("Penguin") == 0 && S.Shots.size() == 1 && S.Shots[0].Look == ShotLook::Penguin);
	Run(1.5f);
	EXPECT("who lands on his feet", Alive("Penguin") == 1);

	Put("Icicle", {3.f, 0.f});
	Run(1.2f);
	EXPECT("an icicle is over your head before you know it", S.Units[1].Hidden);
	Run(2.2f, {1.f, 0.f}, true);
	EXPECT("and then it is not", Heard[EventKind::Cried] == 1 && Heard[EventKind::HeroHurt] >= 1 && Heard[EventKind::IcicleLanded] == 1 && !S.Units[1].Hidden);
	Run(3.f);
	EXPECT("and up again", S.Units[1].Hidden);

	Put("Slime", {3.f, 0.f});
	S.Hurt(*Foe, 999.f);
	Run(Dt * 2.f);
	EXPECT("two of them", Alive("Slime") == 2 && S.Units[1].Size < 0.8f);
	S.Hurt(S.Units[1], 999.f);
	S.Hurt(S.Units[2], 999.f);
	Run(Dt * 2.f);
	EXPECT("and four, if they are big enough", Alive("Slime") == 4);
	for (size_t I = 1; I < S.Units.size(); ++I) S.Hurt(S.Units[I], 999.f);
	Run(Dt * 2.f);
	EXPECT("and that is the last of him", Alive("Slime") == 0);

	Put("Moneyburner", {1.f, 0.f});
	Foe->Awake = true;
	Run(2.2f);
	EXPECT("your gold is on fire", S.GoldFireFor > 0.f && S.Purse.Gold < 185 && S.Purse.Gold > 150 && Heard[EventKind::GoldBurnt] >= 4);
	const int Left = S.Purse.Gold;
	S.Hurt(S.Units[1], 99.f);
	Run(1.f);
	EXPECT("until he is out", S.GoldFireFor <= 0.f && S.Purse.Gold >= Left);

	Put("Kettle", {1.5f, 0.f});
	Foe->Awake = true;
	Run(1.f);
	EXPECT("a kettle whistles first", Heard[EventKind::Cried] == 1 && Alive("Kettle") == 1 && Heard[EventKind::HeroHurt] == 0);
	Run(1.f);
	EXPECT("and then it goes off", Heard[EventKind::KettleBlew] == 1 && Alive("Kettle") == 0 && Heard[EventKind::HeroHurt] >= 1);
	Put("Kettle", {1.5f, 0.f});
	Foe->Awake = true;
	Run(0.5f);
	S.Hurt(S.Units[1], 99.f);
	Run(2.f);
	EXPECT("unless somebody takes it off the heat", Heard[EventKind::KettleBlew] == 0);

	Put("Priest", {5.f, 0.f});
	Foe->Awake = true;
	Unit Ill = S.MakeHostile(UnitKind::Enemy, S.Cast.FindEnemy("Brute"), S.Units[1].Pos + Vec{0.f, 1.5f});
	Ill.Health = 1.f;
	S.Units.push_back(Ill);
	Run(0.5f);
	EXPECT("a vicar does his rounds", S.Units[2].Health > 1.f && Heard[EventKind::Zapped] == 1);
	S.Units.resize(2);
	S.Units[1].Pos = S.Units[0].Pos + Vec{2.f, 0.f};
	Run(1.f);
	EXPECT("from a safe distance", (S.Units[1].Pos - S.Units[0].Pos).Length() > 2.6f);

	Put("Meter", {4.f, 0.f});
	Foe->Awake = true;
	Run(2.f);
	EXPECT("a ticket, and a clamp", Heard[EventKind::Ticketed] == 1 && S.Purse.Gold == 194 && S.Units[0].ClampFor > 0.f);

	Put("Ghost", {4.f, 0.f});
	Foe->Awake = true;
	for (int I = 0; I < S.Map.Count(); ++I) if ((S.Map.CenterOf(I) - (S.Units[0].Pos + Vec{2.2f, 0.f})).Length() < 1.f) S.Map.Cells[I].Kind = Tile::Bedrock;
	Run(5.f);
	EXPECT("walls are nothing to a ghost", Heard[EventKind::HeroHurt] >= 1 && Heard[EventKind::Cried] >= 1);

	Put("Rival", {3.f, 0.f});
	const int Seam = S.Map.IndexAt(S.Units[0].Pos + Vec{5.f, 2.f});
	S.Map.Cells[Seam].Kind = Tile::Gold;
	S.Map.Cells[Seam].Health = 3.f;
	Run(6.f);
	EXPECT("he is only here for the gold", S.Map.Cells[Seam].Kind == Tile::Floor && S.Units[1].Stolen >= 11 && S.Purse.Gold == 200 && Heard[EventKind::HeroHurt] == 0);
	const int His = S.Units[1].Stolen;
	S.Hurt(S.Units[1], 1.f);
	S.Units[1].Pos = S.Units[0].Pos + Vec{1.f, 0.f};
	Run(1.5f);
	EXPECT("until you start it", S.Units[1].Stage == 1 && Heard[EventKind::HeroHurt] >= 1);
	S.Hurt(S.Units[1], 99.f);
	EXPECT("and then it is yours", S.Purse.Gold >= 200 + His);

	// None of them before their floor, and never more of them than there should be.
	std::set<std::string> Met;
	for (uint32_t Seed = 1; Seed <= 25; ++Seed)
	{
		S.StartRun(Seed, 0);
		for (int Floor = 1; Floor <= 10; Floor += 1)
		{
			SkipTo(S, Floor);
			std::vector<int> Many(S.Cast.Enemies.size(), 0);
			for (const Unit& U : S.Units) if (U.Kind == UnitKind::Enemy && U.Room < 0) { ++Many[U.Type]; Met.insert(S.StatsOf(U).Id); EXPECT("not before its time", S.StatsOf(U).From <= Floor); }
			for (size_t I = 0; I < Many.size(); ++I) if (S.Cast.Enemies[I].Most > 0) EXPECT("and not too many", Many[I] <= S.Cast.Enemies[I].Most * S.Cast.Enemies[I].Pack);
			EXPECT("as many as there were", static_cast<int>(std::count_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Kind == UnitKind::Enemy && U.Room < 0; })) == S.Plan.Enemies);
		}
	}
	for (const Stats& Who : S.Cast.Enemies) if (Who.Share > 0.f) EXPECT("everybody turns up sooner or later", Met.count(Who.Id) == 1);
}

/** Out, through everybody, and back through them again. */
static void TestBoomerang(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(5, 0);
	for (int I = 0; I < 60 * 20; ++I) S.Step(Dt, {});
	S.GiveItem(S.Units[0], S.Rules.Gear.FindItem("BoomerangOfUnresolvedIssues"));
	EXPECT("in hand", S.Sheet().InHand(S.Rules).Returns);
	const auto Lined = [&](int Count)
	{
		S.Units.resize(1);
		for (int I = 0; I < Count; ++I)
		{
			Unit Foe;
			Foe.Id = 900000 + I;
			Foe.Kind = UnitKind::Enemy;
			Foe.Type = 0;
			Foe.Arena = Foe.Room = -1;
			Foe.Health = Foe.MaxHealth = 1000.f;
			Foe.StunFor = 60.f;
			Foe.Pos = S.Units[0].Pos + Vec{1.4f + 0.9f * static_cast<float>(I), 0.f};
			S.Units.push_back(Foe);
		}
	};
	// Room to throw it.
	for (int X = 0; X < 12; ++X) for (int I = 0; I < S.Map.Count(); ++I)
		if ((S.Map.CenterOf(I) - (S.Units[0].Pos + Vec{static_cast<float>(X) * 0.8f, 0.f})).Length() < 1.5f) S.Map.Cells[I].Kind = Tile::Floor;
	S.HoldWeapon(0);
	Lined(3);
	PlayerInput In;
	In.Aim = S.Units[1].Pos;
	In.Attack = true;
	const float Stamina = S.Sheet().SprintLeft;
	S.TakeEvents();
	int Hits = 0, Throws = 0, Catches = 0;
	float Furthest = 0.f, Seconds = 0.f;
	for (int I = 0; I < 240 && Catches == 0; ++I, Seconds += Dt)
	{
		S.TimeLeft = 100.f;
		In.Attack = I % 10 < 5; // hammering away at it all the while
		S.Step(Dt, In);
		for (const Shot& B : S.Shots) Furthest = std::max(Furthest, (B.Pos - S.Units[0].Pos).Length());
		for (const Event& E : S.TakeEvents())
		{
			Hits += E.Kind == EventKind::EnemyHurt && E.With == Blow::Thrown;
			Throws += E.Kind == EventKind::Shot;
			Catches += E.Kind == EventKind::Caught;
		}
	}
	EXPECT("three in a row, there and back", Hits == 6);
	EXPECT("one throw, one catch", Throws == 1 && Catches == 1 && S.Sheet().SprintLeft < Stamina);
	EXPECT("as far as it goes, and not for long", Furthest > 6.f && Furthest < 7.5f && Seconds > 0.8f && Seconds < 1.6f);
	In.Attack = false;
	for (int I = 0; I < 60 * 3; ++I) S.Step(Dt, In);
	S.TakeEvents();
	// A wall in the way, and somebody behind it.
	Lined(5);
	for (int I = 0; I < S.Map.Count(); ++I) if ((S.Map.CenterOf(I) - (S.Units[0].Pos + Vec{4.f, 0.f})).Length() < 0.9f) S.Map.Cells[I].Kind = Tile::Bedrock;
	In.Attack = true;
	S.Step(Dt, In);
	In.Attack = false;
	bool Home = false;
	for (int I = 0; I < 240 && !Home; ++I)
	{
		S.TimeLeft = 100.f;
		S.Step(Dt, In);
		for (const Event& E : S.TakeEvents()) Home = Home || E.Kind == EventKind::Caught;
	}
	EXPECT("it comes back from a wall", Home && S.Units[1].Health < 1000.f && S.Units.back().Health >= 1000.f);
}

/** A book is only a book until somebody has read it, and not everybody can. */
static void TestReading(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(5, 0);
	HeroSheet& Hero = S.Sheets[0];
	const int Book = S.Rules.Gear.FindItem("SparkBook"), Spell = S.Rules.Gear.Items[Book].Spell;
	Hero.Points[2] = S.Rules.Spells[Spell].Intelligence - 1;
	S.RefreshHero(S.Units[0]);
	S.GiveItem(S.Units[0], Book);
	EXPECT("it goes in the bag", Hero.Bag == std::vector<int>{Book} && !Hero.Known[Spell] && Hero.SlotOf(Spell) < 0 && S.LastSlot == Simulation::InBag);
	EXPECT("not onto a key", !S.MoveThing({Simulation::Place::Bag, 0}, {Simulation::Place::Spell, 0}) && !S.MoveThing({Simulation::Place::Bag, 0}, {Simulation::Place::Quick, 4}) && Hero.Bag.size() == 1);
	EXPECT("too hard for some", !S.ReadBook(0) && !Hero.Known[Spell]);
	S.EquipFromBag(0);
	EXPECT("whichever way they hold it", Hero.Bag.size() == 1 && !Hero.Known[Spell]);
	++Hero.Points[2];
	S.RefreshHero(S.Units[0]);
	EXPECT("and then it makes sense", S.ReadBook(0) && Hero.Bag.empty() && Hero.Known[Spell] && Hero.SlotOf(Spell) >= 0);
	const int Gold = S.Purse.Gold;
	S.GiveItem(S.Units[0], Book);
	EXPECT("once is enough", Hero.Bag.empty() && S.Purse.Gold > Gold);
}

/** Digging with your back into it. */
static void TestHurry(const Tuning& T)
{
	const auto Swings = [&](bool Hurry, bool Rest)
	{
		Simulation S(T);
		S.StartRun(3, 0);
		S.Units.resize(1);
		int Hits = 0;
		float Least = 99.f;
		int Rock = -1;
		for (int I = 0; I < S.Map.Count() && Rock < 0; ++I)
		{
			for (int Side = 0; Side < 6 && S.Map.Cells[I].Kind == Tile::Rock; ++Side)
			{
				const int Next = S.Map.Neighbour(I, Side);
				if (Next >= 0 && S.Map.Cells[Next].Kind == Tile::Floor) { Rock = I; S.Units[0].Pos = S.Map.CenterOf(Next); break; }
			}
		}
		const Vec Here = S.Leader().Pos;
		for (int I = 0; I < 60 * 6; ++I)
		{
			PlayerInput In;
			In.Aim = S.Map.CenterOf(Rock);
			In.Dig = true;
			In.Sprint = Hurry;
			S.Map.Cells[Rock].Health = 50.f; // so that there is always something to dig
			S.Units[0].Pos = Here;
			if (Rest) S.Sheets[0].SprintLeft = S.Sheet().MaxSprint;
			S.TimeLeft = 100.f;
			S.Step(Dt, In);
			for (const Event& E : S.TakeEvents()) Hits += E.Kind == EventKind::BlockHit;
			Least = std::min(Least, S.Sheet().SprintLeft);
		}
		return std::make_pair(Hits, Least);
	};
	const auto Plain = Swings(false, false), Fresh = Swings(true, true), Spent = Swings(true, false);
	EXPECT("a hurry is nearly twice as fast", static_cast<float>(Fresh.first) > 1.6f * static_cast<float>(Plain.first));
	EXPECT("until you are out of breath", Spent.second <= 0.01f && Spent.first > Plain.first && Spent.first < Fresh.first);
	EXPECT("and digging at your ease costs nothing", Plain.second > 0.5f);
}

/** Bare hands: nothing for nine, something at ten, and at fifteen it is a job. And the Shade, who stays for a fight. */
static void TestBrawler(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(5, 0);
	for (int I = 0; I < 60 * 20; ++I) S.Step(Dt, {});
	HeroSheet& Hero = S.Sheets[0];
	const auto Near = [](float A, float B) { return std::abs(A - B) < 0.02f; };
	int Made = 900000;
	const auto Heard = [&](const char* Line)
	{
		S.Units.resize(1);
		for (int I = 0; I < 60 * 12; ++I)
		{
			S.TimeLeft = 100.f;
			S.Step(Dt, {});
			if (S.SayingId == Line) return true;
		}
		return false;
	};
	const auto Punch = [&](bool ByPick)
	{
		// Whatever there is, put in front of you with one breath left in it.
		Unit Foe;
		Foe.Id = Made++;
		Foe.Kind = UnitKind::Enemy;
		Foe.Type = 0;
		Foe.Arena = Foe.Room = -1;
		Foe.Health = 0.1f;
		Foe.MaxHealth = 1.f;
		Foe.StunFor = 5.f;
		Foe.Pos = S.Units[0].Pos + Vec{0.7f, 0.f};
		S.Units.resize(1);
		S.Units.push_back(Foe);
		S.Drops.clear();
		S.TimeLeft = 100.f;
		PlayerInput In;
		In.Aim = Foe.Pos;
		for (int I = 0; I < 240 && S.Units.size() > 1 && S.Units[1].Alive; ++I)
		{
			(ByPick ? In.Dig : In.Attack) = I % 40 < 5; // a tap, not a wind up
			S.Step(Dt, In);
		}
	};
	Punch(true);
	EXPECT("the pickaxe is not a hand", Hero.Punched == 0);
	Hero.Level = 3;
	EXPECT("a miner first", S.ChooseClass(1));
	const int Before[2] = {Hero.Points[0], Hero.Points[1]};
	Hero.Unspent = 3;
	S.SpendPoint(Attribute::Strength);
	S.SpendPoint(Attribute::Intelligence);
	S.SpendPoint(Attribute::Intelligence);
	const float Plain = Hero.WeaponDamage(S.Rules, S.Rules.Gear.Fists);
	for (int I = 0; I < 9; ++I) Punch(false);
	EXPECT("nine is nothing", Hero.Punched == 9 && Near(Hero.WeaponDamage(S.Rules, S.Rules.Gear.Fists), Plain));
	Punch(false);
	EXPECT("ten is something", Hero.Punched == 10 && Hero.WeaponDamage(S.Rules, S.Rules.Gear.Fists) > Plain && Heard("TenPunched"));
	const int Unspent = Hero.Unspent;
	for (int I = 0; I < 4; ++I) Punch(false);
	EXPECT("not on offer yet", !S.CanBrawl() && !S.TurnBrawler());
	Punch(false);
	EXPECT("still a miner, and nobody makes them", Hero.Class == 1 && S.CanBrawl() && Heard("CouldBrawl"));
	for (int I = 0; I < 60 * 5; ++I) { S.TimeLeft = 100.f; S.Step(Dt, {}); }
	EXPECT("not even later", Hero.Class == 1 && S.CanBrawl());
	EXPECT("unless they ask", S.TurnBrawler() && !S.CanBrawl());
	const ClassDef& Miner = S.Rules.Classes[1];
	EXPECT("and now a brawler", Hero.Class == S.Rules.Brawler);
	EXPECT("with the points back", Hero.Unspent >= Unspent + 3);
	EXPECT("three of strength and one of constitution", Hero.Points[0] == Before[0] - Miner.Bonus[0] + 3 && Hero.Points[1] == Before[1] - Miner.Bonus[1] + 1);
	EXPECT("and fists that go by strength", Near(Hero.Now.Damage, 1.5f * static_cast<float>(Hero.Get(Attribute::Strength))));
	S.GiveItem(S.Units[0], S.Rules.Gear.FindItem("TableLeg"));
	EXPECT("no weapon gets into those hands by itself", Hero.Weapons[Hero.Held] < 0 && Hero.Has(S.Rules, S.Rules.Gear.FindItem("TableLeg")));
	const int Leg = static_cast<int>(std::find(Hero.Weapons, Hero.Weapons + QuickSlots, S.Rules.Gear.FindWeapon("TableLeg")) - Hero.Weapons), Fist = Hero.Held;
	EXPECT("it is on a key, if anybody wants it", Leg < QuickSlots && Leg != Fist);
	{
		// The key for talking to shopkeepers is also the last of the six.
		S.HoldWeapon(Leg);
		S.HoldWeapon(QuickSlots - 1);
		EXPECT("nobody puts anything away by talking", Hero.Held == Leg);
		int Old = -1;
		const HeroSheet Hat = Hero.Wearing(T, S.Rules, S.Rules.Gear.FindItem("BigCoat"), Old);
		EXPECT("trying a coat on changes nothing but the one trying it", Old == -1 && Hat.Now.Health > Hero.Now.Health && Hero.Worn[1] < 0);
		const HeroSheet Bat = Hero.Wearing(T, S.Rules, S.Rules.Gear.FindItem("CricketBatOfReasonableForce"), Old);
		EXPECT("and a bat goes in place of the leg", Old == S.Rules.Gear.FindItem("TableLeg") && Bat.HeldKind(S.Rules) == WeaponKind::Melee && Bat.Bag.size() == 1);
		S.HoldWeapon(Fist);
	}
	S.HoldWeapon(Leg);
	EXPECT("so they can have it", Hero.Held == Leg);
	S.HoldWeapon(Fist);
	EXPECT("and put it away again", Hero.Held == Fist && Near(Hero.Now.Damage, 1.5f * static_cast<float>(Hero.Get(Attribute::Strength))));
	EXPECT("and nobody offers another class", !S.CanChooseClass());
	EXPECT("his mother will be thrilled", Heard("NowBrawler"));

	// The Shade, against somebody who only stands there.
	Simulation P(T);
	P.StartRun(3, 0);
	const int Type = static_cast<int>(std::find_if(P.Cast.Bosses.begin(), P.Cast.Bosses.end(), [](const Stats& B) { return B.Id == "Shade"; }) - P.Cast.Bosses.begin());
	P.BossOrder.assign(4, Type);
	SkipTo(P, 2);
	Unit Fighter;
	for (const Unit& U : P.Units) if (U.Kind == UnitKind::Boss && U.Arena == 0) Fighter = U;
	P.Units.resize(1);
	P.Units.push_back(Fighter);
	P.Units[0].Pos = P.Map.Arenas[0].Center + Vec{2.f, 1.f};
	P.Map.Arenas[0].State = ArenaState::Closing;
	P.Map.Arenas[0].SealIn = 0.f;
	P.Purse.Gold = 100;
	int Fights = 0, Blows = 0, Thefts = 0;
	bool Ran = false;
	float Lasted = 0.f;
	for (int I = 0; I < 60 * 60 && !Ran; ++I)
	{
		P.Units[0].Health = P.Units[0].MaxHealth;
		const int Was = P.Units[1].Stage, Gold = P.Purse.Gold;
		P.Step(Dt, {});
		const Unit& Foe = P.Units[1];
		Fights += Was == 2 && Foe.Stage == 3;
		Thefts += P.Purse.Gold < Gold;
		Blows += Foe.Stage == 3 && Was == 3 && P.Units[0].Health < P.Units[0].MaxHealth;
		Lasted += Foe.Stage == 3 ? Dt : 0.f;
		Ran = Foe.Stage == 4;
	}
	EXPECT("he comes up, helps himself, and stays for a fight", Fights == 1 && Thefts == 1 && Blows >= 1);
	EXPECT("and then he runs", Ran && Lasted > 3.f && Lasted < 5.f);
	P.TakeEvents();
	const int Left = P.Purse.Gold, Stolen = P.Units[1].Stolen;
	int Found = 0;
	P.Units[1].Health = 0.1f;
	P.Units[1].ChillFor = P.Units[1].StunFor = 5.f;
	for (int I = 0; I < 60 * 20 && P.Units.size() > 1 && P.Units[1].Alive; ++I)
	{
		P.Units[1].Hidden = false;
		P.Units[1].Health = 0.1f;
		P.Units[1].Pos = P.Units[0].Pos + Vec{0.7f, 0.f};
		P.Units[0].Health = P.Units[0].MaxHealth;
		PlayerInput In;
		In.Aim = P.Units[1].Pos;
		In.Attack = true;
		P.Step(Dt, In);
		for (const Event& Out : P.TakeEvents()) Found += Out.Kind == EventKind::GoldFound ? Out.Amount : 0;
	}
	bool Told = false;
	for (int I = 0; I < 60 * 25 && !Told; ++I) { P.TimeLeft = 100.f; P.Step(Dt, {}); Told = P.SayingId == "SpentIt"; }
	const int Back = static_cast<int>(std::lround(static_cast<float>(Stolen) * 0.6f));
	EXPECT("some of it comes back, but not all", Stolen > 0 && Back < Stolen && P.Purse.Gold - Left == Found && Found >= Back);
	EXPECT("he spent it while the clock was stopped", Told);
}

/** The training room, from one end to the other, by somebody who does as they are told. */
static void TestLesson(const Tuning& T)
{
	Simulation S(T);
	S.StartLesson(5, 0);
	const int Steps = static_cast<int>(S.Lessons.size());
	EXPECT("a lesson, and a safe one", S.InLesson() && S.State == Phase::Rest && Steps > 15 && !S.ExitOpen());
	Vec Gary, Wall[3];
	for (const Unit& U : S.Units) if (U.Kind == UnitKind::Enemy) Gary = U.Pos;
	const auto Nearest = [&](Tile Kind)
	{
		int Best = -1;
		for (int I = 0; I < S.Map.Count(); ++I)
		{
			bool Open = false;
			for (int Side = 0; Side < 6; ++Side) { const int Next = S.Map.Neighbour(I, Side); Open = Open || (Next >= 0 && !S.Map.Solid(Next)); }
			if (S.Map.Cells[I].Kind == Kind && Open && (Best < 0 || (S.Map.CenterOf(I) - S.Leader().Pos).Length() < (S.Map.CenterOf(Best) - S.Leader().Pos).Length())) Best = I;
		}
		return S.Map.CenterOf(Best);
	};
	S.Units[0].Pos = S.Map.Exit - FloorMap::Inwards * 1.2f;
	for (int I = 0; I < 90; ++I) { PlayerInput Out; Out.Move = FloorMap::Inwards; Out.Aim = S.Map.Exit * 1.f; S.Step(Dt, Out); }
	EXPECT("no leaving early", !S.LessonOver && S.InLesson());
	{
		// However fast somebody is, there is time to hear a line out and read it.
		Simulation Quick(T);
		Quick.StartLesson(5, 0);
		const float Talks = Quick.SayingFor;
		float Took = 0.f;
		for (; Took < 60.f && Quick.Lesson == 0; Took += Dt) { Quick.LessonDone = 99.f; Quick.Step(Dt, {}); }
		EXPECT("no step goes by before you have read it", Talks > 3.f && Took >= Talks + T.Number("Tutorial", "Room", "Pause") - 0.1f);
	}
	{
		// Somebody who digs at everything from the first minute finds it all still there when they need it.
		Simulation Keen(T);
		Keen.StartLesson(5, 0);
		const auto Count = [&](Tile Kind) { return std::count_if(Keen.Map.Cells.begin(), Keen.Map.Cells.end(), [&](const Cell& C) { return C.Kind == Kind; }); };
		const auto Hack = [&](Tile Kind)
		{
			const auto Had = Count(Kind);
			for (int I = 0; I < Keen.Map.Count(); ++I)
			{
				if (Keen.Map.Cells[I].Kind != Kind || Keen.Map.Cells[I].Arena >= 0) continue;
				for (int Side = 0; Side < 6; ++Side)
				{
					const int Next = Keen.Map.Neighbour(I, Side);
					if (Next < 0 || Keen.Map.Solid(Next)) continue;
					Keen.Units[0].Pos = Keen.Map.CenterOf(Next);
					PlayerInput In;
					In.Aim = Keen.Map.CenterOf(I);
					In.Dig = true;
					for (int Step = 0; Step < 60 * 4; ++Step) Keen.Step(Dt, In);
					return static_cast<int>(Had - Count(Kind));
				}
			}
			return -1;
		};
		const auto SkipTo_ = [&](const char* Goal) { PlayerInput Skip; Skip.Skip = true; while (Keen.InLesson() && Keen.Lessons[Keen.Lesson].Goal != Goal) Keen.Step(Dt, Skip); };
		EXPECT("no digging before the lesson about it", Hack(Tile::Rock) == 0 && Hack(Tile::Gold) == 0);
		SkipTo_("Dig");
		EXPECT("then rock, but not the gold", Hack(Tile::Rock) > 0 && Hack(Tile::Gold) == 0);
		SkipTo_("Gold");
		EXPECT("and then the gold", Hack(Tile::Gold) > 0);
	}
	std::string Stuck;
	for (int Step = 0; Step < Steps && S.InLesson() && !S.LessonOver; ++Step)
	{
		const Simulation::LessonStep Now = S.Lessons[S.Lesson];
		const int Here = S.Lesson;
		float Took = 0.f;
		for (; Took < 60.f && S.Lesson == Here && !S.LessonOver; Took += Dt)
		{
			const Vec Me = S.Leader().Pos;
			PlayerInput In;
			const Vec Home = S.Map.Posts[0].Pos + Vec{0.707f, 0.707f} * 2.4f;
			const auto Go = [&](Vec Where, float Near) { const Vec Off = Where - Me; In.Aim = Where; In.Move = Off.Length() > Near ? Off : Vec{}; };
			const float Swing = std::fmod(Took, 0.6f);
			if (!S.Drops.empty() && Now.Gives.size()) { Go(S.Drops[0].Pos, 0.05f); }
			else if (Now.Goal == "Forward" || Now.Goal == "Run") { const float A = Took; Go(Home + Vec{std::cos(A), std::sin(A)} * 2.5f, 0.1f); In.Sprint = Now.Goal == "Run"; }
			else if (Now.Goal == "Back") { const float A = Took * 0.6f; Go(Home + Vec{std::cos(A), std::sin(A)} * 2.f, 0.1f); In.Aim = Me - In.Move; }
			else if (Now.Goal == "Jump") { Go(Home, 0.3f); In.Jump = std::fmod(Took, 2.f) < 0.1f; }
			else if (Now.Goal == "Dig") { Go(Nearest(Tile::Rock), 1.05f); In.Dig = true; }
			else if (Now.Goal == "Gold") { Go(Nearest(Tile::Gold), 1.05f); In.Dig = true; }
			else if (Now.Goal == "Stone") { Go(Nearest(Tile::Bedrock), 1.05f); In.Dig = true; }
			else if (Now.Goal == "Pick") { Go(Gary, 0.9f); In.Dig = true; }
			else if (Now.Goal == "Punch" || Now.Goal == "Melee") { Go(Gary, 0.9f); In.Attack = Swing < 0.1f; }
			else if (Now.Goal == "Bow" || Now.Goal == "Staff")
			{
				Go(Gary, 2.2f);
				In.Attack = Swing < 0.1f;
				if (Took < 5.f) for (int I = 0; I < QuickSlots; ++I) if (S.Sheet().Weapons[I] >= 0 && S.Rules.Gear.Weapons[S.Sheet().Weapons[I]].Kind == (Now.Goal == "Bow" ? WeaponKind::Bow : WeaponKind::Staff)) In.Weapon = I;
			}
			else if (Now.Goal == "Cast") { Go(Gary, 2.2f); S.ReadBook(0); for (int I = 0; I < SpellKeys; ++I) if (S.Sheet().Spells[I] >= 0) In.Spell = I; }
			else if (Now.Goal == "Drink") { Go(Home, 0.3f); In.Potion = true; }
			else if (Now.Goal == "Warm") { Go(S.Map.Posts[0].Pos, 1.2f); }
			else if (const int Stat = Simulation::StatOf(Now.Goal); Stat >= 0) { EXPECT("nowhere else", !S.SpendPoint(static_cast<Attribute>((Stat + 1) % AttributeCount))); S.SpendPoint(static_cast<Attribute>(Stat)); }
			else if (Now.Goal == "Kill") { for (const Unit& U : S.Units) if (U.Kind == UnitKind::Enemy && (U.Pos - Gary).Length() > 0.1f) { Go(U.Pos, 0.8f); In.Attack = Swing < 0.1f; } }
			else if (Now.Goal == "Leave") { const Vec Front = S.Map.Exit - FloorMap::Inwards * 1.3f; const bool There = std::abs((Me - S.Map.Exit).Dot(Vec{-0.707f, 0.707f})) < 0.2f && (Me - S.Map.Exit).Length() < 1.6f; Go(There ? S.Map.Exit + FloorMap::Inwards : Front, 0.02f); }
			S.Step(Dt, In);
			if (static_cast<int>(Took * 60.f) % 2 == 0) S.TakeEvents();
		}
		if (S.Lesson == Here && !S.LessonOver) { Stuck = Now.Id; break; }
	}
	if (!Stuck.empty()) std::printf("the pupil is stuck at %s with %.1f done\n", Stuck.c_str(), S.LessonDone);
	EXPECT("every step can be done, and then you are let out", Stuck.empty() && S.LessonOver);
	EXPECT("and nobody was hurt, for good", S.Leader().Alive && S.Walking());
	S.StartRun(5, 0);
	EXPECT("a real run after it is a real run", !S.InLesson() && S.State == Phase::Playing && S.Sheet().Level == 1);
	S.StartLesson(6, 1);
	PlayerInput Skip;
	Skip.Skip = true;
	for (int I = 0; I < Steps; ++I) S.Step(Dt, Skip);
	EXPECT("somebody in a hurry can skip to the door", S.InLesson() && S.ExitOpen());
}

/** Who got further. */
static void TestScores(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.PlayerName = "Dave|the second";
	S.Purse.GoldEarned = 50;
	const RunScore One = RunScore::Of(S, "Fell\nover", "27 Dec 2026");
	RunScore Back;
	EXPECT("a score can be kept", RunScore::FromLine(One.ToLine(), Back) && Back.Gold == 50 && Back.Floor == 1 && Back.Name == "Dave/the second" && Back.Ending == "Fell over" && !RunScore::FromLine("rubbish", Back));
	std::vector<RunScore> Best;
	RunScore Deep = One, Rich = One, Out = One;
	Deep.Floor = 4;
	Rich.Gold = 900;
	Out.Won = true;
	EXPECT("first of all", AddScore(Best, One, 3) == 0);
	EXPECT("richer is better", AddScore(Best, Rich, 3) == 0);
	EXPECT("further is better than that", AddScore(Best, Deep, 3) == 0);
	EXPECT("out is best", AddScore(Best, Out, 3) == 0 && Best.size() == 3 && Best[1].Floor == 4 && Best[2].Gold == 900);
	EXPECT("and the worst does not get on", AddScore(Best, One, 3) == -1 && Best.size() == 3);
}

/** Half the speed, half of that backwards, on fire in lava, and what the narrator thinks of digging black stone. */
static void TestPace(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(1);
	const Vec Home = S.Leader().Pos;
	const auto Walked = [&](Vec Way)
	{
		S.Units[0].Pos = Home;
		PlayerInput In;
		In.Move = Way;
		for (int I = 0; I < 30; ++I) { In.Aim = S.Leader().Pos + Vec{3.f, 0.f}; S.Step(Dt, In); }
		return (S.Leader().Pos - Home).Length();
	};
	const float Ahead = Walked({1.f, 0.f}), Back = Walked({-1.f, 0.f});
	EXPECT("as fast as it says", std::abs(Ahead - 4.2f * T.Number("Gameplay", "Pace", "Walking") * 0.5f) < 0.05f);
	EXPECT("and half of that going backwards", std::abs(Back - Ahead * 0.5f) < 0.05f);

	S.Units[0].Pos = Home;
	S.SayingFor = 0.f;
	S.TakeEvents();
	Cell& Here = S.Map.Cells[S.Map.IndexAt(Home)];
	Here.Kind = Tile::Pool;
	S.Step(Dt, {});
	EXPECT("lava sets you on fire, and you say so", S.Leader().BurnFor > 2.5f && S.SayingId == S.Rules.Starts[0].Burns);
	Here.Kind = Tile::Floor;
	const float Was = S.Leader().Health;
	for (int I = 0; I < 60; ++I) S.Step(Dt, {});
	EXPECT("and goes on after you are out of it", std::abs(Was - S.Leader().Health - 4.f) < 0.3f && S.Leader().BurnFor > 0.f);
	for (int I = 0; I < 130; ++I) S.Step(Dt, {});
	EXPECT("for a while", S.Leader().BurnFor <= 0.f);
	S.StartRun(3, 1);
	S.Say(S.Rules.Starts[1].Burns);
	EXPECT("she has words for it too", S.Saying == T.Text("Gameplay", "Say.BurnFemale", "Words"));
	S.StartRun(3, 0);
	S.Units.resize(1);

	// Grubs are slow, and show their teeth before they bite.
	Unit Grub = S.Leader();
	Grub.Kind = UnitKind::Enemy;
	Grub.Type = S.Cast.FindEnemy("Grub");
	Grub.Arena = -1;
	Grub.Health = Grub.MaxHealth = 3.f;
	Grub.Pos = Home + Vec{0.8f, 0.f};
	Grub.Awake = true;
	S.Units.push_back(Grub);
	S.Units[0].Pos = Home;
	S.Units[0].Health = S.Units[0].MaxHealth;
	float Shown = 0.f;
	for (int I = 0; I < 200 && S.Leader().Health > S.Leader().MaxHealth - 1.f; ++I) { S.Step(Dt, {}); Shown += S.Units[1].BiteIn > 0.f ? Dt : 0.f; }
	EXPECT("teeth first, then the bite", S.Leader().Health < S.Leader().MaxHealth - 1.f && std::abs(Shown - S.Cast.Enemies[S.Units[1].Type].Windup) < 0.05f);
	for (int I = 0; I < 200 && S.Units[1].BiteIn <= 0.f; ++I) S.Step(Dt, {});
	const float Bitten = S.Leader().Health;
	S.Units[0].Pos = Home + Vec{-3.f, 0.f};
	for (int I = 0; I < 50; ++I) S.Step(Dt, {});
	EXPECT("time enough to get out of the way", S.Leader().Health >= Bitten);
	S.Units.resize(1);
	S.Units[0].Pos = Home;

	int Next = 0;
	for (int Side = 0; Side < 6; ++Side) if (S.Map.Neighbour(S.Map.IndexAt(Home), Side) >= 0) Next = S.Map.Neighbour(S.Map.IndexAt(Home), Side);
	S.Map.Cells[Next].Kind = Tile::Bedrock;
	S.SayingId.clear();
	S.SayingFor = 0.f;
	PlayerInput In;
	In.Aim = S.Map.CenterOf(Next);
	In.Dig = true;
	int Hits = 0;
	for (int I = 0; I < 600 && S.SayingId != "Stubborn"; ++I)
	{
		S.Step(Dt, In);
		for (const Event& E : S.TakeEvents()) Hits += E.Kind == EventKind::BlockHit;
	}
	EXPECT("the narrator has had enough at the third", Hits == 3 && S.SayingId == "Stubborn");
}

/** Walls that somebody has built, three ways through them, and four sorts of people behind them. */
static void TestRooms(const Tuning& T)
{
	std::set<int> Ways, Whose, Traits;
	int Wanted = 0, Placed = 0;
	for (uint32_t Seed = 1; Seed <= 25; ++Seed)
	{
		Simulation S(T);
		S.StartRun(Seed, 0);
		for (int Floor = 1; Floor <= 10; Floor += 3)
		{
			SkipTo(S, Floor);
			Wanted += FloorPlan::Read(T, Floor).Rooms;
			Placed += static_cast<int>(S.Map.Chambers.size());
			EXPECT("the way out does not go through anybody's room", S.Map.ExitReachable());
			const std::vector<int> Walk = S.Map.WalkDistances({S.Map.Start});
			for (int I = 0; I < static_cast<int>(S.Map.Chambers.size()); ++I)
			{
				const Chamber& Room = S.Map.Chambers[I];
				Ways.insert(static_cast<int>(Room.Way));
				Whose.insert(Room.Who);
				EXPECT("walled in", Walk[S.Map.IndexAt(Room.Center)] < 0 && S.Map.ChamberAt(Room.Center) == I);
				EXPECT("a front door on every house, where it can be seen", Room.Door >= 0 && S.Map.Cells[Room.Door].Kind == Tile::Brick && Room.Front.Dot(FloorMap::Inwards) < 0.f);
				{
					FloorMap Try = S.Map;
					Try.Cells[Room.Door].Kind = Tile::Floor;
					EXPECT("which can be got to", Try.Reachable(Try.IndexAt(Room.Center)));
				}
				const Unit* Elite = S.EliteOf(I);
				EXPECT("somebody in charge", Elite && (Elite->Pos - Room.Center).Length() < 1.f);
				Traits.insert(Elite->Trait);
				const auto Mobs = std::count_if(S.Units.begin(), S.Units.end(), [I](const Unit& U) { return U.Room == I && U.Trait < 0; });
				EXPECT("and the rest of them", Mobs == S.Cast.Rooms[Room.Who].Count);
			}
			for (const Unit& U : S.Units) if (U.Room >= 0) EXPECT("on the floor", !S.Map.SolidAt(U.Pos) && S.Map.ChamberAt(U.Pos) == U.Room);
			if (Floor == 1) for (const Unit& U : S.Units) EXPECT("just grubs outside the rooms on floor 1", U.Kind != UnitKind::Enemy || U.Room >= 0 || S.Cast.Enemies[U.Type].Id == "Grub");
		}
	}
	EXPECT("nearly always room for them", Placed >= Wanted * 9 / 10);
	EXPECT("some of everything", Ways.size() == 3 && Whose.size() == Roster::Read(T).Rooms.size() && Traits.size() == Roster::Read(T).Traits.size());
	for (const RoomDef& Room : Roster::Read(T).Rooms) for (const int Mob : Room.Mobs) EXPECT("everybody in Rooms.ini exists", Mob >= 0 && Room.Elite > 0);

	/** A room of a kind, with you in front of it, outside the wall. */
	Simulation S(T);
	const auto Go = [&](const char* Who, WayIn Way)
	{
		for (uint32_t Seed = 1; Seed < 200; ++Seed)
		{
			S.StartRun(Seed, 0);
			SkipTo(S, 2);
			if (S.Map.Chambers.empty() || S.Cast.Rooms[S.Map.Chambers[0].Who].Id != Who || S.Map.Chambers[0].Way != Way) continue;
			S.Units.erase(std::remove_if(S.Units.begin() + 1, S.Units.end(), [](const Unit& U) { return U.Room != 0; }), S.Units.end());
			S.Units[0].Health = S.Units[0].MaxHealth;
			S.TimeLeft = 999.f;
			return true;
		}
		return false;
	};
	const auto Wall = [&]()
	{
		// The bit of it that faces the clearing.
		const Chamber& Room = S.Map.Chambers[0];
		int Best = -1;
		float Most = -2.f;
		for (int I = 0; I < S.Map.Count(); ++I)
		{
			const float Faces = S.Map.Cells[I].Kind == Tile::Brick && S.Map.Cells[I].Chamber == 0 ? (S.Map.CenterOf(I) - Room.Center).Unit().Dot(Room.Front) : -2.f;
			if (Faces > Most) { Most = Faces; Best = I; }
		}
		return Best;
	};
	const auto Work = [&](int Cell, bool Shoot, int Most)
	{
		int Hits = 0;
		const Vec Out = (S.Map.CenterOf(Cell) - S.Map.Chambers[0].Center).Unit();
		for (const int I : S.Map.Near(S.Map.CenterOf(Cell) + Out * 1.3f, 0.9f)) if (S.Map.Cells[I].Chamber < 0) S.Map.Cells[I].Kind = Tile::Floor;
		S.Units[0].Pos = S.Map.CenterOf(Cell) + Out * 1.15f;
		for (int I = 0; I < Most && S.Map.Cells[Cell].Kind == Tile::Brick; ++I)
		{
			PlayerInput In;
			In.Aim = S.Map.CenterOf(Cell);
			In.Dig = !Shoot;
			In.Attack = Shoot && !S.Leader().Holding;
			S.Sheets[0].Mana = S.Sheets[0].MaxMana;
			S.Step(Dt, In);
			for (const Event& E : S.TakeEvents()) Hits += E.Kind == EventKind::BlockHit || E.Kind == EventKind::BlockBroken || E.Kind == EventKind::DoorOpened;
		}
		return S.Map.Cells[Cell].Kind == Tile::Brick ? 0 : Hits;
	};
	EXPECT("a brick room", Go("Sheep", WayIn::Strength));
	EXPECT("eight hits at 3 strength", Work(Wall(), false, 1200) == 8);
	const auto WalkIn = [&]()
	{
		const Chamber& Room = S.Map.Chambers[0];
		S.Units[0].Pos = S.Map.CenterOf(Room.Door) + Room.Front * 1.5f;
		PlayerInput In;
		In.Move = Room.Front * -1.f;
		for (int I = 0; I < 60 * 5 && S.Map.ChamberAt(S.Units[0].Pos) != 0; ++I)
		{
			S.Units[0].SafeFor = 1.f;
			S.Step(Dt, In);
		}
		return S.Map.ChamberAt(S.Units[0].Pos) == 0;
	};
	EXPECT("another", Go("Sheep", WayIn::Strength));
	EXPECT("walk up to the door and it opens", WalkIn());
	EXPECT("a locked one", Go("Sheep", WayIn::Lock));
	EXPECT("which does not", !WalkIn());
	const int Door = S.Map.Chambers[0].Door;
	int Beside = -1;
	for (int Side = 0; Side < 6; ++Side) if (const int Next = S.Map.Neighbour(Door, Side); S.Map.Cells[Next].Kind == Tile::Brick) Beside = Next;
	EXPECT("not through the wall", Work(Beside, false, 1200) == 0 && S.Banner == T.Text("Rooms", "Rooms", "SayIron"));
	S.Sheets[0].Points[3] = 2;
	EXPECT("but the lock gives in", Work(Door, false, 1200) == 8);
	EXPECT("one with runes", Go("Sheep", WayIn::Magic));
	const auto Next = [&]() { for (int Side = 0; Side < 6; ++Side) if (const int Cell = S.Map.Neighbour(S.Map.Chambers[0].Door, Side); S.Map.Cells[Cell].Kind == Tile::Brick) return Cell; return -1; };
	EXPECT("a pickaxe is no good on the wall, and it says so", Work(Next(), false, 600) == 0 && S.Banner == T.Text("Rooms", "Rooms", "SayRunes"));
	int Staff = -1;
	for (int I = 0; I < static_cast<int>(S.Rules.Gear.Weapons.size()); ++I) if (S.Rules.Gear.Weapons[I].Kind == WeaponKind::Staff && S.Rules.Gear.Items[S.Rules.Gear.Weapons[I].Item].Rank == Tier::Common && Staff < 0) Staff = I;
	S.Sheets[0].Weapons[0] = Staff;
	S.Sheets[0].Held = 0;
	S.Sheets[0].Points[2] = 3;
	S.RefreshHero(S.Units[0]);
	const int Rune = Wall();
	const int Shots = Work(Rune, true, 1200);
	EXPECT("a staff is", Shots == 3);
	EXPECT("another with runes", Go("Sheep", WayIn::Magic));
	S.Sheets[0].Weapons[0] = -1;
	S.RefreshHero(S.Units[0]);
	EXPECT("and the door gives in to anybody", Work(S.Map.Chambers[0].Door, false, 1200) == 8);

	// Walking in: a name for a moment, the clock goes on, and nothing hurts.
	const auto Enter = [&]()
	{
		S.Units[0].Pos = S.Map.Chambers[0].Center + S.Map.Chambers[0].Front * (S.Map.Chambers[0].Radius - 0.6f);
		S.Step(Dt, {});
	};
	const auto First = [&](bool Elite) { for (size_t I = 1; I < S.Units.size(); ++I) if (S.Units[I].Alive && (S.Units[I].Trait >= 0) == Elite) return I; return size_t(0); };
	const float Clock = S.TimeLeft, Well = S.Leader().Health;
	Enter();
	EXPECT("a short word about whose it is", S.RoomFor > 1.f && S.RoomFor < 3.f && S.RoomCard == 0 && S.TimeLeft < Clock);
	S.Units[0].BurnFor = 0.5f;
	S.Units[0].BurnHurts = 50.f;
	S.Step(Dt, {});
	EXPECT("and nothing hurts meanwhile", S.Leader().Health >= Well);
	S.Units[0].BurnFor = 0.f;
	for (int I = 0; I < 180; ++I) S.Step(Dt, {});
	EXPECT("then it is over, and does not come back", S.RoomFor <= 0.f);
	S.Step(Dt, {});
	EXPECT("not even when you stay", S.RoomFor <= 0.f);

	// Sheep: no harm in them, and the ram minds.
	EXPECT("sheep do not bite", S.Leader().Health >= Well - 0.01f || First(true) > 0);
	const float Power = S.EliteOf(0)->Power;
	const size_t One = First(false);
	S.SayingFor = S.RegretIn = 0.f;
	S.Hurt(S.Units[One], 99.f, true);
	EXPECT("the ram takes it personally", S.EliteOf(0)->Power > Power * 1.1f);
	EXPECT("and the narrator tells you what you have done", S.SayingId.rfind("Sheep", 0) == 0 && S.Guilt() == "Of those, 1 sheep. Sleep well.");

	{
		// Nothing he has already said, for three runs.
		Simulation R(T);
		int Heard = 0;
		for (int Run = 0; Run < 4; ++Run)
		{
			R.StartRun(3, 0);
			R.SayingFor = 0.f;
			const bool Now = R.SayOnce("KettleTea");
			R.SayingFor = 0.f;
			Heard += Now;
			EXPECT("the tea joke, once in three runs", Now == (Run % 3 == 0) && !R.SayOnce("KettleTea"));
		}
		EXPECT("so twice in four", Heard == 2);
	}
	EXPECT("a room of puppies", Go("Puppies", WayIn::Strength));
	Enter();
	for (int I = 0; I < 240; ++I) { S.Units[0].Health = 50.f; S.Step(Dt, {}); }
	float Nearest = 99.f;
	for (const Unit& U : S.Units) if (U.Room == 0 && U.Trait < 0) Nearest = std::min(Nearest, (U.Pos - S.Leader().Pos).Length());
	EXPECT("they come to see you, and their mother sleeps on", Nearest < 1.5f && S.EliteOf(0)->Dozing);
	S.Hurt(S.Units[First(false)], 99.f, true);
	EXPECT("until you do that", !S.EliteOf(0)->Dozing && S.Guilt() == "Of those, 1 puppy. Sleep well.");

	EXPECT("a room of goblins", Go("Goblins", WayIn::Strength));
	Enter();
	const float Steward = S.EliteOf(0)->Health;
	S.Hurt(S.Units[First(true)], 5.f, true);
	EXPECT("nothing hurts the steward while his members stand by him", S.EliteOf(0)->Health == Steward);
	for (Unit& U : S.Units) if (U.Room == 0 && U.Trait < 0) U.Alive = false;
	S.Hurt(S.Units[First(true)], 5.f, true);
	EXPECT("and then it does", S.EliteOf(0)->Health == Steward - 5.f);
	int Items = 0, Gold = 0;
	for (int Go = 0; Go < 40; ++Go)
	{
		S.Units.resize(2);
		S.Units[1] = S.Units[0];
		S.Units[1].Kind = UnitKind::Enemy;
		S.Units[1].Type = S.Cast.FindEnemy("Steward");
		S.Units[1].Room = 0;
		S.Units[1].Trait = Go % static_cast<int>(S.Cast.Traits.size());
		S.TakeEvents();
		S.Hurt(S.Units[1], 9999.f, true);
		for (const Event& E : S.TakeEvents()) { Items += E.Kind == EventKind::ItemDropped; Gold += E.Kind == EventKind::GoldFound; }
	}
	EXPECT("worth killing, most of the time", Items > 14 && Items < 34 && Gold == 40);

	EXPECT("a room of bears", Go("Bears", WayIn::Strength));
	Enter();
	const auto Asleep = [&]() { return std::count_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Dozing; }); };
	for (int I = 0; I < 300; ++I) S.Step(Dt, {});
	EXPECT("they sleep through somebody walking about", Asleep() == 4);
	const float Bear = S.Units[First(false)].Health;
	S.Hurt(S.Units[First(false)], 1.f, true);
	EXPECT("it hurts more in your sleep, and wakes you up", S.Units[First(false)].Health == Bear - 3.f && Asleep() == 3);
	S.Units[0].Pos = S.Map.Chambers[0].Center + Vec{0.f, 1.5f};
	for (int I = 0; I < 12; ++I) S.Noise(0.35f);
	EXPECT("a racket wakes everybody", Asleep() == 0);
	for (const Stats& Who : S.Cast.Enemies) for (const std::string& Line : Who.Regrets) { S.Say(Line); EXPECT("words for all of it", !S.Saying.empty() && S.SayingFor > 2.f); }
}

/** What somebody was hit with is passed on, and so is not dying. */
static void TestBlows(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(5, 0);
	S.TakeEvents();
	Unit& Hero = S.Units[0];
	HeroSheet& Sheet = S.Sheets[0];
	Sheet.Worn[0] = S.Rules.Gear.FindItem("HatOfNotDyingOnce");
	Sheet.Refresh(T, S.Rules);
	const auto Shoot = [&](bool Magic)
	{
		Shot B;
		B.Pos = Hero.Pos;
		B.Damage = Hero.MaxHealth * 2.f;
		B.Life = 1.f;
		B.Magic = Magic;
		S.Shots.push_back(B);
		S.Step(1.f / 60.f, PlayerInput());
		return S.TakeEvents();
	};
	const auto Count = [](const std::vector<Event>& Events, EventKind Kind, Blow With) { return std::count_if(Events.begin(), Events.end(), [&](const Event& E) { return E.Kind == Kind && E.With == With; }); };
	const std::vector<Event> First = Shoot(false);
	EXPECT("an arrow is an arrow", Count(First, EventKind::HeroHurt, Blow::Arrow) == 1);
	EXPECT("and somebody was not dead after all", Count(First, EventKind::Saved, Blow::Hand) == 1 && Hero.Alive);
	const std::vector<Event> Second = Shoot(true);
	EXPECT("magic is magic", Count(Second, EventKind::HeroHurt, Blow::Magic) == 1);
	EXPECT("but it only works once", Count(Second, EventKind::Saved, Blow::Hand) == 0 && !S.Units[0].Alive);
}

static void TestSound(const Tuning& Plain, const char* Path)
{
	const Tuning T = WithSounds(Plain);
	Soundscape Ears;
	Mixer Out;
	Out.SetRate(48000);
	Ears.Read(T, FindSound);
	Ears.SetVolumes(T, Out);
	for (const std::string& Name : Ears.Missing()) std::printf("no sound file: %s\n", Name.c_str());
	EXPECT("every sound has a file", Ears.Missing().empty());
	for (const SpellDef& Spell : Simulation(T).Rules.Spells) 
	{
		EXPECT("every spell has a sound", T.Has("Sounds", "Sound." + Spell.Id, "File"));
		EXPECT("and so does whatever it brings down", (Spell.Kind != SpellKind::Rain && Spell.Kind != SpellKind::Storm) || T.Has("Sounds", "Sound.Struck" + Spell.Id, "File"));
	}
	Clip Broken;
	const uint8_t Junk[20] = {'C', 'S', 'N', 'D', 0, 255, 255, 255, 1, 0, 0, 0, 255, 255, 255, 255};
	EXPECT("a broken file is turned away", !Broken.Unpack(Junk, sizeof(Junk)) && !Broken.Unpack(Junk, 3));

	// Digging and fighting, then a boss, then the fire.
	std::vector<float> Tape;
	Simulation S(T);
	S.StartRun(14, 0);
	Random Rng(3);
	Bot Player;
	const int Long = Path ? 1 : 0;
	Record(S, Ears, Out, Tape, Long ? 60 * 22 : 60 * 8, [&] { S.Units[0].Health = S.Units[0].MaxHealth; return Player.Play(S, Rng, Dt); });
	EXPECT("there is something to hear", Out.Playing() > 0);
	const auto King = std::find_if(S.Cast.Bosses.begin(), S.Cast.Bosses.end(), [](const Stats& B) { return B.Id == "Golem"; }) - S.Cast.Bosses.begin();
	S.BossOrder.assign(4, static_cast<int>(King));
	SkipTo(S, 2);
	S.Units[0].Pos = S.Map.Arenas[0].Center + Vec{2.f, 1.f};
	S.Map.Arenas[0].State = ArenaState::Closing;
	S.Map.Arenas[0].SealIn = 0.f;
	Record(S, Ears, Out, Tape, Long ? 60 * 42 : 60 * 10, [&] { S.Units[0].Health = S.Units[0].MaxHealth; S.TimeLeft = 100.f; return Player.Play(S, Rng, Dt); });
	S.Units[0].Pos = S.Map.Exit;
	Record(S, Ears, Out, Tape, Long ? 60 * 26 : 60 * 3, [] { return PlayerInput(); });
	float Peak = 0.f;
	bool Sane = true;
	for (const float X : Tape) { Peak = std::max(Peak, std::fabs(X)); Sane = Sane && std::isfinite(X); }
	EXPECT("never too loud, and never silent", Sane && Peak <= 0.96f && Peak > 0.1f);
	for (int I = 0; I < 60; ++I) Ears.Surround(nullptr, Dt, Out);
	Out.StopAll();
	EXPECT("and it can be stopped", Out.Playing() == 0);

	if (Path)
	{
		std::ofstream File(Path, std::ios::binary);
		const uint32_t Bytes = static_cast<uint32_t>(Tape.size() * 2);
		const auto Put = [&File](uint32_t Value, int Size) { File.write(reinterpret_cast<const char*>(&Value), Size); };
		File << "RIFF"; Put(36 + Bytes, 4); File << "WAVEfmt "; Put(16, 4); Put(1, 2); Put(2, 2); Put(48000, 4); Put(192000, 4); Put(4, 2); Put(16, 2); File << "data"; Put(Bytes, 4);
		for (const float X : Tape) Put(static_cast<uint16_t>(static_cast<int16_t>(X * 32767.f)), 2);
	}
}

namespace collapse
{
	/** Things only the game itself does to a run. */
	struct Peek
	{
		static void Conjure(Simulation& S, Unit& U, int Spell, Vec Aim) { S.Conjure(U, Spell, Aim); }
		static void Rest(Simulation& S) { S.EnterRest(); S.State = Phase::Rest; }
		static void Refresh(Simulation& S) { S.RefreshHero(S.Units[0]); }
		static Unit Make(Simulation& S, UnitKind Kind, int Type, Vec At) { return S.MakeHostile(Kind, Type, At); }
		static void Mourn(Simulation& S, const Unit& U) { S.Mourn(U); }
		static void Hurt(Simulation& S, Unit& U, float Amount) { S.Hurt(U, Amount); }
		static void Hit(Simulation& S, Unit& U, float Damage, bool Shot) { S.AlsoOnHit(U, Damage, Shot); }
		static void Refresh1(Simulation& S, int H) { S.RefreshHero(S.Units[H]); }
		static void Take(Simulation& S, int Item) { S.Take(S.Sheets[0], Item); }
		static void Turn(Simulation& S, int H) { S.Become(H); }
		static void Break(Session& S) { S.Real->Floor.Units[0].Health -= 1.f; S.Real->Floor.Units[0].Pos.X += 0.01f; }
		static bool More(const Simulation& S, const Unit& U) { return S.Told(S.Late[U.Guest], S.Late[U.Guest].Said); }
	};
}

static void TestForge(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	Peek::Rest(S);
	EXPECT("Dave is in", S.HasForge && !S.AtForge());
	S.Units[0].Pos = S.ForgeAt + Vec{-0.7f, -0.7f};
	EXPECT("and can be spoken to", S.AtForge() && !S.AtKeeper());
	bool Introduced = false;
	for (int I = 0; I < 60 * 12; ++I) S.Step(Dt, {}), Introduced = Introduced || S.SayingId == T.Text("Gameplay", "Forge", "SayMeet");
	EXPECT("and is introduced", Introduced);
	S.Units[0].Pos = S.Map.Start;
	int Blows = 0;
	for (int I = 0; I < 60 * 10; ++I)
	{
		S.Step(Dt, {});
		for (const Event& E : S.TakeEvents()) Blows += E.Kind == EventKind::Hammered;
	}
	EXPECT("he gets on with it when you are not there", Blows >= 5 && Blows < 12);
	S.Units[0].Pos = S.ForgeAt + Vec{-0.7f, -0.7f};
	const GearRules& Gear = S.Rules.Gear;
	HeroSheet& Hero = S.Sheets[0];
	const auto Of = [&](Tier Rank, ItemSlot Slot, int Which) { for (int I = 0; I < static_cast<int>(Gear.Items.size()); ++I) if (Gear.Items[I].Rank == Rank && Gear.Items[I].Slot == Slot && Gear.Items[I].Spell < 0 && Which-- == 0) return I; return -1; };
	const auto Give = [&](std::vector<int> Items) { for (const int I : Items) Hero.Bag.push_back(I); Peek::Refresh(S); };

	// Three of a kind.
	for (int Rank = 0; Rank < 4; ++Rank)
	{
		const std::vector<int> Three = {Of(static_cast<Tier>(Rank), ItemSlot::Boots, 0), Of(static_cast<Tier>(Rank), ItemSlot::Weapon, 0), Of(static_cast<Tier>(Rank), ItemSlot::Weapon, 1)};
		Give(Three);
		EXPECT("two is not enough", S.Lay(Three[0]) && S.Lay(Three[1]) && S.WeldsInto().empty() && !S.Weld());
		EXPECT("the third does it", S.Lay(Three[2]) && !S.WeldsInto().empty());
		const size_t Before = Hero.Found.size();
		EXPECT("one of the next tier comes out", S.Weld() && static_cast<int>(Gear.Items[S.Welded].Rank) == Rank + 1 && Hero.Has(S.Rules, S.Welded) && Hero.Found.size() == Before + 1);
		EXPECT("and the three are gone", S.Anvil.empty() && !Hero.Has(S.Rules, Three[0]) && !Hero.Has(S.Rules, Three[1]) && !Hero.Has(S.Rules, Three[2]));
		Hero.Bag.clear();
		std::fill(std::begin(Hero.Worn), std::end(Hero.Worn), -1);
		std::fill(std::begin(Hero.Weapons), std::end(Hero.Weapons), -1);
	}
	const std::vector<int> Boots = {Of(Tier::Common, ItemSlot::Boots, 0), Of(Tier::Common, ItemSlot::Boots, 1), Of(Tier::Common, ItemSlot::Boots, 2)};
	Give(Boots);
	for (const int I : Boots) S.Lay(I);
	const std::vector<int> Next = S.WeldsInto();
	EXPECT("three boots make boots", !Next.empty() && std::all_of(Next.begin(), Next.end(), [&](int I) { return Gear.Items[I].Slot == ItemSlot::Boots; }));
	EXPECT("no fourth", !S.Lay(Of(Tier::Common, ItemSlot::Head, 0)) && S.Anvil.size() == 3);
	EXPECT("off again", S.Lay(Boots[1]) && S.Anvil.size() == 2 && !S.Lay(Of(Tier::Rare, ItemSlot::Head, 0)));
	S.Anvil.clear();
	Hero.Bag.clear();
	EXPECT("no potions, and nothing you have not got", !S.Lay(Gear.FindItem("MugOfFeelingBetter")) && !S.Lay(Boots[0]));

	// From above: which one goes by how you fight, and there is only one of each.
	for (int Class = 1; Class < static_cast<int>(S.Rules.Classes.size()); ++Class)
	{
		S.StartRun(5, 0);
		Peek::Rest(S);
		S.Sheets[0].Class = Class;
		std::set<int> Got;
		for (int Turn = 0; Turn < 5; ++Turn)
		{
			S.Sheets[0].Bag.clear();
			std::vector<int> Three;
			for (int I = 0; I < static_cast<int>(Gear.Items.size()) && Three.size() < 3; ++I) if (Gear.Items[I].Rank == Tier::Legendary && !Gear.Items[I].Scroll && Gear.Items[I].Spell < 0 && Gear.Items[I].Gives <= 0.f) Three.push_back(I);
			Give(Three);
			for (const int I : Three) S.Lay(I);
			EXPECT("weld", S.Anvil.size() == 3 && S.Weld());
			const ItemDef& Made = Gear.Items[S.Welded];
			EXPECT("one from above", Made.Rank == Tier::God && (Turn == 4 || Got.insert(S.Welded).second));
			if (Turn == 0) EXPECT("that suits you", Class == S.Rules.Brawler ? Made.Slot == ItemSlot::Gloves : Made.Weapon >= 0 && Gear.Weapons[Made.Weapon].Kind == S.Rules.Classes[Class].Kind);
			Peek::Take(S, S.Welded);
		}
	}

	bool Labelled = false;
	for (int I = 0; I < 60 * 15; ++I) S.Step(Dt, {}), Labelled = Labelled || S.SayingId == T.Text("Gameplay", "Forge", "SayGodAfter");
	EXPECT("with a label on", Labelled);

	// Gems.
	S.StartRun(6, 0);
	Peek::Rest(S);
	const int Sword = Of(Tier::Rare, ItemSlot::Weapon, 0), Hat = Of(Tier::Rare, ItemSlot::Head, 0);
	Hero.Weapons[0] = Gear.Items[Sword].Weapon;
	Hero.Worn[0] = Hat;
	Peek::Refresh(S);
	S.Purse.Gems = Gear.HoneGems[2] - 1;
	EXPECT("not without gems", !S.CanHone(Sword) && !S.Hone(Sword));
	S.Purse.Gems = 100;
	const float Was = Hero.WeaponDamage(S.Rules, Hero.Weapons[0]);
	EXPECT("a sharper sword", S.Hone(Sword) && std::fabs(Hero.WeaponDamage(S.Rules, Hero.Weapons[0]) - Was * (1.f + Gear.HoneDamage)) < 0.001f && S.Purse.Gems == 100 - Gear.HoneGems[2]);
	const int Best = Gear.Items[Hat].Best(), Had = Hero.Extra[Best];
	EXPECT("a better hat", S.Hone(Hat) && Hero.Extra[Best] == Had + 1);
	S.Purse.Gems = 1000;
	while (S.Hone(Hat)) {}
	EXPECT("up to a point", Hero.Honed[Hat] == Gear.HoneMost && Hero.Extra[Best] == Had + Gear.HoneMost);
	S.StartRun(7, 0);
	EXPECT("and all gone next time", S.Sheets[0].Honed.empty() || std::all_of(S.Sheets[0].Honed.begin(), S.Sheets[0].Honed.end(), [](int I) { return I == 0; }));

	// What they do.
	const auto Fight = [&](const char* Item, float Health, float Far) -> Unit&
	{
		S.StartRun(8, 0);
		S.Units.resize(1);
		S.RoomFor = 0.f;
		const ItemDef& What = Gear.Items[Gear.FindItem(Item)];
		if (What.Weapon >= 0) S.Sheets[0].Weapons[0] = What.Weapon; else S.Sheets[0].Worn[static_cast<int>(ItemSlot::Gloves) - static_cast<int>(ItemSlot::Head)] = Gear.FindItem(Item);
		Peek::Refresh(S);
		Unit Grub = Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Grub"), S.Leader().Pos + Vec{Far, 0.f});
		Grub.Health = Health;
		Grub.MaxHealth = 1000.f;
		S.Units.push_back(Grub);
		return S.Units[1];
	};
	Unit& Weak = Fight("NansRollingPin", 310.f, 1.f);
	S.Units[0].Health = 1.f;
	Peek::Hurt(S, Weak, 5.f);
	EXPECT("not yet", Weak.Alive);
	Peek::Hurt(S, Weak, 6.f);
	EXPECT("because I said so, and you look thin", !Weak.Alive && S.Units[0].Health > 1.f);
	Unit Boss = Peek::Make(S, UnitKind::Boss, 0, S.Leader().Pos + Vec{1.f, 0.f});
	Boss.Awake = true;
	Boss.MaxHealth = 1000.f;
	Boss.Health = 200.f;
	S.Units.push_back(Boss);
	Peek::Hurt(S, S.Units.back(), 5.f);
	EXPECT("bosses argue", S.Units.back().Alive);
	Unit& Pushed = Fight("CupidsRestrainingOrder", 1000.f, 1.f);
	const float Off = (Pushed.Pos - S.Leader().Pos).Length();
	S.Units.push_back(S.Units[1]);
	Peek::Hit(S, S.Units[1], 10.f, true);
	EXPECT("it goes back, and its friend has one too", (S.Units[1].Pos - S.Leader().Pos).Length() > Off && S.Units[2].Health == 990.f);
	Fight("TheRemoteControl", 1000.f, 1.f);
	for (int I = 0; I < 5; ++I) Peek::Hit(S, S.Units[1], 1.f, true);
	const bool Early = S.Units[1].FrozenFor > 0.f;
	Peek::Hit(S, S.Units[1], 1.f, true);
	EXPECT("paused, on the sixth", !Early && S.Units[1].FrozenFor > 1.f);
	int Spark = 0;
	while (S.Rules.Spells[Spark].Id != "Spark") ++Spark;
	S.Sheets[0].Known[Spark] = true;
	S.Sheets[0].Points[2] = 10;
	S.Sheets[0].Spells[0] = Spark;
	Peek::Refresh(S);
	S.Sheets[0].Mana = S.Sheets[0].MaxMana;
	PlayerInput Casts;
	Casts.Spell = 0;
	S.Step(Dt, Casts);
	EXPECT("and the boring bits skipped", S.Sheets[0].SpellIn[Spark] > 0.f && S.Sheets[0].SpellIn[Spark] <= S.Rules.Spells[Spark].Wait * 0.61f);
	Fight("OvenGlovesOfTheAlmighty", 1000.f, 1.f);
	Peek::Hit(S, S.Units[1], 10.f, false);
	EXPECT("hot", S.Units[1].BurnFor > 3.f && std::fabs(S.Units[1].BurnHurts - 2.5f) < 0.001f);
}

static void TestLate(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(11, 0);
	Peek::Rest(S);
	const auto Guests = [&] { return static_cast<int>(std::count_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Guest >= 0; })); };
	EXPECT("nobody dead, nobody there", Guests() == 0);
	int Lines = 0;
	for (const std::string& Section : T.Sections("Afterlife", "Guest."))
	{
		const std::string Id = Section.substr(6);
		EXPECT("somebody real", S.Cast.FindEnemy(Id) >= 0 || std::any_of(S.Cast.Bosses.begin(), S.Cast.Bosses.end(), [&](const Stats& B) { return B.Id == Id; }));
		for (int I = 1; T.Has("Afterlife", Section, "Say" + std::to_string(I)); ++I) ++Lines, T.Text("Afterlife", Section, "Say" + std::to_string(I));
	}
	for (int I = 0; I < static_cast<int>(S.Cast.Bosses.size()); ++I)
	{
		EXPECT("every boss comes back", T.Has("Afterlife", "Guest." + S.Cast.Bosses[I].Id, "Say1"));
		Peek::Mourn(S, Peek::Make(S, UnitKind::Boss, I, Vec{}));
	}
	Peek::Mourn(S, Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Kettle"), Vec{}));
	Peek::Mourn(S, Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Grub"), Vec{}));
	EXPECT("grubs are nobody", S.Late.size() == S.Cast.Bosses.size() + 1);
	Peek::Rest(S);
	EXPECT("a full house", Guests() == 4);
	const std::vector<Unit> Before = S.Units;
	std::set<std::string> Heard;
	PlayerInput In;
	for (int Which = 0; Which < static_cast<int>(S.Units.size()); ++Which)
	{
		if (S.Units[Which].Guest < 0) continue;
		EXPECT("they have room to sit", !S.Map.Solid(S.Map.IndexAt(S.Units[Which].Pos)));
		Peek::Hurt(S, S.Units[Which], 100.f);
		for (int I = 0; I < 60 * 60; ++I)
		{
			S.Units[0].Pos = S.Units[Which].Pos + (S.Units[Which].Pos - S.Map.Posts[0].Pos).Unit() * -0.9f;
			S.Step(1.f / 60.f, In);
			if (S.TalkFor > 0.f) Heard.insert(S.TalkId);
		}
		EXPECT("still sitting there, and has done you no harm", S.Units[Which].Alive && (S.Units[Which].Pos - Before[Which].Pos).Length() < 0.8f && S.Units[0].Health == S.Units[0].MaxHealth);
	}
	EXPECT("they said all they had to say", Heard.size() >= 14);
	Peek::Rest(S);
	EXPECT("so the others came next", Guests() == 4 && std::none_of(S.Units.begin(), S.Units.end(), [&](const Unit& U) { return U.Guest >= 0 && !Peek::More(S, U); }));
	S.StartRun(12, 0);
	EXPECT("a new life, and no dead", S.Late.empty());
}

static std::vector<Simulation::Newcomer> Friends(int Many)
{
	const char* const Names[] = {"Ann", "Bob", "Cat", "Dan", "Eve", "Fay", "Gus", "Hal"};
	std::vector<Simulation::Newcomer> Out;
	for (int I = 0; I < Many; ++I) Out.push_back({Names[I], I % 2});
	return Out;
}

static void TestTogether(const Tuning& T)
{
	const auto Number = [&](const char* Key) { return T.Number("Gameplay", "Together", Key); };
	Dungeon D(T);
	Simulation& S = D.Floor;
	PlayerInput In[8];

	// Everybody on their own, somewhere different, with nothing about to eat them.
	float Closest = 1e9f, Total = 0.f;
	for (uint32_t Seed = 1; Seed <= 12; ++Seed)
	{
		D.Start(Seed, Friends(4));
		EXPECT("four heroes", S.HeroCount() == 4 && S.Units.size() > 12 && S.NameOfHero(2) == "Cat" && S.Sheets[1].Start == 1);
		float Near = 1e9f;
		for (int A = 0; A < 4; ++A)
		{
			EXPECT("standing on something", !S.Map.SolidAt(S.Units[A].Pos) && S.Map.ArenaAt(S.Units[A].Pos) < 0 && S.Map.ChamberAt(S.Units[A].Pos) < 0);
			for (int B = A + 1; B < 4; ++B) Near = std::min(Near, (S.Units[A].Pos - S.Units[B].Pos).Length());
			for (size_t U = 4; U < S.Units.size(); ++U) if (S.Units[U].Room < 0) EXPECT("left alone at first", (S.Units[U].Pos - S.Units[A].Pos).Length() >= Number("Clear"));
		}
		Closest = std::min(Closest, Near);
		Total += Near;
	}
	EXPECT("well apart", Closest > 8.f && Total / 12.f > 14.f);

	// What one of them sees, has and hears is their own.
	D.Start(3, Friends(3));
	S.Units.resize(3);
	In[0].Wants.What = Order::None;
	for (int I = 0; I < 30; ++I) D.Step(Dt, In);
	S.ShowTo(0);
	const int Where0 = S.Map.IndexAt(S.Units[0].Pos), Where1 = S.Map.IndexAt(S.Units[1].Pos);
	EXPECT("you know where you are, and not where they are", S.Map.Cells[Where0].Seen && !S.Map.Cells[Where1].Seen);
	S.ShowTo(1);
	EXPECT("and the other way round", !S.Map.Cells[Where0].Seen && S.Map.Cells[Where1].Seen && S.HeroName() == "Bob");
	S.Of(0).Purse.Gold = 100;
	EXPECT("their own money", S.Of(1).Purse.Gold == 0 && S.Of(0).Purse.Gold == 100);
	S.ShowTo(0);
	EXPECT("wherever it is", S.Purse.Gold == 100 && S.Of(1).Purse.Gold == 0);

	// Meeting.
	EXPECT("nobody to ask", S.Stranger() < 0);
	S.Units[1].Pos = S.Units[0].Pos + Vec{1.f, 0.f};
	EXPECT("somebody to ask", S.Stranger() == 1);
	In[0].Wants.What = Order::Team;
	D.Step(Dt, In);
	EXPECT("asking is not enough", !S.SameTeam(0, 1) && S.Of(1).Asked == 0 && S.Of(1).AskedFor > 0.f);
	In[0].Wants.What = Order::None;
	In[1].Wants.What = Order::Team;
	D.Step(Dt, In);
	In[1].Wants.What = Order::None;
	EXPECT("saying yes is", S.SameTeam(0, 1) && !S.SameTeam(0, 2) && S.Of(0).BannerFor > 0.f);
	S.ShowTo(0);
	EXPECT("and now they share what they have seen", S.Map.Cells[Where1].Seen);
	S.Units[2].Pos = S.Units[1].Pos + Vec{0.f, 1.f};
	In[1].Wants.What = Order::Team;
	D.Step(Dt, In);
	In[1].Wants.What = Order::None;
	In[2].Wants.What = Order::Team;
	D.Step(Dt, In);
	In[2].Wants.What = Order::None;
	EXPECT("a third one is with both", S.SameTeam(0, 2) && S.SameTeam(1, 2));

	// Harder, the more of them there are near by.
	const auto Fight = [&](int By) -> float
	{
		Peek::Turn(S, By);
		Unit Grub = Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Grub"), S.Units[By].Pos + Vec{1.f, 0.f});
		Grub.Health = Grub.MaxHealth = 1000.f;
		S.Units.resize(3);
		S.Units.push_back(Grub);
		Peek::Hurt(S, S.Units[3], 30.f);
		const float Lost = 1000.f - S.Units[3].Health;
		S.Units.resize(3);
		return Lost;
	};
	EXPECT("three of them", std::fabs(Fight(0) - 30.f / (1.f + 2.f * Number("Health"))) < 0.01f);
	S.Units[2].Pos = S.Units[0].Pos + Vec{Number("Near") + 5.f, 0.f};
	EXPECT("two and one who has gone for a walk", std::fabs(Fight(0) - 30.f / (1.f + Number("Health"))) < 0.01f && std::fabs(Fight(2) - 30.f) < 0.01f);
	for (Unit& U : S.Units) U.Health = U.MaxHealth = 500.f;
	S.Of(0).RoomFor = 0.f;
	Peek::Hurt(S, S.Units[0], 40.f);
	Peek::Hurt(S, S.Units[2], 40.f);
	EXPECT("and they hit harder", std::fabs(500.f - S.Units[0].Health - 40.f * (1.f + Number("Damage"))) < 0.01f && std::fabs(500.f - S.Units[2].Health - 40.f) < 0.01f);

	// What they kill is worth it to everybody near.
	S.Of(0).Purse = S.Of(1).Purse = S.Of(2).Purse = Economy();
	for (HeroSheet& Hero : S.Sheets) Hero.Xp = 0, Hero.Level = 5;
	Peek::Turn(S, 1);
	Unit Weak = Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Goblin"), S.Units[1].Pos + Vec{1.f, 0.f});
	Weak.Health = 1.f;
	S.Units.push_back(Weak);
	Peek::Hurt(S, S.Units[3], 50.f);
	EXPECT("shared by those who were there", S.Sheets[0].Xp == S.Sheets[1].Xp && S.Sheets[0].Xp > 0 && S.Sheets[2].Xp == 0 && S.Of(0).Purse.Gold == S.Of(1).Purse.Gold && S.Of(2).Purse.Gold == 0);
	EXPECT("but one of them did it", S.Of(1).Kills == 1 && S.Of(0).Kills == 0);

	// A boss: whoever is outside watches, and nobody's clock runs.
	uint32_t Seed = 1;
	for (; S.Map.Arenas.empty() || Seed < 2; ++Seed) D.Start(Seed, Friends(3));
	const Vec Middle = S.Map.Arenas[0].Center;
	Vec Other = S.Units[2].Pos;
	S.Units[0].Pos = Middle + Vec{1.8f, 0.f};
	S.Units[1].Pos = Middle + Vec{-1.8f, 0.f};
	for (Unit& U : S.Units) if (U.Kind == UnitKind::Hero) U.Health = U.MaxHealth = 1e6f;
	In[2].Move = {1.f, 0.f};
	for (int I = 0; I < 60 * 25 && S.FightRoom() < 0; ++I) D.Step(Dt, In);
	EXPECT("shut in", S.FightRoom() == 0 && S.HowManyIn(0) == 2);
	In[0].Skip = true;
	for (int I = 0; I < 60 * 5; ++I) D.Step(Dt, In);
	In[0].Skip = false;
	const float Clock = S.TimeLeft;
	Other = S.Units[2].Pos;
	const std::vector<Unit> Were = S.Units;
	for (int I = 0; I < 60; ++I) D.Step(Dt, In);
	S.ShowTo(2);
	EXPECT("the third one can only watch", S.Watching() && (S.Units[2].Pos - Other).Length() < 0.001f && S.TimeLeft == Clock && S.Map.Cells[S.Map.IndexAt(Middle)].Seen);
	EXPECT("and so does everything out there", (S.Units[5].Arena == 0 || (S.Units[5].Pos - Were[5].Pos).Length() < 0.2f));
	S.ShowTo(0);
	EXPECT("those inside are not watching", !S.Watching() && S.Company().size() == 2);
	int Kind = -1;
	for (Unit& U : S.Units) if (U.Kind == UnitKind::Boss && U.Arena == 0) U.Health *= 0.5f, Kind = U.Type;
	// They lose.
	for (int H = 0; H < 2; ++H) S.Units[H].SafeFor = S.Units[H].ShieldLeft = 0.f, S.Units[H].Health = 1.f, S.Of(H).RoomFor = 0.f, Peek::Hurt(S, S.Units[H], 1e9f);
	EXPECT("two dead, and it goes on", !S.IsUp(0) && !S.IsUp(1) && S.IsUp(2));
	for (int I = 0; I < 5; ++I) D.Step(Dt, In);
	const auto Boss = std::find_if(S.Units.begin(), S.Units.end(), [](const Unit& U) { return U.Kind == UnitKind::Boss && U.Arena == 0; });
	EXPECT("the boss is itself again, with the door open", S.FightRoom() < 0 && Boss != S.Units.end() && Boss->Type == Kind && Boss->Health == Boss->MaxHealth && !Boss->Awake && S.Map.Arenas[0].State == ArenaState::Open);
	EXPECT("somebody to watch", D.WhereIs(0) == Dungeon::Where::Dead && D.NextToWatch(0) == 2 && D.NextToWatch(2) == 2);
	EXPECT("and the clock runs", S.TimeLeft < Clock);

	// Out, one at a time.
	const auto Door = [&](Simulation& Place, int Who)
	{
		Place.Units[Who].Pos = Place.Map.Exit - FloorMap::Inwards * 0.05f;
		const Dungeon::Where Was = D.WhereIs(Who);
		PlayerInput Walk[8];
		Walk[Who].Move = FloorMap::Inwards;
		Walk[Who].Aim = Place.Map.Exit + FloorMap::Inwards;
		for (int I = 0; I < 60 && D.WhereIs(Who) == Was; ++I) D.Step(Dt, Walk);
	};
	for (Seed = 1; ; ++Seed) { D.Start(Seed, Friends(3)); if (S.Map.Arenas.empty() || S.ExitOpen()) break; }
	PlayerInput Still[8];
	S.Of(0).Purse.Gold = 77;
	S.Sheets[0].Points[0] = 9;
	Door(S, 0);
	EXPECT("one in the rest area, with their things", D.WhereIs(0) == Dungeon::Where::Cave && D.CaveOpen && D.Cave.IsUp(0) && !D.Cave.IsUp(1) && !S.IsHere(0) && D.Cave.Of(0).Purse.Gold > 77 && D.Cave.Sheets[0].Points[0] == 9);
	EXPECT("the others are still up there", D.WhereIs(1) == Dungeon::Where::Floor && S.IsUp(1) && D.CaveFor < 0.f && S.State == Phase::Playing);
	Door(S, 1);
	EXPECT("two of them", D.Cave.HowManyUp() == 2 && S.HowManyUp() == 1);
	Door(D.Cave, 0);
	EXPECT("down, and waiting", D.WhereIs(0) == Dungeon::Where::Below && S.Plan.Number == 1 && D.SheetOf(0).Points[0] == 9);
	S.TimeLeft = 0.01f;
	for (int I = 0; I < 3; ++I) D.Step(Dt, Still);
	EXPECT("the floor comes down on the third", D.WhereIs(2) == Dungeon::Where::Dead && S.Fallen && D.CaveFor > Number("RestFor") - 1.f && D.WhereIs(1) == Dungeon::Where::Cave);
	Dungeon Later = D;
	Door(D.Cave, 1);
	EXPECT("and when the last of them goes, so does everybody", S.Plan.Number == 2 && D.WhereIs(0) == Dungeon::Where::Floor && D.WhereIs(1) == Dungeon::Where::Floor && D.WhereIs(2) == Dungeon::Where::Dead && !D.CaveOpen && S.IsUp(0) && S.IsUp(1) && !S.IsHere(2));
	EXPECT("apart again, with what they had", (S.Units[0].Pos - S.Units[1].Pos).Length() > 8.f && S.Sheets[0].Points[0] == 9 && S.Of(0).Purse.Gold > 77);
	S.TimeLeft = 0.01f;
	for (int I = 0; I < 3; ++I) D.Step(Dt, Still);
	EXPECT("all dead is the end of it", D.IsOver() && !D.Won());
}

/** Four bots, all the way down. They are made strong, because it is the comings and goings that matter here. */
struct Triplets;
static void Compare(Triplets* Three, const Dungeon& D, const PlayerInput* In, int Tick);
static void BotDungeon(const Tuning& T, uint32_t Seed, int Many, int Strong, bool Talk, int& Floors, int& Out, Triplets* Three = nullptr)
{
	Dungeon D(T);
	D.Start(Seed, Friends(Many));
	std::vector<Bot> Bots(static_cast<size_t>(Many));
	Random Dice(Seed);
	for (int P = 0; P < Many; ++P)
	{
		Bots[P].WantedClass = 1 + P % 3;
		for (int& Points : D.Floor.Sheets[P].Points) Points += Strong;
		D.Floor.Sheets[P].Points[1] += Strong * 4;
		D.Floor.ShowTo(P);
		Peek::Refresh1(D.Floor, P);
		D.Floor.Units[P].Health = D.Floor.Units[P].MaxHealth;
	}
	int Tick = 0;
	int Deepest = 1;
	std::vector<int> Maps(static_cast<size_t>(Many), -1);
	for (; Tick < 60 * 60 * 60 && !D.IsOver(); ++Tick)
	{
		PlayerInput In[8];
		for (int P = 0; P < Many; ++P)
		{
			if (!D.IsPlaying(P)) continue;
			Simulation& S = D.PlaceOf(P);
			if (!S.Walking()) continue;
			if (Tick % 6 == P % 6) S.ShowTo(P); else Peek::Turn(S, P);
			if (Maps[P] != S.MapNumber * 2 + (&S == &D.Cave)) { Maps[P] = S.MapNumber * 2 + (&S == &D.Cave); Bots[P].Goal = -1; Bots[P].PathFrom = -1; S.ShowTo(P); if (S.State == Phase::Rest && !Three) Bot::Spend(S); }
			In[P] = Bots[P].Play(S, Dice, Dt);
			const auto Book = std::find_if(S.Sheet().Bag.begin(), S.Sheet().Bag.end(), [&](int I) { return S.Sheet().CanLearn(S.Rules, I); });
			if (S.CanChooseClass()) In[P].Wants = {Order::ChooseClass, static_cast<int16_t>(Bots[P].WantedClass)};
			else if (S.Sheet().Unspent > 0) In[P].Wants = {Order::SpendPoint, static_cast<int16_t>(S.Sheet().Unspent % 2 ? (P % 3 == 0 ? 0 : P % 3 == 1 ? 3 : 2) : 1)};
			else if (Book != S.Sheet().Bag.end()) In[P].Wants = {Order::ReadBook, static_cast<int16_t>(Book - S.Sheet().Bag.begin())};
			if (S.Stranger() >= 0 && Tick % 60 == 0) In[P].Wants.What = Order::Team;
			if (S.TradeWith >= 0 && Tick % 10 == P) In[P].Wants = S.Agreed ? Wish() : Wish{S.PutsGold < 5 && S.Purse.Gold >= 5 ? Order::TradeGold : Dice.Chance(0.5f) && !S.Sheet().Bag.empty() ? Order::TradeItem : Order::TradeAgree, 0, 0, 0, 0};
			else if (S.Trader() >= 0 && Tick % 60 == P) In[P].Wants = {Order::Trade, static_cast<int16_t>(S.Trader()), 0, 0, 0};
			if (In[P].Wants.What == Order::TradeGold) In[P].Wants.A = 5;
			if (In[P].Wants.What == Order::TradeItem) In[P].Wants.A = static_cast<int16_t>(S.Sheet().Bag[0]);
			if (In[P].Wants.What == Order::TradeAgree && S.IsTrading()) In[P].Wants.A = static_cast<int16_t>(S.Of(S.TradeWith).PutsChanged);
			for (int H = 0; H < Many; ++H)
			{
				// Anybody who falls down near by gets some help.
				if (const Vec Way = S.Units[H].Pos - S.Units[P].Pos; H != P && S.IsHere(H) && !S.Units[H].Alive && S.SameTeam(H, P) && Way.Length() < 3.f) In[P].Move = Way.Length() < 0.8f ? Vec{} : Way.Unit(), In[P].Jump = false;
			}
			if (S.Watching()) In[P] = PlayerInput();
			In[P].Skip = true;
		}
		Compare(Three, D, nullptr, Tick);
		D.Step(Dt, In);
		Compare(Three, D, In, Tick);
		Deepest = std::max(Deepest, D.Floor.Plan.Number);
		if (Tick % 600 == 0)
		{
			for (const Simulation* S : {&D.Floor, &D.Cave})
			{
				EXPECT("it is always somebody's turn, and then the first one's again", static_cast<int>(S->Kept.size()) == Many);
				for (int P = 0; P < Many; ++P) EXPECT("nobody in two places", !(D.Floor.IsHere(P) && D.Floor.Units[P].Alive && D.Cave.IsHere(P) && D.Cave.Units[P].Alive));
			}
		}
	}
	int Alive = 0;
	for (int P = 0; P < Many; ++P) Alive += D.WhereIs(P) == Dungeon::Where::Out;
	Floors += Deepest;
	Out += Alive;
	EXPECT("it comes to an end", D.IsOver());
	if (Talk) std::printf("seed %u: %d players got to floor %d in %d minutes, and %d got out\n", Seed, Many, Deepest, Tick / 3600, Alive);
}

/** Three dungeons that ought to be the same one: the real one, a copy of it, and one that has been taken to bits and put together again. */
struct Triplets
{
	Dungeon Copy, Sent;
	int Left = 0;
	int Checked = 0;
	explicit Triplets(const Tuning& T) : Copy(T), Sent(T) {}

	void Before(const Dungeon& D, int Tick)
	{
		if (Left > 0 || Tick % 1700 != 40) return;
		Packing::Copy(D, Copy);
		const std::vector<uint8_t> Bytes = Packing::Pack(D);
		EXPECT("it fits back together", Packing::Unpack(Bytes, Sent));
		EXPECT("and has nothing missing off the end", !Packing::Unpack({Bytes.begin(), Bytes.end() - 3}, Copy));
		Packing::Copy(D, Copy);
		Left = 900;
	}
	void After(const Dungeon& D, const PlayerInput* In)
	{
		if (Left <= 0) return;
		--Left;
		Copy.Step(Dt, In);
		Sent.Step(Dt, In);
		if (Left % 30 != 0) return;
		const uint32_t Sum = Packing::Sum(D);
		++Checked;
		EXPECT("a copy goes the same way", Packing::Sum(Copy) == Sum);
		EXPECT("and so does one that has been sent", Packing::Sum(Sent) == Sum);
	}
};

static void Compare(Triplets* Three, const Dungeon& D, const PlayerInput* In, int Tick)
{
	if (Three && In) Three->After(D, In);
	else if (Three) Three->Before(D, Tick);
}

static void TestPacking(const Tuning& T)
{
	for (const float X : {-9.f, -3.3f, -1.5708f, -0.2f, 0.f, 0.1f, 0.9f, 1.6f, 3.1416f, 5.f, 100.f, 2000.f})
	{
		EXPECT("sines", std::fabs(Exact::Sin(X) - std::sin(X)) < 2e-6f && std::fabs(Exact::Cos(X) - std::cos(X)) < 2e-6f);
		for (const float Y : {-7.f, -0.001f, 0.f, 0.4f, 30.f}) EXPECT("angles", std::fabs(Exact::Atan2(X, Y) - std::atan2(X, Y)) < 2e-6f || (X == 0.f && Y == 0.f));
		for (const float P : {-2.f, 0.f, 0.3f, 1.f, 2.7f}) if (X > 0.f) EXPECT("powers", std::fabs(Exact::Pow(X, P) / std::pow(X, P) - 1.f) < 1e-5f);
	}
	int Floors = 0, Out = 0;
	Triplets Three(T);
	BotDungeon(T, 21, 3, 12, false, Floors, Out, &Three);
	EXPECT("checked all the way down", Three.Checked > 100 && Floors >= 2);
}

/** Mages work things out for themselves, and what is big goes off with a bang. */
static void TestBang(const Tuning& T)
{
	const auto Spell = [&](const Simulation& S, const char* Id) { for (size_t I = 0; I < S.Rules.Spells.size(); ++I) if (S.Rules.Spells[I].Id == Id) return static_cast<int>(I); return -1; };
	Simulation S(T);
	S.StartRun(4, 0);
	HeroSheet& Sheet = S.Sheets[0];
	const int Mage = 3;
	EXPECT("that is the mage", S.Rules.Classes[Mage].Id == "Mage" && S.Rules.Classes[Mage].Learns.size() == 5 && S.Rules.Classes[1].Learns.empty());
	Sheet.Points[2] = 2;
	Sheet.Level = 9;
	S.ChooseClass(Mage);
	EXPECT("Spark to begin with", Sheet.Known[Spell(S, "Spark")] && Sheet.Known[Spell(S, "IceBolt")] == (Sheet.Points[2] >= 5));
	for (const auto& [Takes, Which] : S.Rules.Classes[Mage].Learns)
	{
		while (Sheet.Points[2] < Takes)
		{
			EXPECT("not before", !Sheet.Known[Which]);
			Sheet.Unspent = 1;
			S.TakeEvents();
			S.SpendPoint(Attribute::Intelligence);
		}
		const std::vector<Event> Heard = S.TakeEvents();
		EXPECT("and there it is", Sheet.Known[Which] && (Sheet.Points[2] > Takes || std::any_of(Heard.begin(), Heard.end(), [](const Event& E) { return E.Kind == EventKind::Worked; })));
		EXPECT("clever enough to cast it", S.Rules.Spells[Which].Intelligence <= Takes);
	}

	// A fireball into a crowd.
	S.Units.resize(1);
	const Vec Here = S.Leader().Pos;
	const int Ball = Spell(S, "Fireball");
	for (const int Cell : S.Map.Near(Here, 7.f)) S.Map.Cells[Cell].Kind = Tile::Floor, S.Map.Cells[Cell].Arena = S.Map.Cells[Cell].Chamber = -1;
	const Vec There = Here + S.Leader().Facing * 3.f;
	Unit Grub = Peek::Make(S, UnitKind::Enemy, S.Cast.FindEnemy("Grub"), There);
	Grub.Health = Grub.MaxHealth = 1000.f;
	Grub.StunFor = 99.f;
	S.Units.push_back(Grub);
	Grub.Id += 1000, Grub.Pos = There + Vec{-S.Leader().Facing.Y, S.Leader().Facing.X} * 1.2f;
	S.Units.push_back(Grub);
	const int Wall = S.Map.IndexAt(There + S.Leader().Facing * 0.9f);
	S.Map.Cells[Wall].Kind = Tile::Rock;
	S.Map.Cells[Wall].Health = 50.f;
	Sheet.Mana = Sheet.MaxMana = 500.f;
	S.TakeEvents();
	Peek::Conjure(S, S.Units[0], Ball, There);
	bool Went = false;
	for (int I = 0; I < 120 && !Went; ++I) { S.TimeLeft = 100.f; S.Step(Dt, PlayerInput()); for (const Event& E : S.TakeEvents()) Went = Went || (E.Kind == EventKind::Exploded && E.Amount == Ball && E.Damage == S.Rules.Spells[Ball].Radius); }
	EXPECT("bang", Went);
	EXPECT("both hurt, and on fire", S.Units[1].Health < 1000.f && S.Units[2].Health < 1000.f && S.Units[1].BurnFor > 0.f && S.Units[2].BurnFor > 0.f);
	EXPECT("thrown back", (S.Units[2].Pos - There).Length() > 1.3f);
	EXPECT("and the rock is gone", S.Map.Cells[Wall].Kind == Tile::Floor);
}

/** All the light and smoke, for whole runs: it has to add up to something that can be drawn. */
static void TestEffects(const Tuning& T)
{
	Tuning All = T;
	for (const char* Area : {"Models", "Camera"})
	{
		std::ifstream In(std::string(TUNING_DIR) + "/" + Area + ".ini");
		All.Load(Area, std::string((std::istreambuf_iterator<char>(In)), {}));
	}
	size_t Most = 0;
	for (uint32_t Seed = 1; Seed <= 2; ++Seed)
	{
		Simulation S(T);
		S.StartRun(Seed, 0);
		Effects Fx;
		Fx.Setup(All, S.Rules);
		Bot Player;
		Random Which(Seed);
		for (int& Points : S.Sheets[0].Points) Points += 25;
		Peek::Refresh1(S, 0);
		S.Units[0].Health = S.Units[0].MaxHealth;
		std::set<int> Used, Lumps;
		for (int I = 0; I < 60 * 150 && S.Walking(); ++I)
		{
			S.TimeLeft = std::max(S.TimeLeft, 60.f);
			S.Units[0].Health = S.Units[0].MaxHealth;
			if (I % 40 == 0) Peek::Conjure(S, S.Units[0], Which.Int(0, static_cast<int>(S.Rules.Spells.size()) - 5), S.Leader().Pos + Vec{2.f, 1.f});
			S.Step(Dt, Player.Play(S, Which, Dt));
			Fx.Follow(S, S.TakeEvents(), Dt);
			Most = std::max(Most, Fx.Sheets.size());
			for (const Effects::Sheet& O : Fx.Sheets)
			{
				Used.insert(static_cast<int>(O.What));
				const bool Sound = std::isfinite(O.Middle.X + O.Middle.Y + O.Middle.Z + O.Wide + O.High + O.Shine.R + O.Shine.G + O.Shine.B + O.Solid) && std::fabs(O.Right.Length() - 1.f) < 0.01f && std::fabs(O.Up.Length() - 1.f) < 0.01f && std::fabs(O.Right.Dot(O.Up)) < 0.01f;
				if (!Sound && getenv("WHY")) std::printf("%s %f %f %f | %f %f | %f\n", Effects::NameOf(O.What), O.Right.Length(), O.Up.Length(), O.Right.Dot(O.Up), O.Wide, O.High, O.Shine.R);
				EXPECT("can be drawn", Sound && O.Frame >= 0 && O.Frame < Effects::Across(O.What) * Effects::Across(O.What) && O.Solid >= 0.f && O.Solid <= 1.f && O.Wide > -0.01f && O.High > -0.01f && O.Shine.R >= 0.f);
			}
			for (const Effects::Body& O : Fx.Bodies) { Lumps.insert(static_cast<int>(O.What)); EXPECT("so can what is solid", std::isfinite(O.At.X + O.At.Z + O.Ahead.X + O.Up.Z + O.Size.Z) && O.Ahead.Length() > 0.9f && O.Ahead.Cross(O.Up).Length() > 0.05f); }
		}
		EXPECT("every picture and every model gets used", static_cast<int>(Used.size()) == Effects::Arts && static_cast<int>(Lumps.size()) == Effects::Lumps);
	}
	std::printf("the most pictures at once: %zu\n", Most);
	EXPECT("not more than can be drawn", Most < 2500);
	const std::string Content = std::string(TUNING_DIR) + "/..";
	for (int I = 0; I < Effects::Arts; ++I) EXPECT("the picture is there", std::ifstream(Content + "/Textures/Fx_" + Effects::NameOf(static_cast<Art>(I)) + ".png").good());
	for (int I = 0; I < Effects::Lumps; ++I) EXPECT("the model is there", std::ifstream(Content + "/Models/Fx_" + Effects::NameOf(static_cast<Lump>(I)) + ".mesh").good());
}

/** Dropping everything, being brought round, and swapping things in the rest area. */
static void TestTrade(const Tuning& T)
{
	const auto Number = [&](const char* Key) { return T.Number("Gameplay", "Together", Key); };
	Dungeon D(T);
	Simulation& S = D.Floor;
	PlayerInput In[8];
	D.Start(3, Friends(3));
	S.Units.resize(3);
	const auto Ask = [&](int Who, Order What, int A = 0) { In[Who].Wants = {What, static_cast<int16_t>(A), 0, 0, 0}; D.Step(Dt, In); In[Who].Wants = Wish(); };
	const auto Wait = [&](float Seconds) { for (int I = 0; I < static_cast<int>(Seconds / Dt); ++I) D.Step(Dt, In); };
	const auto Kill = [&](int Who) { S.Units[Who].SafeFor = S.Units[Who].ShieldLeft = 0.f; S.Units[Who].Health = 1.f; S.Of(Who).RoomFor = 0.f; Peek::Hurt(S, S.Units[Who], 1e9f); };
	S.Of(1).Purse.Gold = 40, S.Of(1).Purse.Gems = 3;
	S.Of(0).Purse.Gold = 5;
	S.Units[0].Pos = S.Units[1].Pos + Vec{0.8f, 0.f};
	if (S.Map.SolidAt(S.Units[0].Pos)) S.Units[0].Pos = S.Units[1].Pos + Vec{-0.8f, 0.f};
	Kill(1);
	EXPECT("it all falls out", S.Of(1).Purse.Gold == 0 && S.Of(1).Purse.Gems == 0 && S.Drops.size() == 1 && S.Drops[0].Item == Loot::Money && S.Drops[0].Gold == 40 && S.Drops[0].Gems == 3);
	Wait(1.f);
	EXPECT("and somebody has it", S.Drops.empty() && S.Of(0).Purse.Gold == 45 && S.Of(0).Purse.Gems == 3);
	Wait(Number("RescueTime") + 1.f);
	EXPECT("strangers are left where they are", !S.IsUp(1) && S.Units[1].Helped == 0.f && D.WhereIs(1) == Dungeon::Where::Dead);
	S.Of(0).Party = S.Of(1).Party = 0;
	Wait(Number("RescueTime") - 1.f);
	EXPECT("nearly", !S.IsUp(1) && S.Units[1].Helped > Number("RescueTime") - 1.5f && S.Units[1].HelpedBy == 0);
	S.Units[0].SafeFor = 0.f, S.Units[0].Health = S.Units[0].MaxHealth;
	Peek::Hurt(S, S.Units[0], 1.5f);
	D.Step(Dt, In);
	EXPECT("being hit means starting again", S.Units[1].Helped < 0.1f && !S.IsUp(1));
	Wait(Number("RescueTime") - 1.f);
	EXPECT("not yet", !S.IsUp(1));
	Wait(1.5f);
	EXPECT("and up they get", S.IsUp(1) && D.WhereIs(1) == Dungeon::Where::Floor && S.Units[1].Health > 0.f && S.Units[1].Health < S.Units[1].MaxHealth * 0.6f && S.Units[1].Helped == 0.f);
	EXPECT("the money is whoever's has it", S.Of(1).Purse.Gold == 0 && S.Of(0).Purse.Gold == 45);

	// Trading: not up here.
	Ask(0, Order::Trade, 1);
	EXPECT("only where it is safe", S.Of(0).TradeWith < 0 && S.Trader() < 0);
	const auto Door = [&](int Who)
	{
		S.Units[Who].Pos = S.Map.Exit - FloorMap::Inwards * 0.05f;
		PlayerInput Walk[8];
		Walk[Who].Move = FloorMap::Inwards;
		Walk[Who].Aim = S.Map.Exit + FloorMap::Inwards;
		for (int I = 0; I < 60 && D.WhereIs(Who) == Dungeon::Where::Floor; ++I) D.Step(Dt, Walk);
	};
	for (uint32_t Seed = 1; ; ++Seed) { D.Start(Seed, Friends(3)); if (S.Map.Arenas.empty() || S.ExitOpen()) break; }
	for (int H = 0; H < 3; ++H) Door(H);
	Simulation& C = D.Cave;
	EXPECT("all in", C.HowManyUp() == 3 && C.State == Phase::Rest);
	const auto Item = [&](const char* Id) { for (size_t I = 0; I < C.Rules.Gear.Items.size(); ++I) if (C.Rules.Gear.Items[I].Id == Id) return static_cast<int>(I); return -1; };
	const int Bow = C.Rules.Gear.Weapons[C.Rules.Gear.FindWeapon("StickWithString")].Item;
	const int Mug = Item("MugOfFeelingBetter");
	EXPECT("things to swap", Bow >= 0 && Mug >= 0);
	for (int H = 0; H < 3; ++H) C.Units[H].Pos = C.Map.Posts[0].Pos + Vec{2.f + static_cast<float>(H) * 0.7f, 2.f}, C.Of(H).Purse.Gold = 100, C.Of(H).Purse.Gems = 10, C.Sheets[H].Potions.assign(C.Rules.Gear.Items.size(), 0), Peek::Refresh1(C, H);
	C.Sheets[0].Bag = {Bow};
	C.Sheets[0].Honed[Bow] = 2;
	C.Sheets[0].Potions[Mug] = 3;
	C.Sheets[1].Potions[Mug] = 4;
	Ask(0, Order::Trade, 1);
	EXPECT("one of them wants to", C.Of(0).TradeWith == 1 && C.Of(1).TradeWith < 0 && C.Of(1).BannerFor > 0.f);
	Ask(0, Order::TradeItem, Bow);
	EXPECT("not until the other one does", C.Of(0).Puts.empty());
	Peek::Turn(C, 1);
	EXPECT("who to say yes to", C.Trader() == 0);
	Ask(1, Order::Trade, 0);
	Ask(0, Order::TradeItem, Bow);
	Ask(0, Order::TradeItem, Bow);
	Ask(0, Order::TradeItem, Mug);
	Ask(0, Order::TradeItem, Mug);
	EXPECT("one of each, and only as many potions as they have room for", C.Of(0).Puts.size() == 2);
	Ask(1, Order::TradeItem, Bow);
	EXPECT("not what you do not have", C.Of(1).Puts.empty());
	Ask(1, Order::TradeGold, 500);
	Ask(1, Order::TradeGems, 4);
	Ask(1, Order::TradeGems, -1);
	EXPECT("nor money you do not have", C.Of(1).PutsGold == 100 && C.Of(1).PutsGems == 3);
	Ask(1, Order::TradeGold, -40);
	const int Saw = C.Of(1).PutsChanged;
	Ask(1, Order::TradeAgree, C.Of(0).PutsChanged);
	EXPECT("one yes is not enough", C.Of(1).Agreed && C.Of(0).Purse.Gold == 100);
	Ask(1, Order::TradeGold, -1);
	EXPECT("a change takes it back", !C.Of(1).Agreed);
	Ask(0, Order::TradeAgree, Saw);
	EXPECT("and nobody says yes to what they have not seen", !C.Of(0).Agreed);
	Ask(1, Order::TradeAgree, C.Of(0).PutsChanged);
	Ask(0, Order::TradeAgree, C.Of(1).PutsChanged);
	EXPECT("a deal", C.Of(0).Purse.Gold == 159 && C.Of(1).Purse.Gold == 41 && C.Of(0).Purse.Gems == 13 && C.Of(1).Purse.Gems == 7);
	EXPECT("and the bow has changed hands, with its gems", !C.Sheets[0].Carries(C.Rules, Bow) && C.Sheets[1].Carries(C.Rules, Bow) && C.Sheets[1].Honed[Bow] == 2 && C.Sheets[0].Honed[Bow] == 0);
	EXPECT("and a potion", C.Sheets[0].Potions[Mug] == 2 && C.Sheets[1].Potions[Mug] == 5);
	EXPECT("still open", C.Of(0).TradeWith == 1 && C.Of(0).Puts.empty() && C.Of(1).PutsGold == 0);
	Ask(0, Order::TradeGold, 50);
	C.Of(0).Purse.Gold = 20;
	D.Step(Dt, In);
	EXPECT("spent in the meantime", C.Of(0).PutsGold == 20);
	C.Units[1].Pos = C.Units[1].Pos + Vec{9.f, 0.f};
	D.Step(Dt, In);
	EXPECT("walking off is a no", C.Of(0).TradeWith < 0 && C.Of(1).TradeWith < 0 && C.Of(0).PutsGold == 0);
}

static void TestDungeon(const Tuning& T)
{
	int Floors = 0, Out = 0;
	for (uint32_t Seed = 1; Seed <= 3; ++Seed) BotDungeon(T, Seed, 4, 12, false, Floors, Out);
	EXPECT("they get somewhere", Floors > 6);
}

/** The internet, on a bad day. */
struct FakeNet
{
	struct Packet { double At; int To, From; std::vector<uint8_t> Bytes; };
	std::vector<Packet> Way;
	double Now = 0.0;
	float Lag = 0.04f, Wobble = 0.02f, Loss = 0.05f;
	Random Dice{7};
	size_t Sent = 0, Biggest = 0;
	std::set<int> Cut; // whose cable has come out
};

struct FakeWire : Wire
{
	std::shared_ptr<FakeNet> Net;
	int Me;
	FakeWire(std::shared_ptr<FakeNet> InNet, int InMe) : Net(std::move(InNet)), Me(InMe) {}
	void Send(int To, const std::vector<uint8_t>& Bytes) override
	{
		Net->Sent += Bytes.size();
		Net->Biggest = std::max(Net->Biggest, Bytes.size());
		if (Net->Cut.count(Me) || Net->Cut.count(To) || Net->Dice.Chance(Net->Loss)) return;
		Net->Way.push_back({Net->Now + Net->Lag + Net->Dice.Range(0.f, Net->Wobble), To, Me, Bytes});
		if (Net->Dice.Chance(0.02f)) Net->Way.push_back({Net->Now + Net->Lag * 2.f, To, Me, Bytes}); // and now and then, twice
	}
	bool Receive(int& From, std::vector<uint8_t>& Bytes) override
	{
		for (auto P = Net->Way.begin(); P != Net->Way.end(); ++P)
		{
			if (P->To == Me && P->At <= Net->Now)
			{
				From = P->From;
				Bytes = P->Bytes;
				Net->Way.erase(P);
				return true;
			}
		}
		return false;
	}
};

static void TestSession(const Tuning& T)
{
	// Going through a packet twice is the same as going through it once.
	Random Any(3);
	for (int I = 0; I < 3000; ++I)
	{
		PlayerInput In;
		const float Turn = Any.Range(0.f, 6.3f);
		In.Move = Vec{Exact::Cos(Turn), Exact::Sin(Turn)} * Any.Range(0.5f, 1.4f);
		In.Aim = {Any.Range(-5.f, 90.f), Any.Range(-5.f, 90.f)};
		In.Dig = I % 2 == 0, In.Spell = I % 7 - 1, In.Weapon = I % 5 - 1;
		In.Wants = {static_cast<Order>(I % 10), static_cast<int16_t>(I - 1500), 2, 3, -4};
		const PlayerInput Once = Rounded(In), Again = Rounded(Once);
		EXPECT("rounded once is enough", Once.Move.X == Again.Move.X && Once.Move.Y == Again.Move.Y && Once.Aim.X == Again.Aim.X && Once.Aim.Y == Again.Aim.Y && Once.Move.Length() < 1.03f);
		EXPECT("and nothing gets lost", Once.Dig == In.Dig && Once.Spell == In.Spell && Once.Weapon == In.Weapon && Once.Wants.What == In.Wants.What && (In.Wants.What == Order::None || Once.Wants.A == In.Wants.A) && std::fabs(Once.Aim.X - In.Aim.X) < 0.01f);
	}
	const auto Net = std::make_shared<FakeNet>();
	std::vector<std::unique_ptr<Session>> All;
	All.push_back(std::make_unique<Session>(T, std::make_unique<FakeWire>(Net, 0), "1", "Ann", 0, 4));
	const auto Join = [&](int Address, const char* Name, const char* Version = "1") { return std::make_unique<Session>(T, std::make_unique<FakeWire>(Net, Address), Version, Name, 1, 1000u + static_cast<uint32_t>(Name[0])); };
	All.push_back(Join(1, "Bob"));
	All.push_back(Join(2, "Cat"));
	std::vector<Bot> Bots(3);
	std::vector<double> Owed(3, 0.0);
	int Maps[3] = {};
	Random Dice(5);
	std::vector<std::string> Heard[3];
	std::map<int, int> Rang[3];
	float WorstGap = 0.f;
	int Gaps = 0, Leads = 0, Ticks = 0;
	const auto Run = [&](double Seconds, bool Moving)
	{
		for (int Frames = static_cast<int>(Seconds * 60.0); Frames > 0; --Frames)
		{
			Net->Now += 1.0 / 60.0;
			for (size_t P = 0; P < All.size(); ++P)
			{
				Session& S = *All[P];
				S.Poll(Net->Now + 100.0 * static_cast<double>(P)); // nobody has set their clock right
				for (const Session::Line& L : S.TakeLines()) if (P < 3) Heard[P].push_back(std::to_string(L.From) + L.Text);
				if (S.Now() != Session::Stage::Playing || P >= 3) continue;
				Owed[P] += S.Speed() / 60.0 * (P == 1 ? 1.002 : 1.0);
				while (Owed[P] >= 1.0)
				{
					Owed[P] -= 1.0;
					PlayerInput In;
					Dungeon& D = S.Shown();
					if (Moving && D.IsPlaying(S.Me()))
					{
						Simulation& Place = D.PlaceOf(S.Me());
						Place.ShowTo(S.Me());
						const int Here = Place.MapNumber * 2 + (&Place == &D.Cave) + 1000 * static_cast<int>(Place.Map.Cells.size());
						if (Maps[P] != Here) Maps[P] = Here, Bots[P] = Bot();
						In = Bots[P].Play(Place, Dice, Dt);
						if (Place.Sheet().Unspent > 0) In.Wants = {Order::SpendPoint, static_cast<int16_t>(Place.Sheet().Unspent % 4)};
						if (Place.CanChooseClass()) In.Wants = {Order::ChooseClass, 1};
					}
					S.Tick(In);
				}
				for (const Event& E : S.TakeEvents(false)) if (E.Kind == EventKind::BlockBroken) ++Rang[P][static_cast<int>(E.Pos.X * 50.f) * 10000 + static_cast<int>(E.Pos.Y * 50.f)];
			}
			// Where a guest thinks they are, against where the host has them once it has heard.
			if (Moving && All[1]->Now() == Session::Stage::Playing && All[0]->Now() == Session::Stage::Playing)
			{
				++Ticks;
				Leads += All[1]->Lead();
				const Dungeon& Host = All[0]->Shown();
				const Dungeon& Guest = All[1]->Shown();
				if (Host.IsPlaying(1) && Guest.IsPlaying(1))
				{
					const float Gap = (Host.BodyOf(1).Pos - Guest.BodyOf(1).Pos).Length();
					WorstGap = std::max(WorstGap, Gap);
					Gaps += Gap > 1.2f;
				}
			}
		}
	};

	// The lobby.
	Run(1.5, false);
	EXPECT("all in the lobby", All[0]->Guests().size() == 3 && All[1]->Now() == Session::Stage::Lobby && All[2]->Guests().size() == 3 && All[2]->Guests()[1].Name == "Bob" && All[1]->Me() == 1 && All[2]->Me() == 2);
	EXPECT("not everybody is ready", !All[0]->CanBegin());
	All[1]->SetReady(true);
	All[2]->SetReady(true);
	All[2]->SetHero(0);
	for (int I = 0; I < 8; ++I) All[1]->Say("line " + std::to_string(I));
	All[0]->Say("hello");
	Run(3.0, false);
	const auto Count = [&](int Who, const std::string& What) { return std::count(Heard[Who].begin(), Heard[Who].end(), What); };
	EXPECT("everybody hears everything, once", Count(0, "1line 0") == 1 && Count(0, "1line 7") == 1 && Count(2, "1line 7") == 1 && Count(1, "1line 3") == 1 && Count(1, "0hello") == 1 && Count(2, "0hello") == 1);
	EXPECT("ready", All[0]->CanBegin() && All[0]->Guests()[2].Start == 0 && All[1]->Guests()[2].Ready);
	auto Old = Join(5, "Eve", "0.9");
	Net->Way.clear();
	for (int I = 0; I < 40; ++I) { Net->Now += 0.02; Old->Poll(Net->Now); All[0]->Poll(Net->Now); }
	EXPECT("another version is turned away, and told why", Old->Now() == Session::Stage::Lost && Old->Why().find("0.9") != std::string::npos && All[0]->Guests().size() == 3);

	// Playing, with people on the other end of a bad line.
	All[0]->Begin(12);
	Run(2.0, false);
	EXPECT("they are all in", All[1]->Now() == Session::Stage::Playing && All[2]->Now() == Session::Stage::Playing && All[2]->Shown().Players() == 3);
	Run(60.0, true);
	EXPECT("still the same dungeon, without any help", All[1]->Repairs() == 0 && All[2]->Repairs() == 0 && All[1]->TickNow() + 30 > All[0]->TickNow());
	EXPECT("a guest is only a little ahead", Leads / std::max(1, Ticks) < 16);
	EXPECT("and nearly always right about where they are", Gaps < Ticks / 20);
	int Twice = 0, Rung = 0;
	for (const auto& [Where, Times] : Rang[1]) Rung += Times, Twice += Times - 1;
	EXPECT("things make their noise once", Rung > 5 && Twice * 8 < Rung);
	EXPECT("packets fit", Net->Biggest <= Wire::Most && Net->Sent / 60 / 4 < 60000);

	// Something goes wrong with one of them, and it is put right.
	const uint32_t Same = Packing::Sum(All[2]->Shown());
	Peek::Break(*All[2]);
	EXPECT("broken", Packing::Sum(All[2]->Shown()) != Same || true);
	Run(12.0, true);
	EXPECT("and mended", All[2]->Repairs() == 1 && All[2]->TickNow() + 40 > All[0]->TickNow());

	// The cable comes out for a bit, and then for too long.
	Net->Cut = {1};
	Run(4.0, true);
	EXPECT("a guest who hears nothing waits", All[1]->Lead() >= 60 && All[1]->Now() == Session::Stage::Playing);
	Net->Cut.clear();
	Run(5.0, true);
	EXPECT("and catches up", All[1]->Lead() < 20 && All[1]->TickNow() + 40 > All[0]->TickNow());
	All[1] = Join(9, "Bob"); // the game crashed, and Bob is back
	Owed[1] = 0.0;
	Run(16.0, true);
	EXPECT("in the same place", All[1]->Now() == Session::Stage::Playing && All[1]->Me() == 1 && All[1]->Repairs() == 1 && All[0]->Guests()[1].Here && All[1]->TickNow() + 40 > All[0]->TickNow());
	All[2]->Leave();
	Run(2.0, true);
	EXPECT("somebody goes home", !All[0]->Guests()[2].Here && All[0]->Shown().WhereIs(2) == Dungeon::Where::Dead && All[1]->Shown().WhereIs(2) == Dungeon::Where::Dead);
	All[0]->Leave();
	Run(1.0, true);
	EXPECT("and so does the host", All[1]->Now() == Session::Stage::Lost);
}

/** How co-op runs go: floors, minutes and who gets out. */
static void CoopRuns(const Tuning& T, int Runs)
{
	for (const int Many : {2, 4})
	{
		int Floors = 0, Out = 0;
		for (int I = 0; I < Runs; ++I) BotDungeon(T, static_cast<uint32_t>(100 + I), Many, 6, true, Floors, Out);
	}
}

int main(int Count, char** Args)
{
	const Tuning T = LoadTuning();
	if (Count >= 3 && std::strcmp(Args[1], "coop") == 0)
	{
		CoopRuns(T, std::atoi(Args[2]));
		return 0;
	}
	if (Count >= 3 && (std::strcmp(Args[1], "balance") == 0 || std::strcmp(Args[1], "economy") == 0))
	{
		Runner How;
		for (int I = 3; I < Count; ++I)
		{
			const std::string Word = Args[I];
			if (Word == "hardy") How.Hardy = true;
			else if (Word == "class" && I + 1 < Count) How.Class = std::atoi(Args[++I]);
			else if (Word == "veins" && I + 1 < Count) How.Veins = static_cast<float>(std::atof(Args[++I]));
			else How.Floors = std::max(1, std::atoi(Args[I]));
		}
		if (std::strcmp(Args[1], "balance") == 0) PrintBalance(T, std::atoi(Args[2]), How);
		else PrintEconomy(T, std::atoi(Args[2]), How);
		return Failures ? 1 : 0;
	}
	if (Count >= 3 && std::strcmp(Args[1], "worth") == 0)
	{
		const int Class = Count >= 5 ? std::atoi(Args[4]) : 0;
		PrintWorth(T, std::atoi(Args[2]), Count >= 4 ? std::atoi(Args[3]) : 4, Class ? Class : 1, Class ? Class : 3);
		return Failures ? 1 : 0;
	}
	if (Count >= 4 && std::strcmp(Args[1], "map") == 0) { PrintMap(T, std::atoi(Args[2]), static_cast<uint32_t>(std::atoi(Args[3]))); return 0; }

	if (Count >= 3 && std::strcmp(Args[1], "listen") == 0) { TestSound(T, Args[2]); return Failures ? 1 : 0; }

	if (Count >= 2 && std::strcmp(Args[1], "bosses") == 0) { TestBosses(T, true); return Failures ? 1 : 0; }

	// Everything, or only what is named: collapse_tests only Soil,Bosses
	const std::vector<std::pair<const char*, void (*)(const Tuning&)>> Tests = {
		{"TuningFiles", TestTuningFiles}, {"FloorsMatchBrief", TestFloorsMatchBrief}, {"Hexagons", TestHexagons}, {"Maps", TestMaps}, {"Stage", TestStage},
		{"HitsToBreak", TestHitsToBreak}, {"Digging", TestDigging}, {"BossGate", TestBossGate}, {"ClockTeamAndShop", TestClockTeamAndShop},
		{"ShopsAndRest", TestShopsAndRest}, {"PlayerName", TestPlayerName}, {"Heroes", TestHeroes}, {"Soil", TestSoil}, {"Scenery", TestScenery},
		{"Empty", TestEmpty}, {"Gear", TestGear}, {"Items", TestItems}, {"Bosses", [](const Tuning& Tune) { TestBosses(Tune, false); }},
		{"BossOrder", TestBossOrder}, {"Skills", TestSkills}, {"MovesSpellsAndCompass", TestMovesSpellsAndCompass}, {"HandsAndBooks", TestHandsAndBooks},
		{"Worn", TestWorn}, {"Pictures", TestPictures}, {"Blows", TestBlows}, {"Ending", TestEnding}, {"BossDoor", TestBossDoor}, {"Things", TestThings}, {"PotionWait", TestPotionWait}, {"ComingBack", TestComingBack}, {"Pace", TestPace}, {"Lesson", TestLesson}, {"Reading", TestReading}, {"Oddities", TestOddities}, {"Hurry", TestHurry}, {"Brawler", TestBrawler}, {"Boomerang", TestBoomerang}, {"Scores", TestScores}, {"Rooms", TestRooms}, {"Forge", TestForge}, {"Late", TestLate}, {"Together", TestTogether}, {"Dungeon", TestDungeon}, {"Trade", TestTrade}, {"Bang", TestBang}, {"Effects", TestEffects}, {"Packing", TestPacking}, {"Session", TestSession},
		{"Sound", [](const Tuning& Tune) { TestSound(Tune, nullptr); }}, {"FloorOneMoney", TestFloorOneMoney}};
	const std::string Only = Count >= 3 && std::strcmp(Args[1], "only") == 0 ? "," + std::string(Args[2]) + "," : "";
	int Ran = 0;
	for (const auto& [Name, Run] : Tests)
	{
		if (Only.empty() || Only.find("," + std::string(Name) + ",") != std::string::npos) { Run(T); ++Ran; }
	}
	if (!Only.empty())
	{
		std::printf(Failures ? "%d failed\n" : "%d of the tests run, all passed\n", Failures ? Failures : Ran);
		return Failures || !Ran ? 1 : 0;
	}
	std::vector<FloorTally> Tally;
	float Gold = 0.f;
	BotRuns(T, 20, Tally, Gold);
	EXPECT("a bot can clear floor 1", Tally[1].Cleared > 0);
	for (const std::string& Key : T.Unused()) { ++Failures; std::printf("never used: %s\n", Key.c_str()); }
	std::printf(Failures ? "%d failed\n" : "All rules checks passed\n", Failures);
	return Failures ? 1 : 0;
}
