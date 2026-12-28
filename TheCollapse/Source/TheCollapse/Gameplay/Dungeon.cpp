#include "Gameplay/Dungeon.h"

namespace collapse
{
	void Dungeon::Start(uint32_t Seed, const std::vector<Simulation::Newcomer>& Who)
	{
		Floor.StartTogether(Seed, Who);
		Cave.StartTogether(Seed ^ 0x77777777u, Who);
		At.assign(static_cast<size_t>(Floor.HeroCount()), Where::Floor);
		Down.assign(At.size(), {});
		for (int P = 0; P < Players(); ++P)
		{
			Cave.Depart(P);
		}
		CaveOpen = Over = false;
		CaveFor = -1.f;
		Floor.OpenFloor(1);
	}

	int Dungeon::NextToWatch(int From) const
	{
		for (int Step = 1; Step <= Players(); ++Step)
		{
			if (const int Who = (From + Step) % Players(); IsPlaying(Who))
			{
				return Who;
			}
		}
		return -1;
	}

	void Dungeon::OpenCave(int First)
	{
		CaveOpen = true;
		CaveFor = -1.f;
		Cave.Plan = Floor.Plan;
		Cave.Late = Floor.Late;
		Cave.Fallen = false;
		Cave.OpenRest(First);
	}

	void Dungeon::Step(float Dt, const PlayerInput* Inputs)
	{
		if (Over)
		{
			return;
		}
		for (int P = 0; P < Players(); ++P)
		{
			At[P] = At[P] == Where::Below && Inputs[P].Wants.What == Order::Quit ? Where::Dead : At[P];
		}
		Floor.Step(Dt, Inputs, Players());
		for (const int Who : Floor.Through)
		{
			const Simulation::Traveller Leaves = Floor.Depart(Who);
			if (Floor.Plan.Number >= Floor.FloorCount)
			{
				At[Who] = Where::Out;
				continue;
			}
			if (!CaveOpen)
			{
				// It is set up for whoever is first, because they are the one who will be looking at the shop.
				Cave.Arrive(Who, Leaves);
				OpenCave(Who);
			}
			else
			{
				Cave.Catch(Floor.Late);
			}
			Cave.Arrive(Who, Leaves);
			At[Who] = Where::Cave;
		}
		if (CaveOpen)
		{
			Cave.Step(Dt, Inputs, Players());
			for (const int Who : Cave.Through)
			{
				Down[Who] = Cave.Depart(Who);
				At[Who] = Where::Below;
				Cave.TellAll(Cave.NameOfHero(Who) + " has gone down", 3.f);
			}
			if (Floor.HowManyUp() == 0)
			{
				const float Whole = Tune.Number("Gameplay", "Together", "RestFor");
				if (CaveFor < 0.f)
				{
					CaveFor = Whole;
					Cave.TellAll("There is nothing left up there. This will be next.", 5.f);
				}
				CaveFor -= Dt;
				if (CaveFor <= 0.f)
				{
					CaveFor = 0.f;
					Cave.CaveIn("The rest area caved in with you still in it.");
				}
			}
		}
		for (int P = 0; P < Players(); ++P)
		{
			At[P] = At[P] == Where::Dead && Floor.IsUp(P) ? Where::Floor : At[P]; // somebody has brought them round
			At[P] = IsPlaying(P) && !PlaceOf(P).IsUp(P) ? Where::Dead : At[P];
		}
		if (Count(Where::Floor) + Count(Where::Cave) == 0)
		{
			GoOn();
		}
	}

	/** Nobody left in either place: down to the next floor with whoever is waiting there, or that is that. */
	void Dungeon::GoOn()
	{
		if (Count(Where::Below) == 0)
		{
			Over = true;
			return;
		}
		Floor.Late = Cave.Late;
		for (int P = 0; P < Players(); ++P)
		{
			if (At[P] == Where::Below)
			{
				Floor.Arrive(P, Down[P]);
				At[P] = Where::Floor;
			}
			else
			{
				Floor.Units[P].Away = true;
				Floor.Units[P].Alive = false;
			}
		}
		CaveOpen = false;
		CaveFor = -1.f;
		Floor.OpenFloor(Floor.Plan.Number + 1);
	}
}
