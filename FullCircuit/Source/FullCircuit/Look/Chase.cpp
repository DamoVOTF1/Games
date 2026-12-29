#include "Look/Chase.h"

#include "Cars/Car.h"

namespace circuit
{
	Chase::Chase(const Tuning& Tune)
	{
		const auto Number = [&Tune](const char* Key) { return Tune.Number("Camera", "Close", Key); };
		// Up on the screen is less Y when it is not turned.
		Heading = (Number("Turned") - 90.f) * Pi / 180.f;
		Tilt = Number("Tilt") * Pi / 180.f;
		Lens = Number("Lens");
		Wide = Number("Wide");
		WiderFast = Number("WiderFast");
		Ahead = Number("Ahead");
		AheadTime = Number("AheadTime");
		Lead = Number("Lead");
		Settle = std::max(0.05f, Number("Settle"));
	}

	V2 Chase::Hides(const Tuning& Tune)
	{
		return Facing((Tune.Number("Camera", "Close", "Turned") - 90.f) * Pi / 180.f) * std::tan(Tune.Number("Camera", "Close", "Tilt") * Pi / 180.f);
	}

	V2 Chase::Wanted(const Car& Mine, const Track& On) const
	{
		// Between your kart and where the road is a couple of seconds from now, so that most of what is seen is still to come.
		const float Far = Ahead + AheadTime * std::max(0.f, Mine.Forward());
		V2 Sum;
		for (const float Part : {0.4f, 0.7f, 1.f})
		{
			Sum += On.Middle(Mine.At.S + Far * Part) * (1.f / 3.f);
		}
		return Mine.Where + (Sum - Mine.Where) * Lead;
	}

	float Chase::Level(const Track& On, const Car& Mine) const
	{
		// Of the road ahead, and not of whatever is under a bridge
		const float There = Mine.At.S + (Ahead + AheadTime * std::max(0.f, Mine.Forward())) * Lead;
		return On.High(On.Middle(There), There >= On.Lap() ? There - On.Lap() : There);
	}

	void Chase::Jump(const Car& Mine, const Track& On)
	{
		At = Wanted(Mine, On);
		Moving = {};
		High = Mix(Level(On, Mine), Mine.Level, 0.5f);
		Fast = Mine.Speed();
	}

	void Chase::Follow(float Dt, const Car& Mine, const Track& On)
	{
		// A spring that never swings past, in small steps so that a slow computer sees the same thing.
		const V2 Want = Wanted(Mine, On);
		const float Stiff = 2.f / Settle;
		for (float Left = Dt; Left > 1e-5f; Left -= 0.01f)
		{
			const float Step = std::min(0.01f, Left);
			Moving += ((Want - At) * (Stiff * Stiff) - Moving * (2.f * Stiff)) * Step;
			At += Moving * Step;
		}
		// It climbs with your kart, so that going up a hill feels like going up.
		High = Ease(High, Mix(Level(On, Mine), Mine.Level, 0.5f), 3.f, Dt);
		Fast = Ease(Fast, Mine.Speed(), 1.2f, Dt);
	}

	Shot Chase::Look(float Shape) const
	{
		Shot Out;
		const float Half = std::tan(Lens * Pi / 360.f);
		// The same height on every screen, and more at the sides on a wide one.
		const float Sides = Half * std::max(0.75f, Shape / (16.f / 9.f));
		const float Seen = Wide * (1.f + WiderFast * Clamp(Fast / 30.f, 0.f, 1.f));
		const float Far = Seen * 0.5f / Half;
		const V2 Way = Facing(Heading);
		Out.At = {At.X, At.Y, High};
		Out.Eye = {At.X - Way.X * Far * std::sin(Tilt), At.Y - Way.Y * Far * std::sin(Tilt), High + Far * std::cos(Tilt)};
		Out.FieldOfView = 2.f * std::atan(Sides) * 180.f / Pi;
		// Shadows only have to reach as far as this can see.
		Out.Climbed = Clamp(Far * 1.5f / 500.f, 0.f, 1.f);
		return Out;
	}
}
