// What each of the stranger monsters does. One function each, and the numbers that only one of them has are in its own part of Enemies.ini.
#include "Gameplay/Simulation.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	float Simulation::Quirk(const Unit& U, const char* Key) const
	{
		return Tune.Number("Enemies", "Enemy." + StatsOf(U).Id, Key);
	}

	Unit* Simulation::Mark()
	{
		Unit& Hero = Units[Controlled];
		return Hero.Alive ? &Hero : nullptr;
	}

	void Simulation::Cry(const Unit& U)
	{
		Emit(EventKind::Cried, U.Pos, U.Type);
	}

	bool Simulation::OnShow(const Unit& U) const
	{
		return !U.Hidden || (U.Kind == UnitKind::Enemy && StatsOf(U).Does == Manner::Drops && U.Stage == 1);
	}

	float Simulation::Gloom() const
	{
		int Near = 0;
		for (const Unit& U : Units)
		{
			Near += U.Alive && U.Kind == UnitKind::Enemy && StatsOf(U).Does == Manner::Swarms && (U.Pos - Leader().Pos).Length() < 2.2f;
		}
		return Near == 0 ? 0.f : 1.f - 1.f / (1.f + 1.4f * static_cast<float>(Near));
	}

	/** Whatever cannot be said about one in its numbers, once it has somewhere to be. */
	void Simulation::MakeOdd(Unit& U)
	{
		switch (StatsOf(U).Does)
		{
		case Manner::Burrows:
		case Manner::Drops:
			U.Hidden = true;
			break;
		case Manner::Pretends:
			U.Primed = Rng.Chance(Quirk(U, "Honest"));
			U.Facing = {-0.707f, -0.707f}; // where you can see what it is
			break;
		case Manner::Digs:
			U.Awake = true;
			break;
		default:
			break;
		}
	}

	/** Walks up and hits you, like anybody would. */
	void Simulation::Fight(Unit& U, float Dt)
	{
		const Stats& S = StatsOf(U);
		const int Steps = ToHeroes[Map.IndexAt(U.Pos)];
		if (U.BiteIn > 0.f)
		{
			// Stays where it is, facing the way it was, so there is time to get out of the way or hit it first.
			U.BiteIn -= Dt;
			Drive(U, {}, Dt);
			if (U.BiteIn <= 0.f)
			{
				Attack(U, U.Facing);
			}
			return;
		}
		Vec Move;
		const Unit* Foe = NearestFoe(U, std::max(S.Range, 2.f));
		if (Foe)
		{
			const Vec Offset = Foe->Pos - U.Pos;
			const float Gap = Offset.Length() - StatsOf(*Foe).Radius;
			const float Turns = S.Does == Manner::Guards ? Quirk(U, "Turns") * Dt : 7.f;
			U.Facing = TurnTo(U.Facing, Offset.Unit(), Turns);
			const bool Square = U.Facing.Dot(Offset.Unit()) > 0.8f;
			if (Square && Gap <= S.Range * (S.Windup > 0.f ? 0.8f : 1.f) && U.AttackIn <= 0.f)
			{
				if (S.Windup > 0.f)
				{
					U.BiteIn = S.Windup;
					Emit(EventKind::Snarled, U.Pos, U.Type);
					return;
				}
				Attack(U, U.Facing);
			}
			if (Gap > S.Range * (S.Windup > 0.f ? 0.6f : 0.8f))
			{
				Move = Offset.Unit();
			}
		}
		else if (static_cast<float>(Steps) * Hex::Width <= S.Aggro * 2.5f)
		{
			Move = Follow(U, ToHeroes);
			U.Facing = Move.Length() > 0.f ? Move : U.Facing;
		}
		Drive(U, Move, Dt);
	}

	Vec Simulation::TurnTo(Vec From, Vec To, float Most)
	{
		const float Off = std::atan2(From.X * To.Y - From.Y * To.X, From.Dot(To));
		const float By = std::max(-Most, std::min(Most, Off));
		return Vec{From.X * std::cos(By) - From.Y * std::sin(By), From.X * std::sin(By) + From.Y * std::cos(By)}.Unit();
	}

	/** Returns false for anybody who has nothing odd about them. They are all awake by now, except those who see to it themselves. */
	bool Simulation::RunOdd(Unit& U, float Dt)
	{
		Unit* const Hero = Mark();
		const Stats& S = StatsOf(U);
		if (!Hero || U.Room >= 0 || U.Arena >= 0)
		{
			return false;
		}
		U.SpecialIn -= Dt;
		U.SpecialFor -= Dt;
		U.StunFor -= Dt;
		if (U.StunFor > 0.f)
		{
			Drive(U, {}, Dt);
			return true;
		}
		switch (S.Does)
		{
		case Manner::Burrows: RunMole(U, *Hero, Dt); return true;
		case Manner::Swarms: RunBats(U, *Hero, Dt); return true;
		case Manner::Pretends: return RunMimic(U, *Hero);
		case Manner::Steals: return RunSnatcher(U, *Hero, Dt);
		case Manner::Stares: return RunSnowman(U, *Hero, Dt);
		case Manner::Slides: return RunPenguin(U, *Hero, Dt);
		case Manner::Throws: return RunYeti(U, *Hero, Dt);
		case Manner::Drops: RunIcicle(U, *Hero, Dt); return true;
		case Manner::Burns: return RunBurner(U, *Hero, Dt);
		case Manner::Boils: return RunKettle(U, *Hero, Dt);
		case Manner::Heals: return RunPriest(U, *Hero, Dt);
		case Manner::Haunts: RunGhost(U, *Hero, Dt); return true;
		case Manner::Digs: return RunRival(U, Dt);
		default: return false;
		}
	}

	/** Under the floor and through the rock, up behind you, a swipe or two, and down again. */
	void Simulation::RunMole(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			U.Awake = U.Awake || Off.Length() < StatsOf(U).Aggro;
			if (!U.Awake)
			{
				return;
			}
			const Vec Next = U.Pos + Off.Unit() * std::min(Off.Length(), Quirk(U, "Under") * Tune.Number("Gameplay", "Pace", "Walking") * Dt);
			U.Pos = Map.ArenaAt(Next) >= 0 || Map.ChamberAt(Next) >= 0 ? U.Pos : Next;
			U.Facing = Off.Unit();
			const Vec Behind = Hero.Pos - Hero.Facing * 1.1f;
			Vec Away;
			if (U.SpecialIn <= 0.f && Off.Length() < 1.2f && Map.Overlap(Behind, StatsOf(U).Radius, Away) <= 0.f && Map.ClearLine(Hero.Pos, Behind) && Map.ArenaAt(Behind) < 0)
			{
				U.Pos = Behind;
				U.Facing = Hero.Facing;
				U.Hidden = false;
				U.Stage = 1;
				U.SpecialFor = Quirk(U, "Up");
				U.AttackIn = 0.45f;
				Cry(U);
			}
			return;
		}
		if (U.SpecialFor <= 0.f && U.BiteIn <= 0.f)
		{
			U.Hidden = true;
			U.Stage = 0;
			U.SpecialIn = Quirk(U, "Down");
			Emit(EventKind::Burrowed, U.Pos);
			return;
		}
		Fight(U, Dt);
	}

	/** Round and round your head, in for a nip, and off again. */
	void Simulation::RunBats(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		const float Far = Off.Length();
		if (!Map.ClearLine(U.Pos, Hero.Pos))
		{
			Drive(U, Follow(U, ToHeroes), Dt);
			return;
		}
		if (U.SpecialIn <= 0.f)
		{
			U.SpecialIn = Rng.Range(0.25f, 0.6f);
			const float Turn = std::atan2(Off.Y, Off.X) + (U.AttackIn > 0.f ? Rng.Range(1.2f, 2.4f) * (Rng.Chance(0.5f) ? 1.f : -1.f) : Rng.Range(-0.7f, 0.7f));
			U.Way = {std::cos(Turn), std::sin(Turn)};
			if (Rng.Chance(0.25f))
			{
				Cry(U);
			}
		}
		U.Facing = Off.Unit();
		if (U.AttackIn <= 0.f && Far < StatsOf(U).Range + StatsOf(Hero).Radius)
		{
			Attack(U, U.Facing);
			U.SpecialIn = 0.f;
		}
		Drive(U, Far > 2.4f ? Off.Unit() : U.Way, Dt);
	}

	/** A chest. Some of them are only a chest. */
	bool Simulation::RunMimic(Unit& U, Unit& Hero)
	{
		if (U.Stage == 0)
		{
			U.Vel = Vec{};
			U.Awake = false;
			if ((Hero.Pos - U.Pos).Length() < Quirk(U, "Wakes") && Map.ClearLine(U.Pos, Hero.Pos))
			{
				OpenChest(U);
			}
			return true;
		}
		return false;
	}

	void Simulation::OpenChest(Unit& U)
	{
		if (!U.Primed)
		{
			U.Stage = 1;
			U.Awake = true;
			U.AttackIn = 0.3f;
			Cry(U);
			return;
		}
		// Only a box. It stays there, open, and is nobody's enemy.
		U.Stage = 2;
		U.Kind = UnitKind::Friend;
		Emit(EventKind::ChestOpened, U.Pos);
		Emit(EventKind::GoldFound, U.Pos, Purse.EarnGold(Tune, "ChestGold", Plan.Number, GoldTimes()));
		if (Rng.Chance(Quirk(U, "Item")))
		{
			Leave(U.Pos + (Leader().Pos - U.Pos).Unit() * 0.5f, Rules.Gear.RollDrop(static_cast<float>(Plan.Number), Sheet().Found, Rules.Classes[Sheet().Class].Kind, Rng));
		}
		if (!SaidBox && SayingFor <= 0.f)
		{
			SaidBox = true;
			Say("JustABox");
		}
	}

	void Simulation::Leave(Vec Where, int Item)
	{
		Loot Gift;
		Gift.Id = NextId++;
		Gift.Pos = Where;
		Gift.Item = Item;
		Drops.push_back(Gift);
		Emit(EventKind::ItemDropped, Where, Item);
	}

	/** Up to you, into your bag, and away with whatever comes to hand. */
	bool Simulation::RunSnatcher(Unit& U, Unit& Hero, float Dt)
	{
		HeroSheet& Theirs = Sheets[Hero.Type];
		const Vec Off = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			if (Off.Length() < StatsOf(U).Range + StatsOf(Hero).Radius && Map.ClearLine(U.Pos, Hero.Pos) && U.AttackIn <= 0.f && RoomFor <= 0.f && (!Theirs.Bag.empty() || Purse.Gold > 0))
			{
				U.SinceSwing = 0.f;
				if (!Theirs.Bag.empty())
				{
					const int Which = Rng.Int(0, static_cast<int>(Theirs.Bag.size()) - 1);
					U.Swag = Theirs.Bag[Which];
					Theirs.Bag.erase(Theirs.Bag.begin() + Which);
					Announce("He has got your " + Rules.Gear.Items[U.Swag].Label, 3.f);
				}
				else
				{
					U.Stolen = std::min(Purse.Gold, std::max(5, static_cast<int>(static_cast<float>(Purse.Gold) * Quirk(U, "GoldShare"))));
					Purse.Gold -= U.Stolen;
					Emit(EventKind::Robbed, Hero.Pos, U.Stolen);
				}
				U.Stage = 1;
				U.SpecialFor = Quirk(U, "Escapes");
				Cry(U);
				return true;
			}
			return false;
		}
		// Wherever is furthest from you.
		const int Here = Map.IndexAt(U.Pos);
		int Best = -1;
		for (int Side = 0; Side < 6; ++Side)
		{
			const int Next = Map.Neighbour(Here, Side);
			if (Next >= 0 && !Map.Solid(Next) && Map.Cells[Next].Arena < 0 && (Best < 0 || ToHeroes[Next] > ToHeroes[Best]))
			{
				Best = Next;
			}
		}
		const Vec Way = Best >= 0 && ToHeroes[Best] >= ToHeroes[Here] ? (Map.CenterOf(Best) - U.Pos).Unit() : Off.Unit() * -1.f;
		U.Facing = Way;
		Drive(U, Way, Dt);
		if (U.SpecialFor <= 0.f && Off.Length() > 5.f)
		{
			// Down some hole that only he knows.
			U.Alive = false;
			Emit(EventKind::Burrowed, U.Pos);
			if (SayingFor <= 0.f)
			{
				Say("GotAway");
			}
		}
		return true;
	}

	/** Never moves while you are looking. */
	bool Simulation::RunSnowman(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		const bool Watched = Hero.Facing.Dot(Off.Unit() * -1.f) > Quirk(U, "Sees") && Off.Length() < 10.f && Map.ClearLine(U.Pos, Hero.Pos);
		U.Stage = Watched ? 1 : 0;
		if (Watched)
		{
			U.Vel = Vec{};
			U.BiteIn = 0.f;
			U.AttackIn = std::max(U.AttackIn, 0.2f);
			return true;
		}
		if (U.SpecialIn <= 0.f && Off.Length() < 5.f)
		{
			U.SpecialIn = 0.7f;
			Cry(U);
		}
		return false;
	}

	/** Squawks, and then comes at you on its belly in a straight line. */
	bool Simulation::RunPenguin(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			if (U.SpecialIn > 0.f || Off.Length() > Quirk(U, "Starts") || Off.Length() < 1.4f || !Map.ClearLine(U.Pos, Hero.Pos))
			{
				return false;
			}
			U.Stage = 1;
			U.SpecialFor = 0.5f;
			U.Facing = U.Way = Off.Unit();
			Cry(U);
		}
		if (U.Stage == 1)
		{
			U.Vel = Vec{};
			if (U.SpecialFor <= 0.f)
			{
				U.Stage = 2;
				U.SpecialFor = Quirk(U, "SlideTime");
				Emit(EventKind::BellySlide, U.Pos);
			}
			return true;
		}
		const float Fast = Quirk(U, "SlideSpeed");
		const Vec Was = U.Pos;
		Slide(U, U.Way * (Fast * Dt));
		U.Vel = U.Way * Fast;
		const bool Hit = (Hero.Pos - U.Pos).Length() < StatsOf(U).Radius + StatsOf(Hero).Radius + 0.12f && !Airborne(Hero);
		if (Hit)
		{
			Hurt(Hero, StatsOf(U).Damage * U.Power);
			Afflict(Hero, StatsOf(U).Chill, 0.f, 0.f);
			Slide(Hero, U.Way * 0.7f);
		}
		const bool Wall = (U.Pos - Was).Length() < Fast * Dt * 0.4f;
		if (Hit || Wall || U.SpecialFor <= 0.f)
		{
			U.Stage = 0;
			U.SpecialIn = Quirk(U, "Every");
			U.StunFor = Wall ? 1.2f : 0.35f;
			U.Vel = Vec{};
		}
		return true;
	}

	/** Throws snowballs, and penguins if there are any to hand. */
	bool Simulation::RunYeti(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (Off.Length() < 1.8f || Off.Length() > Quirk(U, "Far") || !Map.ClearLine(U.Pos, Hero.Pos))
		{
			return false; // close enough to use his hands, or not close enough
		}
		U.Facing = Off.Unit();
		if (U.SpecialIn > 0.f)
		{
			Drive(U, Off.Length() > 4.5f ? U.Facing : Vec{}, Dt);
			return true;
		}
		U.SpecialIn = Quirk(U, "Every");
		U.SinceSwing = 0.f;
		Unit* Pal = nullptr;
		for (Unit& Other : Units)
		{
			Pal = Other.Alive && Other.Kind == UnitKind::Enemy && StatsOf(Other).Does == Manner::Slides && Other.Stage == 0 && (Other.Pos - U.Pos).Length() < 3.f ? &Other : Pal;
		}
		Fire(U, U.Facing, StatsOf(U).Projectile > 0.f ? StatsOf(U).Projectile : Quirk(U, "ThrowSpeed"));
		Shot& Thrown = Shots.back();
		Thrown.Life = Quirk(U, "Far") / Thrown.Vel.Length();
		Thrown.Look = ShotLook::Snowball;
		if (Pal)
		{
			Thrown.Look = ShotLook::Penguin;
			Thrown.Carries = Pal->Type;
			Thrown.CarriesHealth = Pal->Health;
			Pal->Alive = false;
		}
		Cry(U);
		return true;
	}

	/** Hangs about over your head. Then it does not. */
	void Simulation::RunIcicle(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			U.Awake = U.Awake || Off.Length() < StatsOf(U).Aggro;
			if (!U.Awake)
			{
				return;
			}
			const Vec Next = U.Pos + Off.Unit() * std::min(Off.Length(), StatsOf(U).Speed * Tune.Number("Gameplay", "Pace", "Walking") * Dt);
			U.Pos = Map.ArenaAt(Next) >= 0 || Map.ChamberAt(Next) >= 0 ? U.Pos : Next;
			Vec Away;
			if (U.SpecialIn <= 0.f && Off.Length() < 0.5f && Map.Overlap(U.Pos, StatsOf(U).Radius, Away) <= 0.f)
			{
				U.Stage = 1;
				U.SpecialFor = Quirk(U, "Warns");
				Cry(U);
				Slam Blow;
				Blow.Id = NextId++;
				Blow.Pos = U.Pos;
				Blow.Radius = Quirk(U, "Size");
				Blow.LandsIn = Blow.Windup = U.SpecialFor;
				Blow.Damage = StatsOf(U).Damage * U.Power;
				Slams.push_back(Blow);
			}
			return;
		}
		if (U.Stage == 1)
		{
			if (U.SpecialFor <= 0.f)
			{
				// Point first, and stuck.
				U.Stage = 2;
				U.Hidden = false;
				U.SpecialFor = Quirk(U, "Stuck");
				Emit(EventKind::IcicleLanded, U.Pos);
			}
			return;
		}
		U.Vel = Vec{};
		if (U.SpecialFor <= 0.f)
		{
			U.Stage = 0;
			U.Hidden = true;
			U.SpecialIn = Quirk(U, "Every");
		}
	}

	/** One touch and your money is on fire. Then he keeps out of your way and enjoys it. */
	bool Simulation::RunBurner(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (U.SpecialIn > 0.f)
		{
			if (Off.Length() < 5.f && Map.ClearLine(U.Pos, Hero.Pos))
			{
				Circle(U, Hero, Quirk(U, "Keeps"), Dt);
				return true;
			}
			return false;
		}
		if (Purse.Gold > 0 && RoomFor <= 0.f && Off.Length() < StatsOf(U).Range + StatsOf(Hero).Radius && Map.ClearLine(U.Pos, Hero.Pos))
		{
			U.SinceSwing = 0.f;
			U.SpecialIn = Quirk(U, "Every");
			U.Way = Vec{};
			GoldFireFor = Quirk(U, "BurnsFor");
			GoldFireBy = U.Id;
			GoldFireShare = Quirk(U, "Share");
			GoldFireIn = 0.f;
			Cry(U);
			Announce("Your gold is on fire", 3.f);
			if (SayingFor <= 0.f && !SaidFire)
			{
				SaidFire = true;
				Say("GoldFire");
			}
			return true;
		}
		return false;
	}

	void Simulation::BurnGold(float Dt)
	{
		if (GoldFireFor <= 0.f)
		{
			return;
		}
		GoldFireFor -= Dt;
		GoldFireIn -= Dt;
		// Whoever lit it is the only one who knows how it goes out.
		const bool Lit = std::any_of(Units.begin(), Units.end(), [this](const Unit& U) { return U.Alive && U.Id == GoldFireBy; });
		if (!Lit || Purse.Gold <= 0)
		{
			GoldFireFor = 0.f;
			return;
		}
		if (GoldFireIn <= 0.f)
		{
			GoldFireIn = 0.5f;
			const int Gone = std::min(Purse.Gold, std::max(1, static_cast<int>(std::lround(static_cast<float>(Purse.Gold) * GoldFireShare))));
			Purse.Gold -= Gone;
			Emit(EventKind::GoldBurnt, Leader().Pos, Gone);
		}
	}

	/** Runs at you, starts to whistle, and that is your last chance to have a cup of tea instead. */
	bool Simulation::RunKettle(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		if (U.Stage == 0)
		{
			if (Off.Length() > Quirk(U, "Near") || !Map.ClearLine(U.Pos, Hero.Pos))
			{
				return false;
			}
			U.Stage = 1;
			U.SpecialFor = Quirk(U, "Whistles");
			Cry(U);
		}
		U.Facing = Off.Unit();
		Drive(U, Off.Length() > 0.8f ? U.Facing * 0.45f : Vec{}, Dt);
		if (U.SpecialFor <= 0.f)
		{
			const float Size = Quirk(U, "Size");
			U.Alive = false;
			Emit(EventKind::KettleBlew, U.Pos);
			for (Unit& Other : Units)
			{
				if (Other.Alive && Other.Kind != UnitKind::Friend && (Other.Pos - U.Pos).Length() < Size + StatsOf(Other).Radius && Map.ClearLine(U.Pos, Other.Pos))
				{
					Hurt(Other, StatsOf(U).Damage * U.Power * (Other.Kind == UnitKind::Hero ? 1.f : 0.5f));
					Afflict(Other, 0.f, StatsOf(U).Burn, StatsOf(U).Damage * U.Power);
				}
			}
		}
		return true;
	}

	/** Keeps his distance and puts the others back together. */
	bool Simulation::RunPriest(Unit& U, Unit& Hero, float Dt)
	{
		if (U.SpecialIn <= 0.f)
		{
			Unit* Worst = nullptr;
			for (Unit& Other : Units)
			{
				if (Other.Alive && Other.Id != U.Id && Other.Kind == UnitKind::Enemy && !Other.Hidden && Other.Health < Other.MaxHealth && (Other.Pos - U.Pos).Length() < Quirk(U, "Reach") && Map.ClearLine(U.Pos, Other.Pos) &&
					(!Worst || Other.Health / Other.MaxHealth < Worst->Health / Worst->MaxHealth))
				{
					Worst = &Other;
				}
			}
			if (Worst)
			{
				U.SpecialIn = Quirk(U, "Every");
				U.SinceSwing = 0.f;
				Worst->Health = std::min(Worst->MaxHealth, Worst->Health + Worst->MaxHealth * Quirk(U, "Share"));
				Emit(EventKind::Zapped, Worst->Pos, -1);
				Events.back().From = U.Pos;
				Cry(U);
			}
		}
		const Vec Off = Hero.Pos - U.Pos;
		if (Off.Length() < Quirk(U, "Keeps") && Map.ClearLine(U.Pos, Hero.Pos) && U.AttackIn > 0.f)
		{
			U.Facing = Off.Unit();
			Drive(U, Off.Unit() * -1.f, Dt);
			return true;
		}
		return false;
	}

	/** In a straight line, whatever is in the way. */
	void Simulation::RunGhost(Unit& U, Unit& Hero, float Dt)
	{
		const Vec Off = Hero.Pos - U.Pos;
		U.Facing = Off.Unit();
		const float Speed = StatsOf(U).Speed * Tune.Number("Gameplay", "Pace", "Walking") * (U.ChillFor > 0.f ? 0.6f : 1.f);
		const Vec Next = U.Pos + Off.Unit() * (Speed * Dt);
		const bool Close = Off.Length() < StatsOf(U).Range + StatsOf(Hero).Radius;
		U.Vel = Vec{};
		if (!Close && Off.Length() < StatsOf(U).Aggro * 2.5f && Map.ArenaAt(Next) < 0)
		{
			U.Vel = Off.Unit() * Speed;
			U.Pos = Next;
		}
		if (Close && U.AttackIn <= 0.f)
		{
			Attack(U, U.Facing);
		}
		if (U.SpecialIn <= 0.f && Off.Length() < 8.f)
		{
			U.SpecialIn = Rng.Range(3.5f, 7.f);
			Cry(U);
		}
	}

	/** Has nothing against you. He is only here for the gold, all of it, and he is quicker than you are. */
	bool Simulation::RunRival(Unit& U, float Dt)
	{
		if (U.Stage == 1)
		{
			return false; // you started it
		}
		const Vec Me = U.Pos;
		if ((Leader().Pos - Me).Length() < 5.f && Map.ClearLine(Me, Leader().Pos) && !SaidRival && SayingFor <= 0.f)
		{
			SaidRival = true;
			Say("RivalSeen");
			Cry(U);
		}
		const auto Wants = [this](int I) { const Cell& C = Map.Cells[I]; return C.Kind == Tile::Gold && C.Arena < 0 && C.Chamber < 0; };
		if (U.Turns < 0 || U.Turns >= Map.Count() || !Wants(U.Turns) || U.SpecialIn <= 0.f)
		{
			// The nearest, unless he has just found that he cannot get to it.
			const int Not = U.SpecialIn <= 0.f ? U.Turns : -1;
			float Best = Quirk(U, "Looks");
			U.Turns = -1;
			for (int I = 0; I < Map.Count(); ++I)
			{
				const float Far = (Map.CenterOf(I) - Me).Length();
				if (Far < Best && I != Not && Wants(I))
				{
					Best = Far;
					U.Turns = I;
				}
			}
			U.SpecialIn = 9.f;
		}
		if (U.Turns < 0)
		{
			Drive(U, {}, Dt);
			return true;
		}
		const Vec Way = (Map.CenterOf(U.Turns) - Me).Unit();
		U.Facing = Way;
		// Whatever is in front of him, if it is only rock.
		int Block = -1;
		for (const float Out : {0.5f, 0.85f})
		{
			const int I = Map.IndexAt(Me + Way * Out);
			Block = Block < 0 && Map.Solid(I) ? I : Block;
		}
		if (Block < 0)
		{
			Drive(U, Way, Dt);
			return true;
		}
		U.Vel = Vec{};
		Cell& C = Map.Cells[Block];
		if (C.Arena >= 0 || C.Chamber >= 0 || (C.Kind != Tile::Rock && C.Kind != Tile::Gold))
		{
			U.SpecialIn = 0.f; // not that way
			Drive(U, Vec{-Way.Y, Way.X}, Dt);
			return true;
		}
		if (U.SpecialFor > 0.f)
		{
			return true;
		}
		U.SpecialFor = Quirk(U, "Every");
		U.SinceSwing = 0.f;
		C.Health -= Quirk(U, "Digs");
		Emit(EventKind::RivalDug, Map.CenterOf(Block));
		if (C.Health <= 0.f)
		{
			U.Stolen += C.Kind == Tile::Gold ? static_cast<int>(std::lround(Tune.Number("Economy", "Rewards", "GoldPerBlock") * (1.f + Tune.Number("Economy", "Rewards", "GoldPerFloor") * static_cast<float>(Plan.Number - 1)))) : 0;
			C.Kind = Tile::Floor;
			C.Dug = true;
			C.Health = 0.f;
			Changed.push_back(Block);
			ThinkIn = 0.f;
		}
		return true;
	}

	/** Whether a blow does anything to one of them. */
	bool Simulation::OddTakes(Unit& U, float Amount)
	{
		const Stats& S = StatsOf(U);
		if (S.Does == Manner::Pretends && U.Stage == 0)
		{
			OpenChest(U);
			return U.Kind == UnitKind::Enemy;
		}
		if (S.Does == Manner::Guards && Amount >= 0.2f)
		{
			const Vec From = ((Hitting == Blow::Hand ? Leader().Pos : BlowAt) - U.Pos).Unit();
			// His guard is down while he swings.
			if (U.Facing.Dot(From) > Quirk(U, "Covers") && U.BiteIn <= 0.f && U.SinceSwing > 0.45f)
			{
				U.Awake = true;
				U.SinceHurt = 0.f;
				Emit(EventKind::Clanged, U.Pos);
				return false;
			}
		}
		if (S.Does == Manner::Digs && U.Stage == 0)
		{
			U.Stage = 1;
			U.Turns = -1;
			Cry(U);
		}
		return true;
	}

	/** What there is to see to once one of them is dead. */
	void Simulation::OddDeath(Unit& U)
	{
		if (U.Swag >= 0)
		{
			Leave(U.Pos, U.Swag);
		}
		if (U.Stolen > 0)
		{
			Purse.Gold += U.Stolen;
			Emit(EventKind::GoldFound, U.Pos + Vec{-0.4f, 0.4f}, U.Stolen);
		}
		if (StatsOf(U).Does == Manner::Splits && U.Size > Quirk(U, "Least"))
		{
			Emit(EventKind::SplitUp, U.Pos);
			for (const float Side : {-1.f, 1.f})
			{
				Unit Half = MakeHostile(UnitKind::Enemy, U.Type, U.Pos);
				Half.Size = U.Size * Quirk(U, "Smaller");
				Half.Health = Half.MaxHealth = std::max(1.f, std::floor(U.MaxHealth * 0.5f));
				Half.Power = U.Power * Quirk(U, "Smaller");
				Half.Awake = true;
				Half.AttackIn = 0.6f;
				const Vec Off = (U.Pos - Leader().Pos).Unit();
				Slide(Half, Vec{-Off.Y, Off.X} * (Side * 0.45f) + Off * 0.25f);
				Arrivals.push_back(Half);
			}
		}
	}
}
