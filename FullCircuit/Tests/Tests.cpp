// Checks the physics, the tracks and the race without Unreal. Give it a word to run only the tests with that in their name.
#include "Tests/Common.h"

#include "Career/Career.h"
#include "Look/Bridges.h"
#include "Look/Effects.h"
#include "Look/Chase.h"
#include "Look/Framing.h"
#include "Look/Scenery.h"
#include "Net/Together.h"
#include "Race/Race.h"
#include "Sound/Engines.h"

#include <cstdio>
#include <functional>
#include <map>
#include <memory>

using namespace circuit;

namespace
{
	int Wrong = 0;

	void Check(bool bRight, const std::string& What)
	{
		if (!bRight)
		{
			++Wrong;
			std::printf("   WRONG: %s\n", What.c_str());
		}
	}

	std::string Say(float V)
	{
		char Out[32];
		std::snprintf(Out, sizeof(Out), "%.3f", V);
		return Out;
	}

	const char* const Both[] = {"AlderPark", "SaltHarbour", "CopperCanyon", "FrostHollow"};

	/** The best of three flying laps by one car alone. */
	float LapTime(const Tuning& Tune, const Track& On, const Parts& Fitted, float Ballast = 0.f)
	{
		const Spec Made(Tune, Fitted, Ballast);
		Car C(Made);
		Driver D(On, Made, 0.97f, 0.f, 1);
		C.Place(On, On.Grid(0));
		float Gone = C.At.S - On.Lap();
		float Last = 0.f;
		float Best = 1000.f;
		int Laps = 0;
		Controls Hands;
		for (int I = 0; I < 600 * 200 && Laps < 4; ++I)
		{
			if (I % 10 == 0)
			{
				Hands = D.Drive(C, On, {}, 10.f * Race::Tick);
			}
			const float Before = C.At.S;
			C.Step(Race::Tick, Hands, On);
			float Moved = C.At.S - Before;
			Moved -= On.Lap() * std::round(Moved / On.Lap());
			Gone += Moved;
			if (Gone > On.Lap() * static_cast<float>(Laps + 1))
			{
				const float Now = static_cast<float>(I) * Race::Tick;
				Best = ++Laps > 1 ? std::min(Best, Now - Last) : Best;
				Last = Now;
			}
		}
		return Best;
	}

	/** Holds the same controls for a while. */
	void Hold(Car& C, const Track& On, const Controls& Hands, float Seconds)
	{
		for (int I = 0; I < static_cast<int>(Seconds / Race::Tick); ++I)
		{
			C.Step(Race::Tick, Hands, On);
		}
	}

	void Weight(const Tuning& Tune)
	{
		const Track On(Tune, "AlderPark");
		const Spec Made(Tune, Parts());
		Car C(Made);
		C.Place(On, {40.f, 0.f});
		Hold(C, On, {}, 1.5f);
		float Sum = 0.f;
		for (const Wheel& W : C.Wheels)
		{
			Sum += W.Load;
		}
		Check(std::fabs(Sum / (C.Mass() * Gravity) - 1.f) < 0.01f, "The tyres carry the whole car: " + Say(Sum / (C.Mass() * Gravity)));
		const float FrontAtRest = C.Wheels[0].Load + C.Wheels[1].Load;
		Hold(C, On, {1.f, 0.f, 0.f}, 0.6f);
		const float FrontPulling = C.Wheels[0].Load + C.Wheels[1].Load;
		Check(FrontPulling < FrontAtRest * 0.95f, "Weight goes to the back when pulling away: " + Say(FrontPulling / FrontAtRest));
		Check(C.Pitch < 0.f, "The nose comes up");
		Hold(C, On, {1.f, 0.f, 0.f}, 1.0f);
		Hold(C, On, {0.f, 1.f, 0.f}, 0.35f);
		Check(C.Wheels[0].Load + C.Wheels[1].Load > FrontAtRest * 1.12f && C.Pitch > 0.f, "Weight goes to the front when braking");
		Car T(Made);
		T.Place(On, {1.f, 0.f});
		T.Going = Facing(T.Yaw) * 15.f;
		for (Wheel& W : T.Wheels)
		{
			W.Spin = 15.f / Made.WheelRadius;
		}
		Hold(T, On, {0.3f, 0.f, 0.7f}, 0.5f);
		Check(T.Wheels[0].Load > T.Wheels[1].Load * 1.25f, "Turning right loads the left tyres");
		Check(T.Roll < -0.002f, "And leans it to the left");
		Check(T.YawRate > 0.3f, "Right is right");
		std::printf("   leaning %.2f degrees at %.2f g sideways, left front %.0f N, right front %.0f N\n", T.Roll * 57.3f, T.Pull.Y, T.Wheels[0].Load, T.Wheels[1].Load);
	}

	void Heavier(const Tuning& Tune)
	{
		const Track On(Tune, "SaltHarbour");
		const auto Stop = [&](float Ballast) {
			const Spec Made(Tune, Parts(), Ballast);
			Car C(Made);
			C.Place(On, {2.f, 0.f});
			C.Going = Facing(C.Yaw) * 28.f;
			for (Wheel& W : C.Wheels)
			{
				W.Spin = 28.f / Made.WheelRadius;
			}
			const V2 From = C.Where;
			for (int I = 0; I < 6000 && C.Forward() > 1.f; ++I)
			{
				C.Step(Race::Tick, {0.f, 1.f, 0.f}, On);
			}
			return (C.Where - From).Length();
		};
		const auto Sprint = [&](float Ballast) {
			Car C{Spec(Tune, Parts(), Ballast)};
			C.Place(On, {2.f, 0.f});
			float Seconds = 0.f;
			while (C.Forward() < 11.1f && Seconds < 20.f)
			{
				C.Step(Race::Tick, {1.f, 0.f, 0.f}, On);
				Seconds += Race::Tick;
			}
			return Seconds;
		};
		std::printf("   100 km/h to nothing: %.1f m, with 60 kg more %.1f m. And from nothing to 40: %.2f s, %.2f s\n", Stop(0.f), Stop(60.f), Sprint(0.f), Sprint(60.f));
		Check(Stop(60.f) > Stop(0.f) * 1.04f, "A heavier car takes longer to stop");
		Check(Sprint(60.f) > Sprint(0.f) * 1.08f, "And to get going");
		// A kart lags off the line, comes alive, and then pulls less and less.
		const auto Reach = [&](float Fast) {
			Car C{Spec(Tune, Parts())};
			C.Place(On, {2.f, 0.f});
			float Seconds = 0.f;
			while (C.Forward() < Fast / 3.6f && Seconds < 40.f)
			{
				C.Step(Race::Tick, {1.f, 0.f, 0.f}, On);
				Seconds += Race::Tick;
			}
			return Seconds;
		};
		const float Lag = Reach(20.f);
		const float Alive = Reach(40.f) - Lag;
		const float Tail = Reach(60.f) - Reach(40.f);
		std::printf("   0 to 20 km/h in %.2f s, 20 to 40 in %.2f s, 40 to 60 in %.2f s, 0 to 50 in %.2f s\n", Lag, Alive, Tail, Reach(50.f));
		Check(Lag > Alive * 1.05f && Lag < 4.0f, "Lags off the line: " + Say(Lag));
		Check(Tail > Alive * 1.3f, "And the pull tails off when fast: " + Say(Tail));

		// A light car and a heavy one meet head on: the light one comes off worse.
		Race R(Tune, "SaltHarbour", On);
		R.Line("Pro", 3, 1);
		R.Now = Stage::Racing;
		Car& Light = R.Cars[0].Machine;
		Car& Heavy = R.Cars[1].Machine;
		Heavy.Made.Dry += 130.f;
		Light.Place(On, {30.f, 0.f});
		Heavy.Place(On, {36.f, 0.f});
		Heavy.Yaw = Wrap(Heavy.Yaw + Pi);
		Light.Going = Facing(Light.Yaw) * 10.f;
		Heavy.Going = Facing(Heavy.Yaw) * 10.f;
		const V2 Way = Facing(Light.Yaw);
		const float Before = Light.Mass() * 10.f - Heavy.Mass() * 10.f;
		for (int I = 0; I < 130; ++I)
		{
			R.Advance(Race::Tick, {});
		}
		const float After = Light.Mass() * Light.Going.Dot(Way) + Heavy.Mass() * Heavy.Going.Dot(Way);
		Check(Light.Going.Dot(Way) < 0.f && std::fabs(Light.Going.Dot(Way) - 10.f) > std::fabs(Heavy.Going.Dot(Way) + 10.f) * 1.2f, "The light one is thrown back");
		Check(std::fabs(After - Before) < std::fabs(Before) * 0.35f, "Momentum is not made up: " + Say(Before) + " to " + Say(After));
	}

	/** Turns hard at a steady speed, and says how tight it is and how long a quarter turn takes. */
	std::pair<float, float> Corner(const Tuning& Tune, const Track& On, float Fast)
	{
		const Spec Made(Tune, Parts());
		Car C(Made);
		C.Place(On, {On.Lap() - 20.f, 0.f});
		const float V = Fast / 3.6f;
		C.Going = Facing(C.Yaw) * V;
		for (Wheel& W : C.Wheels)
		{
			W.Spin = V / Made.WheelRadius;
		}
		const V2 Home = C.Where;
		float Turned = 0.f;
		float Quarter = 0.f;
		float Steer = 0.f;
		for (int I = 0; I < 600 * 3; ++I)
		{
			Steer = Towards(Steer, 1.f, 7.5f * Race::Tick);
			const float Before = C.Yaw;
			C.Step(Race::Tick, {Clamp((V - C.Speed()) * 2.f + 0.25f, 0.f, 1.f), 0.f, Steer, true}, On);
			// Kept on the same bit of tarmac
			C.Where = Home;
			C.At = On.Find(Home, C.At.S);
			Turned += Wrap(C.Yaw - Before);
			Quarter = Turned < Pi * 0.5f ? static_cast<float>(I) * Race::Tick : Quarter;
		}
		return {C.Speed() / std::max(0.01f, C.YawRate), Quarter};
	}

	void Turning(const Tuning& Tune)
	{
		const Track On(Tune, "SaltHarbour");
		const std::pair<float, float> Slow = Corner(Tune, On, 30.f);
		const std::pair<float, float> Middle = Corner(Tune, On, 40.f);
		const std::pair<float, float> Fast = Corner(Tune, On, 80.f);
		std::printf("   30 km/h: %.1f m and a quarter turn in %.2f s, 40 km/h: %.1f m and %.2f s, 80 km/h: %.1f m and %.2f s\n", Slow.first, Slow.second, Middle.first, Middle.second, Fast.first, Fast.second);
		Check(Slow.first < 5.f && Slow.second < 1.15f, "Turns sharply when slow");
		Check(Middle.first < 8.5f && Middle.second < 1.35f, "And at 40");
		Check(Fast.first > 14.f, "But not when fast");
	}

	void Upgrades(const Tuning& Tune)
	{
		// The classes go from a hire kart to a racing one, and never past 2 out of 10.
		const League Basic = League::Read(Tune, 0);
		const League Racing_ = League::Read(Tune, 2);
		Check(Basic.Low == 2 && Racing_.High == 20 && League::Read(Tune, 1).Low == Basic.High, "The classes follow on from each other");
		const auto Top = [&](int Tenths) { return Spec(Tune, Parts::All(Tenths)).Top() * 3.6f; };
		Check(Top(2) > 79.f && Top(2) < 81.f && Top(8) < 99.f && Top(20) > 134.f && Top(20) < 141.f, "As fast as real ones: " + Say(Top(2)) + ", " + Say(Top(8)) + " and " + Say(Top(20)));
		Check(std::fabs(Parts::All(14).Overall() - 1.4f) < 0.001f, "All of it together is on the same scale");
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			std::printf("   %-12s", Area);
			for (int Which = 0; Which < League::Many; ++Which)
			{
				const League In = League::Read(Tune, Which);
				const float Plain = LapTime(Tune, On, Parts::All(In.Low));
				std::printf(" %.2f", Plain);
				for (int I = 0; I < Parts::Many; ++I)
				{
					Parts P = Parts::All(In.Low);
					P[I] = In.High;
					const float Now = LapTime(Tune, On, P);
					Check(Now < Plain - 0.04f, std::string(Area) + ": better " + Shop::NameOf(I) + " is quicker in class " + std::to_string(Which + 1) + ", " + Say(Plain) + " to " + Say(Now));
					std::printf(" %+.2f", Now - Plain);
				}
				Check(LapTime(Tune, On, Parts::All(In.High)) < Plain - 2.0f, "All of it together makes a different kart");
			}
			std::printf("\n");
			Check(LapTime(Tune, On, Parts(), 25.f) > LapTime(Tune, On, Parts()) + 0.25f, "Weight costs time");
		}
	}

	/** Holds the wheel over from this speed, on tarmac that goes on for ever and leans by this much, and says how far out the back gets and how far it slides outwards. */
	struct Slid
	{
		float Most = 0.f; // degrees
		float After = 0.f;
		float Radius = 0.f;
		float Wear = 0.f;
	};
	Slid Slide(const Tuning& Tune, const Track& On, float Held, float Brakes, const V2& Lean, bool bWithLoose = true)
	{
		Slid Out;
		Car C{Spec(Tune, Parts::All(8))};
		C.Place(On, {40.f, 0.f});
		const V2 Home = C.Where;
		C.Going = Facing(C.Yaw) * 15.f;
		for (Wheel& W : C.Wheels)
		{
			W.Spin = 15.f / C.Made.WheelRadius;
		}
		const float From = C.Yaw;
		for (int I = 0; I < 600 * 4; ++I)
		{
			const float T = static_cast<float>(I) * Race::Tick;
			Controls Hands;
			Hands.Gas = Brakes > 0.f && T < 0.3f ? 0.f : 1.f;
			Hands.Brake = T < 0.3f ? Brakes : 0.f;
			Hands.Steer = T < Held ? 1.f : 0.f;
			Hands.bTidy = !bWithLoose;
			C.Slope = Lean;
			C.Step(Race::Tick, Hands, On);
			// Kept where it was, so that it is always on the same bit of tarmac
			C.Where = Home;
			C.At = On.Find(Home, C.At.S);
			const float Angle = std::fabs(std::atan2(C.Going.Dot(Facing(C.Yaw).Right()), C.Forward())) * 180.f / Pi;
			Out.Most = std::max(Out.Most, Angle);
			Out.After = T > Held + 1.2f ? std::max(Out.After, Angle) : 0.f;
			if (std::fabs(Wrap(C.Yaw - From)) > 1.f && Out.Radius == 0.f)
			{
				Out.Radius = C.Speed() / std::max(0.05f, std::fabs(C.YawRate));
			}
		}
		Out.Wear = C.Worn();
		return Out;
	}

	void Drifting(const Tuning& Tune)
	{
		const Track On(Tune, "SaltHarbour");
		const Slid Quick = Slide(Tune, On, 0.4f, 0.f, {});
		const Slid Long = Slide(Tune, On, 2.2f, 0.f, {});
		const Slid Braked = Slide(Tune, On, 1.1f, 0.6f, {});
		const Slid NotBraked = Slide(Tune, On, 1.1f, 0.f, {});
		std::printf("   a flick slides %.0f degrees, holding it over %.0f, 1.1 s of it %.0f, or %.0f with a touch of brake first\n", Quick.Most, Long.Most, NotBraked.Most, Braked.Most);
		Check(Quick.Most < 6.f, "A quick turn does not slide");
		Check(Long.Most > 14.f && Long.Most < 32.f, "Holding too much lock does, and does not spin");
		Check(Long.After < 3.f && Braked.After < 3.f, "Letting go gathers it up");
		Check(Braked.Most > NotBraked.Most + 4.f, "Braking into it brings it on");
		Check(Long.Wear > Slide(Tune, On, 2.2f, 0.f, {}, false).Wear * 1.15f, "Sliding wears tyres");

		// Hills: up is slower than down, and a corner that leans out goes wider.
		const auto Climb = [&](float Steep) {
			Car C{Spec(Tune, Parts())};
			C.Place(On, {40.f, 0.f});
			const V2 Home = C.Where;
			const V2 Way = Facing(C.Yaw);
			for (int I = 0; I < 600 * 12; ++I)
			{
				C.Step(Race::Tick, {1.f, 0.f, 0.f}, On);
				C.Going -= (Way * Steep) * (Gravity * Race::Tick);
				C.Where = Home;
				C.At = On.Find(Home, C.At.S);
			}
			return C.Forward() * 3.6f;
		};
		std::printf("   after 12 s: %.0f km/h on the level, %.0f up a hill of 1 in 10 and %.0f down it\n", Climb(0.f), Climb(0.1f), Climb(-0.1f));
		Check(Climb(0.1f) < Climb(0.f) - 8.f && Climb(-0.1f) > Climb(0.f) + 1.f, "Slower up and quicker down");
	}

	/** Drives into the wall at this many metres a second, straight at it, and comes back with how far it went in and how broken the kart is. */
	std::pair<float, float> Crash(const Tuning& Tune, const char* Area, WallKind Want, float Speed)
	{
		const Track On(Tune, Area);
		Race R(Tune, Area, On);
		R.Line("Pro", 3, 1);
		R.Now = Stage::Racing;
		for (float S = 60.f; S < On.Lap() - 60.f; S += 1.f)
		{
			for (const float Side : {-1.f, 1.f})
			{
				if (R.Walls.KindAt(S, Side) != Want || R.Walls.KindAt(S + 2.f, Side) != Want || R.Walls.KindAt(S - 2.f, Side) != Want)
				{
					continue;
				}
				Car& C = R.Cars[0].Machine;
				C.Place(On, {S, Side * (On.Wall(S, Side) - 2.2f)});
				C.Yaw = Wrap(C.Yaw + Side * Pi * 0.5f);
				C.Going = Facing(C.Yaw) * Speed;
				R.Walls.Changed.clear();
				for (int I = 0; I < 200; ++I)
				{
					R.Advance(Race::Tick, {});
				}
				return {R.Walls.Wall(S, Side) - On.Wall(S, Side), C.HurtAt(Zone::Front)};
			}
		}
		Check(false, "There is a wall like that somewhere");
		return {0.f, 0.f};
	}

	void Damage(const Tuning& Tune)
	{
		const struct { WallKind Kind; const char* Area; const char* Name; } Kinds[] = {{WallKind::Steel, "AlderPark", "steel"}, {WallKind::Tyres, "AlderPark", "tyres"}, {WallKind::Concrete, "SaltHarbour", "concrete"}};
		for (const auto& One : Kinds)
		{
			std::printf("   into %-8s", One.Name);
			float Before = 0.f;
			float HurtBefore = 0.f;
			for (const float Speed : {2.f, 6.f, 12.f, 20.f})
			{
				const auto [Gave, Hurt] = Crash(Tune, One.Area, One.Kind, Speed);
				std::printf("  %2.0f km/h: %.2f m and %2.0f%%", Speed * 3.6f, Gave, Hurt * 100.f);
				if (Speed < 3.f)
				{
					Check(Gave == 0.f && Hurt == 0.f, "A nudge does nothing");
				}
				else
				{
					Check(Gave > Before && Hurt >= HurtBefore, std::string(One.Name) + ": faster is worse");
				}
				Before = Gave;
				HurtBefore = Hurt;
			}
			std::printf("\n");
			Check(HurtBefore > 0.2f && HurtBefore <= 1.f, "Flat out into a wall hurts");
		}
		Check(Crash(Tune, "AlderPark", WallKind::Tyres, 12.f).first > Crash(Tune, "SaltHarbour", WallKind::Concrete, 12.f).first * 3.f, "Tyres give more than concrete");
		Check(Crash(Tune, "AlderPark", WallKind::Tyres, 12.f).second < Crash(Tune, "SaltHarbour", WallKind::Concrete, 12.f).second, "And are kinder to the kart");

		// Broken karts and worn tyres are slower.
		const Track On(Tune, "AlderPark");
		const auto Lap = [&](float Hurt, float Wear) {
			const Spec Made(Tune, Parts());
			Car C(Made);
			C.Damage = {Hurt, Hurt, Hurt, Hurt * 0.4f};
			for (Wheel& W : C.Wheels)
			{
				W.Wear = Wear;
			}
			return Plan(On, Made, 2.f, 0.97f * C.GripLeft(Wear) * (1.f - Made.HurtFront * Hurt)).LapTime();
		};
		Check(Lap(0.7f, 0.f) > Lap(0.f, 0.f) + 1.f && Lap(0.f, 0.95f) > Lap(0.f, 0.f) + 1.f, "Damage and wear cost time");
	}

	void Pitting(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			Race R(Tune, Area, On);
			R.bWatching = true;
			R.Line("Pro", 16, 5);
			for (Entrant& E : R.Cars)
			{
				// Everybody needs a stop, but not all at once.
				E.Machine.Wheels[0].Wear = 0.25f + 0.08f * static_cast<float>(E.Brain.Box);
			}
			R.Begin();
			int Stops = 0;
			int Walls = 0;
			float Fastest = 0.f;
			bool bAll = false;
			while (!bAll && R.Clock < 900.f)
			{
				R.Events.clear();
				R.Advance(1.f / 60.f, {});
				bAll = true;
				for (const Entrant& E : R.Cars)
				{
					bAll = bAll && E.HasFinished();
					const float Along = On.FromLine(E.Machine.At.S);
					if (On.InPits(E.Machine.At) && Along > On.Pits().WallFrom && Along < On.Pits().WallTo)
					{
						Fastest = std::max(Fastest, E.Machine.Speed());
					}
				}
				for (const Event& One : R.Events)
				{
					Stops += One.What == Happening::PitDone ? 1 : 0;
					Walls += One.What == Happening::Wall && On.InPits(R.Cars[One.Who].Machine.At) ? 1 : 0;
					if (One.What == Happening::PitDone)
					{
						Check(R.Cars[One.Who].Machine.Worn() < 0.01f && R.Cars[One.Who].Machine.Broken() == 0.f, "Leaves the pits as new");
					}
				}
			}
			std::printf("   %-12s %d stops in 16 laps, %d bumps in the pits, at most %.0f km/h in there\n", Area, Stops, Walls, Fastest * 3.6f);
			Check(bAll, "Everybody finishes");
			Check(Stops >= 6, "Nearly everybody stops: " + std::to_string(Stops));
			Check(Walls <= Stops / 2, "Tidily");
			Check(Fastest < On.Pits().Limit * 1.12f, "Within the limit");
			for (int I = 0; I < PitLane::Many; ++I)
			{
				const Spot At = On.PitBox(I);
				const V2 P = On.At(At.S, At.D);
				Check(On.InPits(At) && std::fabs(P.X) < Framing::Wide * 0.5f && std::fabs(At.D) + 1.2f < On.Wall(At.S, At.D), "The boxes are in the pits");
			}
		}
	}

	void Tracks(const Tuning& Tune)
	{
		const Framing View(16.f / 9.f, Tune.Number("Camera", "View", "Lens"), Tune.Number("Camera", "View", "Tilt"));
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			float Tightest = 0.f;
			for (float S = 0.f; S < On.Lap(); S += 0.5f)
			{
				Tightest = std::max(Tightest, std::fabs(On.Bend(S)));
				for (const float Side : {-1.f, 1.f})
				{
					const float Wall = On.Wall(S, Side);
					Check(Wall > On.Half() + 0.4f, std::string(Area) + ": the wall is off the track at " + Say(S));
					const V2 P = On.At(S, Side * Wall);
					Check(std::fabs(P.X) < Framing::Wide * 0.5f && std::fabs(P.Y) < Framing::High * 0.5f, std::string(Area) + ": the wall is on the screen at " + Say(S));
					Check(!Framing::InDisplay(View.Look({P.X, P.Y, 0.6f})), std::string(Area) + ": nothing is behind the display at " + Say(S));
					// No part of the track goes through another
					for (float T = S + 40.f; T < std::min(On.Lap(), S + On.Lap() - 40.f); T += 2.f)
					{
						const float Apart = (On.Middle(T) - P).Length();
						// One over the other is a bridge, as long as there is room to drive under it.
						const bool bOver = On.DeckAt(S) || On.DeckAt(T);
						if (Apart < On.Half() + 0.3f && !bOver)
						{
							Check(false, std::string(Area) + ": two parts too close at " + Say(S) + " and " + Say(T));
							break;
						}
					}
				}
				const Spot Back = On.Find(On.At(S, 2.f), On.DeckAt(S) || On.IsUnder(On.At(S, 2.f), S) ? S : -1.f);
				Check(std::fabs(Back.D - 2.f) < 0.15f, std::string(Area) + ": finds its way back at " + Say(S));
			}
			std::printf("   %-12s %.0f m, tightest corner %.1f m\n", Area, On.Lap(), 1.f / Tightest);
			Check(1.f / Tightest > 7.5f, "No corner is too tight to drive");
		}
	}

	void Bridges(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			std::printf("   %-12s", Area);
			// All of them but the harbour have one.
			Check(On.Decks().size() == (std::string(Area) == "SaltHarbour" ? 0u : 1u), std::string(Area) + " has the bridge it should");
			for (const Deck& One : On.Decks())
			{
				std::printf(" %.0f m long and %.1f m up", One.To - One.From, One.Clear);
				// The two roads really are one over the other, with room between them, and each stays where it is.
				const V2 P = On.Middle(One.Over);
				const float Above = On.High(P, One.Over);
				const float Below = On.High(On.Middle(One.Below), One.Below);
				Check(Above - Below > 3.6f && Above - Below < 7.f, std::string(Area) + ": room to go under, " + Say(Above - Below));
				Check(On.IsUnder(On.Middle(One.Below), One.Below) && !On.IsUnder(P, One.Over), "And it knows which is which");
				for (float S = One.From - 6.f; S < One.To + 6.f; S += 0.25f)
				{
					const float Step = On.High(On.Middle(S + 0.25f), S + 0.25f) - On.High(On.Middle(S), S);
					Check(std::fabs(Step) < 0.09f, std::string(Area) + ": no step where it starts, " + Say(Step) + " at " + Say(S - One.Over));
				}
				for (float S = One.Below - 9.f; S < One.Below + 9.f; S += 0.5f)
				{
					Check(On.High(On.Middle(S), S) < Above - 3.0f, std::string(Area) + ": the road below stays down");
				}
				Check(BuildBridges(On, {1.f, 0.f, 0.f}).size() > 200, "And there is something to see");
			}
			// Over the road and under it by turns, all the way round
			Car C{Spec(Tune, Parts::All(8))};
			Driver D(On, C.Made, 0.9f, 0.f, 1);
			C.Place(On, On.Grid(0));
			Controls Hands;
			float Worst = 0.f;
			float Was = C.Level;
			for (int I = 0; I < 600 * 70; ++I)
			{
				if (I % 10 == 0)
				{
					Hands = D.Drive(C, On, {}, 10.f * Race::Tick);
				}
				C.Step(Race::Tick, Hands, On);
				Worst = std::max(Worst, std::fabs(C.Level - Was));
				Was = C.Level;
			}
			std::printf(", and driving round never moves up or down more than %.0f mm at once\n", Worst * 1000.f);
			Check(Worst < 0.12f, "Nobody drops off it");
		}
	}

	void Surroundings(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			const Scenery Around(Tune, Area, On);
			int Many = 0;
			int Plants = 0;
			for (const Batch& B : Around.Batches)
			{
				Many += static_cast<int>(B.Copies.size());
				Plants += B.bPlant ? static_cast<int>(B.Copies.size()) : 0;
				const bool bAfloat = B.Model == "Yacht" || B.Model == "Dinghy" || B.Model == "Pontoon";
				if (B.Model.rfind("Wall_", 0) == 0 || B.Model == "Gantry")
				{
					continue;
				}
				const V3 Size = Scenery::SizeOf(B.Model);
				for (const Copy& C : B.Copies)
				{
					for (const float X : {-1.f, -0.5f, 0.f, 0.5f, 1.f})
					{
						for (const float Y : {-1.f, 0.f, 1.f})
						{
							const V2 P = V2{C.At.X, C.At.Y} + Facing(C.Yaw) * (X * Size.X * C.Size * 0.95f) + Facing(C.Yaw).Right() * (Y * Size.Y * C.Size * 0.95f);
							const std::string Name = std::string(Area) + ": " + B.Model + " at " + Say(C.At.X) + ", " + Say(C.At.Y);
							Check(Around.IsFree(On, P, 0.f, B.bPlant ? 0.f : Size.Z * C.Size), Name + " covers the track");
							if (!B.bPlant && B.Model != "Crane")
							{
								Check(Around.IsWater(P) == bAfloat, Name + (bAfloat ? " is aground" : " is in the water"));
							}
						}
					}
				}
			}
			for (float S = 0.f; S < On.Lap(); S += 1.f)
			{
				for (const float Side : {-1.f, 1.f})
				{
					Check(!Around.IsWater(On.At(S, Side * (On.Wall(S, Side) + 0.3f))), std::string(Area) + ": water on the track at " + Say(S));
				}
			}
			// Nothing the ground does may hide the road from the close view.
			const V2 Behind = Chase::Hides(Tune);
			int Hidden = 0;
			float Highest = 0.f;
			float Steepest = 0.f;
			for (float S = 0.f; S < On.Lap(); S += 1.f)
			{
				Steepest = std::max(Steepest, std::fabs(On.Climb(S)));
				for (const float D : {-0.8f, 0.f, 0.8f})
				{
					const V2 P = On.At(S, D * On.Half());
					const float High = On.Hills().Height(P) + 0.4f;
					Highest = std::max(Highest, High);
					for (float Up = 0.5f; Up < 25.f; Up += 0.5f)
					{
						if (On.Hills().Height(P - Behind * Up) > High + Up)
						{
							++Hidden;
							break;
						}
					}
				}
			}
			Check(Hidden < 5, std::string(Area) + ": the hills hide the road in " + std::to_string(Hidden) + " places");
			Check(Steepest < 0.24f, std::string(Area) + ": too steep to drive up: " + Say(Steepest));
			std::printf("   %-12s climbs to %.0f m, and at most %.0f%%\n", Area, Highest, Steepest * 100.f);
			std::printf("   %-12s %d things, %d of them plants\n", Area, Many, Plants);
		}
	}

	void Screens(const Tuning& Tune)
	{
		for (const float Shape : {16.f / 9.f, 16.f / 10.f, 21.f / 9.f, 32.f / 9.f, 4.f / 3.f})
		{
			const Framing View(Shape, Tune.Number("Camera", "View", "Lens"), Tune.Number("Camera", "View", "Tilt"));
			for (const char* Area : Both)
			{
				const Track On(Tune, Area);
				for (float S = 0.f; S < On.Lap(); S += 2.f)
				{
					for (const float Side : {-1.f, 1.f})
					{
						const V2 P = On.At(S, Side * On.Wall(S, Side));
						const V2 Seen = View.Look({P.X, P.Y, 0.f});
						Check(Seen.X > 0.f && Seen.X < 1.f && Seen.Y > 0.f && Seen.Y < 1.f, std::string(Area) + " fits a screen of " + Say(Shape));
					}
				}
			}
			std::printf("   a %.2f screen is seen from %.0f m up\n", Shape, View.Eye.Z);
		}
	}

	/** Somebody with a keyboard: everything is all or nothing, and they are a fifth of a second late. */
	/** The close view has your kart and enough of the road ahead in it, all the way through a race. */
	void Following(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			Race R(Tune, Area, On);
			R.bWatching = true;
			R.Line("Ace", 3, 4);
			Chase Close(Tune);
			Close.Jump(R.Cars[0].Machine, On);
			R.Begin();
			const Car& Mine = R.Cars[0].Machine;
			float Furthest = 0.f;
			float Least = 100.f;
			for (int I = 0; I < 60 * 80; ++I)
			{
				R.Events.clear();
				R.Advance(1.f / 60.f, {});
				Close.Follow(1.f / 60.f, Mine, On);
				const Shot S = Close.Look(16.f / 9.f);
				// Where something is on the screen, from -1 to 1 each way
				const V3 To{S.At.X - S.Eye.X, S.At.Y - S.Eye.Y, S.At.Z - S.Eye.Z};
				const float Far = std::sqrt(To.X * To.X + To.Y * To.Y + To.Z * To.Z);
				const V2 Flat = V2{To.X, To.Y}.Unit();
				const float Down = -To.Z / Far;
				const float Along = std::sqrt(1.f - Down * Down);
				const float Zoom = 1.f / std::tan(S.FieldOfView * Pi / 360.f);
				const auto See = [&](const V2& P) {
					const V2 D = P - V2{S.Eye.X, S.Eye.Y};
					const float Deep = D.Dot(Flat) * Along + S.Eye.Z * Down;
					return V2{D.Dot(Flat.Right()) * Zoom / Deep, (D.Dot(Flat) * Down - S.Eye.Z * Along) * Zoom * 16.f / 9.f / Deep};
				};
				const V2 Kart = See(Mine.Where);
				Furthest = std::max({Furthest, std::fabs(Kart.X), std::fabs(Kart.Y)});
				if (Mine.Speed() > 8.f)
				{
					float Road = 0.f;
					for (; Road < 200.f; Road += 2.f)
					{
						const V2 There = See(On.Middle(Mine.At.S + Road));
						if (std::fabs(There.X) > 1.f || std::fabs(There.Y) > 1.f)
						{
							break;
						}
					}
					Least = std::min(Least, Road / Mine.Speed());
				}
			}
			std::printf("   %-12s your kart is at most %.0f%% of the way to an edge, and there are at least %.1f s of road ahead\n", Area, Furthest * 100.f, Least);
			Check(Furthest < 0.55f, "Your kart stays near the middle, clear of the display");
			Check(Least > 2.f, "The road ahead can be seen in time");
		}
	}

	void Keys(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			const Spec Made(Tune, Parts());
			Car C(Made);
			Driver D(On, Made, 0.80f, 0.f, 3);
			C.Place(On, On.Grid(0));
			std::vector<Controls> Late;
			Controls Hands;
			float Off = 0.f;
			float Gone = 0.f;
			float Spun = 0.f;
			for (int I = 0; I < 600 * 90; ++I)
			{
				if (I % 10 == 0)
				{
					const Controls Ideal = D.Drive(C, On, {}, 10.f * Race::Tick);
					Controls Pressed;
					Pressed.Steer = std::fabs(Ideal.Steer) > 0.22f ? Sign(Ideal.Steer) : 0.f;
					Pressed.Brake = Ideal.Brake > 0.12f ? 1.f : 0.f;
					Pressed.Gas = Pressed.Brake > 0.f || Ideal.Gas < 0.25f ? 0.f : 1.f;
					Late.push_back(Pressed);
					const Controls& Now = Late[Late.size() > 6 ? Late.size() - 7 : 0];
					Hands.Steer = Towards(Hands.Steer, Now.Steer, (Now.Steer == 0.f ? 8.f : 5.f) / 60.f);
					Hands.Gas = Now.Gas;
					Hands.Brake = Now.Brake;
				}
				C.Step(Race::Tick, Hands, On);
				Off += std::fabs(C.At.D) > On.Half() + Track::KerbWide ? Race::Tick : 0.f;
				Gone += C.Speed() * Race::Tick;
				Spun = std::max(Spun, std::fabs(Wrap(std::atan2(On.Way(C.At.S).Y, On.Way(C.At.S).X) - C.Yaw)));
			}
			std::printf("   %-12s %.1f laps in 90 s, off the track for %.1f s, never more than %.0f degrees sideways\n", Area, Gone / On.Lap(), Off, Spun * 57.3f);
			Check(Gone > On.Lap() * 1.3f, "Gets round");
			Check(Off < 6.f, "Mostly stays on");
			Check(Spun < 1.6f, "Does not spin");
		}
	}

	void Racing(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			float Before = 1000.f;
			for (const char* Level : {"Rookie", "Pro", "Ace"})
			{
				Race R(Tune, Area, On);
				R.bWatching = true;
				R.Line(Level, 5, 7);
				R.Begin();
				std::map<Happening, int> Counts;
				int Moves = 0;
				bool bAll = false;
				std::vector<int> Was = R.Order;
				while (!bAll && R.Clock < 400.f)
				{
					R.Advance(1.f / 60.f, {});
					bAll = true;
					for (const Entrant& E : R.Cars)
					{
						bAll = bAll && E.HasFinished();
						const float Over = std::fabs(E.Machine.At.D) - R.Walls.Wall(E.Machine.At.S, E.Machine.At.D);
						Check(Over < 0.f && std::isfinite(E.Machine.Where.X), std::string(Area) + ": nobody goes through a wall");
					}
					for (const Event& One : R.Events)
					{
						++Counts[One.What];
					}
					R.Events.clear();
					Moves += R.Order != Was ? 1 : 0;
					Was = R.Order;
				}
				Check(bAll, std::string(Area) + " " + Level + ": everybody finishes");
				Check(Counts[Happening::Lap] == 5 * static_cast<int>(R.Cars.size()), "Every lap is counted once");
				Check(Counts[Happening::Light] == 5 && Counts[Happening::Go] == 1, "Five lights, and go");
				Check(Counts[Happening::PutBack] <= 2, "Hardly anybody gets stuck");
				Check(R.Quickest < Before - 0.3f, std::string(Level) + " is quicker than the one before: " + Say(R.Quickest));
				Before = R.Quickest;
				for (size_t I = 1; I < R.Order.size(); ++I)
				{
					Check(R.Cars[R.Order[I]].FinishTime >= R.Cars[R.Order[I - 1]].FinishTime, "In the order they finished");
				}
				std::printf("   %-12s %-6s best lap %.2f, won in %.1f s, last %.1f s later, %d changes of place, %d knocks\n", Area, Level, R.Quickest, R.Cars[R.Order[0]].FinishTime,
					R.Cars[R.Order.back()].FinishTime - R.Cars[R.Order[0]].FinishTime, Moves, Counts[Happening::Hit] + Counts[Happening::Wall]);
			}
		}
	}

	void Dirt(const Tuning& Tune)
	{
		const Track On(Tune, "AlderPark");
		Race R(Tune, "AlderPark", On);
		R.bWatching = true;
		R.Line("Pro", 3, 3);
		R.Begin();
		Effects Fx;
		size_t Most = 0;
		int Marks = 0;
		while (R.Clock < 60.f)
		{
			R.Events.clear();
			R.Advance(1.f / 60.f, {});
			Fx.Update(1.f / 60.f, R);
			Most = std::max(Most, Fx.Bits.size());
			Marks += static_cast<int>(Fx.Changed.size());
			for (const int I : Fx.Changed)
			{
				Check(I >= 0 && I < Effects::MostMarks && Fx.Marks[I].Long < 3.5f, "Marks are short and where they should be");
			}
		}
		std::printf("   %d tyre marks in a minute, and never more than %zu bits in the air\n", Marks, Most);
		Check(Marks > 100, "Racing leaves marks");
		Check(Most < Effects::MostBits, "There is room for all the smoke");
		// Into the gravel on purpose
		Car& C = R.Cars[0].Machine;
		for (float S = 0.f; S < On.Lap(); S += 1.f)
		{
			if (On.IsGravel(S, 1.f))
			{
				C.Place(On, {S, On.Half() + 1.8f});
				break;
			}
		}
		C.Going = Facing(C.Yaw) * 14.f;
		R.Events.clear();
		const size_t Before = Fx.Bits.size();
		R.Advance(0.05f, {});
		Fx.Update(0.05f, R);
		Check(Fx.Bits.size() > Before, "Gravel flies");
		Fx.Clear();
		Check(Fx.Bits.empty() && Fx.Marks[0].Dark == 0.f, "And it can all be swept up");
	}

	void Sounds(const Tuning& Tune)
	{
		Engines Out;
		Out.SetRate(48000);
		Out.SetVolumes(Tune, 1.f);
		std::vector<float> Heard(48000 * 2);
		const auto Loudness = [&]() {
			Out.Render(Heard.data(), 48000);
			double Sum = 0.0;
			for (const float V : Heard)
			{
				Check(std::isfinite(V) && std::fabs(V) <= 1.f, "Sound stays within bounds");
				Sum += V * V;
			}
			return static_cast<float>(std::sqrt(Sum / static_cast<double>(Heard.size())));
		};
		Check(Loudness() < 0.001f, "Silent when nothing is going on");
		for (int I = 0; I < Engines::Most; ++I)
		{
			Out.SetEngine(I, 0.8f, 1.f, I == 0 ? 0.9f : 0.3f, 0.f);
		}
		Out.SetTyres(0.7f, 0.3f, 0.6f);
		for (int I = 0; I < static_cast<int>(Noise::Kinds); ++I)
		{
			Out.Play(static_cast<Noise>(I));
		}
		const float Racing = Loudness();
		std::printf("   a full race is %.2f loud, out of 1\n", Racing);
		Check(Racing > 0.08f && Racing < 0.6f, "Loud enough, and not too loud");
		Out.Pause(true);
		Loudness();
		Check(Loudness() < 0.001f, "Quiet when paused");
	}
	/** Runs whole careers with the computer driving your kart, and says how they went. */
	void Careers(const Tuning& Tune)
	{
		std::map<std::string, std::unique_ptr<Track>> Roads;
		std::map<std::string, std::unique_ptr<Race>> Places;
		for (const char* Area : Both)
		{
			Roads[Area] = std::make_unique<Track>(Tune, Area);
			Places[Area] = std::make_unique<Race>(Tune, Area, *Roads[Area]);
		}
		Race& Alder = *Places["AlderPark"];
		Career Mine(Tune);
		Check(!Mine.bStarted && !Mine.Read("rubbish") && !Mine.Read("FullCircuitCareer=1\nSeason=2\n"), "Nothing to go on with at first");
		Mine.Start(5);
		Check(Mine.bStarted && Mine.Story.size() == 3 && Mine.Age() == 16 && Mine.People.size() == 23, "Starts with a short story, at sixteen");
		Check(Mine.Field().size() == 7 && Mine.Where() == "AlderPark" && Mine.Rounds() == 8 && Mine.Fitted.Overall() < 0.21f, "At Alder Park, with seven others, in the slowest kart");
		for (int I = 0; I < Parts::Many; ++I)
		{
			for (int Tenths = 4; Tenths <= 20; ++Tenths)
			{
				Check(Mine.Prices().Price(I, Tenths) > Mine.Prices().Price(I, Tenths - 1), "Each step costs more than the last");
			}
			Check(!Mine.Prices().Maker(I, 0).empty() && Mine.Prices().Change(Mine.Fitted, I).size() > 4, "And has a maker and does something");
		}
		Career Rich(Tune);
		Rich.Start();
		Rich.Money = 1000000;
		for (int I = 0; I < Parts::Many * 10; ++I)
		{
			Rich.Buy(I % Parts::Many);
		}
		Check(Rich.Fitted.Overall() > 0.79f && Rich.Fitted.Overall() < 0.81f && Rich.PartPrice(0) == 0, "No further than the class allows");

		// ---- Damage lasts, and is paid for
		{
			Career Bent(Tune);
			Bent.Start();
			Alder.Line("Rookie", 1, 3, Bent.Grid(0));
			Alder.Cars[0].Machine.Damage = {0.4f, 0.f, 0.9f, 0.f};
			Alder.Cars[0].Machine.Wheels[1].Wear = 0.5f;
			Bent.Finish(Alder, true);
			Check(Bent.Damage[0] == 0.4f && Bent.Damage[2] == 0.60f && Bent.Wear[1] == 0.5f, "What is bent stays bent, and Dad helps with the worst");
			Check(Bent.Last.Place == 8 && Bent.Last.Total == 40 && Bent.Points == 0, "Giving up is last");
			Alder.Line("Rookie", 1, 3, Bent.Grid(0));
			Check(Alder.Cars[0].Machine.Damage[0] == 0.4f && Alder.Cars[0].Machine.Wheels[1].Wear == 0.5f && Alder.Cars[1].Machine.Broken() == 0.f, "And is there for the next race");
			Check(Alder.Order.front() == 0, "Last starts first");
			const int Full = Bent.MendPrice();
			Bent.Money = Full / 2;
			Check(Full > 1 && Bent.Mend() && Bent.Damage[0] > 0.12f && Bent.Damage[0] < 0.28f && Bent.Money == 0, "Half the money mends half of it");
			Bent.Money = 1000;
			Bent.Mend();
			Bent.ChangeTyres();
			Check(Career::Worst(Bent.Damage) == 0.f && Career::Worst(Bent.Wear) == 0.f && Bent.Money < 1000 && Bent.MendPrice() == 0, "And all of it mends all of it");
		}

		// ---- What people think, and saving
		{
			Career Rude(Tune);
			Rude.Start();
			Alder.Line("Rookie", 1, 3, Rude.Grid(0));
			const float Room = Rude.Grid(0).Room[3];
			Alder.Cars[3].Harmed = 0.7f;
			Rude.Story.clear();
			Rude.Finish(Alder, true);
			Check(Rude.People[2].Opinion < -35.f && Rude.People[2].Between == Rivalry::Feud && !Rude.Story.empty(), "Marchetti takes it badly: " + Say(Rude.People[2].Opinion));
			Check(Rude.People[0].Opinion >= 0.f && Rude.Last.Changes[0].Who == 2, "Nobody else minds");
			Check(Rude.Grid(0).Room[3] < Room - 0.15f, "And races you closer: " + Say(Rude.Grid(0).Room[3]));
			Check(!Rude.ShakeHands(2), "Will not shake hands yet");
			const std::string Kept = Rude.Write();
			Career Back(Tune);
			Check(Back.Read(Kept) && Back.Write() == Kept && Back.People[2].Between == Rivalry::Feud && Back.Grid(0).Start == Rude.Grid(0).Start, "Saves and comes back the same");
			Rude.CallOut(4);
			Check(Rude.People[4].Between == Rivalry::Sporting && Rude.ShakeHands(4) && Rude.People[4].Between == Rivalry::None, "Rivals can be made and unmade");
		}

		// ---- Whole careers at different speeds, on whichever class they get to
		for (const float Pace : {0.60f, 0.74f, 0.90f})
		{
			Career C(Tune);
			C.Start(9);
			uint32_t Seed = 11;
			std::vector<int> Was;
			float AtFirst = 0.f;
			int Sets = 0;
			int Between = 0;
			std::printf("   driving at %.2f:", Pace);
			for (int I = 0; I < 24; ++I)
			{
				if (C.Round == 0)
				{
					std::printf("\n      year %d, %s, %.2f:", C.Season, C.Class().Name.c_str(), C.Fitted.Overall());
				}
				C.Mend();
				++Between;
				if (Career::Worst(C.Wear) > 0.65f && C.ChangeTyres())
				{
					++Sets;
				}
				for (int K = 0; K < 20; ++K)
				{
					C.Buy(K % Parts::Many);
				}
				Race& R = *Places[C.Where()];
				const LineUp Who = C.Grid(0);
				Check(Who.Start.size() == 8, "Everybody has a place on the grid");
				if (C.Round > 0)
				{
					Check(Who.Start == std::vector<int>(Was.rbegin(), Was.rend()), "The last race backwards");
				}
				R.bWatching = true;
				R.Line("Rookie", C.Laps(), ++Seed * 977u, Who);
				R.Cars[0].Brain = Driver(*Roads[C.Where()], R.Cars[0].Machine.Made, Pace, 0.4f, Seed);
				R.Begin();
				while (!R.HaveAllFinished() && R.Clock < 900.f)
				{
					R.Events.clear();
					R.Advance(1.f / 60.f, {});
				}
				Check(R.HaveAllFinished(), "Everybody gets home at " + C.Where());
				Was = R.Order;
				const int League_ = C.League;
				const int Round_ = C.Round;
				const std::vector<int> Before = C.Table();
				C.Story.clear();
				C.Finish(R);
				float Theirs = 0.f;
				for (const int P : C.Field())
				{
					Theirs += C.People[static_cast<size_t>(P)].Fitted.Overall() / 7.f;
				}
				std::printf(" %d(%+d, tyre %.0f%%)", C.Last.Place, C.Last.Total, R.Cars[0].Machine.Worn() * 100.f);
				if (Round_ == 0)
				{
					AtFirst = Theirs;
				}
				if (Round_ == 6)
				{
					Check(Theirs > AtFirst + 0.02f, "Everybody else gets better karts too: " + Say(AtFirst) + " to " + Say(Theirs));
				}
				if (Round_ == 7)
				{
					std::printf(" others now %.2f, class %d", Theirs, C.League + 1);
					Check(C.League == League_ || C.League == League_ + 1, "One class at a time");
				}
				for (int L = 0; L < League::Many; ++L)
				{
					const int Many = static_cast<int>(std::count_if(C.People.begin(), C.People.end(), [L](const Person& One) { return One.League == L; }));
					Check(Many == (L == C.League ? 7 : 8), "Eight in every class");
				}
			}
			std::printf("\n      %d wins, %d podiums, %d sets of tyres in %d races\n", C.Wins, C.Podiums, Sets, Between);
		}
	}
}

namespace
{
	/** Two karts on the start straight of Alder Park, one of them in front of the other. */
	struct Meeting
	{
		Meeting(const Tuning& Tune, const Track& On, float Gap, float D, float Fast, float Slow) : R(Tune, "AlderPark", On)
		{
			LineUp Two;
			Two.Many = 2;
			R.Line("Pro", 5, 1, Two);
			R.Now = Stage::Racing;
			Put(On, 0, On.Lap() - 30.f, D, Fast);
			Put(On, 1, On.Lap() - 30.f + Gap, 0.f, Slow);
			Way = On.Way(On.Lap() - 30.f);
		}
		void Put(const Track& On, int Who, float S, float D, float V)
		{
			Car& C = R.Cars[static_cast<size_t>(Who)].Machine;
			C.Place(On, {S, D});
			C.Going = Facing(C.Yaw) * V;
			for (Wheel& W : C.Wheels)
			{
				W.Spin = V / C.Made.WheelRadius;
			}
		}
		float Speed(int Who) const { return R.Cars[static_cast<size_t>(Who)].Machine.Going.Dot(Way); }

		Race R;
		V2 Way;
	};

	void Drafting(const Tuning& Tune)
	{
		const Spec Basic(Tune, Parts::All(2));
		const Spec Best(Tune, Parts::All(20));
		const float More = (Basic.TopWith(1.f) - Basic.Top()) * 3.6f;
		std::printf("   a basic kart does %.0f km/h by itself and %.0f in a tow, and the best one %.0f and %.0f\n", Basic.Top() * 3.6f, Basic.TopWith(1.f) * 3.6f, Best.Top() * 3.6f, Best.TopWith(1.f) * 3.6f);
		Check(More > 4.f && More < 6.f && (Best.TopWith(1.f) - Best.Top()) * 3.6f < 6.5f, "A tow is worth about 5 km/h");
		const Track On(Tune, "AlderPark");
		const auto Tow = [&](float Gap, float D) {
			Meeting M(Tune, On, Gap, D, 20.f, 20.f);
			M.R.Advance(0.05f, {1.f, 0.f, 0.f});
			return M.R.Cars[0].Machine.Tow;
		};
		Check(Tow(4.f, 0.f) > 0.8f && Tow(10.f, 0.f) > 0.3f && Tow(25.f, 0.f) < 0.01f && Tow(4.f, 3.5f) < 0.01f && Tow(-6.f, 0.f) < 0.01f, "Only close behind somebody, and in line with them");
	}

	void Collisions(const Tuning& Tune)
	{
		const Track On(Tune, "AlderPark");
		{
			Meeting M(Tune, On, 4.f, 0.f, 21.f, 13.f);
			const float Before = M.Speed(0) + M.Speed(1);
			for (int I = 0; I < 600 && M.Speed(1) < 15.f; ++I)
			{
				M.R.Advance(Race::Tick, {});
			}
			M.R.Advance(0.05f, {});
			std::printf("   21 m/s into the back of 13: %.1f and %.1f after it", M.Speed(0), M.Speed(1));
			Check(M.Speed(1) > 17.5f && M.Speed(0) < 16.5f, "Hit from behind, it is sent on its way");
			Check(M.Speed(0) + M.Speed(1) > Before - 2.5f && M.Speed(0) + M.Speed(1) < Before + 0.5f, "And the speed comes from the one who hit it");
			Check(std::fabs(M.R.Cars[1].Machine.YawRate) < 0.8f, "Flat on, it goes straight");
			M.R.Advance(0.4f, {});
			std::printf(", and %.1f half a second later\n", M.Speed(1));
			Check(M.Speed(1) > 15.5f, "And stays sent");
		}
		{
			// On the corner of the back bumper
			Meeting M(Tune, On, 4.f, -1.7f, 22.f, 13.f);
			float Most = 0.f;
			for (int I = 0; I < 500; ++I)
			{
				M.R.Advance(Race::Tick, {0.3f, 0.f, 0.f});
				Most = std::max(Most, std::fabs(M.R.Cars[1].Machine.YawRate));
			}
			std::printf("   the same on one corner turns it at %.1f a second\n", Most);
			Check(Most > 0.9f, "Hit on one corner, it swings round");
		}
		{
			// Side by side and leaning on each other costs next to nothing.
			Meeting M(Tune, On, 0.f, -2.2f, 18.f, 18.f);
			for (int I = 0; I < 600; ++I)
			{
				M.R.Advance(Race::Tick, {0.8f, 0.f, 0.12f});
			}
			std::printf("   leaning on each other for a second leaves %.1f and %.1f out of 18\n", M.Speed(0), M.Speed(1));
			Check(M.Speed(0) > 15.f && M.Speed(1) > 14.f, "Rubbing is racing");
		}
	}

	/** You hold your place across the track, next to somebody, all the way round. They have to live with it. */
	void Manners(const Tuning& Tune)
	{
		int Theirs = 0;
		int All = 0;
		int Shut = 0;
		float Beside = 0.f;
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			for (const float Lane : {-2.6f, 2.6f})
			{
				Race R(Tune, Area, On);
				LineUp Two;
				Two.Many = 2;
				Two.Start = {1, 0};
				R.Line("Pro", 9, 3, Two);
				R.Now = Stage::Racing;
				Entrant& You = R.Cars[0];
				Entrant& Them = R.Cars[1];
				Them.Brain.Slips = 0.f;
				for (int I = 0; I < 60 * 70; ++I)
				{
					// A lane, and whatever speed keeps you level with their back wheels
					Controls Hands;
					const Car& C = You.Machine;
					const float Look = 4.f + 0.32f * C.Speed();
					const V2 To = On.At(C.At.S + Look < On.Lap() ? C.At.S + Look : C.At.S + Look - On.Lap(), Lane) - C.Where;
					Hands.Steer = Clamp((2.f * std::sin(std::atan2(Facing(C.Yaw).Cross(To), Facing(C.Yaw).Dot(To))) / To.Length()) * 1.75f / C.MostSteer(), -1.f, 1.f);
					Hands.bTidy = true;
					const float Gap = Them.Gone - You.Gone;
					const float Want = Them.Machine.Speed() + (Gap - 1.0f) * 1.5f;
					Hands.Gas = Clamp((Want - C.Speed()) * 1.2f + 0.3f, 0.f, 1.f);
					Hands.Brake = Clamp((C.Speed() - Want) * 0.4f - 0.1f, 0.f, 1.f);
					R.Events.clear();
					// How fast each was going towards the other
					const V2 Right = On.Way(C.At.S).Right() * Sign(Them.Machine.At.D - C.At.D);
					const float Yours = C.Going.Dot(Right);
					const float Their = -Them.Machine.Going.Dot(Right);
					R.Advance(1.f / 60.f, Hands);
					Beside += std::fabs(Gap) < 2.8f ? 1.f / 60.f : 0.f;
					Shut += Them.Brain.Doing() == Driver::Mind::Defends ? 1 : 0;
					for (const Event& E : R.Events)
					{
						if (E.What == Happening::Hit)
						{
							++All;
							Theirs += Their > Yours + 0.4f ? 1 : 0;
						}
					}
				}
			}
		}
		std::printf("   %.0f s side by side: %d touches, %d of them from being turned in on, and the door shut for %.1f s\n", Beside, All, Theirs, static_cast<float>(Shut) / 60.f);
		Check(Beside > 100.f, "Side by side for long enough to tell");
		Check(Theirs <= 6, "They do not turn in on somebody who is there");
		Check(Shut > 0, "But they do shut the door when they can");
	}

	void Flags(const Tuning& Tune)
	{
		for (const char* Area : Both)
		{
			const Track On(Tune, Area);
			const Scenery Around(Tune, Area, On);
			Race R(Tune, Area, On);
			std::printf("   %-12s %d marshals", Area, static_cast<int>(R.Crew.Posts.size()));
			Check(R.Crew.Posts.size() >= 5 && R.Crew.Posts.front().Home.bLine, "Enough of them, and one at the line");
			float Worst = 0.f;
			for (size_t I = 0; I < R.Crew.Posts.size(); ++I)
			{
				const Post& P = R.Crew.Posts[I].Home;
				const Spot At = On.Find(P.At);
				Check(std::fabs(At.D) > On.Wall(At.S, At.D) + 0.6f, std::string(Area) + ": a marshal stands behind the wall");
				Check(!Around.IsWater(P.At), std::string(Area) + ": and keeps his feet dry");
				float Next = R.Crew.Posts[(I + 1) % R.Crew.Posts.size()].Home.S - P.S;
				Next = Next < 0.f ? Next + On.Lap() : Next;
				Worst = std::max(Worst, Next);
			}
			std::printf(", at most %.0f m apart", Worst);
			Check(Worst < 200.f, "No long stretch without one");

			// Somebody's nose falls off in the road, on an empty track
			LineUp One;
			One.Many = 1;
			R.Line("Pro", 3, 1, One);
			R.Now = Stage::Racing;
			R.Clock = 20.f;
			R.Cars[0].Machine.Place(On, {On.Lap() * 0.5f, 0.f});
			const Post& Near = R.Crew.Posts[1].Home;
			Litter L;
			L.Which = 0;
			L.At = On.At(Near.S + 14.f, 1.f);
			L.Place = {Near.S + 14.f, 1.f};
			R.Crew.Drop(L);
			R.Crew.Step(1.f / 60.f, R.Cars, true, 20.f);
			Check(R.Crew.Posts[1].Shows == Flag::Waved, "Waves a yellow for it");
			Check(R.Crew.IsYellow(Near.S + 2.f) && !R.Crew.IsYellow(Near.S + 40.f), "From there until past it");
			float Took = 0.f;
			while (!R.Crew.Lying.empty() && Took < 40.f)
			{
				// Parked out of the way
				R.Crew.Step(1.f / 60.f, {}, true, 20.f);
				Took += 1.f / 60.f;
			}
			std::printf(", and it takes one %.0f s to clear the road\n", Took);
			Check(Took < 30.f, "And runs out for it");
			for (int I = 0; I < 60 * 6; ++I)
			{
				R.Crew.Step(1.f / 60.f, {}, true, 20.f);
			}
			Check(R.Crew.Posts[1].Shows == Flag::None && !R.Crew.IsYellow(Near.S), "And then it is over");
		}
	}
}

namespace
{
	/** The internet, more or less: late, never by the same amount, and it loses things. */
	class Internet
	{
	public:
		struct Message
		{
			float When;
			uint64_t From;
			Bytes What;
		};
		class End : public Wire
		{
		public:
			End(Internet& Net_, uint64_t Id_) : Net(Net_), Id(Id_) {}

			uint64_t Me() const override { return Id; }
			uint64_t Maker() const override { return Net.Ends.front()->Id; }
			std::vector<uint64_t> Others() const override
			{
				std::vector<uint64_t> All;
				for (const auto& One : Net.Ends)
				{
					if (One->Id != Id && One->bHere)
					{
						All.push_back(One->Id);
					}
				}
				return All;
			}
			void Send(uint64_t To, const Bytes& What, bool bSure) override
			{
				Many += static_cast<int>(What.size());
				Longest = bSure ? Longest : std::max(Longest, static_cast<int>(What.size()));
				End* const Them = Net.Find(To);
				if (!Them || bCut || Them->bCut || (!bSure && Net.Dice.Next() < Net.Loses))
				{
					return;
				}
				float When = Net.Clock + Net.Late * Net.Dice.In(0.7f, 1.5f);
				if (bSure)
				{
					float& Until = SureUntil[To];
					When = Until = std::max(When + (Net.Dice.Next() < Net.Loses ? 0.2f : 0.f), Until);
				}
				Them->Coming.push_back({When, Id, What});
			}
			bool Next(uint64_t& From, Bytes& What) override
			{
				const auto First = std::min_element(Coming.begin(), Coming.end(), [](const auto& A, const auto& B) { return A.When < B.When; });
				if (First == Coming.end() || First->When > Net.Clock)
				{
					return false;
				}
				From = First->From;
				What = First->What;
				Coming.erase(First);
				return true;
			}

			Internet& Net;
			const uint64_t Id;
			bool bHere = true;
			bool bCut = false;
			int Many = 0;
			int Longest = 0; // of the ones that have to fit in a packet
			std::vector<Message> Coming;
			std::map<uint64_t, float> SureUntil;
		};

		Internet(uint32_t Seed, float Late_, float Loses_) : Late(Late_), Loses(Loses_), Dice(Seed) {}
		End& Join()
		{
			Ends.push_back(std::make_unique<End>(*this, 1000 + Ends.size() * 7));
			return *Ends.back();
		}
		End* Find(uint64_t Id)
		{
			for (const auto& One : Ends)
			{
				if (One->Id == Id && One->bHere)
				{
					return One.get();
				}
			}
			return nullptr;
		}

		float Clock = 0.f;
		float Late;
		float Loses;
		Random Dice;
		std::vector<std::unique_ptr<End>> Ends;
	};

	/** One of the computers. */
	struct Side
	{
		Side(const Tuning& Tune_, const Track& On_, Internet::End& Line_, const std::string& Name, int Which_)
			: Tune(Tune_), On(On_), Wire_(Line_), Link(Tune_, Line_, Name), R(Tune_, "AlderPark", On_), Which(Which_), Every(1.f / (62.f - 5.f * static_cast<float>(Which_ % 5)))
		{
		}

		void Line()
		{
			Racing = Link.Number;
			bAlone = false;
			if (!Link.AmIRacing())
			{
				return;
			}
			R.Line("Pro", Link.Rules().Laps, Link.Seed(), Link.Grid());
			R.bWatching = bCareful;
			Hands = std::make_unique<Driver>(On, R.Cars[0].Machine.Made, 0.92f - 0.012f * static_cast<float>(Which), 0.2f, 5u + static_cast<uint32_t>(Which));
			Hands->Box = Link.Seat();
			Link.OnGrid();
			Link.SayRacing(true);
			bLined = true;
		}
		void Frame()
		{
			const float Seconds = Every;
			Link.Tick(Seconds);
			if (Racing != Link.Number)
			{
				Line();
			}
			if (!bLined)
			{
				return;
			}
			R.Events.clear();
			Link.Hear(R);
			if ((Link.bGone || !Link.AmIRacing()) && !bAlone)
			{
				bAlone = true;
				R.TakeOver();
			}
			if (Link.IsHost() && Link.AmIRacing() && R.Now == Stage::Grid && Link.IsEverybodyOnGrid())
			{
				R.Begin();
			}
			Doing = Hands->Drive(R.Cars[0].Machine, On, {}, Seconds);
			Still = R.Now == Stage::Racing && R.Cars[0].Machine.Speed() < 1.f && R.Clock > 4.f ? Still + Seconds : 0.f;
			if (Still > 2.5f)
			{
				R.PutBack(0);
				Still = 0.f;
			}
			R.Advance(Seconds, Doing);
			Link.Tell(R, Seconds);
			for (const Event& One : R.Events)
			{
				Knocks += One.What == Happening::Hit ? 1 : 0;
			}
		}
		/** Which kart on this screen is somebody else's. */
		int KartOf(const Side& Who) const
		{
			for (int I = 0; I < static_cast<int>(R.Cars.size()); ++I)
			{
				if (R.Cars[static_cast<size_t>(I)].Name == Who.Link.Mine.Name)
				{
					return I;
				}
			}
			return -1;
		}

		const Tuning& Tune;
		const Track& On;
		Internet::End& Wire_;
		Together Link;
		Race R;
		std::unique_ptr<Driver> Hands;
		Controls Doing;
		const int Which;
		const float Every; // they do not all draw at the same rate
		float Next = 0.f;
		int Racing = 0;
		int Knocks = 0;
		float Still = 0.f;
		bool bLined = false;
		bool bAlone = false;
		bool bShut = false; // the game has been closed
		bool bCareful = false; // looks out for the others, as anybody would
	};

	/** Some computers and what is between them. */
	struct Party
	{
		Party(const Tuning& Tune_, const Track& On_, int Many, float Late, float Loses, bool bCareful_ = false) : Tune(Tune_), On(On_), Net(3, Late, Loses), bCareful(bCareful_)
		{
			for (int I = 0; I < Many; ++I)
			{
				Add();
			}
		}
		Side& Add()
		{
			const int Which = static_cast<int>(Sides.size());
			Sides.push_back(std::make_unique<Side>(Tune, On, Net.Join(), "Player" + std::to_string(Which + 1), Which));
			Sides.back()->Next = Net.Clock;
			Sides.back()->bCareful = bCareful;
			return *Sides.back();
		}
		Side& operator[](int I) { return *Sides[static_cast<size_t>(I)]; }
		void Run(float For)
		{
			const float End = Net.Clock + For;
			while (true)
			{
				Side* First = nullptr;
				for (const auto& One : Sides)
				{
					if (!One->bShut && (!First || One->Next < First->Next))
					{
						First = One.get();
					}
				}
				if (!First || First->Next > End)
				{
					break;
				}
				Net.Clock = First->Next;
				First->Frame();
				First->Next += First->Every;
			}
			Net.Clock = End;
		}
		void Ready()
		{
			for (const auto& One : Sides)
			{
				if (!One->bShut)
				{
					One->Link.SayRacing(false);
					One->Link.SayReady(true);
				}
			}
		}
		template <class What>
		bool All(What Is)
		{
			return std::all_of(Sides.begin(), Sides.end(), [&](const auto& One) { return One->bShut || Is(*One); });
		}
		/** Everybody has the same karts in the same places, with the same times. */
		void Agree(Side& A, Side& B, float Within = 0.01f)
		{
			for (size_t I = 0; I < A.R.Order.size(); ++I)
			{
				const Entrant& One = A.R.Cars[static_cast<size_t>(A.R.Order[I])];
				const Entrant& Two = B.R.Cars[static_cast<size_t>(B.R.Order[I])];
				Check(One.Name == Two.Name, "The same result for everybody");
				Check(std::fabs(One.FinishTime - Two.FinishTime) < Within, "And the same times");
			}
		}

		const Tuning& Tune;
		const Track& On;
		Internet Net;
		const bool bCareful;
		std::vector<std::unique_ptr<Side>> Sides;
	};

	RoomRules Picks(int Class, int Laps, int Rivals)
	{
		RoomRules Want;
		Want.Class = Class;
		Want.Budget = 2;
		Want.Laps = Laps;
		Want.Rivals = Rivals;
		return Want;
	}

	void OnlineTwo(const Tuning& Tune, const Track& On)
	{
		for (const float Late : {0.02f, 0.06f, 0.13f})
		{
			Party All(Tune, On, 2, Late, 0.03f);
			Side& A = All[0];
			Side& B = All[1];
			All.Run(2.f);
			Check(A.Link.bMet && B.Link.bMet && A.Link.IsHost() && !B.Link.IsHost(), "They have met");
			Check(A.Link.Everybody().size() == 2 && B.Link.Everybody()[0].Name == "Player1" && B.Link.Everybody()[1].Name == "Player2" && B.Link.Seat() == 1, "And have the same list");
			const RoomRules Want = Picks(1, 3, 6);
			A.Link.Pick(Want);
			All.Run(1.5f);
			Check(B.Link.Rules() == Want && B.Link.Money() == A.Link.Money() && A.Link.Money() > 0, "What the host picks is what they both get");
			Check(B.Link.Mine.Fitted.Engine == 8, "And they start from the bottom of that class");
			int Bought = 0;
			while (A.Link.Fit(0, 1))
			{
				++Bought;
			}
			while (B.Link.Fit(1, 1) || B.Link.Fit(4, 1))
			{
			}
			Check(Bought > 0 && A.Link.Left() >= 0 && B.Link.Left() >= 0, "They buy what they can and no more");
			Check(A.Link.Fit(0, -1) && A.Link.Fit(0, 1), "And can change their minds");
			B.Link.SayReady(true);
			All.Run(1.f);
			Check(A.Link.Number == 0 && A.Link.Everybody()[1].bReady && A.Link.NotReady() == 1, "Nothing starts until both are ready");
			// The host changes something at the last moment, and that yes was for something else.
			A.Link.Pick(Picks(1, 4, 6));
			A.Link.SayReady(true);
			All.Run(1.f);
			Check(A.Link.Number == 0, "Nor when it is not what they said yes to");
			A.Link.Pick(Want);
			All.Run(1.f);
			A.Link.SayReady(true);
			B.Link.SayReady(true);
			All.Run(2.f);
			Check(A.Link.Number == 1 && B.Link.Number == 1 && A.R.Cars.size() == 8, "And then it does");
			Check(A.R.Cars[1].Machine.Made.Grip == B.R.Cars[0].Machine.Made.Grip && A.R.Cars[0].Machine.Made.Power == B.R.Cars[1].Machine.Made.Power, "With the karts they made");
			// Round they go, comparing where each kart is with where the other one sees it
			float Sum = 0.f;
			float Worst = 0.f;
			int Counted = 0;
			float Apart = -1.f;
			float Jump = 0.f;
			V2 Last = A.R.Cars[1].Machine.Where;
			for (int I = 0; I < 60 * 240 && !(A.R.HaveAllFinished() && B.R.HaveAllFinished()); ++I)
			{
				All.Run(1.f / 60.f);
				if (A.R.Now == Stage::Racing && B.R.Now == Stage::Racing)
				{
					Apart = Apart < 0.f ? std::fabs(A.R.Clock - B.R.Clock) : Apart;
					const float Off = (A.R.Cars[1].Machine.Where - B.R.Cars[0].Machine.Where).Length();
					Sum += Off;
					Worst = std::max(Worst, Off);
					++Counted;
					const V2 Moved = A.R.Cars[1].Machine.Where - Last;
					Jump = std::max(Jump, Moved.Length() - A.R.Cars[1].Machine.Speed() / 60.f);
				}
				Last = A.R.Cars[1].Machine.Where;
			}
			std::printf("   %3.0f ms each way: yours is seen %.2f m out on average and %.2f at worst, jumps %.2f m at most; %d and %d knocks; %.1f KB/s from the host, %d bytes at most\n", Late * 1000.f,
				Sum / static_cast<float>(std::max(1, Counted)), Worst, Jump, A.Knocks, B.Knocks, static_cast<float>(A.Wire_.Many) / All.Net.Clock / 1024.f, A.Wire_.Longest);
			std::printf("      lights %.0f ms apart, lag measured as %.0f ms\n", Apart * 1000.f, B.Link.LagTo(A.Link.Mine.Id) * 1000.f);
			Check(A.R.HaveAllFinished() && B.R.HaveAllFinished(), "Everybody finishes, on both");
			All.Run(1.f);
			Check(Sum / static_cast<float>(std::max(1, Counted)) < 0.8f, "They see each other where they are");
			Check(A.Wire_.Longest < 1150, "Each message fits in one packet");
			All.Agree(A, B);
			// One runs into the back of the other, and it is the other one's computer that has to feel it.
			All.Ready();
			All.Run(12.f);
			Check(A.R.Now == Stage::Racing && B.R.Now == Stage::Racing, "Off they go again");
			for (Side* One : {&A, &B})
			{
				Car& C = One->R.Cars[0].Machine;
				C.Place(On, {One == &A ? On.Lap() - 45.f : On.Lap() - 39.f, 0.f});
				C.Going = Facing(C.Yaw) * (One == &A ? 20.f : 12.f);
				for (Wheel& W : C.Wheels)
				{
					W.Spin = C.Going.Length() / C.Made.WheelRadius;
				}
			}
			const V2 Along = On.Way(On.Lap() - 39.f);
			A.Link.Tell(A.R, 1.f);
			B.Link.Tell(B.R, 1.f);
			float Fastest = 0.f;
			float Slowest = 100.f;
			for (int I = 0; I < 90; ++I)
			{
				All.Run(1.f / 60.f);
				Fastest = std::max(Fastest, B.R.Cars[0].Machine.Going.Dot(Along));
				Slowest = std::min(Slowest, A.R.Cars[0].Machine.Going.Dot(Along));
			}
			std::printf("      20 m/s into the back of 12 across the line: %.1f and %.1f\n", Slowest, Fastest);
			Check(Fastest > 14.8f && Slowest < 17.5f, "A hit is felt on the other computer");
			// And then one of them loses the connection
			A.Wire_.bCut = B.Wire_.bCut = true;
			All.Run(16.f);
			Check(A.Link.bGone && B.Link.bGone, "Both notice");
			for (int I = 0; I < 200 && !(A.R.HaveAllFinished() && B.R.HaveAllFinished()); ++I)
			{
				All.Run(1.f);
			}
			Check(A.R.HaveAllFinished() && B.R.HaveAllFinished(), "And both can finish the race by themselves");
		}
	}

	void OnlineEight(const Tuning& Tune, const Track& On)
	{
		// ---- As many as there can be
		Party All(Tune, On, 8, 0.05f, 0.02f, true);
		All.Run(3.f);
		Check(All.All([](Side& One) { return One.Link.bMet && One.Link.Everybody().size() == 8; }), "All eight have met");
		Check(All.All([&](Side& One) {
			for (int I = 0; I < 8; ++I)
			{
				if (One.Link.Everybody()[static_cast<size_t>(I)].Id != All[0].Link.Everybody()[static_cast<size_t>(I)].Id)
				{
					return false;
				}
			}
			return true;
		}), "And have the same list, in the same order");
		All[0].Link.Pick(Picks(0, 2, 6));
		All.Run(1.f);
		Check(All[3].Link.Rivals() == 0, "Which leaves no room for the computer's karts");
		All[5].Link.Fit(0, 1);
		for (int I = 0; I < 7; ++I)
		{
			All[I].Link.SayReady(true);
		}
		All.Run(1.f);
		Check(All[0].Link.Number == 0 && All[4].Link.NotReady() == 1, "Seven are waiting for the eighth");
		All[0].Link.StartNow();
		All.Run(2.5f);
		Check(All.All([](Side& One) { return One.Link.Number == 1 && One.Link.AmIRacing() && One.R.Cars.size() == 8; }), "The host can start without them");
		Check(All[2].R.Cars[static_cast<size_t>(All[2].KartOf(All[5]))].Machine.Made.Power == All[5].R.Cars[0].Machine.Made.Power, "Everybody knows what is on whose kart");
		Check(All[2].R.Cars[static_cast<size_t>(All[2].KartOf(All[5]))].Body.X == All[7].R.Cars[static_cast<size_t>(All[7].KartOf(All[5]))].Body.X, "And what colour it is");
		std::map<std::string, int> Places;
		for (int I = 0; I < 8; ++I)
		{
			Places[All[4].R.Cars[static_cast<size_t>(All[4].R.Order[static_cast<size_t>(I)])].Name] = I;
		}
		Check(Places.size() == 8 && All.All([&](Side& One) { return Places[One.Link.Mine.Name] == One.R.Cars[0].Place - 1; }), "And where it starts");
		double Sum = 0.0;
		float Worst = 0.f;
		int Counted = 0;
		int Bytes_ = 0;
		const float From = All.Net.Clock;
		const int Before = All[0].Wire_.Many;
		for (int I = 0; I < 30 * 200 && !All.All([](Side& One) { return One.R.HaveAllFinished(); }); ++I)
		{
			All.Run(1.f / 30.f);
			if (!All.All([](Side& One) { return One.R.Now == Stage::Racing; }))
			{
				continue;
			}
			for (int A = 0; A < 8; ++A)
			{
				for (int B = 0; B < 8; ++B)
				{
					if (A != B)
					{
						const float Off = (All[A].R.Cars[static_cast<size_t>(All[A].KartOf(All[B]))].Machine.Where - All[B].R.Cars[0].Machine.Where).Length();
						Sum += Off;
						Worst = std::max(Worst, Off);
						++Counted;
					}
				}
			}
			Bytes_ = All[0].Wire_.Many - Before;
		}
		std::printf("   eight people, 50 ms apart: karts are seen %.2f m out on average and %.2f at worst; %.1f KB/s from each\n", Sum / std::max(1, Counted), Worst, static_cast<float>(Bytes_) / (All.Net.Clock - From) / 1024.f);
		Check(All.All([](Side& One) { return One.R.HaveAllFinished(); }), "All eight finish, for everybody");
		Check(Sum / std::max(1, Counted) < 0.8, "And see each other where they are");
		All.Run(1.f);
		for (int I = 1; I < 8; ++I)
		{
			All.Agree(All[0], All[I]);
		}

		// ---- One of them switches off, and then the host does
		All.Ready();
		All.Run(14.f);
		Check(All.All([](Side& One) { return One.Link.Number == 2 && One.R.Now == Stage::Racing; }), "Off they go again");
		All[6].bShut = true;
		All[6].Link.Leave();
		All[6].Wire_.bHere = false;
		All.Run(1.f);
		Check(All.All([](Side& One) { return One.Link.Everybody().size() == 7 && One.Link.AmIRacing() && !One.bAlone; }), "Seven go on when one leaves");
		const int Left = All[0].KartOf(All[6]);
		Check(!All[0].R.Cars[static_cast<size_t>(Left)].bFar && All[3].R.Cars[static_cast<size_t>(All[3].KartOf(All[6]))].bFar && !All[3].Link.IsSomebody(All[3].KartOf(All[6])), "And the host drives that kart");
		All.Run(3.f);
		const float Off = (All[0].R.Cars[static_cast<size_t>(Left)].Machine.Where - All[3].R.Cars[static_cast<size_t>(All[3].KartOf(All[6]))].Machine.Where).Length();
		Check(Off < 5.f && All[0].R.Cars[static_cast<size_t>(Left)].Machine.Speed() > 3.f, "Where everybody can see it");
		// The host does not say goodbye. Its lights just go out.
		All[0].bShut = true;
		All[0].Wire_.bCut = true;
		All.Run(14.f);
		Check(All.All([](Side& One) { return !One.Link.bGone && One.Link.HostName() == "Player2" && One.Link.AmIRacing() && !One.bAlone; }), "Somebody else is the host when the host has gone");
		Check(All[1].Link.IsHost() && !All[1].R.Cars[static_cast<size_t>(All[1].KartOf(All[0]))].bFar && !All[1].R.Cars[static_cast<size_t>(All[1].KartOf(All[6]))].bFar, "And drives both of those karts");
		for (int I = 0; I < 200 && !All.All([](Side& One) { return One.R.HaveAllFinished(); }); ++I)
		{
			All.Run(1.f);
		}
		Check(All.All([](Side& One) { return One.R.HaveAllFinished(); }), "Everybody left finishes");
		All.Run(1.f);
		All.Agree(All[1], All[4], 0.05f);
		All.Agree(All[2], All[7], 0.05f);
		// ---- And they can go on without them, with somebody new who comes in the middle
		All[1].Link.Pick(Picks(1, 2, 6));
		All.Run(1.f);
		Check(All[7].Link.Rules().Class == 1 && All[7].Link.Rivals() == 2, "The new host picks");
		All.Ready();
		All.Run(10.f);
		Check(All.All([](Side& One) { return One.Link.Number == 3 && One.R.Now == Stage::Racing && One.R.Cars.size() == 8; }), "And there is another race");
		Side& New = All.Add();
		New.Link.Pick(Picks(2, 9, 1));
		All.Run(3.f);
		// Whoever made the room has gone, so a newcomer has to be told who the host is.
		Check(New.Link.bMet && New.Link.HostName() == "Player2" && New.Link.Everybody().size() == 7 && !New.Link.AmIRacing() && !New.bLined, "Somebody who comes late waits for the next one");
		Check(New.Link.Everybody()[0].bRacing && All.All([&](Side& One) { return &One == &New || (One.Link.AmIRacing() && !One.bAlone); }), "And does not get in the way of this one");
		for (int I = 0; I < 200 && !All.All([&](Side& One) { return &One == &New || One.R.HaveAllFinished(); }); ++I)
		{
			All.Run(1.f);
		}
		All.Ready();
		All.Run(4.f);
		Check(All.All([](Side& One) { return One.Link.Number == 4 && One.Link.AmIRacing() && One.R.Cars.size() == 8; }), "Which they are in");
		// ---- One loses the others, but only for a while
		New.Wire_.bCut = true;
		All.Run(14.f);
		Check(New.Link.bGone && New.bAlone && All[4].Link.Everybody().size() == 6 && All[4].Link.AmIRacing(), "Losing the connection only spoils it for whoever does");
	}

	void Online(const Tuning& Tune)
	{
		const Track On(Tune, "AlderPark");
		OnlineTwo(Tune, On);
		OnlineEight(Tune, On);
		// Rubbish on the line
		Party All(Tune, On, 2, 0.f, 0.f);
		Random Dice(9);
		for (int I = 0; I < 4000; ++I)
		{
			Bytes Junk(static_cast<size_t>(Dice.In(0.f, 300.f)));
			for (uint8_t& One : Junk)
			{
				One = static_cast<uint8_t>(Dice.In(0.f, 255.9f));
			}
			if (Junk.size() > 4 && I % 3 != 0)
			{
				Junk[0] = 'F';
				Junk[1] = 'C';
				Junk[2] = Together::Version;
				Junk[3] = static_cast<uint8_t>(1 + I % 8);
			}
			All[1].Wire_.Send(All[0].Link.Mine.Id, Junk, true);
			All[0].Wire_.Send(All[1].Link.Mine.Id, Junk, true);
		}
		All[0].Racing = All[1].Racing = 1;
		All[0].Frame();
		All[1].Frame();
		Check(All[0].Link.Number == 0 && All[1].Link.Number == 0 && All[0].Link.IsHost(), "Nonsense does nothing");
	}
}

int main(int Count, char** Words)
{
	const Tuning Tune = ReadTuning();
	const std::vector<std::pair<std::string, std::function<void(const Tuning&)>>> All = {
		{"Weight", Weight}, {"Heavier", Heavier}, {"Turning", Turning}, {"Upgrades", Upgrades}, {"Drifting", Drifting}, {"Damage", Damage}, {"Pitting", Pitting}, {"Tracks", Tracks}, {"Bridges", Bridges}, {"Surroundings", Surroundings}, {"Screens", Screens}, {"Following", Following}, {"Keys", Keys}, {"Drafting", Drafting}, {"Collisions", Collisions}, {"Manners", Manners}, {"Flags", Flags}, {"Racing", Racing}, {"Careers", Careers}, {"Dirt", Dirt}, {"Sounds", Sounds}, {"Online", Online}};
	for (const auto& [Name, Run] : All)
	{
		if (Count < 2 || Name.find(Words[1]) != std::string::npos)
		{
			std::printf("%s\n", Name.c_str());
			Run(Tune);
		}
	}
	for (const std::string& Key : Tune.Missing())
	{
		Check(false, "Not in the tuning files: " + Key);
	}
	std::printf(Wrong == 0 ? "\nAll right.\n" : "\n%d wrong.\n", Wrong);
	return Wrong == 0 ? 0 : 1;
}
