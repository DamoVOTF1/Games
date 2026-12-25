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
			if (!Other.Alive || (Other.Kind == UnitKind::Hero) == (U.Kind == UnitKind::Hero) || (Other.Kind == UnitKind::Boss && !Other.Awake))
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
		if (RunHatchling(U, Dt))
		{
			return;
		}
		const Stats& S = StatsOf(U);
		const int Steps = ToHeroes[Map.IndexAt(U.Pos)];
		if (!U.Awake)
		{
			U.Awake = Steps >= 0 && static_cast<float>(Steps) * Hex::Width <= S.Aggro;
			return;
		}
		Vec Move;
		const Unit* Foe = NearestFoe(U, std::max(S.Range, 2.f));
		if (Foe)
		{
			const Vec Offset = Foe->Pos - U.Pos;
			const float Gap = Offset.Length() - StatsOf(*Foe).Radius;
			U.Facing = Offset.Unit();
			if (Gap <= S.Range && U.AttackIn <= 0.f)
			{
				Attack(U, U.Facing);
			}
			if (Gap > S.Range * 0.8f)
			{
				Move = U.Facing;
			}
		}
		else if (static_cast<float>(Steps) * Hex::Width <= S.Aggro * 2.5f)
		{
			Move = Follow(U, ToHeroes);
			U.Facing = Move.Length() > 0.f ? Move : U.Facing;
		}
		Drive(U, Move, Dt);
	}

	void Simulation::RunGates(float Dt)
	{
		const int Room = Map.ArenaAt(Leader().Pos);
		for (int I = 0; I < static_cast<int>(Map.Arenas.size()); ++I)
		{
			Arena& A = Map.Arenas[I];
			const bool PlayerInside = Room == I;
			if (A.State == ArenaState::Open && PlayerInside)
			{
				A.State = ArenaState::Closing;
				A.SealIn = Tune.Number("Gameplay", "Boss", "SealTime");
			}
			else if (A.State == ArenaState::Closing && !PlayerInside)
			{
				A.State = ArenaState::Open; // stepped back out in time
			}
			else if (A.State == ArenaState::Closing)
			{
				A.SealIn -= Dt;
				if (A.SealIn > 0.f)
				{
					continue;
				}
				// The whole team is sealed in together. Anyone the gate would land on is moved inside.
				for (int H = 0; H < Heroes; ++H)
				{
					Unit& U = Units[H];
					if (H != Controlled && Map.ArenaAt(U.Pos) != I)
					{
						U.Pos = Leader().Pos;
					}
				}
				A.State = ArenaState::Sealed;
				for (int H = 0; H < Heroes; ++H)
				{
					Unit& U = Units[H];
					Vec Away;
					for (int Nudge = 0; Nudge < 100 && Map.Overlap(U.Pos, StatsOf(U).Radius, Away) > 0.01f; ++Nudge)
					{
						U.Pos = U.Pos + (A.Center - U.Pos).Unit() * 0.1f;
					}
				}
				for (Unit& U : Units)
				{
					if (U.Kind == UnitKind::Boss && U.Arena == I)
					{
						U.Awake = true;
						Announce(StatsOf(U).Label, 3.f);
					}
					else if (U.Kind == UnitKind::Enemy && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Gate)
					{
						U.Pos = U.Pos + (U.Pos - A.Center).Unit() * 1.5f;
					}
				}
				Changed.insert(Changed.end(), A.GateCells.begin(), A.GateCells.end());
				ThinkIn = 0.f;
				Emit(EventKind::GateSealed, A.Center);
			}
		}
	}
}
