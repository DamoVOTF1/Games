#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	Simulation::Simulation(const Tuning& InTune) : Cast(Roster::Read(InTune)), Rules(HeroRules::Read(InTune)), Tune(InTune)
	{
		FloorCount = FloorPlan::Count(Tune);
		Purse.Reset(Tune);
	}

	const Stats& Simulation::StatsOf(const Unit& U) const
	{
		return U.Kind == UnitKind::Hero ? Sheets[U.Type].Now : U.Kind == UnitKind::Boss ? Cast.Bosses[U.Type] : Cast.Enemies[U.Type];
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
		if (FoundLockedExit && !ExitOpen())
		{
			// The exit is no use yet, so point at the nearest boss still standing.
			float Nearest = 1e9f;
			for (const Arena& A : Map.Arenas)
			{
				const float D = (A.Center - Leader().Pos).Length();
				if (A.State != ArenaState::Cleared && D < Nearest)
				{
					Nearest = D;
					Goal = A.Center;
				}
			}
		}
		const Vec Offset = Goal - Leader().Pos;
		Direction = Offset.Unit();
		const float Elapsed = Plan.TimeLimit + ExtraTime - TimeLeft;
		const float Range = Tune.Number("Gameplay", "Compass", "Range") + Elapsed * Tune.Number("Gameplay", "Compass", "GrowthPerSecond");
		return HasMap || Map.Cells[Map.IndexAt(Goal)].Seen || Offset.Length() <= Range;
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

	void Simulation::StartRun(uint32_t Seed, int Start)
	{
		Rng = Random(Seed);
		Purse.Reset(Tune);
		Purse.SetOwned("Potion", Tune.Whole("Gameplay", "Potion", "StartWith"));
		Kills = 0;
		BossOrder.clear();
		CardFor = 0.f;
		Units.clear();

		// One player for now. Each extra player will add a sheet and a unit here.
		Heroes = 1;
		HeroSheet Fresh;
		Fresh.Start = std::max(0, std::min(static_cast<int>(Rules.Starts.size()) - 1, Start));
		for (int I = 0; I < AttributeCount; ++I)
		{
			Fresh.Points[I] = Rules.Starts[Fresh.Start].Points[I];
		}
		Fresh.Weapons[0] = Rules.Classes[0].Weapon;
		Sheets.assign(1, Fresh);
		Unit Hero;
		Hero.Id = NextId++;
		Hero.Health = 0.f;
		RefreshHero(Hero);
		Hero.Health = Hero.MaxHealth;
		Units.push_back(Hero);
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
		FoundLockedExit = false;
		HasMap = false;
		FlareFor = 0.f;
		LastItemFor = 0.f;
		LastSkillFor = 0.f;
		ExtraTime = Purse.Bonus("Hourglass");
		Purse.SetOwned("Hourglass", 0);
		TimeLeft = Plan.TimeLimit + ExtraTime;
		Units.resize(static_cast<size_t>(Heroes));
		Shots.clear();
		Slams.clear();
		Drops.clear();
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
			U.AttackIn = U.JumpFor = U.JumpIn = U.HeldFor = 0.f;
			U.Holding = U.Wants = false;
			U.Pos = Map.Start;
			HeroSheet& Sheet = Sheets[U.Type];
			Sheet.Mana = Sheet.MaxMana;
			Sheet.SprintLeft = Sheet.MaxSprint;
			Sheet.Winded = false;
		}

		for (const Vec& Spot : Map.EnemySpawns)
		{
			Units.push_back(MakeHostile(UnitKind::Enemy, Cast.PickEnemy(Plan.Theme, Rng), Spot));
		}
		// Any boss can turn up anywhere, but never two of the same on one floor.
		std::vector<int> Here;
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			Unit Boss = MakeHostile(UnitKind::Boss, NextBoss(Here), Map.Arenas[I].Center);
			Boss.Arena = I;
			if (StatsOf(Boss).Style == BossStyle::Couch)
			{
				Map.Bury(I, 3, 1.f, Rng); // behind loose stones, which anybody can shift in one go
			}
			Units.push_back(Boss);
		}
		State = Phase::Playing;
		Announce("Floor " + std::to_string(Number) + " - " + BiomeName(Plan.Theme) + ": find the exit gate", 4.f);
		Think();
	}

	/** Deals the next boss. All of them come up before any comes up again. */
	int Simulation::NextBoss(std::vector<int>& Here)
	{
		const auto Fresh = [&Here](int Boss) { return std::find(Here.begin(), Here.end(), Boss) == Here.end(); };
		auto Next = std::find_if(BossOrder.begin(), BossOrder.end(), Fresh);
		if (Next == BossOrder.end())
		{
			const auto Middle = static_cast<int>(BossOrder.size());
			for (int I = 0; I < static_cast<int>(Cast.Bosses.size()); ++I)
			{
				BossOrder.insert(BossOrder.begin() + Rng.Int(Middle, static_cast<int>(BossOrder.size())), I);
			}
			Next = std::find_if(BossOrder.begin(), BossOrder.end(), Fresh);
			Next = Next == BossOrder.end() ? BossOrder.begin() : Next;
		}
		const int Boss = *Next;
		BossOrder.erase(Next);
		Here.push_back(Boss);
		return Boss;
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
		U.Health = U.MaxHealth = std::ceil(S.Health * Plan.EnemyPower);
		U.SlamIn = S.SlamEvery * 0.6f;
		U.VolleyIn = S.VolleyEvery * 0.8f;
		U.SummonIn = S.SummonEvery * 0.3f;
		U.SpecialIn = S.SpecialEvery;
		U.Lives = S.Lives;
		return U;
	}

	void Simulation::RefreshHero(Unit& U)
	{
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.Refresh(Tune, Rules, Purse);
		U.MaxHealth = Sheet.Now.Health;
		U.Power = 1.f;
		U.Health = std::min(U.Health, U.MaxHealth);
		Sheet.Mana = std::min(Sheet.Mana, Sheet.MaxMana);
		Sheet.SprintLeft = std::min(Sheet.SprintLeft, Sheet.MaxSprint);
	}

	bool Simulation::SpendPoint(Attribute Which)
	{
		Unit& U = Units[Controlled];
		HeroSheet& Sheet = Sheets[U.Type];
		if (Sheet.Unspent <= 0)
		{
			return false;
		}
		--Sheet.Unspent;
		++Sheet.Points[static_cast<int>(Which)];
		const float Before = U.MaxHealth;
		RefreshHero(U);
		U.Health += U.MaxHealth - Before;
		return true;
	}

	bool Simulation::CanChooseClass() const
	{
		return Sheet().Class == 0 && Sheet().Level >= Tune.Whole("Characters", "Levelling", "ClassLevel");
	}

	bool Simulation::ChooseClass(int Class)
	{
		if (!CanChooseClass() || Class <= 0 || Class >= static_cast<int>(Rules.Classes.size()))
		{
			return false;
		}
		Unit& U = Units[Controlled];
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.Class = Class;
		for (int I = 0; I < AttributeCount; ++I)
		{
			Sheet.Points[I] += Rules.Classes[Class].Bonus[I];
		}
		if (Rules.Classes[Class].Weapon >= 0)
		{
			const int Slot = Sheet.TakeWeapon(Rules, Purse, Rules.Classes[Class].Weapon);
			Sheet.Held = Sheet.Worth(Rules, Purse, Slot) > Sheet.Worth(Rules, Purse, Sheet.Held) ? Slot : Sheet.Held;
		}
		const float Before = U.MaxHealth;
		RefreshHero(U);
		U.Health += U.MaxHealth - Before;
		Announce("You are now a " + Rules.Classes[Class].Label, 3.f);
		return true;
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
		if (CardFor > 0.f)
		{
			// Everything holds its breath while the card is up.
			CardFor = Input.Skip ? 0.f : CardFor - Dt;
			return;
		}
		const bool WasCollapsing = Collapsing();
		TimeLeft -= Dt;
		BannerFor -= Dt;
		FlareFor -= Dt;
		LastItemFor -= Dt;
		LastSkillFor -= Dt;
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
			U.JumpIn -= Dt;
			U.JumpFor -= Dt;
			U.SinceSwing += Dt;
			U.SinceDig += Dt;
			U.SinceHurt += Dt;
			if (!U.Alive)
			{
				continue;
			}
			if (static_cast<int>(I) == Controlled)
			{
				RunPlayer(U, Input, Dt);
			}
			else if (U.Kind == UnitKind::Enemy)
			{
				RunEnemy(U, Dt);
			}
			else if (U.Kind == UnitKind::Friend)
			{
				RunFriend(U, Dt);
			}
			else
			{
				RunBoss(U, Dt);
			}
			if (U.Kind == UnitKind::Hero && U.Alive && !Airborne(U) && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Pool)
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
		PickUpLoot(Dt);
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
			else if (BannerFor <= 0.f || !FoundLockedExit)
			{
				FoundLockedExit = true;
				Announce("The gate is locked. Something down here holds it shut.", 4.f);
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
			Mended(U);
		}
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.Mana = std::min(Sheet.MaxMana, Sheet.Mana + Sheet.ManaBack * Dt);
		Sheet.UltimateIn -= Dt;
		for (float& Wait : Sheet.SpellIn)
		{
			Wait -= Dt;
		}

		const bool Moving = Input.Move.Length() > 0.1f;
		if (Input.Jump && U.JumpIn <= 0.f)
		{
			U.JumpFor = Tune.Number("Gameplay", "Jump", "Time");
			U.JumpIn = Sheet.JumpWait;
			U.Leaping = U.Sprinting && Moving;
			if (Moving)
			{
				const float Speed = Tune.Number("Gameplay", "Jump", "Speed") * (U.Sprinting ? Tune.Number("Gameplay", "Sprint", "Speed") : 1.f);
				U.Vel = Input.Move.Unit() * Speed;
			}
		}
		const bool Busy = Moving || Input.Dig || Input.Attack || Input.Jump || Input.Spell >= 0;
		const float Still = U.StillFor;
		U.StillFor = Busy ? 0.f : U.StillFor + Dt;
		U.Sprinting = Input.Sprint && Moving && !Sheet.Winded && Sheet.SprintLeft > 0.f;
		if (U.Sprinting)
		{
			Sheet.SprintLeft -= Dt;
			Sheet.Winded = Sheet.SprintLeft <= 0.f;
		}
		else
		{
			Sheet.SprintLeft = std::min(Sheet.MaxSprint, Sheet.SprintLeft + Dt * Tune.Number("Gameplay", "Sprint", "Recovery"));
			// Out of breath: a quarter has to come back before you can run again.
			Sheet.Winded = Sheet.Winded && Sheet.SprintLeft < Sheet.MaxSprint * 0.25f;
		}
		Drive(U, Input.Move, Dt);

		if (CanCast(Input.Spell))
		{
			CastSpell(U, Input.Spell, U.Facing);
		}

		if (Input.Weapon >= 0 && Input.Weapon < WeaponSlots && Sheet.Weapons[Input.Weapon] >= 0 && Input.Weapon != Sheet.Held)
		{
			Sheet.Held = Input.Weapon;
			RefreshHero(U);
		}
		// One attack for each press. Keep hold of the key and letting go is an attack of its own.
		U.Wants = U.Wants || (Input.Attack && !U.Holding);
		const bool LetGo = U.Holding && !Input.Attack && U.HeldFor >= Rules.Skills.HoldTime;
		U.HeldFor = Input.Attack ? U.HeldFor + Dt : 0.f;
		U.Holding = Input.Attack;
		if (LetGo)
		{
			Swing(U, Rules.Skills.Find(SkillWhen::Held));
		}
		else if (U.AttackIn <= 0.f && U.Wants)
		{
			Swing(U, SkillNow(U, Input.Move, Still));
		}
		else if (U.AttackIn <= 0.f && Input.Dig)
		{
			const bool OnBoss = DigBoss(U);
			const int Block = OnBoss ? -1 : DigTarget(U, Input.Aim);
			if (OnBoss || Block >= 0)
			{
				U.AttackIn = Tune.Number("Characters", "Strength", "DigInterval");
				U.SinceSwing = 0.f;
				U.SinceDig = 0.f;
				if (Block >= 0)
				{
					Dig(U, Block);
				}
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
		LookAround();
	}

	void Simulation::LookAround()
	{
		// Light spreads through open space only, so sealed-off caves stay hidden until dug into.
		float Radius = Tune.Number("Gameplay", "Sight", "Radius") + ExtraLight();
		for (const SpellDef& Spell : Rules.Spells)
		{
			Radius = Spell.Kind == SpellKind::Light && FlareFor > 0.f ? std::max(Radius, Spell.Radius) : Radius;
		}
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
					static_cast<float>(ToHeroes[I]) * Hex::Width <= Radius * 1.6f;
			}
			if (!Lit)
			{
				continue;
			}
			// The tile itself and the walls around it.
			for (int Side = -1; Side < 6; ++Side)
			{
				const int Shown = Side < 0 ? I : Map.Neighbour(I, Side);
				if (Shown >= 0 && !Map.Cells[Shown].Seen)
				{
					Map.Cells[Shown].Seen = true;
					Changed.push_back(Shown);
				}
			}
		}
	}

	// ---- Movement -----------------------------------------------------------------

	void Simulation::Slide(Unit& U, Vec Delta) const
	{
		const float Radius = StatsOf(U).Radius;
		// Short hops so nothing passes through a wall at speed.
		const int Hops = std::max(1, static_cast<int>(std::ceil(Delta.Length() / 0.2f)));
		const Vec Hop = Delta * (1.f / static_cast<float>(Hops));
		for (int I = 0; I < Hops; ++I)
		{
			const Vec Before = U.Pos;
			U.Pos = U.Pos + Hop;
			// Pushed back out of whatever it runs into, so it slides along walls at any angle.
			Vec Away;
			float Deep = Map.Overlap(U.Pos, Radius, Away);
			for (int Push = 0; Push < 5 && Deep > 1e-4f; ++Push)
			{
				U.Pos = U.Pos + Away * (Deep + 1e-4f);
				Deep = Map.Overlap(U.Pos, Radius, Away);
			}
			if (Deep > 0.01f)
			{
				U.Pos = Before; // wedged between walls: no way through
			}
		}
	}

	void Simulation::Drive(Unit& U, Vec Wanted, float Dt)
	{
		if (!Airborne(U))
		{
			float Speed = StatsOf(U).Speed;
			if (U.Sprinting)
			{
				Speed *= Tune.Number("Gameplay", "Sprint", "Speed");
			}
			const Vec Target = Wanted.Unit() * (Speed * std::min(1.f, Wanted.Length()));
			// On ice only the player slides; enemies are at home there.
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
				if (!First.Alive || !Second.Alive || First.Hidden || Second.Hidden || First.Kind == UnitKind::Friend || Second.Kind == UnitKind::Friend)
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
				// Bosses do not get shoved.
				const bool FirstMoves = First.Kind != UnitKind::Boss;
				const bool SecondMoves = Second.Kind != UnitKind::Boss;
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
