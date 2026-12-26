// Checks the rules of the game, then lets a bot play whole runs.
//   collapse_tests              run the checks
//   collapse_tests balance 200  bot results per floor over 200 runs
//   collapse_tests bosses       how long each boss lasts (gives their weaknesses away)
//   collapse_tests map 7 3      print floor 7 with seed 3
//   collapse_tests listen a.wav records what a player would hear: a bot digging and fighting, a boss, and a rest
#include "Bot.h"
#include "Characters/SteamName.h"
#include "Gameplay/Stage.h"
#include "Sound/Soundscape.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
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

/** Puts the simulation on a later floor by walking the leader onto each exit. */
static void SkipTo(Simulation& S, int Floor)
{
	while (S.Plan.Number < Floor)
	{
		S.Units[S.Controlled].Pos = S.Map.Exit;
		S.Step(Dt, {});
		S.NextFloor();
	}
}

static void TestTuningFiles(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(1, 0);
	SkipTo(S, 10);
	for (const std::string& Key : T.Missing()) { std::printf("missing: %s\n", Key.c_str()); }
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
			EXPECT("start is open", !M.SolidAt(M.Start));
			EXPECT("exit exists", M.Cells[M.IndexAt(M.Exit)].Kind == Tile::Exit);
			EXPECT("exit is far from start", (M.Exit - M.Start).Length() >= 0.55f * M.Extent());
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
	EXPECT("gold block pays out", S.Purse.Gold == 12);
	S.Map.Cells[Block].Kind = Tile::Bedrock;
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("bedrock cannot be dug", S.Map.Cells[Block].Kind == Tile::Bedrock);
	S.Map.Cells[Block].Kind = Tile::Rock;
	S.Map.Cells[Block].Health = 8.f;
	In.Dig = false;
	In.Attack = true;
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("the weapon does not dig", S.Map.Cells[Block].Kind == Tile::Rock);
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
		EXPECT("gate still open after 4 seconds", Room.State == ArenaState::Closing);
		S.Units[0].Pos = Before;
		S.Step(Dt, {});
		EXPECT("stepping out cancels the seal", Room.State == ArenaState::Open);
		S.Units[0].Pos = Inside;
		for (int I = 0; I < 5 * 60 + 5; ++I) S.Step(Dt, {});
		EXPECT("gate seals after 5 seconds", Room.State == ArenaState::Sealed);
		for (int H = 0; H < S.HeroCount(); ++H) EXPECT("whole team is inside", S.Map.ArenaAt(S.Units[H].Pos) == 0);
		EXPECT("nothing is announced before the gate seals", !Warned);
		if (Floor == 10) EXPECT("last exit is locked", !S.ExitOpen());
		const int Gold = S.Purse.Gold;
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
		EXPECT("boss gives an item", S.Sheet().Found.size() == 1 && S.LastItem >= 0);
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
	S.Units[0].Pos = S.Map.Exit;
	S.Step(Dt, {});
	EXPECT("exit leads to the rest area", S.State == Phase::Rest && S.Plan.Number == 1);
	const int Gold = S.Purse.Gold;
	EXPECT("the keeper sells potions and nothing that makes you stronger", S.Purse.Shop.size() == 1 && S.Purse.Shop[0].Id == "Potion");
	const int Had = S.Purse.Owned("Potion");
	EXPECT("can buy", S.BuyFromKeeper(0) && S.Purse.Owned("Potion") == Had + 1 && S.Purse.Gold == Gold - S.Purse.Shop[0].GoldPrice());
	while (S.BuyFromKeeper(0)) {}
	EXPECT("up to as many as you can carry", S.Purse.Owned("Potion") == S.Purse.Shop[0].Max);
	S.NextFloor();
	EXPECT("each floor has its own time", S.TimeLeft == S.Plan.TimeLimit);

	S.StartRun(4, 1);
	SkipTo(S, 10);
	for (Arena& A : S.Map.Arenas) A.State = ArenaState::Cleared;
	S.Units[S.Controlled].Pos = S.Map.Exit;
	S.Step(Dt, {});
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
		const Vec Start = S.Map.Start;
		Check("floor 1 has a shop");
		EXPECT("not far from the start", (S.ShopAt - Start).Length() < 20.f && S.Map.ExitReachable());
		PlayerInput Buy;
		Buy.Use = true;
		S.Units[0].Pos = S.Wares[2].Pos + Vec{-0.6f, -0.6f};
		S.Step(Dt, Buy);
		EXPECT("no money, no goods", !S.Wares[2].Sold && S.Sheet().Found.empty());
		S.Purse.Gold = 1000;
		S.Purse.Gems = 10;
		S.Step(Dt, Buy);
		EXPECT("money buys it", S.Wares[2].Sold && S.Sheet().Found.size() == 1 && S.Purse.Gold == 1000 - S.Wares[2].Gold);
		EXPECT("once", !S.BuyWare(2) && S.WareAt() != 2);

		S.Units[0].Pos = S.Map.Exit;
		const int Here = S.MapNumber;
		S.Step(Dt, {});
		EXPECT("then there is somewhere to rest", S.State == Phase::Rest && S.MapNumber == Here + 1);
		const Vec In = S.Leader().Pos;
		EXPECT("the way out of it is open", S.Map.WalkDistances({In})[S.Map.IndexAt(S.Map.Exit)] > 0);
		Check("the rest area has a shop");
		for (const Ware& W : S.Wares) EXPECT("with nothing you have had", W.Item != S.Sheet().Found[0]);
		const float Clock = S.TimeLeft;
		S.Units[0].Health = 1.f;
		S.Units[0].Pos = S.Map.Posts[0].Pos + Vec{-1.f, -1.f};
		for (int I = 0; I < 60 * 12; ++I) S.Step(Dt, {});
		EXPECT("the fire heals you and the clock stands still", S.Leader().Health == S.Leader().MaxHealth && S.TimeLeft == Clock && S.State == Phase::Rest);
		S.Units[0].Pos = S.Map.Exit;
		S.Step(Dt, {});
		EXPECT("and the way out leads down", S.State == Phase::Playing && S.Plan.Number == 2 && S.MapNumber == Here + 2 && !S.HasShop);
	}
}

static void TestPlayerName(const Tuning& T)
{
	const std::string File = "\"users\"\n{\n\t\"76561197960265729\"\n\t{\n\t\t\"AccountName\"\t\t\"secretlogin\"\n\t\t\"PersonaName\"\t\t\"One \\\"Ace\\\" {x}\"\n\t\t\"MostRecent\"\t\t\"0\"\n\t}\n"
		"\t\"76561197960265730\"\n\t{\n\t\t\"AccountName\"\t\t\"otherlogin\"\n\t\t\"PersonaName\"\t\t\"D\xc3\xa1mo\"\n\t\t\"mostrecent\"\t\t\"1\"\n\t}\n}\n";
	EXPECT("finds the player by number", SteamNameIn(File, "76561197960265729") == "One \"Ace\" {x}");
	EXPECT("or whoever was last on Steam", SteamNameIn(File, "") == "D\xc3\xa1mo" && SteamNameIn(File, "5") == "D\xc3\xa1mo");
	EXPECT("and gives nothing rather than nonsense", SteamNameIn("", "").empty() && SteamNameIn("\"users\" { \"1\" { \"AccountName\" \"a\" } }", "1").empty() && SteamNameIn("}}}\"", "").empty());
	Simulation S(T);
	S.StartRun(1, 1);
	EXPECT("without Steam the heroes have names of their own", S.HeroName() == S.Rules.Starts[1].Name);
	S.PlayerName = "Damo";
	S.StartRun(2, 0);
	EXPECT("with it the player's name stays from run to run", S.HeroName() == "Damo");
}

static void TestHeroes(const Tuning& T)
{
	Simulation S(T);
	EXPECT("male and female to choose from", S.Rules.Starts.size() == 2 && S.Rules.Starts[0].Id == "Male" && S.Rules.Starts[1].Id == "Female");
	const int Male[4] = {3, 3, 2, 2}, Female[4] = {2, 3, 3, 3};
	for (int I = 0; I < 4; ++I) EXPECT("starting stats", S.Rules.Starts[0].Points[I] == Male[I] && S.Rules.Starts[1].Points[I] == Female[I]);

	S.StartRun(6, 1);
	const HeroSheet Woman = S.Sheet();
	EXPECT("a 3 Intelligence start can cast Spark", S.CanCast(0) && !S.CanCast(1));
	S.StartRun(6, 0);
	const HeroSheet Man = S.Sheet();
	EXPECT("a 2 Intelligence start cannot", !S.CanCast(0));
	EXPECT("strength digs faster", Man.Digging > Woman.Digging);
	EXPECT("intelligence gives mana", Woman.MaxMana > Man.MaxMana);
	EXPECT("dexterity gives sprint and quicker jumps", Woman.MaxSprint > Man.MaxSprint && Woman.JumpWait < Man.JumpWait);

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
	EXPECT("three classes", S.Rules.Classes.size() == 4);
	const int Dexterity = S.Sheet().Get(Attribute::Dexterity), Constitution = S.Sheet().Get(Attribute::Constitution);
	EXPECT("archer can be chosen once", S.ChooseClass(2) && !S.ChooseClass(1));
	EXPECT("archer adds dexterity and constitution", S.Sheet().Get(Attribute::Dexterity) > Dexterity && S.Sheet().Get(Attribute::Constitution) > Constitution);
	EXPECT("archer shoots", S.StatsOf(S.Leader()).Projectile > 0.f);
}

static void TestGear(const Tuning& T)
{
	Simulation S(T);
	bool Has[TierCount][4] = {};
	for (const ItemDef& Item : S.Rules.Gear.Items)
	{
		if (Item.Weapon >= 0) Has[static_cast<int>(Item.Rank)][static_cast<int>(S.Rules.Gear.Weapons[Item.Weapon].Kind)] = true;
		bool Useful = Item.Weapon >= 0;
		for (const float Value : Item.Effects) Useful = Useful || Value > 0.f;
		EXPECT("every item does something", Useful);
	}
	for (const auto& Kinds : Has) EXPECT("melee, ranged and staff in each tier", Kinds[1] && Kinds[2] && Kinds[3] && !Kinds[0]);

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
	EXPECT("starts with a pickaxe and nothing else", Hero.Weapons[0] == Gear.FindWeapon("Pickaxe") && Hero.Weapons[1] < 0 && Hero.Charms.empty());
	Hero.Points[0] = 20;
	EXPECT("a pickaxe always does 1 damage", S.StatsOf(S.Leader()).Damage == 1.f && Hero.WeaponDamage(S.Rules, Hero.Weapons[0]) == 1.f);
	Hero.Points[0] = 3;
	EXPECT("every weapon beats the pickaxe", [&] { for (int I = 1; I < static_cast<int>(Gear.Weapons.size()); ++I) if (Hero.WeaponDamage(S.Rules, I) <= 1.f) return false; return true; }());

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
		Grub.Health = 0.5f;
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
	EXPECT("a weapon goes in the next slot", Hero.TakeWeapon(S.Rules, Gear.FindWeapon("LongNight")) == 1);
	PlayerInput In;
	In.Weapon = 1;
	S.Step(Dt, In);
	EXPECT("number keys switch weapon", Hero.Held == 1 && S.StatsOf(S.Leader()).Projectile > 0.f);
	In.Weapon = 3;
	S.Step(Dt, In);
	EXPECT("an empty slot does nothing", Hero.Held == 1);
	Hero.TakeWeapon(S.Rules, Gear.FindWeapon("Worldsplitter"));
	Hero.TakeWeapon(S.Rules, Gear.FindWeapon("StormRod"));
	EXPECT("a full set replaces the weakest", Hero.TakeWeapon(S.Rules, Gear.FindWeapon("Dragonspine")) == 0);
	EXPECT("knows what it carries", Hero.Weapons[0] != Gear.FindWeapon("Pickaxe"));

	const auto Give = [&](const char* Id)
	{
		for (int I = 0; I < static_cast<int>(Gear.Items.size()); ++I) if (Gear.Items[I].Id == Id) Hero.Charms.push_back(I);
		S.Sheets[0].Unspent = 1;
		S.SpendPoint(Attribute::Dexterity);
	};
	const int Hits = S.HitsToBreak();
	Give("DiggersGloves");
	EXPECT("gloves dig faster", S.HitsToBreak() < Hits && Hero.Get(Attribute::Strength) == 4);
	Give("PhoenixFeather");
	for (int Death = 0; Death < 2; ++Death)
	{
		Slam Hit;
		Hit.Pos = S.Leader().Pos;
		Hit.Radius = 1.f;
		Hit.Damage = 9999.f;
		S.Slams.push_back(Hit);
		S.Step(Dt, {});
		EXPECT("phoenix feather saves you once", S.Leader().Alive == (Death == 0));
	}
}

/** Puts a hero of a given level alone with one boss. Returns the seconds the boss lasts, or 999. */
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
	Fighter.SummonIn = 1.f;
	S.Units.resize(1);
	S.Units.push_back(Fighter);
	S.Plan.EnemyPower = 1.f;
	S.TimeLeft = 9999.f;
	S.Units[0].Pos = S.Map.Arenas[0].Center + Vec{2.f, 1.f};
	S.Map.Arenas[0].State = ArenaState::Closing;
	S.Map.Arenas[0].SealIn = 0.f;
	S.Step(Dt, {});
	EXPECT("a card comes up when the fight starts", S.CardFor > 0.f && S.CardBoss == Type && !S.Cast.Bosses[Type].About.empty());
	PlayerInput Away;
	Away.Skip = true;
	S.Step(Dt, Away);
	EXPECT("and can be put away", S.CardFor <= 0.f);
	float Seconds = 0.f;
	for (; Seconds < 200.f; Seconds += Dt)
	{
		const Unit* Foe = nullptr;
		for (const Unit& U : S.Units) if (U.Kind == UnitKind::Boss) Foe = &U;
		if (!Foe || S.State != Phase::Playing) break;
		S.Units[0].Health = S.Units[0].MaxHealth * 0.9f; // this measures the boss, not the hero
		S.Step(Dt, Policy(S, *Foe));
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
		float Plain = 0.f, Easy = 0.f;
		for (uint32_t Seed = 1; Seed <= 6; ++Seed)
		{
			Plain += Duel(T, Boss, Brawl, Seed) / 6.f;
			Easy += Duel(T, Boss, Trick, Seed) / 6.f;
		}
		if (Print) std::printf("%-12s ordinary fight %4.0f s, with its weakness %4.0f s\n", Boss, Plain, Easy);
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
		S.Purse.SetOwned("Potion", 1);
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
	int Swings = 0;
	float Stay = 0.f;
	Report("King", [&](const Simulation& S, const Unit&)
	{
		if (S.TimeLeft > 9998.f)
		{
			Walls.clear();
			At = 0;
			Swings = 0;
			Stay = 0.f;
			for (int I = 0; I < S.Map.Count(); ++I)
			{
				bool Inside = false;
				for (int Side = 0; Side < 6; ++Side)
				{
					const int Next = S.Map.Neighbour(I, Side);
					Inside = Inside || (Next >= 0 && S.Map.Cells[Next].Arena == 0 && S.Map.Cells[Next].Kind == Tile::Floor);
				}
				if (Inside && S.Map.Cells[I].Kind == Tile::Bedrock) Walls.push_back(I);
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
		In.Dig = Off.Length() < 0.4f;
		Swings += S.Leader().SinceDig < 0.001f && In.Dig;
		Stay += Dt;
		if (!Led && (Swings > 0 || Stay > 4.f)) { ++At; Swings = 0; Stay = 0.f; }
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
		S.StartRun(Seed, 0);
		std::vector<int> Met;
		for (int Floor = 1; Floor <= 10; ++Floor)
		{
			SkipTo(S, Floor);
			std::set<int> Here;
			for (const Unit& U : S.Units)
			{
				if (U.Kind != UnitKind::Boss) continue;
				EXPECT("no boss twice on one floor", Here.insert(U.Type).second);
				Met.push_back(U.Type);
				if (S.Cast.Bosses[U.Type].Style != BossStyle::Couch) continue;
				for (const Post& Thing : S.Map.Posts) EXPECT("nothing gives him away beforehand", Thing.Kind != Furniture::Sofa && Thing.Kind != Furniture::Telly);
				EXPECT("with three children in the walls", S.Map.BuriedIn(U.Arena).size() == 3);
				EXPECT("and the way out still open to everyone else", S.Map.ExitReachable());
				// Digging them all out must not open the room.
				FloorMap Dug = S.Map;
				for (Arena& Room : Dug.Arenas) Room.State = ArenaState::Sealed;
				for (const int Wall : Dug.BuriedIn(U.Arena)) Dug.Cells[Wall].Kind = Tile::Floor;
				const std::vector<int> Walk = Dug.WalkDistances({Dug.Arenas[U.Arena].Center});
				bool Leak = false;
				for (int I = 0; I < Dug.Count(); ++I) Leak = Leak || (Walk[I] >= 0 && Dug.Cells[I].Arena < 0);
				EXPECT("and no way out through where they were", !Leak);
			}
			for (const Unit& U : S.Units) EXPECT("nobody starts inside a wall", !S.Map.SolidAt(U.Pos));
		}
		First.insert(Met[0]);
		std::set<int> Early(Met.begin(), Met.begin() + 7);
		EXPECT("all seven come up before any comes back", Early.size() == 7 || Met.size() < 7);
	}
	EXPECT("anyone can come first", First.size() == 7);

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
	EXPECT("he starts on the sofa", S.Units[1].Pose == Posture::Seated && S.Map.Posts.size() == 2 && S.Map.Posts[0].Kind == Furniture::Sofa);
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
	for (const int Cell : S.Map.Near(Home, 8.f)) if (S.Map.Diggable(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
	Unit& Me = S.Units[0];
	Me.Health = Me.MaxHealth;
	Me.Alive = true;
	S.State = Phase::Playing;
	Me.Pos = Home;
	Me.Vel = Vec{};
	Me.AttackIn = Me.JumpFor = Me.JumpIn = Me.StillFor = Me.HeldFor = 0.f;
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
		if (Bow) S.Sheets[0].Held = S.Sheets[0].TakeWeapon(S.Rules, S.Rules.Gear.FindWeapon("LongNight"));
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
			for (const int Cell : Room) if (S.Map.Diggable(Cell)) S.Map.Cells[Cell].Kind = Tile::Floor;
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
	const float Health = S.Leader().Health;
	for (int I = 0; I < 30; ++I) S.Step(Dt, In);
	EXPECT("a jump clears a slam", S.Slams.empty() && S.Leader().Health == Health);
	S.Units[0].JumpIn = 0.f;
	In.Move = {1.f, 0.f};
	S.Step(Dt, In);
	EXPECT("a running jump goes somewhere", S.Leader().Vel.Length() > 5.f);
	In.Move = {};
	for (int I = 0; I < 40; ++I) S.Step(Dt, In);
	S.Units[0].Pos = Home;
	S.Slams.push_back(Hit);
	for (int I = 0; I < 30; ++I) S.Step(Dt, In);
	EXPECT("jump has to recover", S.Leader().Health < Health);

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
		In.Spell = Spell;
		S.Step(Dt, In);
		EXPECT("casting costs mana", S.Sheet().Mana < S.Sheet().MaxMana);
		const SpellKind Kind = S.Rules.Spells[Spell].Kind;
		if (Kind == SpellKind::Heal) EXPECT("heal heals", S.Leader().Health > 30.f);
		if (Kind == SpellKind::Light) EXPECT("flare lights", S.FlareFor > 0.f);
		In.Spell = -1;
		for (int I = 0; I < 30 && S.Units.size() > 1; ++I) S.Step(Dt, In);
		if (Kind == SpellKind::Bolt || Kind == SpellKind::Burst) EXPECT("bolts and bursts hurt", S.Units.back().Health < 5000.f);
	}

	// Lava burns, unless you jump over it.
	S.Units.resize(1);
	S.Units[0].Pos = Home;
	S.Units[0].Health = S.Units[0].MaxHealth;
	S.Map.Cells[S.Map.IndexAt(Home)].Kind = Tile::Pool;
	S.Step(Dt, {});
	EXPECT("lava burns", S.Leader().Health < S.Leader().MaxHealth);

	Vec Way;
	S.StartRun(6, 0);
	const bool Early = S.Compass(Way);
	S.TimeLeft = 1.f;
	EXPECT("compass finds the exit late on", S.Compass(Way) && !Early);
	EXPECT("compass points the right way", Way.Dot((S.Map.Exit - S.Leader().Pos).Unit()) > 0.99f);
}

struct FloorTally { int Played = 0, Cleared = 0, TimedOut = 0, Bosses = 0, Level3 = 0, Level2 = 0, Kills = 0, Items = 0, Armed = 0; float Seconds = 0.f, Level = 0.f; };

/** Bot runs. Returns how many were won; checks nothing gets stuck in a wall along the way. */
static int BotRuns(const Tuning& T, int Runs, std::vector<FloorTally>& Tally, float& Gold)
{
	int Won = 0;
	Tally.assign(11, FloorTally());
	for (int Run = 0; Run < Runs; ++Run)
	{
		Simulation S(T);
		Random Rng(static_cast<uint32_t>(Run) + 900);
		S.StartRun(static_cast<uint32_t>(Run) + 1, Run % 2);
		Bot Player;
		Player.WantedClass = 1 + Run % 3;
		while (S.Walking())
		{
			if (S.State == Phase::Rest)
			{
				Bot::Spend(S);
				S.Units[0].Pos = S.Map.Posts[0].Pos + Vec{-1.f, -1.f};
				for (int I = 0; I < 600; ++I) S.Step(Dt, {}); // sits by the fire
				S.NextFloor();
				Player = Bot();
				Player.WantedClass = 1 + Run % 3;
			}
			FloorTally& F = Tally[S.Plan.Number];
			++F.Played;
			const int KillsBefore = S.Kills;
			while (S.State == Phase::Playing)
			{
				S.Step(Dt, Player.Play(S, Rng, Dt));
				Player.LevelUp(S);
				F.Seconds += Dt;
				for (const Unit& U : S.Units)
				{
					if (U.Alive && S.Map.SolidAt(U.Pos)) { EXPECT("nobody ends up inside a wall", false); }
					if (!std::isfinite(U.Pos.X) || !std::isfinite(U.Health)) { EXPECT("numbers stay finite", false); }
				}
				S.TakeEvents();
				S.TakeChangedCells();
			}
			F.Cleared += S.State != Phase::Lost;
			// Levels of those who got out alive, and everyone's kills.
			if (S.State != Phase::Lost)
			{
				F.Level += static_cast<float>(S.Sheet().Level);
				F.Level2 += S.Sheet().Level >= 2;
				F.Level3 += S.Sheet().Level >= 3;
			}
			F.Kills += S.Kills - KillsBefore;
			F.Items += static_cast<int>(S.Sheet().Found.size());
			F.Armed += S.Sheet().Weapons[S.Sheet().Held] != 0;
			F.TimedOut += S.State == Phase::Lost && S.TimeLeft <= 0.f;
			for (const Arena& A : S.Map.Arenas) F.Bosses += A.State == ArenaState::Cleared;
		}
		Won += S.State == Phase::Won;
		Gold += static_cast<float>(S.Purse.GoldEarned);
	}
	return Won;
}

static void PrintBalance(const Tuning& T, int Runs)
{
	std::vector<FloorTally> Tally;
	float Gold = 0.f;
	const int Won = BotRuns(T, Runs, Tally, Gold);
	std::printf("floor  played  cleared  out of time  bosses beaten  average seconds  kills  leave at level 2+  level 3+  average level leaving  items so far  has more than a pickaxe\n");
	for (int F = 1; F <= 10; ++F)
	{
		const FloorTally& R = Tally[F];
		if (R.Played) std::printf("%5d  %6d  %6d%%  %11d  %13d  %15.0f  %5.1f  %16d%%  %7d%%  %21.1f  %12.1f  %22d%%\n", F, R.Played, 100 * R.Cleared / R.Played, R.TimedOut, R.Bosses, R.Seconds / static_cast<float>(R.Played), static_cast<float>(R.Kills) / static_cast<float>(R.Played),
			100 * R.Level2 / std::max(1, R.Cleared), 100 * R.Level3 / std::max(1, R.Cleared), R.Level / static_cast<float>(std::max(1, R.Cleared)), static_cast<float>(R.Items) / static_cast<float>(R.Played), 100 * R.Armed / R.Played);
	}
	std::printf("runs won: %d of %d, average gold earned %.0f\n", Won, Runs, Gold / static_cast<float>(Runs));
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
	for (const SpellDef& Spell : Simulation(T).Rules.Spells) EXPECT("every spell has a sound", T.Has("Sounds", "Sound." + Spell.Id, "File"));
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

int main(int Count, char** Args)
{
	const Tuning T = LoadTuning();
	if (Count >= 3 && std::strcmp(Args[1], "balance") == 0) { PrintBalance(T, std::atoi(Args[2])); return Failures ? 1 : 0; }
	if (Count >= 4 && std::strcmp(Args[1], "map") == 0) { PrintMap(T, std::atoi(Args[2]), static_cast<uint32_t>(std::atoi(Args[3]))); return 0; }

	if (Count >= 3 && std::strcmp(Args[1], "listen") == 0) { TestSound(T, Args[2]); return Failures ? 1 : 0; }

	if (Count >= 2 && std::strcmp(Args[1], "bosses") == 0) { TestBosses(T, true); return Failures ? 1 : 0; }

	TestTuningFiles(T);
	TestFloorsMatchBrief(T);
	TestHexagons(T);
	TestMaps(T);
	TestStage(T);
	TestHitsToBreak(T);
	TestDigging(T);
	TestBossGate(T);
	TestClockTeamAndShop(T);
	TestShopsAndRest(T);
	TestPlayerName(T);
	TestHeroes(T);
	TestGear(T);
	TestBosses(T, false);
	TestBossOrder(T);
	TestSkills(T);
	TestMovesSpellsAndCompass(T);
	TestSound(T, nullptr);
	std::vector<FloorTally> Tally;
	float Gold = 0.f;
	BotRuns(T, 20, Tally, Gold);
	EXPECT("a bot can clear floor 1", Tally[1].Cleared > 0);
	for (const std::string& Key : T.Unused()) { ++Failures; std::printf("never used: %s\n", Key.c_str()); }
	std::printf(Failures ? "%d failed\n" : "All rules checks passed\n", Failures);
	return Failures ? 1 : 0;
}
