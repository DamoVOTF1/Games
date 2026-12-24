// Checks the rules of the game, then lets a bot play whole runs.
//   collapse_tests              run the checks
//   collapse_tests balance 200  bot results per floor over 200 runs
//   collapse_tests map 7 3      print floor 7 with seed 3
#include "Bot.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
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
			EXPECT("exit is far from start", (M.Exit - M.Start).Length() >= 0.55f * static_cast<float>(M.Size));
			for (const Arena& A : M.Arenas)
			{
				EXPECT("each gate has three cells", A.GateCells.size() == 3);
				// With the gate shut, nothing inside can walk out.
				FloorMap Shut = M;
				for (Arena& Room : Shut.Arenas) Room.State = ArenaState::Sealed;
				const std::vector<int> Walk = Shut.WalkDistances({A.Center()});
				bool Leak = false;
				for (size_t I = 0; I < Walk.size(); ++I) Leak = Leak || (Walk[I] >= 0 && Shut.Cells[I].Arena < 0);
				EXPECT("sealed room has no way out", !Leak);
			}
			for (size_t I = 0; I < M.Cells.size(); ++I)
			{
				Total += 1.f;
				Blocks += M.Solid(static_cast<int>(I) % M.Size, static_cast<int>(I) / M.Size) ? 1.f : 0.f;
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

static void TestDigging(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(3, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	const int Block = S.Map.IndexAt(S.Leader().Pos + Vec{1.f, 0.f});
	S.Map.Cells[Block].Kind = Tile::Gold;
	S.Map.Cells[Block].Health = 50.f;
	PlayerInput In;
	In.Attack = true;
	In.Aim = S.Map.CenterOf(Block);
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("pickaxe breaks a block", S.Map.Cells[Block].Kind == Tile::Floor);
	EXPECT("gold block pays out", S.Purse.Gold == 12);
	S.Map.Cells[Block].Kind = Tile::Bedrock;
	for (int I = 0; I < 180; ++I) S.Step(Dt, In);
	EXPECT("bedrock cannot be dug", S.Map.Cells[Block].Kind == Tile::Bedrock);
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
		const Vec Inside = Room.Center() + Vec{3.f, 3.f};
		const Vec Before = S.Leader().Pos;
		S.Units[0].Pos = Inside;
		for (int I = 0; I < 4 * 60; ++I) S.Step(Dt, {});
		EXPECT("gate still open after 4 seconds", Room.State == ArenaState::Closing);
		S.Units[0].Pos = Before;
		S.Step(Dt, {});
		EXPECT("stepping out cancels the seal", Room.State == ArenaState::Open);
		S.Units[0].Pos = Inside;
		for (int I = 0; I < 5 * 60 + 5; ++I) S.Step(Dt, {});
		EXPECT("gate seals after 5 seconds", Room.State == ArenaState::Sealed);
		for (int H = 0; H < S.HeroCount(); ++H) EXPECT("whole team is inside", S.Map.ArenaAt(S.Units[H].Pos) == 0);
		if (Floor == 10) EXPECT("last exit is locked", !S.ExitOpen());
		const int Gold = S.Purse.Gold;
		for (Unit& U : S.Units) if (U.Kind == UnitKind::Boss) U.Health = 1.f;
		PlayerInput In;
		In.Attack = true;
		for (int I = 0; I < 1200 && Room.State == ArenaState::Sealed; ++I)
		{
			for (Unit& U : S.Units) if (U.Kind == UnitKind::Hero) U.Health = U.MaxHealth; else In.Aim = U.Pos;
			In.Move = In.Aim - S.Leader().Pos;
			S.Step(Dt, In);
		}
		EXPECT("gate opens when the boss dies", Room.State == ArenaState::Cleared);
		EXPECT("boss pays out", S.Purse.Gold > Gold && S.Purse.Gems >= 2);
		EXPECT("exit is open", S.ExitOpen());
	}
}

static void TestClockTeamAndShop(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(2, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	EXPECT("team of three", S.HeroCount() == 3);
	for (int I = 0; I < 181 * 60 && S.State == Phase::Playing; ++I) S.Step(Dt, {});
	EXPECT("running out of time loses the run", S.State == Phase::Lost);

	S.StartRun(2, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	S.Purse.Gold = 1000;
	S.Purse.Gems = 10;
	S.Units[0].Pos = S.Map.Exit;
	S.Step(Dt, {});
	EXPECT("exit leads to the shop", S.State == Phase::Shop);
	const int Gold = S.Purse.Gold;
	int Armour = 0, Glass = 0;
	for (int I = 0; I < static_cast<int>(S.Purse.Shop.size()); ++I)
	{
		if (S.Purse.Shop[I].Id == "Armour") Armour = I;
		if (S.Purse.Shop[I].Id == "Hourglass") Glass = I;
	}
	const int Price = S.Purse.Shop[Armour].GoldPrice();
	EXPECT("can buy", S.Purse.Buy(Armour) && S.Purse.Buy(Glass));
	EXPECT("price is taken", S.Purse.Gold == Gold - Price);
	EXPECT("price goes up", S.Purse.Shop[Armour].GoldPrice() > Price);
	const float Health = S.Units[0].MaxHealth;
	S.NextFloor();
	EXPECT("armour adds health", S.Units[0].MaxHealth > Health);
	EXPECT("hourglass adds time", std::fabs(S.TimeLeft - 210.f) < 0.01f);

	S.StartRun(4, 1);
	SkipTo(S, 10);
	for (Arena& A : S.Map.Arenas) A.State = ArenaState::Cleared;
	S.Units[S.Controlled].Pos = S.Map.Exit;
	S.Step(Dt, {});
	EXPECT("leaving floor 10 wins", S.State == Phase::Won);
}

static void TestDodgeReviveAndCompass(const Tuning& T)
{
	Simulation S(T);
	S.StartRun(6, 0);
	S.Units.resize(static_cast<size_t>(S.HeroCount()));
	PlayerInput In;
	In.Move = {1.f, 0.f};
	In.Dodge = true;
	const Vec Before = S.Leader().Pos;
	S.Step(Dt, In);
	EXPECT("dodge is faster than running", (S.Leader().Pos - Before).Length() > 0.15f);

	// A slam on the player: control passes to a companion and the fallen hero gets back up.
	for (int I = 0; I < 60; ++I) S.Step(Dt, {});
	Slam Hit;
	Hit.Pos = S.Leader().Pos;
	Hit.Radius = 0.05f;
	Hit.Damage = 9999.f;
	S.Slams.push_back(Hit);
	S.Step(Dt, {});
	EXPECT("player's hero falls", !S.Units[0].Alive);
	EXPECT("control moves to a companion", S.State == Phase::Playing && S.Controlled != 0 && S.Leader().Alive);
	for (int I = 0; I < 13 * 60; ++I) S.Step(Dt, {});
	EXPECT("fallen hero is revived", S.Units[0].Alive);

	Vec Way;
	S.StartRun(6, 0);
	const bool Early = S.Compass(Way);
	S.TimeLeft = 1.f;
	EXPECT("compass finds the exit late on", S.Compass(Way) && !Early);
	EXPECT("compass points the right way", Way.Dot((S.Map.Exit - S.Leader().Pos).Unit()) > 0.99f);
}

struct FloorTally { int Played = 0, Cleared = 0, TimedOut = 0, Bosses = 0; float Seconds = 0.f; };

/** Bot runs. Returns how many were won; checks nothing gets stuck in a wall along the way. */
static int BotRuns(const Tuning& T, int Runs, std::vector<FloorTally>& Tally, float& Gold)
{
	int Won = 0;
	Tally.assign(11, FloorTally());
	for (int Run = 0; Run < Runs; ++Run)
	{
		Simulation S(T);
		Random Rng(static_cast<uint32_t>(Run) + 900);
		S.StartRun(static_cast<uint32_t>(Run) + 1, Run % 3);
		Bot Player;
		while (S.State == Phase::Playing || S.State == Phase::Shop)
		{
			if (S.State == Phase::Shop)
			{
				Bot::Spend(S);
				S.NextFloor();
				Player = Bot();
			}
			// Fights the boss on every third run, and always where the exit is locked.
			Player.FightBosses = S.Plan.ExitLocked || Run % 3 == 0;
			FloorTally& F = Tally[S.Plan.Number];
			++F.Played;
			while (S.State == Phase::Playing)
			{
				S.Step(Dt, Player.Play(S, Rng, Dt));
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
	std::printf("floor  played  cleared  out of time  bosses beaten  average seconds\n");
	for (int F = 1; F <= 10; ++F)
	{
		const FloorTally& R = Tally[F];
		if (R.Played) std::printf("%5d  %6d  %6d%%  %11d  %13d  %15.0f\n", F, R.Played, 100 * R.Cleared / R.Played, R.TimedOut, R.Bosses, R.Seconds / static_cast<float>(R.Played));
	}
	std::printf("runs won: %d of %d, average gold earned %.0f\n", Won, Runs, Gold / static_cast<float>(Runs));
}

static void PrintMap(const Tuning& T, int Floor, uint32_t Seed)
{
	Random Rng(Seed);
	const FloorMap M = FloorMap::Generate(T, FloorPlan::Read(T, Floor), Rng);
	for (int Y = 0; Y < M.Size; ++Y)
	{
		for (int X = 0; X < M.Size; ++X)
		{
			const int I = M.Index(X, Y);
			std::putchar(I == M.IndexAt(M.Start) ? 'S' : " #$*%=~E"[static_cast<int>(M.Cells[I].Kind)]);
		}
		std::putchar('\n');
	}
}

int main(int Count, char** Args)
{
	const Tuning T = LoadTuning();
	if (Count >= 3 && std::strcmp(Args[1], "balance") == 0) { PrintBalance(T, std::atoi(Args[2])); return Failures ? 1 : 0; }
	if (Count >= 4 && std::strcmp(Args[1], "map") == 0) { PrintMap(T, std::atoi(Args[2]), static_cast<uint32_t>(std::atoi(Args[3]))); return 0; }

	TestTuningFiles(T);
	TestFloorsMatchBrief(T);
	TestMaps(T);
	TestDigging(T);
	TestBossGate(T);
	TestClockTeamAndShop(T);
	TestDodgeReviveAndCompass(T);
	std::vector<FloorTally> Tally;
	float Gold = 0.f;
	BotRuns(T, 12, Tally, Gold);
	EXPECT("a bot can clear floor 1", Tally[1].Cleared > 0);
	for (const std::string& Key : T.Unused()) { ++Failures; std::printf("never used: %s\n", Key.c_str()); }
	std::printf(Failures ? "%d failed\n" : "All rules checks passed\n", Failures);
	return Failures ? 1 : 0;
}
