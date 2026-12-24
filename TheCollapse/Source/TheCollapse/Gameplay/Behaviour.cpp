#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	/** Direction of the next step along a walking field, or zero if there is no way. */
	Vec Simulation::Follow(const Unit& U, const std::vector<int>& Field) const
	{
		const int Here = Map.IndexAt(U.Pos);
		const int X = Here % Map.Size;
		const int Y = Here / Map.Size;
		int Best = Field[Here] < 0 ? 1 << 30 : Field[Here];
		int BestCell = -1;
		for (int DY = -1; DY <= 1; ++DY)
		{
			for (int DX = -1; DX <= 1; ++DX)
			{
				if ((DX == 0 && DY == 0) || !Map.Inside(X + DX, Y + DY))
				{
					continue;
				}
				// No cutting corners: bodies are wider than a point.
				if (DX != 0 && DY != 0 && (Map.Solid(X + DX, Y) || Map.Solid(X, Y + DY)))
				{
					continue;
				}
				const int Steps = Field[Map.Index(X + DX, Y + DY)];
				if (Steps >= 0 && Steps < Best)
				{
					Best = Steps;
					BestCell = Map.Index(X + DX, Y + DY);
				}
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

	bool Simulation::AvoidSlam(const Unit& U, Vec& Away) const
	{
		for (const Slam& S : Slams)
		{
			const Vec Offset = U.Pos - S.Pos;
			if (Offset.Length() < S.Radius + 0.4f)
			{
				Away = Offset.Length() > 0.05f ? Offset.Unit() : Vec{0.f, 1.f};
				return true;
			}
		}
		return false;
	}

	void Simulation::RunCompanion(Unit& U, float Dt)
	{
		const Stats& S = StatsOf(U);
		if (S.HealPower > 0.f && U.HealIn <= 0.f)
		{
			Unit* Weakest = nullptr;
			for (int I = 0; I < Heroes; ++I)
			{
				Unit& Ally = Units[I];
				if (Ally.Alive && Ally.Health < Ally.MaxHealth * 0.9f && (Ally.Pos - U.Pos).Length() < 8.f &&
					(!Weakest || Ally.Health / Ally.MaxHealth < Weakest->Health / Weakest->MaxHealth))
				{
					Weakest = &Ally;
				}
			}
			if (Weakest)
			{
				const float Amount = S.HealPower * U.Power;
				Weakest->Health = std::min(Weakest->MaxHealth, Weakest->Health + Amount);
				Emit(EventKind::Healed, Weakest->Pos, static_cast<int>(Amount));
				U.HealIn = S.HealEvery;
			}
		}

		// Cut off or left behind for too long: rejoin the player.
		const int Steps = ToLeader[Map.IndexAt(U.Pos)];
		const bool Lost = Steps < 0 || static_cast<float>(Steps) > Tune.Number("Gameplay", "Team", "Leash");
		U.LostFor = Lost ? U.LostFor + Dt : 0.f;
		if (U.LostFor > 1.5f)
		{
			U.Pos = Leader().Pos;
			U.LostFor = 0.f;
		}

		Vec Move;
		const Unit* Foe = NearestFoe(U, std::max(S.Range, 5.f));
		if (Foe)
		{
			const Vec Offset = Foe->Pos - U.Pos;
			const float Gap = Offset.Length() - StatsOf(*Foe).Radius;
			if (Gap <= S.Range && U.AttackIn <= 0.f)
			{
				Attack(U, Offset.Unit());
			}
			if (Gap > S.Range * 0.85f && Steps >= 0 && Steps < 9)
			{
				Move = Offset.Unit();
			}
			else if (S.Projectile > 0.f && Gap < 2.2f)
			{
				Move = Offset.Unit() * -1.f;
			}
			U.Facing = Offset.Unit();
		}
		if ((!Foe && Steps > 2) || Steps >= 9)
		{
			Move = Follow(U, ToLeader);
			U.Facing = Move.Length() > 0.f ? Move : U.Facing;
		}
		Vec Away;
		if (AvoidSlam(U, Away))
		{
			Move = Away;
		}
		Drive(U, Move, Dt);
	}

	void Simulation::RunEnemy(Unit& U, float Dt)
	{
		const Stats& S = StatsOf(U);
		const int Steps = ToHeroes[Map.IndexAt(U.Pos)];
		if (!U.Awake)
		{
			U.Awake = Steps >= 0 && static_cast<float>(Steps) <= S.Aggro;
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
		else if (static_cast<float>(Steps) <= S.Aggro * 2.5f)
		{
			Move = Follow(U, ToHeroes);
			U.Facing = Move.Length() > 0.f ? Move : U.Facing;
		}
		Drive(U, Move, Dt);
	}

	void Simulation::RunBoss(Unit& U, float Dt)
	{
		if (!U.Awake)
		{
			return;
		}
		const Stats& S = StatsOf(U);
		const Unit* Foe = NearestFoe(U, S.Aggro);
		if (!Foe)
		{
			Drive(U, (Map.Arenas[U.Arena].Center() - U.Pos), Dt);
			return;
		}
		const Vec Offset = Foe->Pos - U.Pos;
		const float Gap = Offset.Length() - StatsOf(*Foe).Radius;
		U.Facing = Offset.Unit();
		const float Rush = U.Health < U.MaxHealth * S.EnrageAt ? S.EnrageSpeed : 1.f;

		U.SlamIn -= Dt * Rush;
		if (S.SlamRadius > 0.f && U.SlamIn <= 0.f)
		{
			Slam Next;
			Next.Id = NextId++;
			Next.Pos = S.SlamAtHero ? Foe->Pos : U.Pos;
			Next.Radius = S.SlamRadius;
			Next.LandsIn = Next.Windup = S.SlamWindup;
			Next.Damage = S.SlamDamage * U.Power;
			Slams.push_back(Next);
			U.SlamIn = S.SlamEvery;
		}
		U.VolleyIn -= Dt * Rush;
		if (S.VolleyShots > 0 && U.VolleyIn <= 0.f)
		{
			const float Turn = Rng.Range(0.f, 6.28f);
			for (int I = 0; I < S.VolleyShots; ++I)
			{
				const float Angle = Turn + 6.2832f * static_cast<float>(I) / static_cast<float>(S.VolleyShots);
				Fire(U, {std::cos(Angle), std::sin(Angle)}, 5.f);
			}
			U.VolleyIn = S.VolleyEvery;
		}
		U.SummonIn -= Dt * Rush;
		if (S.SummonCount > 0 && U.SummonIn <= 0.f)
		{
			for (int I = 0; I < S.SummonCount; ++I)
			{
				const float Angle = Rng.Range(0.f, 6.28f);
				Unit Helper = MakeHostile(UnitKind::Enemy, Cast.PickEnemy(Plan.Theme, Rng),
					Map.Arenas[U.Arena].Center() + Vec{std::cos(Angle), std::sin(Angle)} * 3.f);
				Helper.Awake = true;
				Helper.Arena = U.Arena;
				Arrivals.push_back(Helper);
			}
			U.SummonIn = S.SummonEvery;
		}

		// Stand still while a slam centred on the boss is winding up.
		const bool Winding = !S.SlamAtHero && !Slams.empty();
		if (!Winding && Gap <= S.Range && U.AttackIn <= 0.f)
		{
			Attack(U, U.Facing);
			U.AttackIn = S.Interval / Rush;
		}
		Drive(U, !Winding && Gap > S.Range * 0.7f ? U.Facing : Vec{}, Dt);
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
				// The whole team is sealed in together, and no one is left standing in the gateway.
				for (int H = 0; H < Heroes; ++H)
				{
					Unit& U = Units[H];
					const bool Clear = Map.ArenaAt(U.Pos) == I && Map.ArenaAt(U.Pos + (U.Pos - A.Center()).Unit() * 0.5f) == I;
					if (H != Controlled && !Clear)
					{
						U.Pos = Leader().Pos;
					}
				}
				Unit& Player = Units[Controlled];
				const Vec Inward = A.Center() - Player.Pos;
				const float Edge = static_cast<float>(A.Radius) - 0.6f;
				if (Inward.Length() > Edge)
				{
					Player.Pos = Player.Pos + Inward.Unit() * (Inward.Length() - Edge);
				}
				for (Unit& U : Units)
				{
					if (U.Kind == UnitKind::Boss && U.Arena == I)
					{
						U.Awake = true;
						Announce("Sealed in! Defeat " + StatsOf(U).Label, 3.f);
					}
					else if (U.Kind == UnitKind::Enemy && Map.Cells[Map.IndexAt(U.Pos)].Kind == Tile::Gate)
					{
						U.Pos = U.Pos + (U.Pos - A.Center()).Unit() * 1.5f;
					}
				}
				A.State = ArenaState::Sealed;
				Changed.insert(Changed.end(), A.GateCells.begin(), A.GateCells.end());
				ThinkIn = 0.f;
				Emit(EventKind::GateSealed, A.Center());
			}
		}
	}
}
