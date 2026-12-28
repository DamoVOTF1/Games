#include "Gameplay/Simulation.h"
#include "Rules/Exact.h"

#include <algorithm>
#include <sstream>

namespace collapse
{
	Simulation::Simulation(const Tuning& InTune) : Cast(Roster::Read(InTune)), Rules(HeroRules::Read(InTune)), Tune(InTune)
	{
		FloorCount = FloorPlan::Count(Tune);
	}

	const Stats& Simulation::StatsOf(const Unit& U) const
	{
		return U.Kind == UnitKind::Hero ? Sheets[U.Type].Now : U.Kind == UnitKind::Boss ? Cast.Bosses[U.Type] : Cast.Enemies[U.Type];
	}

	bool Simulation::Collapsing() const
	{
		return State == Phase::Playing && TimeLeft <= Tune.Number("Gameplay", "Collapse", "Warning");
	}

	namespace
	{
		/** The three times the ground shakes before it shakes for good, in Gameplay.ini. */
		const char* const Shakes[] = {"First", "Second", "Third"};
	}

	float Simulation::Tremor() const
	{
		const auto Number = [this](const std::string& Key) { return Tune.Number("Gameplay", "Collapse", Key); };
		if (State == Phase::Lost && TimeLeft <= 0.f)
		{
			return 1.f;
		}
		if (State != Phase::Playing || ClockStopped())
		{
			return 0.f;
		}
		if (TimeLeft <= Number("ConstantFrom"))
		{
			return 1.f;
		}
		for (const std::string Which : Shakes)
		{
			const float Into = Number(Which + "At") - TimeLeft;
			const float Lasts = Number(Which + "For");
			if (Into >= 0.f && Into < Lasts)
			{
				// Dies away over the last part of it.
				return std::min(1.f, (Lasts - Into) / std::max(0.05f, Lasts * 0.4f));
			}
		}
		return 0.f;
	}

	void Simulation::CrumbleAway(float Was, float Dt)
	{
		const auto Number = [this](const std::string& Key) { return Tune.Number("Gameplay", "Collapse", Key); };
		for (const std::string Which : Shakes)
		{
			const float At = Number(Which + "At");
			if (Was > At && TimeLeft <= At)
			{
				TellAll(Tune.Text("Gameplay", "Collapse", Which + "Say"), 4.f);
			}
		}
		// Bits of the roof come down round the player, mostly while the ground shakes.
		if (TimeLeft <= Number("FirstAt"))
		{
			NextStone -= Dt * (Number("Stones") + Tremor() * Number("ShakingStones"));
			for (int Try = 0; Try < 12 && NextStone <= 0.f; ++Try)
			{
				const float Angle = Crumbs.Range(0.f, 6.2832f);
				const Vec P = Leader().Pos + Vec{Exact::Cos(Angle), Exact::Sin(Angle)} * Crumbs.Range(Number("StoneNear"), Number("StoneFar"));
				const Cell& C = Map.Cells[Map.IndexAt(P)];
				if (C.Kind == Tile::Floor && (C.Seen || C.SeenBy))
				{
					Stones.push_back({P, Number("StoneFall"), Crumbs.Range(0.6f, 1.4f)});
					NextStone += Crumbs.Range(0.6f, 1.4f);
				}
			}
			NextStone = std::max(0.f, NextStone);
		}
		for (Stone& Bit : Stones)
		{
			Bit.LandsIn -= Dt;
			if (Bit.LandsIn <= 0.f)
			{
				Emit(EventKind::StoneLanded, Bit.Pos);
				Events.back().Damage = Bit.Size;
			}
		}
		Stones.erase(std::remove_if(Stones.begin(), Stones.end(), [](const Stone& Bit) { return Bit.LandsIn <= 0.f; }), Stones.end());
	}

	void Simulation::Speak(float Dt)
	{
		const auto Number = [this](const char* Key) { return Tune.Number("Gameplay", "Intro", Key); };
		SayingFor -= Dt;
		if (!Verdict.empty() && SayingFor <= 0.f && Line > 1)
		{
			Say(Verdict);
			Verdict.clear();
		}
		if (Line > 1)
		{
			return;
		}
		LineIn -= Dt;
		if (LineIn <= 0.f)
		{
			// One of the hero's lines, and then one of the narrator's. Never the one from last time.
			const std::vector<std::string>& Lines = Line == 0 ? Rules.Starts[Sheet().Start].Wakes : Rules.Narrators;
			const int Count = static_cast<int>(Lines.size());
			const int Which = Crumbs.Int(0, Count - 1);
			LastSaid[Line] = Which == LastSaid[Line] ? (Which + 1) % Count : Which;
			Say(Lines[LastSaid[Line]]);
			LineIn = SayingFor + Number("Gap");
			++Line;
		}
	}

	void Simulation::Say(const std::string& Id)
	{
		SayingId = Id;
		Saying = Tune.Text("Gameplay", "Say." + Id, "Words");
		SayingFor = Tune.Number("Gameplay", "Say." + Id, "For");
		Emit(EventKind::Spoke, Leader().Pos);
	}

	bool Simulation::Stale(const std::string& Id) const
	{
		const auto Last = LastHeard.find(Id);
		return Last != LastHeard.end() && Runs - Last->second < Tune.Whole("Gameplay", "Remarks", "SameAfter");
	}

	bool Simulation::SayOnce(const std::string& Id)
	{
		if (SayingFor > 0.f || Stale(Id))
		{
			return false;
		}
		LastHeard[Id] = Runs;
		Say(Id);
		return true;
	}

	void Simulation::HelpTheLost()
	{
		const auto Number = [this](const char* Key) { return Tune.Number("Gameplay", "Guide", Key); };
		GuideFor = Guided && FloorTime < Number("After") + Number("SteadyFor") ? Number("After") + Number("SteadyFor") - FloorTime : 0.f;
		if (!Guided && !SeenArrow && FloorTime >= Number("After") && Plan.Number <= Tune.Whole("Gameplay", "Guide", "Floors"))
		{
			Guided = true;
			GuideFor = Number("SteadyFor");
			SayOnce("Lost");
		}
	}

	void Simulation::CheckPool(Unit& U)
	{
		if (Sheets[U.Type].TooEmptyToShoot(Rules) != Sheets[U.Type].Empty)
		{
			RefreshHero(U);
		}
	}

	void Simulation::TryDoor(Vec Was)
	{
		const int Way = Map.ThroughDoor(Was, Leader().Pos);
		if (Way < 0)
		{
			Announce(Tune.Text("Gameplay", "Exit", "WrongWay"), 4.f);
		}
		if (InLesson())
		{
			LessonOver = Way > 0 && ExitOpen();
			if (Way > 0 && !LessonOver)
			{
				Announce(Tune.Text("Gameplay", "Exit", "NotYet"), 4.f);
				Units[Controlled].Pos = Was;
			}
			return;
		}
		if (State == Phase::Rest)
		{
			if (Way > 0)
			{
				if (Together)
				{
					Through.push_back(Controlled);
					return;
				}
				NextFloor();
			}
			return;
		}
		if (Way > 0 && ExitOpen())
		{
			FinishFloor();
		}
		else if (!ExitOpen() && (Leader().Pos - Map.Exit).Length() < 0.9f && (BannerFor <= 0.f || !FoundLockedExit))
		{
			FoundLockedExit = true;
			Announce("The gate is locked. Something down here holds it shut.", 4.f);
		}
	}

	bool Simulation::ExitOpen() const
	{
		if (InLesson())
		{
			return Lessons[Lesson].Goal == "Leave";
		}
		if (const int Room = Map.Cells[Map.IndexAt(Map.Exit)].Arena; Room >= 0 && Map.Arenas[Room].State != ArenaState::Cleared)
		{
			return false;
		}
		if (!Plan.ExitLocked)
		{
			return true;
		}
		return std::all_of(Map.Arenas.begin(), Map.Arenas.end(), [](const Arena& A) { return A.State == ArenaState::Cleared; });
	}

	bool Simulation::Compass(Vec& Direction, float* Distance) const
	{
		Vec Goal = Map.Exit;
		if (FoundLockedExit && !ExitOpen() && Map.Cells[Map.IndexAt(Map.Exit)].Arena < 0)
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
		if (State == Phase::Rest)
		{
			return false; // it is right there
		}
		const Vec Offset = Goal - Leader().Pos;
		Direction = Offset.Unit();
		if (Distance)
		{
			*Distance = Offset.Length();
		}
		const float Elapsed = Plan.TimeLimit - TimeLeft;
		const float Range = Tune.Number("Gameplay", "Compass", "Range") + Elapsed * Tune.Number("Gameplay", "Compass", "GrowthPerSecond");
		return HasMap || Guided || Knows(Map.IndexAt(Goal)) || Offset.Length() <= Range;
	}

	/** Seconds the arrow shows for, and how often, going by how near the goal is. */
	static void ArrowPace(const Tuning& Tune, float Distance, float& On, float& Every)
	{
		const auto Number = [&Tune](const char* Key) { return Tune.Number("Gameplay", "Compass", Key); };
		const float Near = std::min(1.f, std::max(0.f, (Number("Range") - Distance) / std::max(0.1f, Number("Range") - Number("Steady"))));
		const float Share = Number("First") / Number("Every");
		Every = Number("Every") * (1.f - 0.6f * Near);
		On = std::max(Number("First"), Every * (Share + (1.f - Share) * Near * Near));
	}

	float Simulation::CompassGlow() const
	{
		Vec Way;
		float Distance = 0.f;
		if (!Compass(Way, &Distance))
		{
			return 0.f;
		}
		if (HasMap)
		{
			return 1.f; // it is on the map, so there is nothing to wonder about
		}
		float On, Every;
		ArrowPace(Tune, Distance, On, Every);
		const float Fade = Tune.Number("Gameplay", "Compass", "Fade");
		return On >= Every - 0.01f || GuideFor > 0.f ? 1.f : std::max(0.f, std::min(1.f, std::min(ArrowTime, On - ArrowTime) / Fade));
	}

	std::vector<Event> Simulation::TakeEvents()
	{
		Heard = 0;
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
		Events.push_back({Kind, Pos, Amount, 0.f, Pos, Blow::Hand, Controlled});
	}

	void Simulation::Announce(const std::string& Text, float Seconds)
	{
		Banner = Text;
		BannerFor = Seconds;
	}

	// ---- The run ----------------------------------------------------------------

	HeroSheet Simulation::NewHero(int Start) const
	{
		HeroSheet Fresh;
		Fresh.Start = std::max(0, std::min(static_cast<int>(Rules.Starts.size()) - 1, Start));
		for (int I = 0; I < AttributeCount; ++I)
		{
			Fresh.Points[I] = Rules.Starts[Fresh.Start].Points[I];
		}
		Fresh.Weapons[0] = Rules.Classes[0].Weapon;
		return Fresh;
	}

	/** What a new run starts with, whoever is on it. */
	void Simulation::BeginRun(uint32_t Seed)
	{
		Rng = Random(Seed);
		BossOrder.clear();
		RoomOrder.clear();
		for (int I = 0; I < static_cast<int>(Cast.Bosses.size()); ++I)
		{
			BossOrder.insert(BossOrder.begin() + Rng.Int(0, I), I);
		}
		const auto Known = [this](int Boss) { return std::find(KnownBosses.begin(), KnownBosses.end(), Cast.Bosses[Boss].Id) != KnownBosses.end(); };
		const std::string First = Tune.Text("Gameplay", "Boss", "First");
		std::stable_sort(BossOrder.begin(), BossOrder.end(), [&](int A, int B)
		{
			const auto Rank = [&](int Boss) { return Known(Boss) ? 2 : Cast.Bosses[Boss].Id == First ? 0 : 1; };
			return Rank(A) < Rank(B);
		});
		Crumbs = Random(Seed ^ 0x5A5Au);
		Units.clear();
		Sheets.clear();
		Late.clear();
		Lesson = -1;
		LessonOver = false;
		RunTime = 0.f;
		Together = Fallen = false;
		Through.clear();
		Kept.clear();
		Controlled = Parties = 0;
		++Runs;
		KeeperHas.clear();
		std::istringstream Names(Tune.Text("Items", "Shop", "Keeper"));
		for (std::string Name; std::getline(Names, Name, ',');)
		{
			if (const int Item = Rules.Gear.FindItem(Name); Item >= 0)
			{
				KeeperHas.push_back(Item);
			}
		}
	}

	void Simulation::StartRun(uint32_t Seed, int Start)
	{
		BeginRun(Seed);
		// What carries over from one run to the next is what has been said, and what they are called.
		Personal Fresh;
		Fresh.PlayerName = PlayerName;
		Fresh.LastHeard = LastHeard;
		std::copy(std::begin(LastSaid), std::end(LastSaid), std::begin(Fresh.LastSaid));
		static_cast<Personal&>(*this) = Fresh;
		Heroes = 1;
		AddHero(NewHero(Start));
		EnterFloor(1);
	}

	/** Adds a player to a run that is about to begin. */
	void Simulation::AddHero(const HeroSheet& Sheet)
	{
		LineIn = Tune.Number("Gameplay", "Intro", "Wait");
		Sheets.push_back(Sheet);
		Unit Hero;
		Hero.Id = NextId++;
		Hero.Type = static_cast<int>(Sheets.size()) - 1;
		Hero.Health = 0.f;
		RefreshHero(Hero);
		Hero.Health = Hero.MaxHealth;
		Units.push_back(Hero);
		if (const int Item = Rules.Gear.FindItem(Tune.Text("Items", "Potions", "StartWith")); Item >= 0)
		{
			Sheets.back().Potions[Item] = Tune.Whole("Items", "Potions", "StartWithMany");
		}
	}

	void Simulation::NextFloor()
	{
		if (State == Phase::Rest)
		{
			EnterFloor(Plan.Number + 1);
		}
	}

	void Simulation::EnterFloor(int Number)
	{
		Plan = FloorPlan::Read(Tune, Number);
		Plan.Arenas = BossesOn(Number);
		Map = FloorMap::Generate(Tune, Plan, Rng);
		Arrive();
		TimeLeft = Plan.TimeLimit + (AnyCan(ItemSkill::FiveMoreMinutes) ? SkillNumber(ItemSkill::FiveMoreMinutes, "Seconds") : 0.f);
		Plan.TimeLimit += Together ? Tune.Number("Gameplay", "Together", "MoreTime") : 0.f;
		TimeLeft += Together ? Tune.Number("Gameplay", "Together", "MoreTime") : 0.f;
		FloorTime = 0.f;
		Fallen = false;
		Vec Table;
		if (Plan.Shop && Map.FindShop(8.f, 17.f, Table, Rng))
		{
			OpenShop(Table);
		}

		// Some come several at once, and take the places of as many others.
		std::vector<int> Already(Cast.Enemies.size(), 0);
		for (size_t Spot = 0; Spot < Map.EnemySpawns.size();)
		{
			const int Type = Cast.PickEnemy(Plan.Theme, Rng, Plan.Mobs, Plan.Number, Already);
			++Already[Type];
			const Vec Where = Map.EnemySpawns[Spot];
			for (int I = 0; I < std::max(1, Cast.Enemies[Type].Pack) && Spot < Map.EnemySpawns.size(); ++I, ++Spot)
			{
				Unit One = MakeHostile(UnitKind::Enemy, Type, Where);
				Slide(One, Hex::SideNormal(I) * (I > 0 ? 0.8f : 0.f));
				MakeOdd(One);
				Units.push_back(One);
			}
		}
		// Any boss can turn up anywhere, but never two of the same on one floor.
		std::vector<int> Here;
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			Unit Boss = MakeHostile(UnitKind::Boss, NextBoss(Here), Map.Arenas[I].Center);
			Boss.Arena = I;
			if (StatsOf(Boss).Style == BossStyle::Couch)
			{
				Map.Bury(I, static_cast<int>(Own(Boss, "Children")), static_cast<int>(Own(Boss, "LooseWalls")), Tune.Number("MapDesign", BiomeName(Plan.Theme), "BlockHealth"), Rng);
				FurnishDen(Map.Arenas[I].Center);
			}
			Units.push_back(Boss);
		}
		FillRooms();
		if (Together)
		{
			Scatter();
		}
		State = Phase::Playing;
		TellAll("Floor " + std::to_string(Number) + " - " + BiomeName(Plan.Theme) + ": find the exit gate", 4.f);
		Think();
	}

	void Simulation::Arrive()
	{
		++MapNumber;
		HasShop = HasForge = false;
		CardFor = GateFor = 0.f;
		GateRoom = -1;
		Units.resize(static_cast<size_t>(Heroes));
		Shots.clear();
		Slams.clear();
		Patches.clear();
		Strikes.clear();
		Stones.clear();
		NextStone = 1.f;
		SlowFor = 0.f;
		Drops.clear();
		Wares.clear();
		Arrivals.clear();
		Events.clear();
		Changed.clear();
		Through.clear();
		for (int I = 0; I < Heroes; ++I)
		{
			const Turn Theirs(*this, I);
			Settle(I);
		}
		Become(0);
	}

	void Simulation::Settle(int Hero)
	{
		FoundLockedExit = HasMap = false;
		GoldFireFor = 0.f;
		Sold.clear(); // whatever the last one bought, he has kept
		FlareFor = LastItemFor = LastSkillFor = WarmFor = GuideFor = 0.f;
		RoomCard = -1;
		RoomFor = RegretIn = WrongWayIn = AssistIn = 0.f;
		Guided = SeenArrow = Warmed = SavedHere = false;
		Anvil.clear();
		Welded = -1;
		StopTrade();
		Unit& U = Units[Hero];
		U.Helped = 0.f;
		U.HelpedBy = -1;
		if (U.Away)
		{
			return;
		}
		// Keep the share of health lost, so armour bought in the shop helps straight away.
		const float Share = U.Health / U.MaxHealth;
		RefreshHero(U);
		U.Health = U.MaxHealth * std::min(1.f, Share);
		U.Alive = true;
		U.Vel = Vec{};
		U.AttackIn = U.JumpFor = U.HeldFor = 0.f;
		U.ChillFor = U.BurnFor = U.ClampFor = U.Sandy = U.Owed = U.Rush = 0.f;
		U.Holding = U.Wants = false;
		U.Pos = Map.Start;
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.Mana = Sheet.MaxMana;
		Sheet.SprintLeft = Sheet.MaxSprint;
		Sheet.Winded = false;
	}

	/** The cave between floors: a fire, somewhere to lie down, a shop, and the way on. No clock and nothing that bites. */
	void Simulation::EnterRest()
	{
		Vec Middle;
		Map = FloorMap::Rest(Middle);
		Arrive();
		const Vec Up{0.707f, 0.707f};
		const Vec Right{-0.707f, 0.707f};
		Map.Posts.push_back({Furniture::Fire, Middle - Up * 0.4f, Up * -1.f, 0.55f});
		Map.Posts.push_back({Furniture::Bedroll, Middle - Up * 2.6f - Right * 1.6f, (Up * 0.8f + Right * 0.6f).Unit(), 0.f});
		Map.Posts.push_back({Furniture::Bedroll, Middle - Up * 2.9f + Right * 1.2f, (Up * 0.9f - Right * 0.4f).Unit(), 0.f});
		{
			const Turn First(*this, std::min(Opener, Heroes - 1));
			OpenShop(Middle + Up * 3.4f + Right * 0.5f);
		}
		OpenForge(Middle + Up * 2.6f - Right * 3.2f);
		SeatTheLate(Map.Posts[0].Pos);
		Map.StandDoor();
		State = Phase::Rest;
		if (!Together)
		{
			Announce("Floor " + std::to_string(Plan.Number) + " cleared. " + std::to_string(static_cast<int>(TimeLeft)) + (static_cast<int>(TimeLeft) == 1 ? " second" : " seconds") + " left: +" + std::to_string(TimeBonus) + " gold", 5.f);
		}
		Think();
	}

	// ---- Shops --------------------------------------------------------------------

	/** A pasting table of things that might have dropped, and whoever is selling them. */
	void Simulation::OpenShop(Vec Table)
	{
		const Vec Front{-0.707f, -0.707f}; // towards the camera
		const Vec Along{-0.707f, 0.707f};
		HasShop = true;
		Stock.assign(KeeperHas.size(), 0);
		for (int& Many : Stock)
		{
			Many = Rng.Int(Tune.Whole("Items", "Shop", "KeeperLeast"), Tune.Whole("Items", "Shop", "KeeperMost")) * Heroes;
		}
		ShopAt = Table + Along * 2.1f;
		Map.Posts.push_back({Furniture::Table, Table, Front, 0.42f});
		for (const float Side : {-1.1f, -0.55f, 0.55f, 1.1f})
		{
			Map.Posts.push_back({Furniture::Space, Table + Along * Side, Front, 0.42f});
		}
		Map.Posts.push_back({Furniture::Space, ShopAt, Front, 0.35f});
		Unit Keeper = MakeHostile(UnitKind::Friend, Cast.FindEnemy("Keeper"), ShopAt);
		Keeper.Awake = true;
		Keeper.Facing = Front;
		Units.push_back(Keeper);

		std::vector<int> Had = Sheet().Found; // so that nothing on the table repeats, or is something you have
		const int Count = Tune.Whole("Items", "Shop", "Items");
		const bool Unarmed = std::all_of(std::begin(Sheet().Weapons), std::end(Sheet().Weapons), [](int Weapon) { return Weapon < 0; });
		for (int I = 0; I < Count; ++I)
		{
			Ware W;
			W.Id = NextId++;
			// Nobody has to carry on with bare hands if they have the money.
			const bool Arms = I == 0 && Unarmed && Tune.Number("Items", "Shop", "ArmsTheUnarmed") > 0.f;
			for (int Try = 0; Try < (Arms ? 400 : 40); ++Try)
			{
				W.Item = Rules.Gear.RollDrop(static_cast<float>(Plan.Number) + Tune.Number("Items", "Shop", "Floors"), Had, Rules.Classes[Sheet().Class].Kind, Rng);
				if (std::find(Had.begin(), Had.end(), W.Item) == Had.end() && (!Arms || (Rules.Gear.Items[W.Item].Weapon >= 0 && Rules.Gear.Items[W.Item].Rank == Tier::Common)))
				{
					break; // otherwise there is nothing new left in that tier
				}
			}
			Had.push_back(W.Item);
			W.Gold = Rules.Gear.GoldPrice(W.Item);
			W.Gems = Rules.Gear.GemsPrice(W.Item);
			W.Pos = Table + Along * ((static_cast<float>(I) - 0.5f * static_cast<float>(Count - 1)) * 2.4f / static_cast<float>(std::max(1, Count - 1)));
			Wares.push_back(W);
		}
	}

	int Simulation::WareAt() const
	{
		int Best = -1;
		float Nearest = 1.35f;
		for (int I = 0; I < static_cast<int>(Wares.size()); ++I)
		{
			const float Far = (Wares[I].Pos - Leader().Pos).Length();
			if (!Wares[I].Sold && Far < Nearest)
			{
				Nearest = Far;
				Best = I;
			}
		}
		return AtKeeper() && (ShopAt - Leader().Pos).Length() < Nearest ? -1 : Best;
	}

	bool Simulation::AtKeeper() const
	{
		return HasShop && (ShopAt - Leader().Pos).Length() < 1.5f;
	}

	bool Simulation::CanBuyWare(int Which) const
	{
		return Which >= 0 && Which < static_cast<int>(Wares.size()) && !Wares[Which].Sold && Purse.Gold >= Cost(Wares[Which].Gold) && Purse.Gems >= Wares[Which].Gems;
	}

	bool Simulation::Unscanned()
	{
		if (!Sheet().Can(ItemSkill::ForgotToScan) || !Rng.Chance(SkillNumber(ItemSkill::ForgotToScan, "Chance")))
		{
			return false;
		}
		Announce("You forgot to scan that one. Keep walking.", 3.f);
		return true;
	}

	bool Simulation::BuyWare(int Which)
	{
		if (!CanBuyWare(Which))
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		Ware& W = Wares[Which];
		W.Sold = true;
		if (!Unscanned())
		{
			Purse.Gold -= Cost(W.Gold);
			Purse.Gems -= W.Gems;
		}
		Emit(EventKind::Bought, W.Pos, W.Item);
		GiveItem(Units[Controlled], W.Item);
		return true;
	}

	int Simulation::Cost(int Gold) const
	{
		float Off = 0.f;
		for (const int Item : Sheet().Worn)
		{
			Off += Item < 0 ? 0.f : Rules.Gear.Items[Item].Discount;
		}
		return static_cast<int>(std::lround(static_cast<float>(Gold) * (1.f - Off)));
	}

	int Simulation::SellPrice(int Item) const
	{
		const int Own = Rules.Gear.Items[Item].Sells;
		return Own >= 0 ? Own : static_cast<int>(std::lround(static_cast<float>(Rules.Gear.GoldPrice(Item)) * SellShare()));
	}

	float Simulation::SellShare() const
	{
		const auto Number = [this](const char* Key) { return Tune.Number("Items", "Selling", Key); };
		const float Along = (static_cast<float>(Sheet().Get(Attribute::Dexterity)) - Number("FromDexterity")) / std::max(1.f, Number("ToDexterity") - Number("FromDexterity"));
		return Number("Least") + (Number("Most") - Number("Least")) * std::max(0.f, std::min(1.f, Along));
	}

	void Simulation::SellWeapon(int Slot)
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		if (Slot < 0 || Slot >= QuickSlots || Hero.Weapons[Slot] < 0)
		{
			return;
		}
		// By way of the bag, like anything else.
		Hero.Bag.push_back(Rules.Gear.Weapons[Hero.Weapons[Slot]].Item);
		Hero.Weapons[Slot] = -1;
		SellFromBag(static_cast<int>(Hero.Bag.size()) - 1);
		Unit& U = Units[Controlled];
		const float Share = U.Health / U.MaxHealth;
		RefreshHero(U);
		U.Health = U.MaxHealth * Share;
	}

	int Simulation::KeeperLeft(int Item) const
	{
		const size_t At = static_cast<size_t>(std::find(KeeperHas.begin(), KeeperHas.end(), Item) - KeeperHas.begin());
		return At < Stock.size() ? Stock[At] : 0;
	}

	bool Simulation::CanBuyFromKeeper(int Item) const
	{
		const ItemSlot Sort = Rules.Gear.Items[Item].Slot;
		const bool Potion = Sort == ItemSlot::HealthPotion || Sort == ItemSlot::ManaPotion;
		return KeeperLeft(Item) > 0 && Purse.Gold >= Cost(Rules.Gear.GoldPrice(Item)) && Purse.Gems >= Rules.Gear.GemsPrice(Item) &&
			(!Potion || Sheet().PotionCount(Rules, Sort) < Tune.Whole("Items", "Potions", "Most"));
	}

	bool Simulation::BuyFromKeeper(int Item)
	{
		if (!CanBuyFromKeeper(Item))
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		if (!Unscanned())
		{
			Purse.Gold -= Cost(Rules.Gear.GoldPrice(Item));
			Purse.Gems -= Rules.Gear.GemsPrice(Item);
		}
		--Stock[static_cast<size_t>(std::find(KeeperHas.begin(), KeeperHas.end(), Item) - KeeperHas.begin())];
		Emit(EventKind::Bought, Leader().Pos, Item);
		GiveItem(Units[Controlled], Item);
		LastItemFor = 0.f; // no need to say what it was
		return true;
	}

	void Simulation::SellFromBag(int Which)
	{
		std::vector<int>& Bag = Sheets[Leader().Type].Bag;
		if (Which < 0 || Which >= static_cast<int>(Bag.size()))
		{
			return;
		}
		const int Paid = SellPrice(Bag[Which]);
		Purse.Gold += Paid;
		Emit(EventKind::Bought, Leader().Pos, Bag[Which]);
		Sold.insert(Sold.begin(), {Bag[Which], Paid});
		if (static_cast<int>(Sold.size()) > Tune.Whole("Items", "Shop", "BuyBack"))
		{
			Sold.pop_back();
		}
		Bag.erase(Bag.begin() + Which);
	}

	bool Simulation::BuyBack(int Which)
	{
		if (!CanBuyBack(Which))
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		Purse.Gold -= Sold[Which].Gold;
		Emit(EventKind::Bought, Leader().Pos, Sold[Which].Item);
		Sheets[Leader().Type].Bag.push_back(Sold[Which].Item);
		Sold.erase(Sold.begin() + Which);
		return true;
	}

	bool Simulation::ReadBook(int Which)
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		if (Which < 0 || Which >= static_cast<int>(Hero.Bag.size()) || !Hero.CanLearn(Rules, Hero.Bag[Which]))
		{
			return false;
		}
		const int Spell = Rules.Gear.Items[Hero.Bag[Which]].Spell;
		Hero.Bag.erase(Hero.Bag.begin() + Which);
		Hero.TakeSpell(Rules, Spell, false);
		RefreshHero(Units[Controlled]);
		return true;
	}

	void Simulation::EquipFromBag(int Which)
	{
		if (Which >= 0 && Which < static_cast<int>(Sheet().Bag.size()) && Rules.Gear.Items[Sheet().Bag[Which]].Spell >= 0)
		{
			ReadBook(Which);
			return;
		}
		Unit& U = Units[Controlled];
		const float Share = U.Health / U.MaxHealth; // changing clothes is no cure
		Sheets[U.Type].Equip(Rules, Which);
		RefreshHero(U);
		U.Health = U.MaxHealth * Share;
	}

	void Simulation::HoldWeapon(int Slot)
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		if (Slot >= 0 && Slot < QuickSlots && Slot != Hero.Held && (Hero.Weapons[Slot] >= 0 || (Slot < WeaponsFirst && Hero.LikesFists(Rules) && !Hero.Taken(Slot))))
		{
			Hero.Held = Slot;
			RefreshHero(Units[Controlled]);
		}
	}

	namespace
	{
		/** The one thing on a key. */
		struct OnKey
		{
			int Weapon = -1;
			int Spell = -1;
			int Drink = -1;
		};
	}

	bool Simulation::MoveThing(ThingAt From, ThingAt To)
	{
		Unit& U = Units[Controlled];
		HeroSheet& Hero = Sheets[U.Type];
		const GearRules& Gear = Rules.Gear;
		const int InHand = Hero.Weapons[Hero.Held];
		const auto Fits = [&](ThingAt Where)
		{
			const int Many = Where.Where == Place::Quick ? QuickSlots : Where.Where == Place::Worn ? WornPlaces : Where.Where == Place::Spell ? SpellSlots
				: Where.Where == Place::Drink ? 2 : Where.Where == Place::Book ? static_cast<int>(Rules.Spells.size()) : static_cast<int>(Hero.Bag.size());
			return Where.Index >= 0 && Where.Index < Many;
		};
		// Takes whatever is on a key off it, and puts something on one that is empty.
		const auto Lift = [&](ThingAt Key)
		{
			OnKey Was;
			if (Key.Where == Place::Spell)
			{
				std::swap(Was.Spell, Hero.Spells[Key.Index]);
			}
			else
			{
				std::swap(Was.Weapon, Hero.Weapons[Key.Index]);
				std::swap(Was.Spell, Hero.SpellAt(Key.Index));
				std::swap(Was.Drink, Hero.Drinks[Key.Index]);
			}
			return Was;
		};
		const auto Lay = [&](ThingAt Key, OnKey What)
		{
			if (Key.Where == Place::Spell)
			{
				Hero.Spells[Key.Index] = What.Spell;
			}
			else
			{
				Hero.Weapons[Key.Index] = What.Weapon;
				Hero.SpellAt(Key.Index) = What.Spell;
				Hero.Drinks[Key.Index] = What.Drink;
			}
		};
		// Finds room for what has been pushed off a key. A spell without any is still in the book, and potions have keys of their own.
		const auto Rehome = [&](OnKey What, ThingAt Key)
		{
			if (Fits(Key) && (Key.Where == Place::Quick || (Key.Where == Place::Spell && What.Weapon < 0 && What.Drink < 0)))
			{
				Lay(Key, What);
			}
			else if (What.Weapon >= 0)
			{
				if (const int Free = Hero.FreeSlot(); Free >= 0)
				{
					Hero.Weapons[Free] = What.Weapon;
				}
				else
				{
					Hero.Bag.push_back(Gear.Weapons[What.Weapon].Item);
				}
			}
			else if (const int Free = Hero.FreeSpellKey(); What.Spell >= 0 && Free >= 0)
			{
				Hero.Spells[Free] = What.Spell;
			}
		};
		const auto Done = [&](bool Pushed)
		{
			// The weapon in your hand stays there, whichever key it is on now.
			const int* const Now = std::find(Hero.Weapons, Hero.Weapons + QuickSlots, InHand);
			if (InHand >= 0 && Now != Hero.Weapons + QuickSlots)
			{
				Hero.Held = static_cast<int>(Now - Hero.Weapons);
			}
			else if (Pushed && InHand >= 0 && Hero.Weapons[Hero.Held] < 0)
			{
				for (int I = 0; I < QuickSlots; ++I)
				{
					Hero.Held = Hero.Worth(Rules, I) > Hero.Worth(Rules, Hero.Held) ? I : Hero.Held;
				}
			}
			const float Share = U.Health / U.MaxHealth;
			RefreshHero(U);
			U.Health = U.MaxHealth * Share;
			return true;
		};
		if (!Fits(From) || (To.Where != Place::Bag && !Fits(To)))
		{
			return false;
		}

		OnKey Moved;
		Moved.Spell = From.Where == Place::Book ? From.Index : From.Where == Place::Spell ? Hero.Spells[From.Index] : From.Where == Place::Quick ? Hero.SpellAt(From.Index) : -1;
		Moved.Drink = From.Where == Place::Drink ? From.Index : From.Where == Place::Quick ? Hero.Drinks[From.Index] : -1;
		if (Moved.Spell >= 0 || Moved.Drink >= 0)
		{
			if (Moved.Spell >= 0 && !Hero.Known[Moved.Spell] && Hero.Scrolls[Moved.Spell] <= 0)
			{
				return false;
			}
			if (To.Where == Place::Bag && (From.Where == Place::Quick || From.Where == Place::Spell))
			{
				Lift(From); // off its key
				return true;
			}
			if (To.Where != Place::Quick && (To.Where != Place::Spell || Moved.Spell < 0))
			{
				return false;
			}
			// Only ever on one key, so what was on the new one can have the old one.
			ThingAt Old{Place::Quick, -1};
			if (const int Key = Moved.Spell >= 0 ? Hero.SlotOf(Moved.Spell) : -1; Key >= 0)
			{
				Old = Key < SpellSlots ? ThingAt{Place::Spell, Key} : ThingAt{Place::Quick, Key - SpellSlots};
			}
			else if (Moved.Drink >= 0)
			{
				const int* const Key_ = std::find(Hero.Drinks, Hero.Drinks + QuickSlots, Moved.Drink);
				Old.Index = Key_ == Hero.Drinks + QuickSlots ? -1 : static_cast<int>(Key_ - Hero.Drinks);
			}
			if (Fits(Old))
			{
				Lift(Old);
			}
			const OnKey Was = Lift(To);
			Lay(To, Moved);
			Rehome(Was, Old);
			return Done(true);
		}

		// Everything else is an item, wherever it is. Reads one place, or writes it.
		const auto Read = [&](ThingAt Where)
		{
			if (!Fits(Where))
			{
				return -1;
			}
			const int Weapon = Where.Where == Place::Quick ? Hero.Weapons[Where.Index] : -1;
			return Where.Where == Place::Quick ? (Weapon < 0 ? -1 : Gear.Weapons[Weapon].Item) : Where.Where == Place::Worn ? Hero.Worn[Where.Index]
				: Where.Where == Place::Bag ? Hero.Bag[Where.Index] : -1;
		};
		const auto Goes = [&](int Item, Place Where, int Index)
		{
			return Item < 0 || Where == Place::Bag || (Where == Place::Quick ? Gear.Items[Item].Weapon >= 0 : Where == Place::Worn && SlotOfPlace(Index) == Gear.Items[Item].Slot);
		};
		const int Moving = Read(From);
		const int Back = Read(To);
		if (Moving < 0 || !Goes(Moving, To.Where, To.Index) || !Goes(Back, From.Where, From.Index))
		{
			return false;
		}
		const auto Write = [&](ThingAt Where, int Item)
		{
			if (Where.Where == Place::Quick)
			{
				Hero.Weapons[Where.Index] = Item < 0 ? -1 : Gear.Items[Item].Weapon;
			}
			else if (Where.Where == Place::Worn)
			{
				Hero.Worn[Where.Index] = Item;
			}
			else if (Fits(Where))
			{
				Hero.Bag[Where.Index] = Item;
			}
			else
			{
				Hero.Bag.push_back(Item); // onto an empty square
			}
		};
		OnKey Was;
		if (To.Where == Place::Quick && Hero.Taken(To.Index))
		{
			Was = Lift(To);
		}
		Write(To, Moving);
		Write(From, Back);
		if (Was.Spell >= 0 || Was.Drink >= 0)
		{
			Rehome(Was, From.Where == Place::Quick ? From : ThingAt{Place::Quick, -1});
		}
		Hero.Bag.erase(std::remove(Hero.Bag.begin(), Hero.Bag.end(), -1), Hero.Bag.end());
		return Done(false);
	}

	/** Deals the next boss. All of them come up before any comes up again. */
	int Simulation::NextBoss(std::vector<int>& Here)
	{
		// They stay in the list until somebody is shut in with them. See RunGates.
		const auto Next = std::find_if(BossOrder.begin(), BossOrder.end(), [&Here](int Boss) { return std::find(Here.begin(), Here.end(), Boss) == Here.end(); });
		Here.push_back(Next == BossOrder.end() ? BossOrder.front() : *Next);
		return Here.back();
	}

	/** How many of the bosses you have not met are on a floor. They are spread over the floors to come, and one is kept for the last. */
	int Simulation::BossesOn(int Number)
	{
		const int Left = static_cast<int>(BossOrder.size());
		const int Most = std::min(Plan.Arenas, Left);
		const int Between = FloorPlan::Count(Tune) - Number;
		if (Between <= 0)
		{
			return Most;
		}
		const float Share = static_cast<float>(std::max(0, Left - 1)) / static_cast<float>(Between);
		const int Sure = Number <= Tune.Whole("Gameplay", "Boss", "SureUntil") ? 1 : 0;
		const int Whole = static_cast<int>(Share);
		return std::min(Most, std::max(Sure, Whole + (Rng.Chance(Share - static_cast<float>(Whole)) ? 1 : 0)));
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
		U.Health = U.MaxHealth = std::ceil(S.Health * Plan.EnemyPower * (Kind == UnitKind::Enemy ? Tune.Number("Gameplay", "Mobs", "HealthTimes") : 1.f));
		U.Lives = S.Lives;
		return U;
	}

	void Simulation::RefreshHero(Unit& U)
	{
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.Empty = Sheet.TooEmptyToShoot(Rules);
		Sheet.Refresh(Tune, Rules);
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
		if (Sheet.Unspent <= 0 || (InLesson() && StatOf(Lessons[Lesson].Goal) != static_cast<int>(Which)))
		{
			return false;
		}
		--Sheet.Unspent;
		++Sheet.Points[static_cast<int>(Which)];
		++Sheet.Spent[static_cast<int>(Which)];
		++SpentNow[static_cast<int>(Which)];
		if (Sheet.Unspent == 0 && !InLesson())
		{
			JudgePoints();
		}
		const float Before = U.MaxHealth;
		RefreshHero(U);
		U.Health += U.MaxHealth - Before;
		WorkOutSpells(U);
		return true;
	}

	/** Some people do not need a book. */
	void Simulation::WorkOutSpells(Unit& U)
	{
		HeroSheet& Sheet = Sheets[U.Type];
		if (InLesson())
		{
			return;
		}
		for (const auto& [Takes, Spell] : Rules.Classes[Sheet.Class].Learns)
		{
			if (Sheet.Points[static_cast<int>(Attribute::Intelligence)] >= Takes && !Sheet.Known[Spell])
			{
				Sheet.TakeSpell(Rules, Spell, false);
				Announce("You have worked out " + Rules.Spells[Spell].Label + " all by yourself", 5.f);
				Emit(EventKind::Worked, U.Pos, Spell);
			}
		}
	}

	/** Finds something for the narrator to say about how the points went. He says it once the game goes on. */
	void Simulation::JudgePoints()
	{
		const auto Names = [this](const std::string& Key)
		{
			std::vector<std::string> Out;
			std::istringstream In(Tune.Text("Gameplay", "Points", Key));
			for (std::string Name; std::getline(In, Name, ',');)
			{
				Out.push_back(Name);
			}
			return Out;
		};
		int All = 0;
		int Now = 0;
		int Most = 0;
		for (int I = 0; I < AttributeCount; ++I)
		{
			All += Sheet().Spent[I];
			Now += SpentNow[I];
			Most = SpentNow[I] > SpentNow[Most] ? I : Most;
		}
		const std::string Stat = AttributeName(Most);
		const bool OneWay = Sheet().Spent[Most] == All && All >= Tune.Whole("Gameplay", "Points", "AllFrom");
		const bool Mostly = SpentNow[Most] == Now && Now > 1;
		std::vector<std::string> Lines = OneWay ? Names("All" + Stat) : std::vector<std::string>{};
		const auto SaidIt = [this](const std::string& Which) { return std::find(Judged.begin(), Judged.end(), Which) != Judged.end(); };
		Lines.erase(std::remove_if(Lines.begin(), Lines.end(), SaidIt), Lines.end());
		const bool Sure = !Lines.empty();
		if (!Sure)
		{
			Lines = Mostly ? Names(Stat) : Now > 1 ? Names("Spread") : std::vector<std::string>{};
			Lines.erase(std::remove_if(Lines.begin(), Lines.end(), SaidIt), Lines.end());
		}
		std::fill(std::begin(SpentNow), std::end(SpentNow), 0);
		if (InLesson() || Lines.empty() || (!Sure && !Crumbs.Chance(Tune.Number("Gameplay", "Points", "Chance"))))
		{
			return;
		}
		Verdict = Lines[Crumbs.Int(0, static_cast<int>(Lines.size()) - 1)];
		Judged.push_back(Verdict);
	}

	bool Simulation::CanChooseClass() const
	{
		return Sheet().Class == 0 && Sheet().Level >= Tune.Whole("Characters", "Levelling", "ClassLevel");
	}

	/** Out of the class you were in, if any, and into this one. */
	void Simulation::Join(int Class)
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		for (int I = 0; I < AttributeCount; ++I)
		{
			Hero.Points[I] += Rules.Classes[Class].Bonus[I] - Rules.Classes[Hero.Class].Bonus[I];
		}
		Hero.Class = Class;
	}

	/** One more killed with a hand. Enough of them and it becomes what you do. */
	void Simulation::CountPunched()
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		++Hero.Punched;
		if (Hero.Punched == Rules.Skills.BareShows)
		{
			Emit(EventKind::SkillLearnt, Units[Controlled].Pos, 0);
			Announce(Rules.Skills.BareLabel + ", level " + std::to_string(Hero.Punched), 4.f);
			Verdict = Tune.Text("Skills", "Unarmed", "SayShows");
		}
		if (Hero.Punched == Rules.Skills.BareBrawler && Rules.Brawler >= 0)
		{
			// It is there if they want it. Nobody has to.
			Emit(EventKind::SkillGrew, Units[Controlled].Pos, 0);
			Announce("There is another class for you now, on the character screen", 5.f);
			Verdict = Tune.Text("Skills", "Unarmed", "SayOffer");
		}
		RefreshHero(Units[Controlled]);
	}

	bool Simulation::CanBrawl() const
	{
		return Rules.Brawler >= 0 && Sheet().Class != Rules.Brawler && Sheet().Punched >= Rules.Skills.BareBrawler;
	}

	/** Out with whatever you were, and all the points you have spent are yours again. */
	bool Simulation::TurnBrawler()
	{
		if (!CanBrawl())
		{
			return false;
		}
		Unit& U = Units[Controlled];
		HeroSheet& Hero = Sheets[U.Type];
		Join(Rules.Brawler);
		for (int I = 0; I < AttributeCount; ++I)
		{
			Hero.Points[I] -= Hero.Spent[I];
			Hero.Unspent += Hero.Spent[I];
			Hero.Spent[I] = SpentNow[I] = 0;
		}
		// With empty hands, if there is anywhere to put what was in them.
		for (int I = 0; I < WeaponsFirst && Hero.Weapons[Hero.Held] >= 0; ++I)
		{
			Hero.Held = Hero.Taken(I) ? Hero.Held : I;
		}
		RefreshHero(U);
		U.Health = std::min(U.Health, U.MaxHealth);
		Announce("You are now " + WithA(Rules.Classes[Rules.Brawler].Label) + ". Your points are yours to spend again.", 5.f);
		Verdict = Tune.Text("Skills", "Unarmed", "SayBrawler");
		return true;
	}

	bool Simulation::ChooseClass(int Class)
	{
		if (Class == Rules.Brawler && CanBrawl())
		{
			return TurnBrawler();
		}
		if (!CanChooseClass() || Class <= 0 || Class >= static_cast<int>(Rules.Classes.size()) || Rules.Classes[Class].Secret)
		{
			return false;
		}
		Unit& U = Units[Controlled];
		HeroSheet& Sheet = Sheets[U.Type];
		Join(Class);
		if (Rules.Classes[Class].Weapon >= 0)
		{
			const int Given = Rules.Classes[Class].Weapon;
			const int Slot = Sheet.Has(Rules, Rules.Gear.Weapons[Given].Item) ? -1 : Sheet.TakeWeapon(Rules, Given);
			Sheet.Held = Sheet.Beats(Rules, Slot, Sheet.Held) ? Slot : Sheet.Held;
		}
		if (Rules.Classes[Class].Spell >= 0)
		{
			Sheet.TakeSpell(Rules, Rules.Classes[Class].Spell, false);
		}
		if (std::all_of(std::begin(Sheet.Weapons), std::end(Sheet.Weapons), [](int Weapon) { return Weapon < 0; }) && !InLesson())
		{
			Verdict = Tune.Text("Gameplay", "Points", "UnarmedClass");
		}
		if (Rules.Classes[Class].Gift >= 0)
		{
			GiveItem(U, Rules.Classes[Class].Gift);
		}
		const float Before = U.MaxHealth;
		RefreshHero(U);
		U.Health += U.MaxHealth - Before;
		Announce("You are now " + WithA(Rules.Classes[Class].Label), 3.f);
		WorkOutSpells(U);
		return true;
	}

	void Simulation::FinishFloor()
	{
		TimeBonus = Purse.EarnGold(Tune, "GoldPerSecondLeft", Plan.Number, TimeLeft);
		if (Together)
		{
			Through.push_back(Controlled);
			return;
		}
		if (Plan.Number >= FloorCount)
		{
			State = Phase::Won;
			return;
		}
		EnterRest();
	}

	void Simulation::Lose(const std::string& Reason)
	{
		LostReason = Reason;
		State = Phase::Lost;
	}

	// ---- One step ---------------------------------------------------------------

	/** What goes on for one player whatever they are doing. */
	void Simulation::Tick(float Dt, bool Waiting, bool Resting)
	{
		AssistIn -= Dt;
		Vec Way;
		float Distance = 0.f;
		float On, Every;
		const bool Pointing = Compass(Way, &Distance);
		ArrowPace(Tune, Distance, On, Every);
		ArrowTime = Pointing && ArrowTime < Every ? ArrowTime + Dt : 0.f;
		BannerFor -= Dt;
		FlareFor -= Dt;
		LastItemFor -= Dt;
		LastSkillFor -= Dt;
		EtherealIn -= Dt;
		StubbornIn -= Dt;
		ShoutIn -= Dt;
		EmptyIn -= Dt;
		WarmFor -= Dt;
		AskedFor -= Dt;
		SeenArrow = SeenArrow || Pointing;
		Speak(Dt);
		if (!Waiting && !Resting)
		{
			HelpTheLost();
		}
	}

	void Simulation::Step(float Dt, const PlayerInput* Inputs, int Count)
	{
		if (!Walking())
		{
			return;
		}
		if (Together)
		{
			Become(0); // whoever has been looking
		}
		Through.clear();
		bool Skip = false;
		for (int H = 0; H < Heroes && H < Count; ++H)
		{
			Skip = Skip || (Inputs[H].Skip && (!Together || Map.ArenaAt(Units[H].Pos) == GateRoom));
			if (Inputs[H].Wants.What != Order::None && IsUp(H))
			{
				const Turn Theirs(*this, H);
				Obey(Inputs[H].Wants);
			}
		}
		if (GateFor > 0.f)
		{
			// Everybody watches the gate come up. Then it is time to be introduced.
			GateFor -= Dt;
			CardFor = GateFor > 0.f ? 0.f : Tune.Number("Gameplay", "Boss", "CardTime");
			return;
		}
		if (CardFor > 0.f)
		{
			// Everything holds its breath while the card is up.
			CardFor = Skip ? 0.f : CardFor - Dt;
			return;
		}
		if (Together && HowManyUp() == 0)
		{
			return; // there is nobody here for any of it to happen to
		}
		RunTime += Dt;
		const bool Resting = State == Phase::Rest;
		const float TimeWas = TimeLeft;
		Vec PlaceWas[MostHeroes];
		for (int H = 0; H < Heroes; ++H)
		{
			PlaceWas[H] = Units[H].Pos;
		}
		SlowFor -= Dt;
		const float World = Dt * WorldSpeed(); // everything but the player
		// The cave is good enough to wait while there is a boss to deal with.
		const bool Waiting = Resting || ClockStopped();
		TimeLeft -= Waiting ? 0.f : World * (AnyCan(ItemSkill::NoRush) ? 1.f - SkillNumber(ItemSkill::NoRush, "Share") : 1.f);
		FloorTime += Resting ? 0.f : Dt;
		for (int H = 0; H < Heroes; ++H)
		{
			if (IsUp(H) || !Together)
			{
				const Turn Theirs(*this, H);
				Tick(Dt, Waiting, Resting);
			}
		}
		if (!Waiting)
		{
			CrumbleAway(TimeWas, World);
		}
		else
		{
			Stones.clear();
		}
		if (!Resting && TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			const std::string Reason = "The floor caved in before you reached the exit gate.";
			if (Together)
			{
				CaveIn(Reason);
				return;
			}
			Emit(EventKind::CavedIn, Leader().Pos);
			Lose(Reason);
			return;
		}

		ThinkIn -= Dt;
		if (ThinkIn <= 0.f)
		{
			Think();
		}
		RunGates(World);
		for (int H = 0; H < Heroes; ++H)
		{
			if (IsUp(H) || !Together)
			{
				const Turn Theirs(*this, H);
				RunRooms(Dt);
			}
		}

		const int Ring = Together ? FightRoom() : -1; // while there is a fight on, everybody else holds still
		for (size_t I = 0; I < Units.size() && Walking(); ++I)
		{
			Unit& U = Units[I];
			if (U.Away || (Ring >= 0 && U.Arena != Ring && Map.ArenaAt(U.Pos) != Ring))
			{
				continue;
			}
			const float Pace = U.Kind == UnitKind::Hero ? Dt : World;
			U.AttackIn -= Pace;
			U.JumpFor -= Pace;
			U.SinceSwing += Pace;
			U.SinceDig += Pace;
			U.SinceHurt += Pace;
			U.ChillFor -= Pace;
			U.ClampFor -= Pace;
			U.BurnFor -= Pace;
			U.FrozenFor -= Pace;
			U.MarkedFor -= Pace;
			U.HasteFor -= Pace;
			U.ArrowsFor -= Pace;
			U.WasntIn -= Pace;
			U.RushFor -= Pace;
			U.Rush = U.RushFor > 0.f ? U.Rush : 0.f;
			U.SafeFor -= Pace;
			U.ShieldFor -= Pace;
			U.ShieldLeft = U.ShieldFor > 0.f ? U.ShieldLeft : 0.f;
			if (!U.Alive)
			{
				continue;
			}
			Become(U.Kind == UnitKind::Hero ? static_cast<int>(I) : MarkFor(U));
			if (U.Kind == UnitKind::Hero)
			{
				RunPlayer(U, static_cast<int>(I) < Count ? Inputs[I] : PlayerInput{}, Pace);
			}
			else if (U.Guest >= 0)
			{
				U.Vel = Vec{}; // no more of that
			}
			else if (U.FrozenFor > 0.f)
			{
				U.Vel = Vec{};
			}
			else if (U.Kind == UnitKind::Enemy)
			{
				RunEnemy(U, Pace);
			}
			else if (U.Kind == UnitKind::Friend)
			{
				RunFriend(U, Pace);
			}
			else
			{
				RunBoss(U, Pace);
			}
			if (U.Alive && U.Owed > 0.f)
			{
				const float Due = std::min(U.Owed, U.OwedEach * Pace);
				U.Owed -= Due;
				Hurt(U, Due, true);
			}
			if (U.Kind != UnitKind::Hero && U.Alive && U.BurnFor > 0.f)
			{
				const Turn Theirs(*this, IsUp(U.BurntBy) ? U.BurntBy : Controlled);
				Smoulder(U, Pace);
			}
			if (U.Kind == UnitKind::Hero && U.Alive && U.BurnFor > 0.f)
			{
				Hurt(U, U.BurnHurts * Pace);
			}
			if (U.Kind == UnitKind::Hero && U.Alive && !Airborne(U) && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Pool && !Sheet().Can(ItemSkill::Toasty))
			{
				if (U.SafeFor <= 0.f)
				{
					const float Hurts = Tune.Number("Gameplay", "Hazards", "LavaBurnHurts");
					U.BurnHurts = U.BurnFor > 0.f ? std::max(U.BurnHurts, Hurts) : Hurts;
					U.BurnFor = std::max(U.BurnFor, Tune.Number("Gameplay", "Hazards", "LavaBurns"));
					if (ShoutIn <= 0.f && SayingFor <= 0.f)
					{
						ShoutIn = Tune.Number("Gameplay", "Hazards", "ShoutEvery");
						Say(Rules.Starts[Sheet().Start].Burns);
					}
				}
				Hurt(U, Tune.Number("Gameplay", "Hazards", "PoolDamage") * Pace);
			}
		}
		Become(0);
		if (!Walking())
		{
			return;
		}
		SeparateUnits();
		MoveShots(Dt);
		LandSlams(World);
		RunPatches(World);
		for (int H = 0; H < Heroes; ++H)
		{
			const Turn Theirs(*this, H);
			BurnGold(World);
		}
		LandStrikes(Dt);
		PickUpLoot(Dt);
		if (Together)
		{
			RunRescues(Dt, Ring);
			MindTrades();
		}
		if (!Walking())
		{
			return;
		}

		// Heroes stay in the list when they fall; everything else is removed.
		const auto FirstHostile = Units.begin() + Heroes;
		Units.erase(std::remove_if(FirstHostile, Units.end(), [](const Unit& U) { return !U.Alive; }), Units.end());
		Units.insert(Units.end(), Arrivals.begin(), Arrivals.end());
		Arrivals.clear();

		if (InLesson())
		{
			RunLesson(Dt, Inputs[0], PlaceWas[0]);
		}
		if (Resting)
		{
			HearTheLate(Dt);
		}
		const int Here = MapNumber;
		for (int H = 0; H < Heroes && Walking() && MapNumber == Here; ++H)
		{
			if (IsUp(H) || !Together)
			{
				const Turn Theirs(*this, H);
				if (Resting)
				{
					Warm(Dt);
				}
				TryDoor(PlaceWas[H]);
			}
		}
	}

	/** The fire does you good. */
	void Simulation::Warm(float Dt)
	{
		Unit& U = Units[Controlled];
		if ((Map.Posts[0].Pos - U.Pos).Length() < Tune.Number("Gameplay", "Rest", "FireReach"))
		{
			if (!Warmed)
			{
				Warmed = true;
				WarmFor = Tune.Number("Gameplay", "Rest", "FireFlash");
				SayOnce(Rules.Starts[Sheet().Start].Warms);
			}
			WarmFor = U.Health < U.MaxHealth ? std::max(WarmFor, 0.3f) : WarmFor;
			U.Health = std::min(U.MaxHealth, U.Health + U.MaxHealth * Tune.Number("Gameplay", "Rest", "FireHeal") * Dt);
		}
	}

	void Simulation::RunPlayer(Unit& U, const PlayerInput& Input, float Dt)
	{
		const Vec Move = Input.Stand ? Vec{} : Input.Move;
		const Vec Aim = (Input.Aim - U.Pos).Unit();
		if (Aim.Length() > 0.f)
		{
			U.Facing = Aim;
		}
		if (Input.Potion)
		{
			Drink(U, ItemSlot::HealthPotion);
		}
		if (Input.ManaPotion)
		{
			Drink(U, ItemSlot::ManaPotion);
		}
		if (Input.Use && WareAt() >= 0)
		{
			BuyWare(WareAt());
		}
		HeroSheet& Sheet = Sheets[U.Type];
		Sheet.HealthIn -= Dt;
		Sheet.ManaIn -= Dt;
		if (U.Mending > 0.f)
		{
			// The rest of a potion, whoever is hitting you.
			const float Now = std::min(U.Mending, U.MendsAt * Dt);
			U.Health = std::max(U.Health, std::min(U.MaxHealth, U.Health + Now));
			U.Mending -= Now;
			U.MendsAt = U.Mending > 0.f ? U.MendsAt : 0.f;
		}
		if (Sheet.HealthIn <= 0.f)
		{
			U.Health = std::max(U.Health, std::min(U.MaxHealth, U.Health + Sheet.HealthBack * Dt));
		}
		Sheet.BreathIn -= Dt;
		Sheet.Mana = std::min(Sheet.MaxMana, Sheet.Mana + Sheet.ManaBack * Dt * (Sheet.ManaIn > 0.f ? Tune.Number("Characters", "Intelligence", "ManaInFight") : 1.f));
		Sheet.UltimateIn -= Dt;
		for (auto& Sort : Sheet.PotionIn)
		{
			for (float& Wait : Sort)
			{
				Wait -= Dt;
			}
		}
		for (float& Wait : Sheet.SpellIn)
		{
			Wait -= Dt;
		}

		// Any of the six keys casts, drinks or takes in hand whatever is on it.
		const int Quick = Input.Weapon >= 0 && Input.Weapon < QuickSlots ? Input.Weapon : -1;
		const int Key = Input.Spell >= 0 ? Input.Spell : Quick >= 0 && Sheet.SpellAt(Quick) >= 0 ? SpellSlots + Quick : -1;
		if (Quick >= 0 && Sheet.Drinks[Quick] >= 0)
		{
			Drink(U, Sheet.Drinks[Quick] == 0 ? ItemSlot::HealthPotion : ItemSlot::ManaPotion);
		}
		const bool Moving = Move.Length() > 0.1f;
		if (Input.Jump && U.JumpFor <= 0.f && Sheet.SprintLeft >= Sheet.JumpCost)
		{
			U.JumpFor = Tune.Number("Gameplay", "Jump", "Time");
			Sheet.SprintLeft -= Sheet.JumpCost;
			U.Leaping = U.Sprinting && Moving;
			if (Moving)
			{
				const float Speed = Tune.Number("Gameplay", "Jump", "Speed") * (U.Sprinting ? Tune.Number("Gameplay", "Sprint", "Speed") : 1.f);
				U.Vel = Move.Unit() * Speed;
			}
		}
		const bool Busy = Moving || Input.Dig || Input.Attack || Input.Jump || Key >= 0;
		const float Still = U.StillFor;
		U.StillFor = Busy ? 0.f : U.StillFor + Dt;
		U.Sprinting = Input.Sprint && Moving && !Sheet.Winded && Sheet.SprintLeft > 0.f;
		U.Hurrying = Input.Sprint && Input.Dig && !Sheet.Winded && Sheet.SprintLeft > 0.f;
		if (U.Sprinting)
		{
			Sheet.SprintLeft -= Dt;
			Noise(Tune.Number("Rooms", "Rooms", "SprintNoise") * Dt);
			Sheet.Winded = Sheet.SprintLeft <= 0.f;
		}
		else if (!U.Hurrying)
		{
			Sheet.SprintLeft = std::min(Sheet.MaxSprint, Sheet.SprintLeft + Dt * Sheet.SprintBack * (Sheet.BreathIn > 0.f ? Tune.Number("Characters", "Dexterity", "AfterShotShare") : 1.f));
			// Out of breath: a quarter has to come back before you can run again.
			Sheet.Winded = Sheet.Winded && Sheet.SprintLeft < Sheet.MaxSprint * 0.25f;
		}
		Drive(U, Move, Dt);
		PushDoor(U, Move, Dt);
		if (const int Here = Map.IndexAt(U.Pos); Here != U.WalkedOn)
		{
			// Sand comes out of your boots a little at a time, on anything that is not more sand.
			U.WalkedOn = Here;
			U.Sandy = Map.Cells[Here].Made == Soil::Sand ? U.Sandy : std::max(0.f, U.Sandy - Tune.Number("Gameplay", "Sand", "WearsOff"));
		}

		const int Spell = Key >= 0 && Key < SpellKeys ? Sheet.Spells[Key] : -1;
		if (Spell >= 0 && Rules.Spells[Spell].Kind >= SpellKind::Hop && ShutIn())
		{
			Announce("Not while you are shut in here", 2.f);
		}
		if (CanCast(Spell))
		{
			CastSpell(U, Spell, Input.Aim);
		}

		HoldWeapon(Input.Weapon);
		CheckPool(U);
		// One attack for each press. Keep hold of the key and letting go is an attack of its own.
		U.Wants = U.Wants || (Input.Attack && !U.Holding);
		const bool LetGo = U.Holding && !Input.Attack && U.HeldFor >= Rules.Skills.HoldTime;
		U.HeldFor = Input.Attack ? U.HeldFor + Dt : 0.f;
		U.Holding = Input.Attack;
		const bool Gone = Thrown();
		if (LetGo && !Gone)
		{
			Swing(U, Rules.Skills.Find(SkillWhen::Held));
		}
		else if (U.AttackIn <= 0.f && U.Wants && !Gone)
		{
			Swing(U, SkillNow(U, Move, Still));
		}
		else if (U.AttackIn <= 0.f && Input.Dig)
		{
			SwingPickaxe(U, DigTarget(U, Input.Aim), SkillNow(U, Move, Still));
		}
		CheckPool(U);
	}

	// ---- Sight and thinking -------------------------------------------------------

	void Simulation::Think()
	{
		ThinkIn = 0.2f;
		std::vector<Vec> Standing;
		for (int I = 0; I < Heroes; ++I)
		{
			if (IsUp(I))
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
		float Radius[MostHeroes];
		for (int H = 0; H < Heroes; ++H)
		{
			Radius[H] = Tune.Number("Gameplay", "Sight", "Radius");
			for (const SpellDef& Spell : Rules.Spells)
			{
				Radius[H] = Spell.Kind == SpellKind::Light && Of(H).FlareFor > 0.f ? std::max(Radius[H], Spell.Radius) : Radius[H];
			}
		}
		for (int I = 0; I < static_cast<int>(Map.Cells.size()); ++I)
		{
			if (ToHeroes[I] < 0 && Map.Cells[I].Kind != Tile::Pool)
			{
				continue;
			}
			const Vec P = Map.CenterOf(I);
			for (int H = 0; H < Heroes; ++H)
			{
				const bool Lit = IsUp(H) && (Units[H].Pos - P).Length() <= Radius[H] &&
					(Map.Cells[I].Kind != Tile::Pool || Map.ClearLine(Units[H].Pos, P)) &&
					static_cast<float>(ToHeroes[I]) * Hex::Width <= Radius[H] * 1.6f;
				// The tile itself and the walls around it.
				for (int Side = -1; Side < 6 && Lit; ++Side)
				{
					if (const int Shown = Side < 0 ? I : Map.Neighbour(I, Side); Shown >= 0)
					{
						Show(Shown, H);
					}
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

	Vec Simulation::Around(const Unit& U, Vec Wanted) const
	{
		for (const Post& Thing : Map.Posts)
		{
			const Vec Off = Thing.Pos - U.Pos;
			const Vec Way = Off.Unit();
			if (Off.Length() < Thing.Radius + StatsOf(U).Radius + 0.2f && Wanted.Unit().Dot(Way) > 0.35f)
			{
				// Along its edge, on whichever side is nearer to where it was going.
				const Vec Edge{-Way.Y, Way.X};
				return Edge * (Wanted.Dot(Edge) < 0.f ? -Wanted.Length() : Wanted.Length());
			}
		}
		return Wanted;
	}

	void Simulation::Drive(Unit& U, Vec Wanted, float Dt)
	{
		if (U.Kind != UnitKind::Hero)
		{
			Wanted = Around(U, Wanted);
		}
		if (!Airborne(U))
		{
			float Speed = StatsOf(U).Speed * Tune.Number("Gameplay", "Pace", "Walking");
			if (U.Kind == UnitKind::Hero && Wanted.Length() > 0.1f && Wanted.Unit().Dot(U.Facing) < -0.5f)
			{
				Speed *= Tune.Number("Gameplay", "Pace", "Backwards");
			}
			if (U.Sprinting)
			{
				Speed *= Tune.Number("Gameplay", "Sprint", "Speed");
			}
			if (U.Trait >= 0)
			{
				Speed *= Cast.Traits[U.Trait].Speed;
			}
			Speed *= 1.f + U.Rush;
			if (U.HasteFor > 0.f)
			{
				Speed *= Tune.Number("Spells", "Effects", "HasteSpeed");
			}
			if (U.ChillFor > 0.f)
			{
				Speed *= 1.f - Tune.Number("Spells", "Effects", U.Kind == UnitKind::Boss ? "ChillSlowBoss" : U.Kind == UnitKind::Hero ? "ChillSlowHero" : "ChillSlow");
			}
			Speed *= 1.f - U.Sandy;
			Speed *= U.ClampFor > 0.f ? Tune.Number("Gameplay", "Hazards", "ClampSpeed") : 1.f;
			if (U.Kind == UnitKind::Hero && std::any_of(Patches.begin(), Patches.end(), [&U](const Patch& P) { return P.Kind == PatchKind::Web && P.Wait <= 0.f && (P.Pos - U.Pos).Length() < P.Radius; }))
			{
				Speed *= Tune.Number("Gameplay", "Hazards", "WebSpeed");
			}
			const Vec Target = Wanted.Unit() * (Speed * std::min(1.f, Wanted.Length()));
			// On ice only the player slides; enemies are at home there.
			const bool Slippery = Plan.Theme == Biome::Ice && U.Kind == UnitKind::Hero && !Sheet().Can(ItemSkill::Toasty);
			const float Grip = Slippery ? 1.f - Exact::Pow(1.f - Tune.Number("Gameplay", "Hazards", "IceGrip"), Dt * 60.f) : 1.f;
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
