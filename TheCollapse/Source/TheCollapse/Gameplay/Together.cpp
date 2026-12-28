// More than one player in the same dungeon: whose turn it is, who is with whom, and what that does to the monsters.
#include "Gameplay/Simulation.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	// ---- Whose turn it is -----------------------------------------------------------

	void Simulation::Become(int Hero)
	{
		if (Hero != Controlled && !Kept.empty())
		{
			std::swap(static_cast<Personal&>(*this), Kept[Controlled]);
			std::swap(static_cast<Personal&>(*this), Kept[Hero]);
		}
		Controlled = Hero;
	}

	uint8_t Simulation::Sights(int Hero) const
	{
		int Out = 0;
		for (int H = 0; H < Heroes; ++H)
		{
			Out |= SameTeam(H, Hero) ? 1 << H : 0;
		}
		return static_cast<uint8_t>(Out);
	}

	void Simulation::Show(int CellIndex, int Hero)
	{
		Cell& C = Map.Cells[CellIndex];
		if (Together)
		{
			C.SeenBy = static_cast<uint8_t>(C.SeenBy | (1 << Hero));
		}
		else if (!C.Seen)
		{
			C.Seen = true;
			Changed.push_back(CellIndex);
		}
	}

	void Simulation::ShowTo(int Hero)
	{
		Become(Hero);
		if (!Together || State == Phase::Rest)
		{
			return;
		}
		const uint8_t Mine = Sights(Hero);
		for (int I = 0; I < static_cast<int>(Map.Cells.size()); ++I)
		{
			Cell& C = Map.Cells[I];
			if (const bool Seen = (C.SeenBy & Mine) != 0; Seen != C.Seen)
			{
				C.Seen = Seen;
				Changed.push_back(I);
			}
		}
	}

	// ---- Starting, coming and going --------------------------------------------------

	void Simulation::StartTogether(uint32_t Seed, const std::vector<Newcomer>& Who)
	{
		// Nothing from this PC may make a difference, or everybody's game would be a different one.
		KnownBosses.clear();
		NextId = 1;
		Runs = 0;
		MapNumber = 0;
		BeginRun(Seed);
		Together = true;
		Heroes = std::min(MostHeroes, static_cast<int>(Who.size()));
		Kept.assign(static_cast<size_t>(Heroes), Personal());
		static_cast<Personal&>(*this) = Personal();
		for (int H = 0; H < Heroes; ++H)
		{
			const Turn Theirs(*this, H);
			PlayerName = Who[H].Name;
			AddHero(NewHero(Who[H].Start));
			Crumbs.Unit(); // so that they do not all wake up saying the same
		}
	}

	void Simulation::OpenFloor(int Number)
	{
		EnterFloor(Number);
	}

	void Simulation::OpenRest(int First)
	{
		Opener = First;
		EnterRest();
	}

	void Simulation::Catch(const std::vector<Departed>& More)
	{
		for (size_t I = 0; I < More.size(); ++I)
		{
			if (I >= Late.size())
			{
				Late.push_back(More[I]);
			}
			Late[I].Times = More[I].Times;
			Late[I].Fresh = Late[I].Fresh || More[I].Fresh;
		}
		if (State == Phase::Rest)
		{
			SeatTheLate(Map.Posts[0].Pos);
		}
	}

	/** The end of a place, and of everybody still in it. */
	void Simulation::CaveIn(const std::string& Reason)
	{
		for (int H = 0; H < Heroes; ++H)
		{
			if (IsUp(H))
			{
				Units[H].Alive = false;
				const Turn Theirs(*this, H);
				Emit(EventKind::CavedIn, Units[H].Pos);
				Perish(Units[H], Reason);
			}
		}
		Fallen = true;
	}

	Simulation::Traveller Simulation::Depart(int Hero)
	{
		Traveller Out;
		Out.Body = Units[Hero];
		Out.Sheet = Sheets[Hero];
		Out.Mine = Of(Hero);
		Units[Hero].Away = true;
		Units[Hero].Alive = false;
		return Out;
	}

	void Simulation::Arrive(int Hero, const Traveller& Who)
	{
		const bool Dead = !Who.Body.Alive;
		Units[Hero] = Who.Body;
		Units[Hero].Away = Dead; // they can watch
		Sheets[Hero] = Who.Sheet;
		Of(Hero) = Who.Mine;
		if (!Dead)
		{
			const Turn Theirs(*this, Hero);
			Settle(Hero);
			ThinkIn = 0.f;
		}
	}

	int Simulation::HowManyUp() const
	{
		int Out = 0;
		for (int H = 0; H < Heroes; ++H)
		{
			Out += IsUp(H);
		}
		return Out;
	}

	/** Puts everybody somewhere of their own, well apart and about as far from the door as each other, with nothing hungry beside them. */
	void Simulation::Scatter()
	{
		const auto Number = [this](const char* Key) { return Tune.Number("Gameplay", "Together", Key); };
		std::vector<int> Open;
		for (int I = 0; I < static_cast<int>(Map.Cells.size()); ++I)
		{
			const auto Clear = [this](int Which) { return Which >= 0 && Map.Cells[Which].Kind == Tile::Floor && Map.Cells[Which].Arena < 0 && Map.Cells[Which].Chamber < 0; };
			bool Room = Clear(I);
			for (int Side = 0; Side < 6 && Room; ++Side)
			{
				Room = Clear(Map.Neighbour(I, Side));
			}
			if (Room)
			{
				Open.push_back(I);
			}
		}
		const float Far = (Map.Start - Map.Exit).Length();
		std::vector<Vec> Taken;
		for (int H = 0; H < Heroes; ++H)
		{
			if (Units[H].Away)
			{
				continue;
			}
			Vec Best = Map.Start;
			float Most = -1e9f;
			for (int Try = 0; Try < 60 && !Open.empty(); ++Try)
			{
				const Vec P = Map.CenterOf(Open[Rng.Int(0, static_cast<int>(Open.size()) - 1)]);
				float Apart = 1e9f;
				for (const Vec& Other : Taken)
				{
					Apart = std::min(Apart, (Other - P).Length());
				}
				// Far enough from everybody else is far enough. After that it is about being fair.
				const float Score = std::min(Apart, Number("Apart")) * 2.f - std::fabs((P - Map.Exit).Length() - Far);
				if (Score > Most)
				{
					Most = Score;
					Best = P;
				}
			}
			Taken.push_back(Best);
			Units[H].Pos = Best;
		}
		const float Clear = Number("Clear");
		Units.erase(std::remove_if(Units.begin() + Heroes, Units.end(), [&](const Unit& U)
		{
			return U.Kind == UnitKind::Enemy && U.Room < 0 && std::any_of(Taken.begin(), Taken.end(), [&](const Vec& P) { return (P - U.Pos).Length() < Clear; });
		}), Units.end());
	}

	void Simulation::Perish(Unit& U, const std::string& Reason)
	{
		U.Vel = Vec{};
		LostReason = Reason;
		U.Helped = 0.f;
		U.HelpedBy = -1;
		StopTrade();
		DropPurse(U);
		Emit(EventKind::HeroDown, U.Pos);
		TellAll(NameOfHero(U.Type) + " is dead", 4.f);
	}

	void Simulation::TellAll(const std::string& Text, float Seconds)
	{
		for (int H = 0; H < Heroes; ++H)
		{
			Of(H).Banner = Text;
			Of(H).BannerFor = Seconds;
		}
	}

	bool Simulation::AnyCan(ItemSkill Which) const
	{
		return std::any_of(Units.begin(), Units.begin() + Heroes, [&](const Unit& U) { return !U.Away && (U.Alive || !Together) && Sheets[U.Type].Can(Which); });
	}

	// ---- Who is with whom --------------------------------------------------------------

	std::vector<int> Simulation::Company() const
	{
		std::vector<int> Out = {Controlled};
		const int Room = Map.ArenaAt(Leader().Pos);
		const bool Shut = Room >= 0 && Map.Arenas[Room].State != ArenaState::Open;
		for (int H = 0; H < Heroes && Together; ++H)
		{
			if (H != Controlled && IsUp(H) && (Shut ? Map.ArenaAt(Units[H].Pos) == Room : SameTeam(H, Controlled) && (Units[H].Pos - Leader().Pos).Length() < Tune.Number("Gameplay", "Together", "Near")))
			{
				Out.push_back(H);
			}
		}
		return Out;
	}

	float Simulation::Tougher(const char* What, int People) const
	{
		return People < 2 ? 1.f : 1.f + static_cast<float>(People - 1) * Tune.Number("Gameplay", "Together", What);
	}

	int Simulation::Stranger() const
	{
		int Best = -1;
		float Nearest = Together ? Tune.Number("Gameplay", "Together", "Meet") : 0.f;
		for (int H = 0; H < Heroes; ++H)
		{
			const float Far = (Units[H].Pos - Leader().Pos).Length();
			if (H != Controlled && IsUp(H) && !SameTeam(H, Controlled) && Far < Nearest)
			{
				Nearest = Far;
				Best = H;
			}
		}
		return Best;
	}

	bool Simulation::Team()
	{
		const int Who = AskedFor > 0.f && Asked >= 0 && !SameTeam(Asked, Controlled) ? Asked : Stranger();
		if (Who < 0)
		{
			return false;
		}
		const int Me = Controlled;
		if (Who != Asked || AskedFor <= 0.f)
		{
			Of(Who).Asked = Me;
			Of(Who).AskedFor = Tune.Number("Gameplay", "Together", "AskFor");
			Announce("You have asked " + NameOfHero(Who) + " to join you", 4.f);
			Emit(EventKind::Asked, Leader().Pos, Who);
			return true;
		}
		// Yes. Whoever was with either of them is with both of them now.
		const int Theirs = Of(Who).Party;
		const int Mine = Party;
		const int Now = Theirs >= 0 ? Theirs : Mine >= 0 ? Mine : Parties++;
		for (int H = 0; H < Heroes; ++H)
		{
			Personal& One = Of(H);
			if (H == Me || H == Who || (One.Party >= 0 && (One.Party == Mine || One.Party == Theirs)))
			{
				One.Party = Now;
				One.Banner = H == Me ? "You are with " + NameOfHero(Who) + " now" : NameOfHero(H == Who ? Me : Who) + " is with you now";
				One.BannerFor = 4.f;
			}
		}
		Asked = -1;
		AskedFor = 0.f;
		Emit(EventKind::TeamedUp, Leader().Pos, Who);
		return true;
	}

	void Simulation::LeaveTeam()
	{
		for (int H = 0; H < Heroes; ++H)
		{
			if (H != Controlled && Party >= 0 && Of(H).Party == Party)
			{
				Of(H).Banner = NameOfHero(Controlled) + " has gone off on their own";
				Of(H).BannerFor = 4.f;
			}
		}
		Party = -1;
	}

	/** Everything they had on them, in a heap. */
	void Simulation::DropPurse(const Unit& U)
	{
		if (Purse.Gold <= 0 && Purse.Gems <= 0)
		{
			return;
		}
		Loot Heap;
		Heap.Id = NextId++;
		Heap.Pos = U.Pos;
		Heap.Item = Loot::Money;
		Heap.Gold = Purse.Gold;
		Heap.Gems = Purse.Gems;
		Heap.Whose = Controlled;
		Drops.push_back(Heap);
		Purse.Gold = Purse.Gems = 0;
	}

	void Simulation::RunRescues(float Dt, int Ring)
	{
		const float Reach = Tune.Number("Gameplay", "Together", "RescueReach");
		const float Whole = Tune.Number("Gameplay", "Together", "RescueTime");
		for (int D = 0; D < Heroes; ++D)
		{
			Unit& Dead = Units[D];
			if (Dead.Away || Dead.Alive || (Ring >= 0 && Map.ArenaAt(Dead.Pos) != Ring))
			{
				continue;
			}
			// Whoever has begun carries on, and otherwise the nearest.
			int Best = -1;
			float Nearest = Reach;
			for (int H = 0; H < Heroes; ++H)
			{
				const float Far = (Units[H].Pos - Dead.Pos).Length() * (H == Dead.HelpedBy ? 0.5f : 1.f);
				if (H != D && IsUp(H) && SameTeam(H, D) && (Units[H].Pos - Dead.Pos).Length() < Reach && Far < Nearest)
				{
					Nearest = Far;
					Best = H;
				}
			}
			if (Best < 0 || Best != Dead.HelpedBy)
			{
				Dead.HelpedBy = Best;
				Dead.Helped = 0.f;
				if (Best >= 0)
				{
					const Turn Theirs(*this, Best);
					Emit(EventKind::Helping, Dead.Pos, D);
				}
			}
			if (Best < 0)
			{
				continue;
			}
			Unit& Friend = Units[Best];
			Dead.Helped = Friend.SinceHurt <= Dt * 1.5f ? 0.f : Dead.Helped + Dt; // being hit means starting again
			if (Dead.Helped < Whole)
			{
				continue;
			}
			const Turn Theirs(*this, D);
			Dead.Alive = true;
			Dead.Helped = 0.f;
			Dead.HelpedBy = -1;
			const int Under = Map.IndexAt(Dead.Pos);
			Dead.Pos = Map.Solid(Under) || Map.Cells[Under].Kind == Tile::Pool ? Friend.Pos : Dead.Pos;
			Dead.Vel = Vec{};
			RefreshHero(Dead);
			Dead.Health = Dead.MaxHealth * Tune.Number("Gameplay", "Together", "RescueHealth");
			Dead.AttackIn = Dead.JumpFor = Dead.HeldFor = Dead.StillFor = 0.f;
			Dead.ChillFor = Dead.BurnFor = Dead.ClampFor = Dead.FrozenFor = Dead.Owed = Dead.Mending = 0.f;
			Dead.Holding = Dead.Wants = false;
			Dead.SafeFor = Tune.Number("Gameplay", "Together", "RescueSafe");
			LostReason.clear();
			Emit(EventKind::Revived, Dead.Pos, Best);
			const char* const After[4] = {"It was the smell that did it.", "Nobody mention the crying.", "Drinks are on them.", "Death has kept the receipt."};
			TellAll(NameOfHero(D) + " is back, thanks to " + NameOfHero(Best) + ". " + After[(D + Best * 3 + Plan.Number) % 4], 4.f);
			ThinkIn = 0.f;
		}
	}

	// ---- What monsters make of it --------------------------------------------------------

	/** Which hero a monster is minding: the nearest one, but it does not change its mind over every step somebody takes. */
	int Simulation::MarkFor(Unit& U) const
	{
		if (Heroes == 1)
		{
			return 0;
		}
		const int Room = U.Arena;
		const auto Can = [&](int H) { return IsUp(H) && (Room < 0 || HowManyIn(Room) == 0 || Map.ArenaAt(Units[H].Pos) == Room); };
		int Best = Can(U.After) ? U.After : -1;
		float Nearest = Best >= 0 ? (Units[Best].Pos - U.Pos).Length() * 0.75f : 1e9f;
		for (int H = 0; H < Heroes; ++H)
		{
			const float Far = Can(H) ? (Units[H].Pos - U.Pos).Length() : 1e9f;
			if (Far < Nearest)
			{
				Nearest = Far;
				Best = H;
			}
		}
		return U.After = std::max(0, Best);
	}

	int Simulation::HowManyIn(int Room) const
	{
		int Out = 0;
		for (int H = 0; H < Heroes; ++H)
		{
			Out += IsUp(H) && Map.ArenaAt(Units[H].Pos) == Room;
		}
		return Out;
	}

	int Simulation::FightRoom() const
	{
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			if (Map.Arenas[I].State == ArenaState::Sealed)
			{
				return I;
			}
		}
		return -1;
	}

	/** Everybody who went in is dead. The boss has a sit down, and the door opens for whoever is next. */
	void Simulation::Reset(int Room)
	{
		int Type = -1;
		for (const Unit& U : Units)
		{
			Type = U.Kind == UnitKind::Boss && U.Arena == Room && U.Alive ? U.Type : Type;
		}
		const auto Theirs = [Room](const Unit& U) { return U.Kind != UnitKind::Hero && U.Arena == Room; };
		Units.erase(std::remove_if(Units.begin(), Units.end(), Theirs), Units.end());
		Arrivals.erase(std::remove_if(Arrivals.begin(), Arrivals.end(), Theirs), Arrivals.end());
		Slams.clear();
		Patches.clear();
		Shots.clear();
		Arena& A = Map.Arenas[Room];
		A.State = Type >= 0 ? ArenaState::Open : ArenaState::Cleared;
		if (Type >= 0)
		{
			Unit Boss = MakeHostile(UnitKind::Boss, Type, A.Center);
			Boss.Arena = Room;
			if (StatsOf(Boss).Style == BossStyle::Couch)
			{
				Map.Bury(Room, static_cast<int>(Own(Boss, "Children")), static_cast<int>(Own(Boss, "LooseWalls")), Tune.Number("MapDesign", BiomeName(Plan.Theme), "BlockHealth"), Rng);
			}
			Units.push_back(Boss);
		}
		for (int I = 0; I < Map.Count(); ++I)
		{
			if (Map.Cells[I].Arena == Room)
			{
				Changed.push_back(I);
			}
		}
		Emit(EventKind::GateOpened, A.Center);
		ThinkIn = 0.f;
	}

	void Simulation::WorkOut()
	{
		for (HeroSheet& Sheet : Sheets)
		{
			Sheet.Refresh(Tune, Rules);
		}
	}

	uint32_t Simulation::Dice() const
	{
		Random Next = Rng;
		return static_cast<uint32_t>(Next.Int(0, 0x3FFFFFFF));
	}

	// ---- Things asked for ------------------------------------------------------------------

	bool Simulation::Obey(const Wish& What)
	{
		// Only what is really there can be asked for: some of this comes from other people's computers.
		const auto Item = [this](int Which) { return Which >= 0 && Which < static_cast<int>(Rules.Gear.Items.size()); };
		switch (What.What)
		{
		case Order::SpendPoint: return What.A >= 0 && What.A < AttributeCount && SpendPoint(static_cast<Attribute>(What.A));
		case Order::ChooseClass: return ChooseClass(What.A);
		case Order::TurnBrawler: return TurnBrawler();
		case Order::BuyWare: return (HasShop && (AtKeeper() || WareAt() >= 0)) && BuyWare(What.A);
		case Order::BuyBack: return AtKeeper() && BuyBack(What.A);
		case Order::BuyFromKeeper: return AtKeeper() && Item(What.A) && BuyFromKeeper(What.A);
		case Order::SellFromBag:
			if (AtKeeper())
			{
				SellFromBag(What.A);
			}
			return true;
		case Order::SellWeapon:
			if (AtKeeper())
			{
				SellWeapon(What.A);
			}
			return true;
		case Order::EquipFromBag: EquipFromBag(What.A); return true;
		case Order::ReadBook: return ReadBook(What.A);
		case Order::HoldWeapon: HoldWeapon(What.A); return true;
		case Order::MoveThing:
			return What.A >= 0 && What.A <= static_cast<int>(Place::Drink) && What.C >= 0 && What.C <= static_cast<int>(Place::Drink) &&
				MoveThing({static_cast<Place>(What.A), What.B}, {static_cast<Place>(What.C), What.D});
		case Order::Lay: return AtForge() && Item(What.A) && Lay(What.A);
		case Order::ClearAnvil: Anvil.clear(); Welded = -1; return true;
		case Order::Weld: return AtForge() && Weld();
		case Order::Hone: return AtForge() && Item(What.A) && Hone(What.A);
		case Order::Team: return Team();
		case Order::LeaveTeam: LeaveTeam(); return true;
		case Order::Trade: return StartTrade(What.A);
		case Order::TradeItem: return Item(What.A) && PutIn(What.A);
		case Order::TradeBack: return TakeBack(What.A);
		case Order::TradeGold: PutMoney(What.A, 0); return true;
		case Order::TradeGems: PutMoney(0, What.A); return true;
		case Order::TradeAgree: return Agree(What.A);
		case Order::TradeStop: StopTrade(); return true;
		case Order::Quit:
			Units[Controlled].Alive = false;
			Perish(Units[Controlled], "You went home.");
			TellAll(NameOfHero(Controlled) + " has gone home", 4.f);
			return true;
		default: return false;
		}
	}
}
