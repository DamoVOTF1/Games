// The rooms somebody has built: getting in, who is there, and what is odd about each of them. The numbers are in Rooms.ini.
#include "Gameplay/Simulation.h"
#include "Rules/Exact.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace collapse
{
	// ---- Getting in -----------------------------------------------------------------

	void Simulation::HitWall(Unit& U, int CellIndex)
	{
		Cell& C = Map.Cells[CellIndex];
		const Chamber& Room = Map.Chambers[C.Chamber];
		// From the inside anything will do, so that nobody is stuck in there.
		const bool Inside = Map.ChamberAt(U.Pos) == C.Chamber;
		const bool Door = CellIndex == Room.Door;
		const float Force = Inside || Room.Way == WayIn::Strength ? Sheets[U.Type].Digging
			: Door && Room.Way == WayIn::Lock ? static_cast<float>(Sheets[U.Type].Get(Attribute::Dexterity))
			: Door ? Sheets[U.Type].Digging * Tune.Number("Rooms", "Rooms", "RuneDoor") : 0.f;
		if (Force <= 0.f && WrongWayIn <= 0.f)
		{
			WrongWayIn = Tune.Number("Rooms", "Rooms", "SayEvery");
			Announce(Tune.Text("Rooms", "Rooms", Room.Way == WayIn::Magic ? "SayRunes" : "SayIron"), Tune.Number("Rooms", "Rooms", "SayFor"));
		}
		C.Health -= Force;
		if (C.Health > 0.f)
		{
			Emit(EventKind::BlockHit, Map.CenterOf(CellIndex));
			return;
		}
		Breach(CellIndex);
	}

	void Simulation::Breach(int CellIndex)
	{
		Cell& C = Map.Cells[CellIndex];
		C.Kind = Tile::Floor;
		C.Dug = true;
		C.Health = 0.f;
		Emit(CellIndex == Map.Chambers[C.Chamber].Door ? EventKind::DoorOpened : EventKind::BlockBroken, Map.CenterOf(CellIndex));
		Changed.push_back(CellIndex);
		if (!Map.Chambers[C.Chamber].Open)
		{
			// Off comes the roof, so the whole house looks different.
			Map.Chambers[C.Chamber].Open = true;
			for (int I = 0; I < Map.Count(); ++I)
			{
				if (Map.Cells[I].Chamber == C.Chamber && I != CellIndex)
				{
					Changed.push_back(I);
				}
			}
		}
		ThinkIn = 0.f;
	}

	void Simulation::PushDoor(const Unit& U, Vec Move, float Dt)
	{
		for (const Chamber& Room : Map.Chambers)
		{
			if (Room.Way != WayIn::Strength || Map.Cells[Room.Door].Kind != Tile::Brick)
			{
				continue;
			}
			const Vec Off = Map.CenterOf(Room.Door) - U.Pos;
			if (Move.Length() > 0.1f && Off.Length() < StatsOf(U).Radius + Hex::Width * 0.5f + 0.25f && Off.Unit().Dot(Move.Unit()) > 0.6f)
			{
				DoorFor += Dt;
				if (DoorFor >= Tune.Number("Rooms", "Rooms", "Push"))
				{
					DoorFor = 0.f;
					Breach(Room.Door);
				}
				return;
			}
		}
		DoorFor = 0.f;
	}

	void Simulation::Dispel(Vec P, float Reach, float Times)
	{
		for (const int I : Map.Near(P, Reach))
		{
			Cell& C = Map.Cells[I];
			if (C.Kind != Tile::Brick || Map.Chambers[C.Chamber].Way != WayIn::Magic)
			{
				continue;
			}
			C.Health -= Times * static_cast<float>(Sheet().Get(Attribute::Intelligence));
			if (C.Health > 0.f)
			{
				Emit(EventKind::BlockHit, Map.CenterOf(I));
			}
			else
			{
				Breach(I);
			}
		}
	}

	// ---- Who is there ---------------------------------------------------------------

	void Simulation::FillRooms()
	{
		for (int I = 0; I < static_cast<int>(Map.Chambers.size()); ++I)
		{
			Chamber& Room = Map.Chambers[I];
			const auto Fits = [this](int Which) { return Cast.Rooms[Which].From <= Plan.Number; };
			auto Next = std::find_if(RoomOrder.begin(), RoomOrder.end(), Fits);
			if (Next == RoomOrder.end())
			{
				// Everybody has had a turn, so they go round again.
				for (int Which = 0; Which < static_cast<int>(Cast.Rooms.size()); ++Which)
				{
					RoomOrder.insert(RoomOrder.begin() + Rng.Int(0, static_cast<int>(RoomOrder.size())), Which);
				}
				Next = std::find_if(RoomOrder.begin(), RoomOrder.end(), Fits);
			}
			Room.Who = *Next;
			RoomOrder.erase(Next);
			const RoomDef& Def = Cast.Rooms[Room.Who];
			const auto Add = [&](int Type, Vec Where)
			{
				Unit U = MakeHostile(UnitKind::Enemy, Type, Where);
				U.Room = I;
				U.Dozing = StatsOf(U).Does == Manner::Sleeps;
				U.Stir = -Rng.Range(0.f, 1.2f); // some sleep better than others
				U.Facing = Hex::SideNormal(Rng.Int(0, 5));
				Units.push_back(U);
			};
			for (int Mob = 0; Mob < Def.Count; ++Mob)
			{
				const float Turn = 6.2832f * (static_cast<float>(Mob) + Rng.Range(-0.25f, 0.25f)) / static_cast<float>(Def.Count);
				Add(Def.Mobs[Rng.Int(0, static_cast<int>(Def.Mobs.size()) - 1)], Room.Center + Vec{Exact::Cos(Turn), Exact::Sin(Turn)} * (Room.Radius * Rng.Range(0.45f, 0.7f)));
			}
			Add(Def.Elite, Room.Center);
			Unit& Elite = Units.back();
			Elite.Trait = Rng.Int(0, static_cast<int>(Cast.Traits.size()) - 1);
			const TraitDef& Trait = Cast.Traits[Elite.Trait];
			Elite.Health = Elite.MaxHealth = std::ceil(Elite.MaxHealth * Trait.Health);
			Elite.Power *= Trait.Damage;
		}
	}

	void Simulation::RunRooms(float Dt)
	{
		RoomFor -= Dt;
		RegretIn -= Dt;
		WrongWayIn -= Dt;
		const int Here = Map.ChamberAt(Leader().Pos);
		if (Here >= 0 && !Map.Chambers[Here].Entered)
		{
			Map.Chambers[Here].Entered = true;
			RoomCard = Here;
			RoomFor = Tune.Number("Rooms", "Rooms", "IntroTime");
			Emit(EventKind::RoomEntered, Map.Chambers[Here].Center, Map.Chambers[Here].Who);
		}
	}

	const Unit* Simulation::EliteOf(int Room) const
	{
		const auto Found = std::find_if(Units.begin(), Units.end(), [Room](const Unit& U) { return U.Alive && U.Room == Room && U.Trait >= 0; });
		return Found == Units.end() ? nullptr : &*Found;
	}

	std::string Simulation::NameOf(const Unit& U) const
	{
		return U.Trait < 0 ? StatsOf(U).Label : StatsOf(U).Label + ", " + Cast.Traits[U.Trait].Label;
	}

	// ---- What is odd about them -------------------------------------------------------

	void Simulation::Noise(float Loud)
	{
		const int Here = Map.ChamberAt(Leader().Pos);
		for (Unit& U : Units)
		{
			// Their mother is so tired that it takes more than noise.
			if (Here >= 0 && U.Alive && U.Dozing && U.Room == Here && Cast.Rooms[Map.Chambers[Here].Who].What == Gimmick::Asleep && (U.Pos - Leader().Pos).Length() < Tune.Number("Rooms", "Rooms", "Hears"))
			{
				U.Stir += Loud;
				if (U.Stir >= 1.f)
				{
					Rouse(U);
				}
			}
		}
	}

	void Simulation::Rouse(Unit& U)
	{
		if (U.Dozing)
		{
			U.Dozing = false;
			U.Awake = true;
			U.AttackIn = std::max(U.AttackIn, 0.6f);
			Emit(EventKind::Roused, U.Pos, U.Type);
		}
	}

	/** Changes what a blow does to somebody in a room. Returns false if it does nothing at all. */
	bool Simulation::RoomTakes(Unit& U, float& Amount)
	{
		const RoomDef& Def = Cast.Rooms[Map.Chambers[U.Room].Who];
		if (Def.What == Gimmick::Union && U.Trait >= 0 && std::any_of(Units.begin(), Units.end(), [&U](const Unit& Other) { return Other.Alive && Other.Room == U.Room && Other.Trait < 0; }))
		{
			Emit(EventKind::Shrugged, U.Pos);
			return false;
		}
		if (U.Dozing)
		{
			Amount *= Tune.Number("Rooms", "Rooms", "SleepTimes");
			Rouse(U);
		}
		if (Def.What == Gimmick::Orphans && U.Trait < 0)
		{
			for (Unit& Other : Units)
			{
				if (Other.Alive && Other.Room == U.Room && Other.Trait >= 0)
				{
					Rouse(Other);
				}
			}
		}
		return true;
	}

	void Simulation::RoomDeath(const Unit& U)
	{
		if (U.Trait >= 0)
		{
			if (const float Burst = Cast.Traits[U.Trait].Burst; Burst > 0.f)
			{
				Slam Blow;
				Blow.Id = NextId++;
				Blow.Pos = U.Pos;
				Blow.Radius = Burst;
				Blow.LandsIn = Blow.Windup = 0.9f;
				Blow.Damage = StatsOf(U).Damage * U.Power;
				Slams.push_back(Blow);
			}
			return;
		}
		const float More = Cast.Rooms[Map.Chambers[U.Room].Who].Nastier;
		for (Unit& Other : Units)
		{
			if (More > 0.f && Other.Alive && Other.Room == U.Room && Other.Trait >= 0)
			{
				Other.Power *= 1.f + More;
				Other.Heat += 1.f;
				Emit(EventKind::Roused, Other.Pos, Other.Type);
			}
		}
	}

	/** Sheep keep away, puppies do not, and some of them are asleep. Returns false for anybody who fights like the rest. */
	bool Simulation::RunRoomer(Unit& U, float Dt)
	{
		if (U.Room < 0)
		{
			return false;
		}
		if (U.Dozing)
		{
			U.Vel = Vec{};
			return true;
		}
		const Stats& S = StatsOf(U);
		if (!U.Awake || S.Does == Manner::Fights || S.Does == Manner::Sleeps)
		{
			return false;
		}
		const Vec Off = Leader().Pos - U.Pos;
		const float Far = Off.Length();
		U.SpecialIn -= Dt;
		if (S.Does == Manner::Flees)
		{
			const bool Scared = Far < 3.4f && Map.ClearLine(U.Pos, Leader().Pos);
			if (U.SpecialIn <= 0.f || (Scared && U.Stage == 0))
			{
				// Off in a new direction: away from you, more or less, or nowhere in particular.
				const float Turn = Scared ? Exact::Atan2(-Off.Y, -Off.X) + Rng.Range(-1.1f, 1.1f) : Rng.Range(0.f, 6.2832f);
				U.Way = Vec{Exact::Cos(Turn), Exact::Sin(Turn)} * (Scared ? 1.f : Rng.Chance(0.55f) ? 0.f : 0.35f);
				U.SpecialIn = Scared ? Rng.Range(0.35f, 0.7f) : Rng.Range(1.f, 2.6f);
				U.Stage = Scared ? 1 : 0;
			}
			U.Facing = U.Way.Length() > 0.f ? U.Way.Unit() : U.Facing;
			Drive(U, U.Way, Dt);
			return true;
		}
		// Delighted to see you.
		U.Facing = Far > 0.01f ? Off.Unit() : U.Facing;
		Drive(U, Far < 1.1f ? Vec{} : Far < 3.f && Map.ClearLine(U.Pos, Leader().Pos) ? U.Facing : Follow(U, ToHeroes), Dt);
		return true;
	}

	// ---- Feeling bad about it -----------------------------------------------------------

	void Simulation::Regret(const Unit& U)
	{
		const Stats& S = StatsOf(U);
		if (U.Type >= static_cast<int>(Slain.size()))
		{
			Slain.resize(static_cast<size_t>(U.Type) + 1, 0);
		}
		++Slain[U.Type];
		if (S.Does == Manner::Flees || S.Does == Manner::Follows)
		{
			Emit(EventKind::PoorThing, U.Pos, U.Type);
		}
		std::vector<std::string> Fresh;
		std::copy_if(S.Regrets.begin(), S.Regrets.end(), std::back_inserter(Fresh), [this](const std::string& Words) { return !Stale(Words); });
		if (Fresh.empty() || RegretIn > 0.f || SayingFor > 0.f || !Crumbs.Chance(S.RegretChance))
		{
			return;
		}
		RegretIn = Tune.Number("Rooms", "Rooms", "RegretEvery");
		SayOnce(Fresh[Crumbs.Int(0, static_cast<int>(Fresh.size()) - 1)]);
	}

	std::string Simulation::Guilt() const
	{
		const auto Killed = [this](const char* Who) { const int Type = Cast.FindEnemy(Who); return Type < static_cast<int>(Slain.size()) ? Slain[Type] : 0; };
		const int Sheep = Killed("Sheep"), Puppies = Killed("Puppy");
		if (Sheep + Puppies == 0)
		{
			return {};
		}
		const std::string Pups = Puppies == 0 ? "" : std::to_string(Puppies) + (Puppies == 1 ? " puppy" : " puppies");
		return "Of those, " + (Sheep == 0 ? Pups : std::to_string(Sheep) + " sheep" + (Puppies == 0 ? "" : " and " + Pups)) + ". Sleep well.";
	}
}
