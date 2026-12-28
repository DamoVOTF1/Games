// How each boss fights. Stats come from Bosses.ini; Style there picks one of the functions below.
// No two are the same sort of fight. One never moves, one keeps away, one charges, one is in four places at once, one turns the room
// into a spit roast, one robs you in the dark, and one just wants to sit down. If you add one, give it an idea of its own.
// Every boss also has a weakness that nothing in the game points to. Please keep it that way:
// no messages, colours, sounds or descriptions that give one away.
#include "Gameplay/Simulation.h"
#include "Rules/Exact.h"

#include <algorithm>
#include <cmath>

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

	float Simulation::Own(const Unit& U, const char* Key) const
	{
		return Tune.Number("Bosses", "Boss." + StatsOf(U).Id, Key);
	}

	float Simulation::Haste(const Unit& U) const
	{
		const Stats& S = StatsOf(U);
		return U.Health < U.MaxHealth * S.EnrageAt ? S.EnrageSpeed : 1.f;
	}

	void Simulation::StartSlam(const Unit& U, Vec Where, float Radius, float Inner, float Later)
	{
		Slam Next;
		Next.Id = NextId++;
		Next.Pos = Where;
		Next.Radius = Radius;
		Next.Inner = Inner;
		Next.Windup = Own(U, "SlamWindup");
		Next.LandsIn = Next.Windup + Later;
		Next.Damage = Own(U, "SlamDamage") * U.Power;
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
			if (!Brittle && ++U.Turns % std::max(1, static_cast<int>(Own(U, "CoalEvery"))) == 0)
			{
				Patch Coal;
				Coal.Pos = Units[Controlled].Pos;
				Coal.Radius = Own(U, "CoalSize");
				Coal.Wait = 0.9f;
				Coal.Life = Own(U, "CoalLife");
				Coal.Hurts = Own(U, "CoalHurts") * U.Power;
				Patches.push_back(Coal);
			}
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

	bool Simulation::RunMinion(Unit& U, float Dt)
	{
		const std::string& Id = StatsOf(U).Id;
		if (U.Arena < 0 || (Id != "Egg" && Id != "Reflection"))
		{
			return false;
		}
		U.SpecialFor -= Dt;
		const Unit* Boss = BossIn(U.Arena);
		if (Id == "Egg")
		{
			U.Vel = Vec{};
			if (Boss && U.SpecialFor <= 0.f)
			{
				Unit Young = MakeHostile(UnitKind::Enemy, Cast.FindEnemy("Hatchling"), U.Pos);
				Young.Awake = true;
				Young.Arena = U.Arena;
				Arrivals.push_back(Young);
				Emit(EventKind::Hatched, U.Pos);
				Emit(EventKind::Shattered, U.Pos, U.Id);
				U.Alive = false;
			}
			return true;
		}
		if (Boss)
		{
			Circle(U, Units[Controlled], Own(*Boss, "Keeps"), Dt);
			U.AttackIn = std::max(U.AttackIn, 0.f);
			if (U.SpecialFor <= 0.f)
			{
				U.SpecialFor = Own(*Boss, "ShootEvery");
				U.SinceSwing = 0.f;
				Fire(U, U.Facing, Own(*Boss, "ShotSpeed"));
			}
		}
		return true;
	}

	/** An egg just breaks. A reflection goes off in your face, if it was you that did it. */
	void Simulation::Shatter(Unit& U, bool Hits)
	{
		const std::string& Id = StatsOf(U).Id;
		if (Id != "Egg" && Id != "Reflection")
		{
			return;
		}
		U.Alive = false;
		Emit(EventKind::Shattered, U.Pos, U.Id);
		const Unit* Boss = BossIn(U.Arena);
		const int Shards = Hits && Boss && Id == "Reflection" ? static_cast<int>(Own(*Boss, "Shards")) : 0;
		for (int I = 0; I < Shards; ++I)
		{
			const float Angle = 6.2832f * (static_cast<float>(I) + 0.5f) / static_cast<float>(Shards);
			Fire(U, {Exact::Cos(Angle), Exact::Sin(Angle)}, 5.f);
		}
	}

	void Simulation::RunPatches(float Dt)
	{
		Unit& Hero = Units[Controlled];
		// Standing in two of them is no worse than standing in one.
		float Worst = 0.f;
		for (Patch& P : Patches)
		{
			P.Wait -= Dt;
			if (P.Wait > 0.f)
			{
				continue;
			}
			P.Life -= Dt;
			const bool Cool = P.Kind == PatchKind::Coal && Sheets[Hero.Type].Can(ItemSkill::Toasty);
			if (!Hero.Alive || Cool || Airborne(Hero) || (Hero.Pos - P.Pos).Length() > P.Radius || P.Hurts <= 0.f)
			{
				continue;
			}
			Worst = std::max(Worst, P.Hurts);
			Hero.ChillFor = P.Kind == PatchKind::Line ? std::max(Hero.ChillFor, 0.3f) : Hero.ChillFor;
		}
		Patches.erase(std::remove_if(Patches.begin(), Patches.end(), [](const Patch& P) { return P.Wait <= 0.f && P.Life <= 0.f; }), Patches.end());
		if (Worst > 0.f)
		{
			Hurt(Hero, Worst * Dt);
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
			U.Health = U.MaxHealth * std::min(1.f, std::max(0.f, 1.f - U.StunFor / std::max(0.1f, Own(U, "DownFor"))));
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
		U.SpecialIn -= Dt * Haste(U);
		U.SpecialFor -= Dt;
		U.SlamIn -= Dt * Haste(U);
		switch (StatsOf(U).Style)
		{
		case BossStyle::Golem: RunGolem(U, Hero, Dt); break;
		case BossStyle::Brood: RunBrood(U, Hero, Dt); break;
		case BossStyle::Charger: RunCharger(U, Hero, Dt); break;
		case BossStyle::Hollow: RunHollow(U, Hero, Dt); break;
		case BossStyle::Furnace: RunFurnace(U, Hero, Dt); break;
		case BossStyle::Couch: RunCouch(U, Hero, Dt); break;
		case BossStyle::Shade: RunShade(U, Hero, Dt); break;
		}
	}

	void Simulation::Chase(Unit& U, const Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		const Vec Offset = Hero.Pos - U.Pos;
		const float Gap = Offset.Length() - StatsOf(Hero).Radius;
		if (U.BiteIn > 0.f)
		{
			// Too far into the swing to change his mind.
			U.BiteIn -= Dt;
			Drive(U, {}, Dt);
			if (U.BiteIn <= 0.f)
			{
				Attack(U, U.Facing);
				U.AttackIn = S.Interval / Haste(U);
			}
			return;
		}
		U.Facing = Offset.Unit();
		if (Gap <= S.Range * 0.85f && U.AttackIn <= 0.f)
		{
			U.BiteIn = S.Windup;
			return;
		}
		Drive(U, Gap > S.Range * 0.7f ? U.Facing : Vec{}, Dt);
	}

	void Simulation::Circle(Unit& U, const Unit& Hero, float Keeps, float Dt)
	{
		const Vec Offset = Hero.Pos - U.Pos;
		const float Far = Offset.Length();
		const Vec To = Offset.Unit();
		U.Facing = To;
		if (U.Way.Length() < 0.5f)
		{
			U.Way = Vec{Rng.Chance(0.5f) ? 1.f : -1.f, 0.f}; // which way round
		}
		const Vec Round = Vec{-To.Y, To.X} * U.Way.X;
		const Vec Want = Round + To * std::max(-1.6f, std::min(1.6f, (Far - Keeps) * 0.9f));
		const Vec Before = U.Pos;
		Drive(U, Want.Unit(), Dt);
		// Turns back at a wall, and stays in the room.
		if ((U.Pos - Before).Length() < 0.3f * StatsOf(U).Speed * Tune.Number("Gameplay", "Pace", "Walking") * Dt || Map.ArenaAt(U.Pos) != U.Arena)
		{
			U.Pos = Map.ArenaAt(U.Pos) != U.Arena ? Before : U.Pos;
			U.Way.X = -U.Way.X;
		}
	}

	// ---- One by one -------------------------------------------------------------------

	/** Never moves, never decides. The room does it for him. */
	void Simulation::RunGolem(Unit& U, const Unit& Hero, float Dt)
	{
		const Vec Home = Map.Arenas[U.Arena].Center;
		Drive(U, (Home - U.Pos).Length() > 0.3f ? (Home - U.Pos).Unit() : Vec{}, Dt);
		U.Facing = (Hero.Pos - U.Pos).Unit();
		if (U.SlamIn > 0.f)
		{
			return;
		}
		U.SlamIn = Own(U, "Every");
		U.SinceSwing = 0.f;
		if (++U.Turns % 3 == 0)
		{
			// Bits of the roof, and one of them has your name on it.
			for (int I = 0; I < static_cast<int>(Own(U, "Rocks")); ++I)
			{
				const Vec Off = I == 0 ? Vec{} : Vec{Rng.Range(-3.5f, 3.5f), Rng.Range(-3.5f, 3.5f)};
				StartSlam(U, Hero.Pos + Off, Own(U, "RockSize"), 0.f, 0.25f * static_cast<float>(I));
			}
			return;
		}
		// Rings of the floor, one after another. There is always one that has been, or is not due yet.
		const float Band = Own(U, "Band");
		const bool Outwards = U.Turns % 3 == 1;
		for (int I = 0; I < 3; ++I)
		{
			const int Which = Outwards ? I : 2 - I;
			StartSlam(U, Home, Band * static_cast<float>(Which + 1), Band * static_cast<float>(Which), Own(U, "Apart") * static_cast<float>(I) / Haste(U));
		}
	}

	/** Keeps out of the way behind her young, and has more. */
	void Simulation::RunBrood(Unit& U, const Unit& Hero, float Dt)
	{
		if (Hero.StillFor >= HoldStill)
		{
			Drive(U, {}, Dt);
			return;
		}
		Circle(U, Hero, Own(U, "Keeps"), Dt);
		if (U.SpecialIn <= 0.f)
		{
			U.SpecialIn = Own(U, "EggEvery");
			const long Already = std::count_if(Units.begin(), Units.end(), [&U](const Unit& Other)
				{ return Other.Kind == UnitKind::Enemy && Other.Alive && Other.Arena == U.Arena; });
			if (Already < static_cast<long>(Own(U, "MostYoung")))
			{
				Unit Egg = MakeHostile(UnitKind::Enemy, Cast.FindEnemy("Egg"), U.Pos - U.Facing * 0.6f);
				Vec Away;
				Egg.Pos = Map.Overlap(Egg.Pos, 0.25f, Away) > 0.f || Map.ArenaAt(Egg.Pos) != U.Arena ? U.Pos : Egg.Pos;
				Egg.Health = Egg.MaxHealth = 1.f;
				Egg.Awake = true;
				Egg.Arena = U.Arena;
				Egg.SpecialFor = Own(U, "HatchAfter");
				Arrivals.push_back(Egg);
			}
		}
		if (U.SlamIn <= 0.f)
		{
			U.SlamIn = Own(U, "WebEvery");
			U.SinceSwing = 0.f;
			Patch Web;
			Web.Kind = PatchKind::Web;
			Web.Pos = Hero.Pos;
			Web.Radius = Own(U, "WebSize");
			Web.Wait = 0.7f;
			const float Lasts = Own(U, "WebLife");
			Web.Life = Lasts > 0.f ? Lasts : 1e9f;
			// Not on top of another: you are in it already.
			if (std::none_of(Patches.begin(), Patches.end(), [&Web](const Patch& P) { return P.Kind == PatchKind::Web && (P.Pos - Web.Pos).Length() < Web.Radius * 0.4f; }))
			{
				Patches.push_back(Web);
			}
		}
	}

	/** Several charges running, with lines painted behind him, and then the paperwork. */
	void Simulation::RunCharger(Unit& U, Unit& Hero, float Dt)
	{
		const Stats& S = StatsOf(U);
		const Vec Offset = Hero.Pos - U.Pos;
		const float Rush = Own(U, "ChargeSpeed") * Tune.Number("Gameplay", "Pace", "Walking");
		if (U.Stage == 0)
		{
			// Writing it all down.
			Drive(U, {}, Dt);
			U.Facing = Offset.Unit();
			if (U.SpecialIn <= 0.f)
			{
				U.Stage = 1;
				U.Turns = static_cast<int>(Own(U, "Charges"));
				U.SpecialFor = 1.f;
			}
			return;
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
				U.SpecialFor = (Offset.Length() + 0.8f) / Rush;
				U.Calm = 0.f;
			}
			return;
		}
		const Vec Before = U.Pos;
		Slide(U, U.Way * (Rush * Dt));
		U.Vel = U.Way * Rush;
		U.Calm += (U.Pos - Before).Length();
		if (U.Calm > 0.7f)
		{
			U.Calm = 0.f;
			Patch Trail;
			Trail.Kind = PatchKind::Line;
			Trail.Pos = U.Pos;
			Trail.Way = U.Way;
			Trail.Radius = 0.55f;
			Trail.Wait = 0.45f;
			Trail.Life = Own(U, "LineLife");
			Trail.Hurts = Own(U, "LineHurts") * U.Power;
			Patches.push_back(Trail);
		}
		if (U.Primed && (Hero.Pos - U.Pos).Length() < S.Radius + StatsOf(Hero).Radius + 0.25f)
		{
			U.Primed = false;
			if (!Airborne(Hero))
			{
				Hurt(Hero, S.Damage * 2.f * U.Power);
				U.SpecialFor = 0.f; // the blow stops him
			}
		}
		const bool Crashed = (U.Pos - Before).Dot(U.Way) < 0.6f * Rush * Dt;
		if (Crashed || U.SpecialFor <= 0.f)
		{
			U.Primed = false;
			const bool Again = !Crashed && --U.Turns > 0;
			U.Stage = Again ? 1 : 0;
			U.SpecialFor = 0.7f / Haste(U);
			U.SpecialIn = Own(U, "Writes");
		}
		if (Crashed)
		{
			U.StunFor = Own(U, "Stunned");
			Emit(EventKind::SlamLanded, U.Pos);
			Hurt(U, U.MaxHealth * S.Weakness, true);
		}
	}

	/** Never where you left her, never on her own, and never close enough to touch. */
	void Simulation::RunHollow(Unit& U, const Unit& Hero, float Dt)
	{
		Circle(U, Hero, Own(U, "Keeps"), Dt);
		if (U.SpecialIn <= 0.f)
		{
			U.SpecialIn = Own(U, "BlinkEvery");
			for (Unit& Other : Units)
			{
				if (Other.Alive && Other.Kind == UnitKind::Enemy && Other.Arena == U.Arena)
				{
					Shatter(Other, false);
				}
			}
			// All of them round you at once, and she is any one of them.
			const int Many = static_cast<int>(Own(U, "Copies")) + 1;
			const float First = Rng.Range(0.f, 6.28f);
			const float Out = Own(U, "Keeps");
			for (int I = 0; I < Many; ++I)
			{
				const float Angle = First + 6.2832f * static_cast<float>(I) / static_cast<float>(Many);
				for (float Far = Out; Far > 1.5f; Far -= 0.4f)
				{
					const Vec P = Hero.Pos + Vec{Exact::Cos(Angle), Exact::Sin(Angle)} * Far;
					Vec Away;
					if (Map.ArenaAt(P) != U.Arena || Map.Overlap(P, StatsOf(U).Radius, Away) > 0.f)
					{
						continue;
					}
					if (I == 0)
					{
						U.Pos = P;
					}
					else
					{
						Unit Copy = MakeHostile(UnitKind::Enemy, Cast.FindEnemy("Reflection"), P);
						Copy.Health = Copy.MaxHealth = 1.f;
						Copy.Awake = true;
						Copy.Arena = U.Arena;
						Copy.Facing = (Hero.Pos - P).Unit();
						Copy.SpecialFor = 0.8f;
						Arrivals.push_back(Copy);
					}
					break;
				}
			}
			U.SpecialFor = 0.8f;
			Emit(EventKind::Blinked, U.Pos);
			Events.back().From = U.Pos;
		}
		if (U.SpecialFor <= 0.f)
		{
			U.SpecialFor = Own(U, "ShootEvery") / Haste(U);
			U.SinceSwing = 0.f;
			const Vec Aim = (Hero.Pos - U.Pos).Unit();
			const int Fan = static_cast<int>(Own(U, "Fan"));
			for (int I = 0; I < Fan; ++I)
			{
				const float Turn = 0.22f * (static_cast<float>(I) - 0.5f * static_cast<float>(Fan - 1));
				Fire(U, {Aim.X * Exact::Cos(Turn) - Aim.Y * Exact::Sin(Turn), Aim.X * Exact::Sin(Turn) + Aim.Y * Exact::Cos(Turn)}, Own(U, "ShotSpeed"));
			}
		}
	}

	/** Two arms of fire go round, and every blow makes them go faster. */
	void Simulation::RunFurnace(Unit& U, Unit& Hero, float Dt)
	{
		U.Calm += Dt;
		U.Power = Plan.EnemyPower * (1.f + 0.05f * U.Heat);
		U.Primed = U.Primed || U.Calm > Own(U, "Quiet");
		U.ArmsOut = U.Primed ? std::max(0.f, U.ArmsOut - 9.f * Dt) : std::min(Own(U, "ArmLength"), U.ArmsOut + 3.5f * Dt);
		const Vec Offset = Hero.Pos - U.Pos;
		U.Facing = Offset.Unit();
		if (U.Primed)
		{
			Drive(U, {}, Dt);
			return;
		}
		Drive(U, Offset.Length() > 2.f ? U.Facing : Vec{}, Dt);
		U.Spin = std::fmod(U.Spin + Own(U, "Turn") * (1.f + Own(U, "HotterTurn") * U.Heat) * Haste(U) * Dt, 6.2832f);
		const int Arms = static_cast<int>(Own(U, "Arms"));
		U.Arms = Arms;
		for (int I = 0; I < Arms && U.SpecialIn <= 0.f && !Airborne(Hero); ++I)
		{
			const float Angle = U.Spin + 6.2832f * static_cast<float>(I) / static_cast<float>(Arms);
			const Vec Along{Exact::Cos(Angle), Exact::Sin(Angle)};
			const float Out = Offset.Dot(Along);
			if (Out > 0.f && Out < U.ArmsOut && (Offset - Along * Out).Length() < 0.3f + StatsOf(Hero).Radius)
			{
				U.SpecialIn = 0.8f;
				Hurt(Hero, Own(U, "ArmDamage") * U.Power);
				Afflict(Hero, 0.f, 1.5f, Own(U, "ArmDamage"));
			}
		}
	}

	/** Would rather not get up. Gets up. Wants to sit down again. */
	void Simulation::RunCouch(Unit& U, Unit& Hero, float Dt)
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
			return;
		}
		const auto Sofa = std::find_if(Map.Posts.begin(), Map.Posts.end(), [&](const Post& P) { return P.Kind == Furniture::Sofa && Map.ArenaAt(P.Pos) == U.Arena; });
		if (U.Stage == 0)
		{
			// Throws whatever is within reach of the sofa.
			if (U.Pose != Posture::Seated)
			{
				U.Pose = Posture::Seated;
				U.Calm = 0.f;
				U.Heat = U.Health;
			}
			U.Calm += Dt;
			if (U.AttackIn <= 0.f)
			{
				const Vec Aim = (Hero.Pos - U.Pos).Unit();
				const int Many = static_cast<int>(Own(U, "Throws"));
				for (int I = 0; I < Many; ++I)
				{
					const float Turn = 0.32f * (static_cast<float>(I) - 0.5f * static_cast<float>(Many - 1));
					Fire(U, {Aim.X * Exact::Cos(Turn) - Aim.Y * Exact::Sin(Turn), Aim.X * Exact::Sin(Turn) + Aim.Y * Exact::Cos(Turn)}, 6.f);
				}
				U.AttackIn = Own(U, "ThrowEvery");
				U.SinceSwing = 0.f;
			}
			if (U.Calm > Own(U, "SitsFor") || U.Health < U.Heat)
			{
				U.Stage = 1;
				U.Pose = Posture::Up;
				U.AttackIn = 0.8f;
				U.SpecialFor = Own(U, "UpFor");
				if (Sofa != Map.Posts.end())
				{
					U.Pos = Sofa->Pos + Sofa->Facing * (Sofa->Radius + S.Radius + 0.05f);
				}
				return;
			}
			U.Health = U.Heat = std::min(U.MaxHealth, U.Health + Own(U, "Comfort") * Dt);
			return;
		}
		if (U.Stage == 1)
		{
			if (U.SlamIn <= 0.f)
			{
				U.SlamIn = Own(U, "SlamEvery");
				StartSlam(U, U.Pos, Own(U, "SlamSize"));
			}
			Chase(U, Hero, Dt);
			if (U.SpecialFor <= 0.f && Sofa != Map.Posts.end())
			{
				U.Stage = 3;
				U.SpecialFor = 7.f;
			}
			return;
		}
		// Back to the sofa, whatever you think about it. If he cannot get there he gives up and has another go at you.
		const Vec Seat = Sofa->Pos + Sofa->Facing * (Sofa->Radius + S.Radius + 0.05f);
		const Vec Off = Seat - U.Pos;
		if (Off.Length() < 0.35f)
		{
			U.Pos = Sofa->Pos;
			U.Facing = Sofa->Facing;
			U.Vel = Vec{};
			U.Stage = 0;
			return;
		}
		U.Facing = Off.Unit();
		Drive(U, U.Facing, Dt);
		if (U.SpecialFor <= 0.f)
		{
			U.Stage = 1;
			U.SpecialFor = Own(U, "UpFor");
		}
	}

	/** A sofa and a telly, there from the start. He turns up on it when the gate shuts. */
	void Simulation::FurnishDen(Vec Middle)
	{
		// Turned towards the camera, near enough, so you can see who is on it.
		const Vec Out{0.f, -1.f};
		Map.Posts.push_back({Furniture::Sofa, Middle, Out, 0.75f});
		Map.Posts.push_back({Furniture::Telly, Middle + Out * 2.6f, Out * -1.f, 0.4f});
	}

	/** Out of sight, up behind you, a blow and a hand in your pocket, a bit of a fight, and off with it. */
	void Simulation::RunShade(Unit& U, Unit& Hero, float Dt)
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
			U.SpecialFor = Own(U, "Hides");
		}
		if (U.Stage == 1)
		{
			if (U.SpecialFor > 0.f)
			{
				return;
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
				return;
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
			U.StunFor = Own(U, "Dazed");
			U.Primed = true;
			return;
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
					Hurt(Hero, S.Damage * U.Power * (BackTurned ? Own(U, "BackTimes") : 1.f));
					const int Taken = Hero.Alive ? std::min(Purse.Gold, std::max(5, static_cast<int>(static_cast<float>(Purse.Gold) * Own(U, "StealShare")))) : 0;
					if (Taken > 0)
					{
						Purse.Gold -= Taken;
						U.Stolen += Taken;
						Emit(EventKind::Robbed, Hero.Pos, Taken);
					}
				}
				U.Stage = 3;
				U.SpecialFor = Own(U, "FightsFor");
				U.AttackIn = std::max(U.AttackIn, S.Interval * 0.5f);
			}
			return;
		}
		if (U.Stage == 3)
		{
			Chase(U, Hero, Dt);
			if (U.SpecialFor <= 0.f && U.BiteIn <= 0.f)
			{
				U.Stage = 4;
				U.SpecialFor = Own(U, "RunsFor");
				U.Way = Vec{};
			}
			return;
		}
		// Legs it.
		const Vec Off = U.Pos - Hero.Pos;
		const Vec Past = Vec{-Off.Y, Off.X}.Unit();
		const Vec Out = Off.Unit();
		Vec Way = Out;
		for (const Vec& Try : {Out, (Out + Past).Unit(), (Out - Past).Unit(), Past, Past * -1.f})
		{
			if (Map.ArenaAt(U.Pos + Try * 1.4f) == U.Arena && !Map.SolidAt(U.Pos + Try * 1.4f))
			{
				Way = Try;
				break;
			}
		}
		Drive(U, Way, Dt);
		U.Facing = Way;
		if (U.SpecialFor <= 0.f)
		{
			U.Stage = 0;
		}
	}
}
