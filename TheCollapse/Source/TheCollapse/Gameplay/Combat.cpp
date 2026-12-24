#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	int Simulation::DigTarget(const Unit& U, Vec Aim) const
	{
		const float Reach = Tune.Number("Gameplay", "Digging", "Reach");
		const Vec Offset = Aim - U.Pos;
		const Vec Way = Offset.Unit();
		// The first block along the aim line, never past the cursor by more than half a block.
		const float Far = std::min(Reach, Offset.Length() + 0.5f);
		for (float D = 0.f; D <= Far; D += 0.05f)
		{
			const Vec P = U.Pos + Way * D;
			if (Map.SolidAt(P))
			{
				const int Block = Map.IndexAt(P);
				return Map.Diggable(Block) ? Block : -1;
			}
		}
		return -1;
	}

	void Simulation::Dig(Unit& U, int CellIndex)
	{
		Cell& C = Map.Cells[CellIndex];
		const Vec P = Map.CenterOf(CellIndex);
		C.Health -= StatsOf(U).Digging * (1.f + Purse.Bonus("Pick"));
		if (C.Health > 0.f)
		{
			Emit(EventKind::BlockHit, P);
			return;
		}
		if (C.Kind == Tile::Gold)
		{
			Emit(EventKind::GoldFound, P, Purse.EarnGold(Tune, "GoldPerBlock", Plan.Number));
		}
		else if (C.Kind == Tile::Gem)
		{
			Emit(EventKind::GemFound, P, Purse.EarnGems(Tune, "GemsPerBlock"));
		}
		C.Kind = Tile::Floor;
		C.Health = 0.f;
		Emit(EventKind::BlockBroken, P);
		Changed.push_back(CellIndex);
		ThinkIn = 0.f; // paths and light change straight away
	}

	void Simulation::Fire(const Unit& U, Vec Direction, float Speed)
	{
		const Stats& S = StatsOf(U);
		Shot B;
		B.Id = NextId++;
		B.Pos = U.Pos + Direction * S.Radius;
		B.Vel = Direction * Speed;
		B.Damage = S.Damage * U.Power;
		B.FromHero = U.Kind == UnitKind::Hero;
		B.Life = (std::max(S.Range, 6.f) + 1.5f) / Speed;
		Shots.push_back(B);
	}

	bool Simulation::Attack(Unit& U, Vec Direction)
	{
		const Stats& S = StatsOf(U);
		U.AttackIn = S.Interval;
		U.SinceSwing = 0.f;
		U.Facing = Direction;
		if (S.Projectile > 0.f)
		{
			Fire(U, Direction, S.Projectile);
			return true;
		}
		bool Hit = false;
		const bool ByHero = U.Kind == UnitKind::Hero;
		for (size_t I = 0; I < Units.size(); ++I)
		{
			Unit& Other = Units[I];
			if (!Other.Alive || (Other.Kind == UnitKind::Hero) == ByHero)
			{
				continue;
			}
			const Vec Offset = Other.Pos - U.Pos;
			const bool InReach = Offset.Length() <= S.Range + StatsOf(Other).Radius;
			if (InReach && Offset.Unit().Dot(Direction) > 0.3f && Map.ClearLine(U.Pos, Other.Pos))
			{
				Hurt(Other, S.Damage * U.Power);
				Hit = true;
			}
		}
		return Hit;
	}

	void Simulation::MoveShots(float Dt)
	{
		for (Shot& B : Shots)
		{
			const int Hops = std::max(1, static_cast<int>(std::ceil(B.Vel.Length() * Dt / 0.2f)));
			for (int Hop = 0; Hop < Hops && B.Life > 0.f; ++Hop)
			{
				B.Pos = B.Pos + B.Vel * (Dt / static_cast<float>(Hops));
				if (Map.SolidAt(B.Pos))
				{
					B.Life = 0.f;
					break;
				}
				for (Unit& U : Units)
				{
					if (U.Alive && (U.Kind == UnitKind::Hero) != B.FromHero && (U.Pos - B.Pos).Length() < StatsOf(U).Radius + 0.15f)
					{
						Hurt(U, B.Damage);
						B.Life = 0.f;
						break;
					}
				}
			}
			B.Life -= Dt;
		}
		Shots.erase(std::remove_if(Shots.begin(), Shots.end(), [](const Shot& B) { return B.Life <= 0.f; }), Shots.end());
	}

	void Simulation::LandSlams(float Dt)
	{
		for (Slam& S : Slams)
		{
			S.LandsIn -= Dt;
			if (S.LandsIn > 0.f)
			{
				continue;
			}
			Emit(EventKind::SlamLanded, S.Pos);
			for (int I = 0; I < Heroes; ++I)
			{
				if (Units[I].Alive && (Units[I].Pos - S.Pos).Length() < S.Radius)
				{
					Hurt(Units[I], S.Damage);
				}
			}
		}
		Slams.erase(std::remove_if(Slams.begin(), Slams.end(), [](const Slam& S) { return S.LandsIn <= 0.f; }), Slams.end());
	}

	void Simulation::Hurt(Unit& U, float Amount)
	{
		// Bosses cannot be picked off from outside before the gate seals.
		if (!U.Alive || U.DodgeFor > 0.f || (U.Kind == UnitKind::Boss && !U.Awake))
		{
			return;
		}
		U.Health -= Amount;
		U.Awake = true;
		if (Amount >= 1.f)
		{
			U.SinceHurt = 0.f;
			Emit(U.Kind == UnitKind::Hero ? EventKind::HeroHurt : EventKind::EnemyHurt, U.Pos, static_cast<int>(std::lround(Amount)));
		}
		if (U.Health > 0.f)
		{
			return;
		}
		U.Health = 0.f;
		U.Alive = false;
		if (U.Kind == UnitKind::Hero)
		{
			KillHero(U);
		}
		else
		{
			KillHostile(U);
		}
	}

	void Simulation::KillHostile(Unit& U)
	{
		++Kills;
		const bool IsBoss = U.Kind == UnitKind::Boss;
		Emit(EventKind::GoldFound, U.Pos, Purse.EarnGold(Tune, IsBoss ? "BossGold" : "EnemyGold", Plan.Number));
		if (IsBoss)
		{
			Emit(EventKind::GemFound, U.Pos + Vec{0.6f, 0.6f}, Purse.EarnGems(Tune, "BossGems"));
			Announce(StatsOf(U).Label + " has fallen. The gate is open!", 4.f);
			Arena& Room = Map.Arenas[U.Arena];
			Room.State = ArenaState::Cleared;
			Changed.insert(Changed.end(), Room.GateCells.begin(), Room.GateCells.end());
			ThinkIn = 0.f;
			Slams.clear();
			Emit(EventKind::GateOpened, Room.Center());
			for (Unit& Other : Units)
			{
				// Anything the boss summoned goes with it.
				if (Other.Alive && Other.Kind == UnitKind::Enemy && Other.Arena == U.Arena)
				{
					Other.Alive = false;
				}
			}
		}
		GainXp(StatsOf(U).Xp);
	}

	void Simulation::KillHero(Unit& U)
	{
		U.ReviveIn = Tune.Number("Gameplay", "Team", "ReviveTime");
		U.Vel = Vec{};
		Emit(EventKind::HeroDown, U.Pos);
		if (&U != &Units[Controlled])
		{
			return;
		}
		for (int I = 0; I < Heroes; ++I)
		{
			if (Units[I].Alive)
			{
				Controlled = I;
				ThinkIn = 0.f;
				Announce(StatsOf(U).Label + " is down! You are now the " + StatsOf(Units[I]).Label, 3.f);
				return;
			}
		}
		Lose("Your whole team has fallen.");
	}

	void Simulation::ReviveHeroes(float Dt)
	{
		for (int I = 0; I < Heroes; ++I)
		{
			Unit& U = Units[I];
			if (U.Alive)
			{
				continue;
			}
			U.ReviveIn -= Dt;
			if (U.ReviveIn <= 0.f)
			{
				U.Alive = true;
				U.Health = U.MaxHealth * Tune.Number("Gameplay", "Team", "ReviveHealth");
				U.Pos = Leader().Pos;
				Emit(EventKind::Healed, U.Pos, static_cast<int>(U.Health));
			}
		}
	}

	void Simulation::GainXp(int Amount)
	{
		Xp += Amount;
		while (Xp >= XpToLevel())
		{
			Xp -= XpToLevel();
			++Level;
			for (int I = 0; I < Heroes; ++I)
			{
				Unit& U = Units[I];
				const float Before = U.MaxHealth;
				RefreshHero(U);
				if (U.Alive)
				{
					U.Health += U.MaxHealth - Before;
				}
			}
			Emit(EventKind::LevelUp, Leader().Pos, Level);
		}
	}
}
