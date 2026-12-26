// How each boss fights. Stats come from Bosses.ini; Style there picks one of the functions below.
// Every boss also has a weakness that nothing in the game points to. Please keep it that way:
// no messages, colours, sounds or descriptions that give one away.
#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	namespace
	{
		constexpr float HoldStill = 1.2f; // seconds without moving before you count as standing still
	}

	Unit* Simulation::BossIn(int Room)
	{
		for (Unit& U : Units)
		{
			if (U.Kind == UnitKind::Boss && U.Alive && U.Awake && U.Arena == Room)
			{
				return &U;
			}
		}
		return nullptr;
	}

	void Simulation::StartSlam(const Unit& U, Vec Where, float Radius)
	{
		const Stats& S = StatsOf(U);
		Slam Next;
		Next.Id = NextId++;
		Next.Pos = Where;
		Next.Radius = Radius;
		Next.LandsIn = Next.Windup = S.SlamWindup;
		Next.Damage = S.SlamDamage * U.Power;
		Slams.push_back(Next);
	}

	/** What a hit on a boss really does. */
	float Simulation::BossTakes(Unit& U, float Amount)
	{
		const Stats& S = StatsOf(U);
		switch (S.Style)
		{
		case BossStyle::Brood:
		{
			const bool Guarded = std::any_of(Units.begin(), Units.end(), [&U](const Unit& Other)
				{ return Other.Alive && Other.Kind == UnitKind::Enemy && Other.Arena == U.Arena; });
			return Guarded ? Amount * S.Guard : Amount;
		}
		case BossStyle::Furnace:
		{
			const bool Brittle = U.Primed;
			U.Primed = false;
			U.Calm = 0.f;
			U.Heat = Brittle ? 0.f : std::min(20.f, U.Heat + 1.f);
			return Brittle ? U.MaxHealth * S.Weakness : Amount * S.Guard;
		}
		case BossStyle::Couch:
			return U.Stage == 2 ? 0.f : Amount * S.Guard;
		case BossStyle::Shade:
			return U.Primed ? Amount * S.Weakness : Amount * S.Guard;
		default:
			return Amount * S.Guard;
		}
	}

	/** The pickaxe against a boss. True if it did something. */
	bool Simulation::DigBoss(const Unit& U)
	{
		Unit* Boss = BossIn(Map.ArenaAt(U.Pos));
		if (!Boss || StatsOf(*Boss).Style != BossStyle::Golem)
		{
			return false;
		}
		const Vec Offset = Boss->Pos - U.Pos;
		const float Reach = Tune.Number("Gameplay", "Digging", "Reach") + StatsOf(*Boss).Radius;
		if (Offset.Length() > Reach || Offset.Unit().Dot(U.Facing) < 0.5f)
		{
			return false;
		}
		Hurt(*Boss, Boss->MaxHealth * StatsOf(*Boss).Weakness, true);
		return true;
	}

	/** Called whenever a hero is healed on purpose. */
	void Simulation::Mended(const Unit& U)
	{
		Unit* Boss = BossIn(Map.ArenaAt(U.Pos));
		if (Boss && StatsOf(*Boss).Style == BossStyle::Hollow && (Boss->Pos - U.Pos).Length() < 6.f)
		{
			Hurt(*Boss, Boss->MaxHealth * StatsOf(*Boss).Weakness, true);
		}
	}

	/** The young of the brood hunt by sound. True if this one has lost track of the player. */
	bool Simulation::RunHatchling(Unit& U, float Dt)
	{
		Unit* Mother = U.Arena >= 0 ? BossIn(U.Arena) : nullptr;
		if (!Mother || StatsOf(*Mother).Style != BossStyle::Brood || Leader().StillFor < HoldStill)
		{
			return false;
		}
		const Vec Offset = Mother->Pos - U.Pos;
		const float Gap = Offset.Length() - StatsOf(*Mother).Radius;
		U.Facing = Offset.Unit();
		if (Gap <= StatsOf(U).Range && U.AttackIn <= 0.f)
		{
			U.AttackIn = StatsOf(U).Interval;
			U.SinceSwing = 0.f;
			Hurt(*Mother, Mother->MaxHealth * StatsOf(*Mother).Weakness, true);
		}
		Drive(U, Gap > StatsOf(U).Range * 0.6f ? U.Facing : Vec{}, Dt);
		return true;
	}

	void Simulation::RunBoss(Unit& U, float Dt)
	{
		if (!U.Awake)
		{
			return;
		}
		U.StunFor -= Dt;
		if (U.Pose == Posture::Down)
		{
			// Life runs back into it, and up it gets.
			U.Health = U.MaxHealth * std::min(1.f, std::max(0.f, 1.f - U.StunFor / std::max(0.1f, StatsOf(U).SpecialEvery)));
			if (U.StunFor <= 0.f)
			{
				U.Pose = Posture::Up;
				U.Health = U.MaxHealth;
				U.AttackIn = 0.6f;
				Emit(EventKind::BossRose, U.Pos);
			}
			return;
		}
		if (U.StunFor > 0.f)
		{
			Drive(U, {}, Dt);
			return;
		}
		Unit& Hero = Units[Controlled];
		if (!Hero.Alive)
		{
			Drive(U, {}, Dt);
			return;
		}
		U.SpecialIn -= Dt;
		U.SpecialFor -= Dt;
		bool Busy = false;
		switch (StatsOf(U).Style)
		{
		case BossStyle::Golem: Busy = RunGolem(U, Hero); break;
		case BossStyle::Brood: Busy = RunBrood(U, Hero, Dt); break;
		case BossStyle::Charger: Busy = RunCharger(U, Hero, Dt); break;
		case BossStyle::Hollow: Busy = RunHollow(U, Hero); break;
		case BossStyle::Furnace: Busy = RunFurnace(U, Dt); break;
		case BossStyle::Couch: Busy = RunCouch(U, Hero, Dt); break;
		case BossStyle::Shade: Busy = RunShade(U, Hero, Dt); break;
		}
		if (!Busy && U.Alive)
		{
			FightOn(U, Hero, Dt);
		}
	}

	/** What they all do: chase, hit, slam, fire rings of shots and call for help. */
	void Simulation::FightOn(Unit& U, Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		const Vec Offset = Hero.Pos - U.Pos;
		const float Gap = Offset.Length() - StatsOf(Hero).Radius;
		U.Facing = Offset.Unit();
		const float Rush = (U.Health < U.MaxHealth * S.EnrageAt ? S.EnrageSpeed : 1.f) * (1.f + 0.04f * U.Heat);

		U.SlamIn -= Dt * Rush;
		if (S.SlamRadius > 0.f && U.SlamIn <= 0.f)
		{
			StartSlam(U, S.SlamAtHero ? Hero.Pos : U.Pos, S.SlamRadius);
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
			const long Already = std::count_if(Units.begin(), Units.end(), [&U](const Unit& Other)
				{ return Other.Kind == UnitKind::Enemy && Other.Alive && Other.Arena == U.Arena; });
			for (int I = 0; I < S.SummonCount && Already + I < 8; ++I)
			{
				const float Angle = Rng.Range(0.f, 6.28f);
				const int Type = S.Summons.empty() ? Cast.PickEnemy(Plan.Theme, Rng) : Cast.FindEnemy(S.Summons);
				Unit Helper = MakeHostile(UnitKind::Enemy, Type, Map.Arenas[U.Arena].Center + Vec{std::cos(Angle), std::sin(Angle)} * 2.5f);
				Helper.Awake = true;
				Helper.Arena = U.Arena;
				Arrivals.push_back(Helper);
			}
			U.SummonIn = S.SummonEvery;
		}

		// Stand still while a slam centred on the boss is winding up.
		const bool Winding = S.SlamRadius > 0.f && !S.SlamAtHero && std::any_of(Slams.begin(), Slams.end(), [&U](const Slam& L) { return (L.Pos - U.Pos).Length() < 0.1f; });
		if (!Winding && Gap <= S.Range && U.AttackIn <= 0.f)
		{
			const float Before = Hero.Health;
			Attack(U, U.Facing);
			U.AttackIn = S.Interval / Rush;
			if (S.Style == BossStyle::Hollow && Hero.Health < Before)
			{
				U.Health = std::min(U.MaxHealth, U.Health + (Before - Hero.Health) * S.SpecialPower);
			}
		}
		Drive(U, !Winding && Gap > S.Range * 0.7f ? U.Facing : Vec{}, Dt);
	}

	// ---- One by one -------------------------------------------------------------------

	/** Thick-skinned, and brings the roof down now and then. */
	bool Simulation::RunGolem(Unit& U, const Unit& Hero)
	{
		const Stats& S = StatsOf(U);
		if (U.SpecialIn <= 0.f)
		{
			for (int I = 0; I < static_cast<int>(S.SpecialPower); ++I)
			{
				const Vec Off{Rng.Range(-3.5f, 3.5f), Rng.Range(-3.5f, 3.5f)};
				StartSlam(U, Hero.Pos + Off, S.SlamRadius * 0.6f);
			}
			U.SpecialIn = S.SpecialEvery;
		}
		return false;
	}

	/** Slow and well guarded, behind a swarm of her young. */
	bool Simulation::RunBrood(Unit& U, const Unit& Hero, float Dt)
	{
		if (Hero.StillFor < HoldStill)
		{
			return false;
		}
		Drive(U, {}, Dt);
		return true;
	}

	/** Lines up, then charges. */
	bool Simulation::RunCharger(Unit& U, Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		const Vec Offset = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			if (U.SpecialIn > 0.f)
			{
				return false;
			}
			U.Stage = 1;
			U.SpecialFor = 1.f;
		}
		if (U.Stage == 1)
		{
			// Backs off for a run-up first.
			U.Facing = Offset.Unit();
			Drive(U, U.SpecialFor > 0.35f && Offset.Length() < 5.f ? U.Facing * -1.6f : Vec{}, Dt);
			if (U.SpecialFor <= 0.f)
			{
				U.Stage = 2;
				U.Way = Offset.Unit();
				U.Primed = true;
				U.SpecialFor = (Offset.Length() + 0.8f) / S.SpecialPower;
			}
			return true;
		}
		const Vec Before = U.Pos;
		Slide(U, U.Way * (S.SpecialPower * Dt));
		U.Vel = U.Way * S.SpecialPower;
		if (U.Primed && (Hero.Pos - U.Pos).Length() < S.Radius + StatsOf(Hero).Radius + 0.25f)
		{
			U.Primed = false;
			if (!Airborne(Hero))
			{
				Hurt(Hero, S.Damage * 2.f * U.Power);
				U.SpecialFor = 0.f; // the blow stops him
			}
		}
		const bool Crashed = (U.Pos - Before).Dot(U.Way) < 0.6f * S.SpecialPower * Dt;
		if (Crashed || U.SpecialFor <= 0.f)
		{
			U.Stage = 0;
			U.Primed = false;
			U.SpecialIn = S.SpecialEvery;
		}
		if (Crashed)
		{
			U.StunFor = S.SpecialTime;
			Emit(EventKind::SlamLanded, U.Pos);
			Hurt(U, U.MaxHealth * S.Weakness, true);
		}
		return true;
	}

	/** Never where you left her. Fires as she arrives, and her touch feeds her. */
	bool Simulation::RunHollow(Unit& U, const Unit& Hero)
	{
		const Stats& S = StatsOf(U);
		if (U.SpecialIn > 0.f)
		{
			return false;
		}
		U.SpecialIn = S.SpecialEvery;
		for (int Try = 0; Try < 30; ++Try)
		{
			const float Angle = Rng.Range(0.f, 6.28f);
			const Vec P = Hero.Pos + Vec{std::cos(Angle), std::sin(Angle)} * S.SpecialTime;
			Vec Away;
			if (Map.ArenaAt(P) == U.Arena && Map.Overlap(P, S.Radius, Away) <= 0.f)
			{
				U.Pos = P;
				break;
			}
		}
		const Vec Aim = (Hero.Pos - U.Pos).Unit();
		for (int I = -2; I <= 2; ++I)
		{
			const float Turn = 0.22f * static_cast<float>(I);
			Fire(U, {Aim.X * std::cos(Turn) - Aim.Y * std::sin(Turn), Aim.X * std::sin(Turn) + Aim.Y * std::cos(Turn)}, 6.5f);
		}
		return false;
	}

	/** Every blow makes him hotter: faster, and harder hitting. */
	bool Simulation::RunFurnace(Unit& U, float Dt)
	{
		U.Calm += Dt;
		U.Power = Plan.EnemyPower * (1.f + 0.05f * U.Heat);
		U.Primed = U.Primed || U.Calm > StatsOf(U).SpecialTime;
		if (!U.Primed)
		{
			return false;
		}
		Drive(U, {}, Dt);
		return true;
	}

	/** Would rather not get up. Gets up. Keeps getting up. */
	bool Simulation::RunCouch(Unit& U, Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		if (U.Stage == 2)
		{
			// All his children are out. They come to him, and off they go together.
			Drive(U, {}, Dt);
			if (U.SpecialFor <= 0.f)
			{
				U.Alive = false;
				Emit(EventKind::WentHome, U.Pos, U.Id);
				KillHostile(U);
			}
			return true;
		}
		if (U.Stage == 1)
		{
			return false;
		}
		// Throws whatever is within reach of the sofa.
		U.Pose = Posture::Seated;
		U.Calm += Dt;
		if (U.AttackIn <= 0.f)
		{
			Fire(U, (Hero.Pos - U.Pos).Unit(), 6.f);
			U.AttackIn = 0.9f;
			U.SinceSwing = 0.f;
		}
		if (U.Calm > S.SpecialPower || U.Health < U.MaxHealth)
		{
			U.Stage = 1;
			U.Pose = Posture::Up;
			U.AttackIn = 0.8f;
			for (const Post& Sofa : Map.Posts)
			{
				if (Sofa.Kind == Furniture::Sofa && (Sofa.Pos - U.Pos).Length() < 0.5f)
				{
					U.Pos = Sofa.Pos + Sofa.Facing * (Sofa.Radius + S.Radius + 0.05f);
				}
			}
		}
		return true;
	}

	/** A sofa and a telly. They come up with him, so nothing in the room gives him away before the gate shuts. */
	void Simulation::FurnishDen(Unit& Boss)
	{
		const Arena& Room = Map.Arenas[Boss.Arena];
		// Turned towards the camera, near enough, so you can see who is on it.
		const Vec Out{0.f, -1.f};
		Boss.Facing = Out;
		Boss.Pose = Posture::Seated;
		Map.Posts.push_back({Furniture::Sofa, Room.Center, Out, 0.75f});
		Map.Posts.push_back({Furniture::Telly, Room.Center + Out * 2.6f, Out * -1.f, 0.4f});
		Boss.Pos = Room.Center;
		for (int I = 0; I < Heroes; ++I)
		{
			Slide(Units[I], {}); // out from under it
		}
	}

	/** Goes out of sight, comes up behind you, strikes, and is gone again. */
	bool Simulation::RunShade(Unit& U, Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		if (U.Primed)
		{
			U.Primed = false; // back to his senses
			U.Stage = 0;
		}
		if (U.Stage == 0)
		{
			U.Hidden = true;
			U.Stage = 1;
			U.SpecialFor = S.SpecialEvery;
		}
		if (U.Stage == 1)
		{
			if (U.SpecialFor > 0.f)
			{
				return true;
			}
			U.Hidden = false;
			const Vec Behind = Hero.Pos - Hero.Facing * 1.7f;
			Vec Away;
			if (Map.ArenaAt(Behind) == U.Arena && Map.ClearLine(Hero.Pos, Behind) && Map.Overlap(Behind, S.Radius * 0.5f, Away) <= 0.f)
			{
				U.Pos = Behind;
				U.Facing = Hero.Facing;
				U.Stage = 2;
				U.SpecialFor = 0.6f;
				return true;
			}
			// Nowhere to come up but in plain sight.
			for (float Out = 1.8f; Out > 0.f; Out -= 0.2f)
			{
				U.Pos = Hero.Pos + Hero.Facing * Out;
				if (Map.ArenaAt(U.Pos) == U.Arena && Map.Overlap(U.Pos, S.Radius, Away) <= 0.05f)
				{
					break;
				}
			}
			U.Facing = Hero.Facing * -1.f;
			U.StunFor = S.SpecialTime;
			U.Primed = true;
			return true;
		}
		if (U.Stage == 2)
		{
			Drive(U, {}, Dt);
			if (U.SpecialFor <= 0.f)
			{
				const Vec Offset = U.Pos - Hero.Pos;
				if (Offset.Length() < 2.3f)
				{
					const bool BackTurned = Hero.Facing.Dot(Offset.Unit()) < 0.f;
					U.SinceSwing = 0.f;
					Hurt(Hero, S.Damage * U.Power * (BackTurned ? S.SpecialPower : 1.f));
				}
				U.Stage = 3;
				U.SpecialFor = 2.2f;
			}
			return true;
		}
		if (U.SpecialFor <= 0.f)
		{
			U.Stage = 0;
		}
		return false;
	}
}
