#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	Simulation::Simulation(const Tuning& InTune) : Cast(Roster::Read(InTune)), Tune(InTune)
	{
		FloorCount = FloorPlan::Count(Tune);
		Purse.Reset(Tune);
	}

	const Stats& Simulation::StatsOf(const Unit& U) const
	{
		return U.Kind == UnitKind::Hero ? Cast.Heroes[U.Type] : U.Kind == UnitKind::Enemy ? Cast.Enemies[U.Type] : Cast.Bosses[U.Type];
	}

	int Simulation::XpToLevel() const
	{
		return static_cast<int>(Tune.Number("Gameplay", "Levelling", "FirstLevelXp") *
			std::pow(Tune.Number("Gameplay", "Levelling", "XpGrowth"), static_cast<float>(Level - 1)));
	}

	bool Simulation::Collapsing() const
	{
		return State == Phase::Playing && TimeLeft <= Tune.Number("Gameplay", "Collapse", "Warning");
	}

	bool Simulation::ExitOpen() const
	{
		if (!Plan.ExitLocked)
		{
			return true;
		}
		return std::all_of(Map.Arenas.begin(), Map.Arenas.end(), [](const Arena& A) { return A.State == ArenaState::Cleared; });
	}

	bool Simulation::Compass(Vec& Direction) const
	{
		Vec Goal = Map.Exit;
		if (!ExitOpen())
		{
			// The exit is no use yet, so point at the nearest boss still standing.
			float Nearest = 1e9f;
			for (const Arena& A : Map.Arenas)
			{
				const float D = (A.Center() - Leader().Pos).Length();
				if (A.State != ArenaState::Cleared && D < Nearest)
				{
					Nearest = D;
					Goal = A.Center();
				}
			}
		}
		const Vec Offset = Goal - Leader().Pos;
		Direction = Offset.Unit();
		const float Elapsed = Plan.TimeLimit + ExtraTime - TimeLeft;
		const float Range = Tune.Number("Gameplay", "Compass", "Range") + Elapsed * Tune.Number("Gameplay", "Compass", "GrowthPerSecond");
		return Map.Cells[Map.IndexAt(Goal)].Seen || Offset.Length() <= Range;
	}

	std::vector<Event> Simulation::TakeEvents()
	{
		std::vector<Event> Out;
		Out.swap(Events);
		return Out;
	}

	std::vector<int> Simulation::TakeChangedCells()
	{
		std::vector<int> Out;
		Out.swap(Changed);
		return Out;
	}

	void Simulation::Emit(EventKind Kind, Vec Pos, int Amount)
	{
		Events.push_back({Kind, Pos, Amount});
	}

	void Simulation::Announce(const std::string& Text, float Seconds)
	{
		Banner = Text;
		BannerFor = Seconds;
	}

	// ---- The run ----------------------------------------------------------------

	void Simulation::StartRun(uint32_t Seed, int HeroType)
	{
		Rng = Random(Seed);
		Purse.Reset(Tune);
		Purse.SetOwned("Potion", Tune.Whole("Gameplay", "Potion", "StartWith"));
		Level = 1;
		Xp = 0;
		Kills = 0;
		Units.clear();

		const int Types = static_cast<int>(Cast.Heroes.size());
		Heroes = 1 + std::max(0, std::min(Types - 1, Tune.Whole("Gameplay", "Team", "Companions")));
		for (int I = 0; I < Heroes; ++I)
		{
			Unit U;
			U.Id = NextId++;
			U.Type = (std::max(0, HeroType) + I) % Types;
			RefreshHero(U);
			U.Health = U.MaxHealth;
			Units.push_back(U);
		}
		EnterFloor(1);
	}

	void Simulation::NextFloor()
	{
		if (State == Phase::Shop)
		{
			EnterFloor(Plan.Number + 1);
		}
	}

	void Simulation::EnterFloor(int Number)
	{
		Plan = FloorPlan::Read(Tune, Number);
		Map = FloorMap::Generate(Tune, Plan, Rng);
		ExtraTime = Purse.Bonus("Hourglass");
		Purse.SetOwned("Hourglass", 0);
		TimeLeft = Plan.TimeLimit + ExtraTime;
		Units.resize(static_cast<size_t>(Heroes));
		Shots.clear();
		Slams.clear();
		Arrivals.clear();
		Events.clear();
		Changed.clear();
		Controlled = 0;

		const float Mend = Tune.Number("Gameplay", "BetweenFloors", "Heal");
		for (Unit& U : Units)
		{
			// Keep the share of health lost, so armour bought in the shop helps straight away.
			const float Share = U.Health / U.MaxHealth;
			RefreshHero(U);
			U.Health = U.MaxHealth * std::min(1.f, Share + (1.f - Share) * (Number > 1 ? Mend : 1.f));
			U.Alive = true;
			U.Vel = Vec{};
			U.AttackIn = U.DodgeFor = U.DodgeIn = U.LostFor = 0.f;
		}
		PlaceHeroes(Map.Start);

		for (const Vec& Spot : Map.EnemySpawns)
		{
			Units.push_back(MakeHostile(UnitKind::Enemy, Cast.PickEnemy(Plan.Theme, Rng), Spot));
		}
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			Unit Boss = MakeHostile(UnitKind::Boss, Cast.BossFor(Plan.Theme), Map.Arenas[I].Center());
			Boss.Arena = I;
			Units.push_back(Boss);
		}
		State = Phase::Playing;
		Announce("Floor " + std::to_string(Number) + " - " + BiomeName(Plan.Theme) +
			(Plan.ExitLocked ? ": defeat the boss to open the exit gate" : ": find the exit gate"), 4.f);
		Think();
	}

	void Simulation::PlaceHeroes(Vec Where)
	{
		for (int I = 0; I < Heroes; ++I)
		{
			const float Angle = 2.1f * static_cast<float>(I);
			Units[I].Pos = I == Controlled ? Where : Where + Vec{std::cos(Angle), std::sin(Angle)} * 1.1f;
		}
	}

	Unit Simulation::MakeHostile(UnitKind Kind, int Type, Vec Where)
	{
		Unit U;
		U.Id = NextId++;
		U.Kind = Kind;
		U.Type = Type;
		U.Pos = Where;
		U.Power = Plan.EnemyPower;
		const Stats& S = StatsOf(U);
		U.Health = U.MaxHealth = S.Health * Plan.EnemyPower;
		U.SlamIn = S.SlamEvery * 0.6f;
		U.VolleyIn = S.VolleyEvery * 0.8f;
		U.SummonIn = S.SummonEvery * 0.5f;
		return U;
	}

	void Simulation::RefreshHero(Unit& U) const
	{
		const float Gained = static_cast<float>(Level - 1);
		U.MaxHealth = StatsOf(U).Health * (1.f + Gained * Tune.Number("Gameplay", "Levelling", "HealthPerLevel")) * (1.f + Purse.Bonus("Armour"));
		U.Power = (1.f + Gained * Tune.Number("Gameplay", "Levelling", "DamagePerLevel")) * (1.f + Purse.Bonus("Weapon"));
		U.Health = std::min(U.Health, U.MaxHealth);
	}

	void Simulation::FinishFloor()
	{
		TimeBonus = Purse.EarnGold(Tune, "GoldPerSecondLeft", Plan.Number, TimeLeft);
		State = Plan.Number >= FloorCount ? Phase::Won : Phase::Shop;
	}

	void Simulation::Lose(const std::string& Reason)
	{
		LostReason = Reason;
		State = Phase::Lost;
	}

	// ---- One step ---------------------------------------------------------------

	void Simulation::Step(float Dt, const PlayerInput& Input)
	{
		if (State != Phase::Playing)
		{
			return;
		}
		const bool WasCollapsing = Collapsing();
		TimeLeft -= Dt;
		BannerFor -= Dt;
		if (!WasCollapsing && Collapsing())
		{
			Announce("The cave is collapsing!", 4.f);
		}
		if (TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			Lose("The floor caved in before you reached the exit gate.");
			return;
		}

		ThinkIn -= Dt;
		if (ThinkIn <= 0.f)
		{
			Think();
		}
		RunGates(Dt);

		for (size_t I = 0; I < Units.size() && State == Phase::Playing; ++I)
		{
			Unit& U = Units[I];
			U.AttackIn -= Dt;
			U.HealIn -= Dt;
			U.DodgeIn -= Dt;
			U.DodgeFor -= Dt;
			U.SinceSwing += Dt;
			U.SinceHurt += Dt;
			if (!U.Alive)
			{
				continue;
			}
			if (static_cast<int>(I) == Controlled)
			{
				RunPlayer(U, Input, Dt);
			}
			else if (U.Kind == UnitKind::Hero)
			{
				RunCompanion(U, Dt);
			}
			else if (U.Kind == UnitKind::Enemy)
			{
				RunEnemy(U, Dt);
			}
			else
			{
				RunBoss(U, Dt);
			}
			if (U.Kind == UnitKind::Hero && U.Alive && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Pool)
			{
				Hurt(U, Tune.Number("Gameplay", "Hazards", "PoolDamage") * Dt);
			}
		}
		if (State != Phase::Playing)
		{
			return;
		}
		SeparateUnits();
		MoveShots(Dt);
		LandSlams(Dt);
		ReviveHeroes(Dt);
		if (State != Phase::Playing)
		{
			return;
		}

		// Heroes stay in the list when they fall; everything else is removed.
		const auto FirstHostile = Units.begin() + Heroes;
		Units.erase(std::remove_if(FirstHostile, Units.end(), [](const Unit& U) { return !U.Alive; }), Units.end());
		Units.insert(Units.end(), Arrivals.begin(), Arrivals.end());
		Arrivals.clear();

		if ((Leader().Pos - Map.Exit).Length() < 0.8f)
		{
			if (ExitOpen())
			{
				FinishFloor();
			}
			else if (BannerFor <= 0.f)
			{
				Announce("The exit gate is locked: defeat the boss first", 2.f);
			}
		}
	}

	void Simulation::RunPlayer(Unit& U, const PlayerInput& Input, float Dt)
	{
		const Vec Aim = (Input.Aim - U.Pos).Unit();
		if (Aim.Length() > 0.f)
		{
			U.Facing = Aim;
		}
		if (Input.Potion && U.Health < U.MaxHealth && Purse.Owned("Potion") > 0)
		{
			Purse.SetOwned("Potion", Purse.Owned("Potion") - 1);
			const float Amount = U.MaxHealth * Tune.Number("Gameplay", "Potion", "Heal");
			U.Health = std::min(U.MaxHealth, U.Health + Amount);
			Emit(EventKind::Healed, U.Pos, static_cast<int>(Amount));
		}
		if (Input.Dodge && U.DodgeIn <= 0.f)
		{
			const Vec Way = Input.Move.Length() > 0.f ? Input.Move.Unit() : U.Facing;
			U.Vel = Way * Tune.Number("Gameplay", "Dodge", "Speed");
			U.DodgeFor = Tune.Number("Gameplay", "Dodge", "Time");
			U.DodgeIn = Tune.Number("Gameplay", "Dodge", "Cooldown");
		}
		Drive(U, Input.Move, Dt);

		if (Input.Attack && U.AttackIn <= 0.f)
		{
			const Stats& S = StatsOf(U);
			const int Block = DigTarget(U, Input.Aim);
			if (S.Projectile <= 0.f || Block < 0)
			{
				Attack(U, U.Facing);
			}
			U.AttackIn = S.Interval;
			U.SinceSwing = 0.f;
			if (Block >= 0)
			{
				Dig(U, Block);
			}
		}
	}

	// ---- Sight and thinking -------------------------------------------------------

	void Simulation::Think()
	{
		ThinkIn = 0.2f;
		std::vector<Vec> Standing;
		for (int I = 0; I < Heroes; ++I)
		{
			if (Units[I].Alive)
			{
				Standing.push_back(Units[I].Pos);
			}
		}
		ToHeroes = Map.WalkDistances(Standing);
		ToLeader = Map.WalkDistances({Leader().Pos});
		LookAround();
	}

	void Simulation::LookAround()
	{
		// Light spreads through open space only, so sealed-off caves stay hidden until dug into.
		const float Radius = Tune.Number("Gameplay", "Sight", "Radius");
		for (int I = 0; I < static_cast<int>(Map.Cells.size()); ++I)
		{
			if (ToHeroes[I] < 0 && Map.Cells[I].Kind != Tile::Pool)
			{
				continue;
			}
			const Vec P = Map.CenterOf(I);
			bool Lit = false;
			for (int H = 0; H < Heroes && !Lit; ++H)
			{
				Lit = Units[H].Alive && (Units[H].Pos - P).Length() <= Radius &&
					(Map.Cells[I].Kind != Tile::Pool || Map.ClearLine(Units[H].Pos, P)) &&
					static_cast<float>(ToHeroes[I]) <= Radius * 1.6f;
			}
			if (!Lit)
			{
				continue;
			}
			const int X = I % Map.Size;
			const int Y = I / Map.Size;
			for (int NY = Y - 1; NY <= Y + 1; ++NY)
			{
				for (int NX = X - 1; NX <= X + 1; ++NX)
				{
					if (Map.Inside(NX, NY) && !Map.Cells[Map.Index(NX, NY)].Seen)
					{
						Map.Cells[Map.Index(NX, NY)].Seen = true;
						Changed.push_back(Map.Index(NX, NY));
					}
				}
			}
		}
	}

	// ---- Movement -----------------------------------------------------------------

	bool Simulation::Fits(Vec P, float Radius) const
	{
		const int X0 = static_cast<int>(std::floor(P.X - Radius)), X1 = static_cast<int>(std::floor(P.X + Radius));
		const int Y0 = static_cast<int>(std::floor(P.Y - Radius)), Y1 = static_cast<int>(std::floor(P.Y + Radius));
		for (int Y = Y0; Y <= Y1; ++Y)
		{
			for (int X = X0; X <= X1; ++X)
			{
				if (Map.Solid(X, Y))
				{
					return false;
				}
			}
		}
		return true;
	}

	void Simulation::Slide(Unit& U, Vec Delta) const
	{
		const float Radius = StatsOf(U).Radius;
		// Short hops so nothing passes through a wall at speed.
		const int Hops = std::max(1, static_cast<int>(std::ceil(Delta.Length() / 0.2f)));
		const Vec Hop = Delta * (1.f / static_cast<float>(Hops));
		for (int I = 0; I < Hops; ++I)
		{
			if (Fits({U.Pos.X + Hop.X, U.Pos.Y}, Radius))
			{
				U.Pos.X += Hop.X;
			}
			if (Fits({U.Pos.X, U.Pos.Y + Hop.Y}, Radius))
			{
				U.Pos.Y += Hop.Y;
			}
		}
	}

	void Simulation::Drive(Unit& U, Vec Wanted, float Dt)
	{
		if (U.DodgeFor <= 0.f)
		{
			float Speed = StatsOf(U).Speed;
			if (U.Kind == UnitKind::Hero)
			{
				Speed *= 1.f + Purse.Bonus("Boots");
			}
			const Vec Target = Wanted.Unit() * (Speed * std::min(1.f, Wanted.Length()));
			// On ice only the player slides; the AI would look foolish and fall behind.
			const bool Slippery = Plan.Theme == Biome::Ice && &U == &Units[Controlled];
			const float Grip = Slippery ? 1.f - std::pow(1.f - Tune.Number("Gameplay", "Hazards", "IceGrip"), Dt * 60.f) : 1.f;
			U.Vel = U.Vel + (Target - U.Vel) * Grip;
		}
		const Vec Before = U.Pos;
		Slide(U, U.Vel * Dt);
		if (Dt > 0.f)
		{
			// Hitting a wall kills the speed into it, so you do not stick there while sliding.
			U.Vel = (U.Pos - Before) * (1.f / Dt);
		}
	}

	void Simulation::SeparateUnits()
	{
		for (size_t A = 0; A < Units.size(); ++A)
		{
			for (size_t B = A + 1; B < Units.size(); ++B)
			{
				Unit& First = Units[A];
				Unit& Second = Units[B];
				if (!First.Alive || !Second.Alive)
				{
					continue;
				}
				const Vec Offset = Second.Pos - First.Pos;
				const float Overlap = StatsOf(First).Radius + StatsOf(Second).Radius - Offset.Length();
				if (Overlap <= 0.f)
				{
					continue;
				}
				const Vec Push = (Offset.Length() > 1e-3f ? Offset.Unit() : Vec{1.f, 0.f}) * (Overlap * 0.5f);
				// Bosses do not get shoved, and companions never push the player around.
				const bool FirstMoves = First.Kind != UnitKind::Boss && !(static_cast<int>(A) == Controlled && Second.Kind == UnitKind::Hero);
				const bool SecondMoves = Second.Kind != UnitKind::Boss && !(static_cast<int>(B) == Controlled && First.Kind == UnitKind::Hero);
				if (FirstMoves)
				{
					Slide(First, Push * -1.f);
				}
				if (SecondMoves)
				{
					Slide(Second, Push);
				}
			}
		}
	}
}
