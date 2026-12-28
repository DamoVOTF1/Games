#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	/** Direction of the next step along a walking field, or zero if there is no way. */
	Vec Simulation::Follow(const Unit& U, const std::vector<int>& Field) const
	{
		const int Here = Map.IndexAt(U.Pos);
		// Of the equally short ways, the one that heads most directly for the player.
		float Best = Field[Here] < 0 ? 1e9f : static_cast<float>(Field[Here]);
		int BestCell = -1;
		for (int Side = 0; Side < 6; ++Side)
		{
			const int Next = Map.Neighbour(Here, Side);
			if (Next < 0 || Field[Next] < 0 || (Field[Here] >= 0 && Field[Next] >= Field[Here]))
			{
				continue;
			}
			const float Score = static_cast<float>(Field[Next]) + 0.001f * (Map.CenterOf(Next) - Leader().Pos).Length();
			if (Score < Best)
			{
				Best = Score;
				BestCell = Next;
			}
		}
		return BestCell < 0 ? Vec{} : (Map.CenterOf(BestCell) - U.Pos).Unit();
	}

	const Unit* Simulation::NearestFoe(const Unit& U, float Within) const
	{
		const Unit* Best = nullptr;
		float BestDistance = Within;
		for (const Unit& Other : Units)
		{
			if (!Other.Alive || Other.Kind == UnitKind::Friend || (Other.Kind == UnitKind::Hero) == (U.Kind == UnitKind::Hero) || (Other.Kind == UnitKind::Boss && !Other.Awake))
			{
				continue;
			}
			const float D = (Other.Pos - U.Pos).Length() - StatsOf(Other).Radius;
			if (D < BestDistance && Map.ClearLine(U.Pos, Other.Pos))
			{
				BestDistance = D;
				Best = &Other;
			}
		}
		return Best;
	}

	void Simulation::RunEnemy(Unit& U, float Dt)
	{
		if (StatsOf(U).Id == "Gary")
		{
			// He is paid to stand there, or he would be if he were paid.
			U.Pos = GaryAt;
			U.Vel = Vec{};
			U.Facing = (Leader().Pos - U.Pos).Unit();
			return;
		}
		if (RunMinion(U, Dt) || RunHatchling(U, Dt) || RunRoomer(U, Dt))
		{
			return;
		}
		const Stats& S = StatsOf(U);
		const int Steps = ToHeroes[Map.IndexAt(U.Pos)];
		const bool Sees = S.Does == Manner::Burrows || S.Does == Manner::Drops || S.Does == Manner::Pretends; // to that themselves
		if (!U.Awake && !Sees)
		{
			const float Notices = S.Aggro * (Sheet().Can(ItemSkill::SlipsOut) ? SkillNumber(ItemSkill::SlipsOut, "Share") : 1.f);
			U.Awake = Steps >= 0 && static_cast<float>(Steps) * Hex::Width <= Notices;
			return;
		}
		if (!RunOdd(U, Dt))
		{
			Fight(U, Dt);
		}
	}

	/** The king's children look for each other, then go to him. */
	void Simulation::RunFriend(Unit& U, float Dt)
	{
		if (StatsOf(U).Does == Manner::Pretends)
		{
			return; // a box
		}
		if (HasForge && StatsOf(U).Id == "Smith")
		{
			RunDave(U, Dt);
			return;
		}
		if (U.Arena < 0)
		{
			// The shopkeeper stays put and keeps an eye on you.
			const Vec Off = Leader().Pos - U.Pos;
			U.Facing = Off.Length() < 5.f && Off.Length() > 0.1f ? Off.Unit() : U.Facing;
			return;
		}
		const Unit* Father = BossIn(U.Arena);
		Vec Goal = Father ? Father->Pos : U.Pos;
		float Near = 1.3f;
		float Best = 1e9f;
		for (const int Wall : Map.BuriedIn(U.Arena))
		{
			const float Far = (Map.CenterOf(Wall) - U.Pos).Length();
			if (Far < Best)
			{
				Best = Far;
				Goal = Map.CenterOf(Wall);
				Near = 1.15f;
			}
		}
		const Vec Offset = Goal - U.Pos;
		U.Facing = Offset.Length() > 0.f ? Offset.Unit() : U.Facing;
		const Vec Way = Map.ClearLine(U.Pos, Goal) ? U.Facing : Follow(U, Map.WalkDistances({Goal}));
		Drive(U, Offset.Length() > Near ? Way : Vec{}, Dt);
	}

	void Simulation::ClearGate(int Room)
	{
		const Vec Middle = Map.Arenas[Room].Center;
		for (int H = 0; H < Heroes; ++H)
		{
			Unit& U = Units[H];
			Vec Away;
			for (int Nudge = 0; Nudge < 100 && Map.ArenaAt(U.Pos) == Room && Map.Overlap(U.Pos, StatsOf(U).Radius, Away) > 0.01f; ++Nudge)
			{
				U.Pos = U.Pos + (Middle - U.Pos).Unit() * 0.1f;
			}
		}
		for (Unit& U : Units)
		{
			if (U.Kind == UnitKind::Enemy && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Gate)
			{
				U.Pos = U.Pos + (U.Pos - Middle).Unit() * 1.5f;
			}
		}
		Changed.insert(Changed.end(), Map.Arenas[Room].GateCells.begin(), Map.Arenas[Room].GateCells.end());
		ThinkIn = 0.f;
	}

	void Simulation::RunGates(float Dt)
	{
		const int Ring = Together ? FightRoom() : -1;
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			Arena& A = Map.Arenas[I];
			const bool PlayerInside = Together ? HowManyIn(I) > 0 : Map.ArenaAt(Leader().Pos) == I;
			if (Ring >= 0 && I != Ring)
			{
				continue; // one at a time
			}
			if (Together && A.State == ArenaState::Sealed && !PlayerInside)
			{
				Reset(I);
				continue;
			}
			if (A.State == ArenaState::Open && PlayerInside)
			{
				A.State = ArenaState::Closing;
				A.SealIn = Tune.Number("Gameplay", "Boss", "SealTime");
				ClearGate(I);
				Emit(EventKind::RoomShut, Together ? A.Center : Leader().Pos);
			}
			else if (A.State == ArenaState::Closing && !PlayerInside)
			{
				A.State = ArenaState::Open; // gone, by some way that is not the door
				ClearGate(I);
			}
			else if (A.State == ArenaState::Closing)
			{
				A.SealIn -= Dt;
				if (A.SealIn > 0.f)
				{
					continue;
				}
				A.State = ArenaState::Sealed;
				// No use hiding the rest of the room any more.
				for (int Cell = 0; Cell < Map.Count(); ++Cell)
				{
					for (int H = 0; H < Heroes && Map.Cells[Cell].Arena == I; ++H)
					{
						Show(Cell, H); // whoever is not in there gets to watch
					}
				}
				ClearGate(I);
				for (Unit& U : Units)
				{
					if (U.Kind == UnitKind::Boss && U.Arena == I)
					{
						U.Awake = true;
						if (StatsOf(U).Style == BossStyle::Couch)
						{
							U.Pos = A.Center;
							U.Facing = {0.f, -1.f};
							U.Pose = Posture::Seated;
						}
						CardBoss = U.Type;
						// Once a run is enough.
						if (const auto Met = std::find(BossOrder.begin(), BossOrder.end(), U.Type); Met != BossOrder.end())
						{
							BossOrder.erase(Met);
						}
						GateRoom = I;
						GateFor = Tune.Number("Gameplay", "Boss", "GateTime");
						for (int H = 0; H < Heroes; ++H)
						{
							Of(H).BannerFor = 0.f;
						}
					}
				}
				Emit(EventKind::GateSealed, A.Center);
			}
		}
	}
}
