#include "Flight/Gate.h"

namespace fp
{
	namespace
	{
		// All of it is blue. Bright is what runs through the middle of a thread, and Pale is the nearest it gets to white
		const V3 Ice{0.20f, 0.55f, 1.0f}, Bright{0.36f, 0.70f, 1.0f}, Deep{0.05f, 0.19f, 1.0f}, Pale{0.70f, 0.87f, 1.0f}, Ash{0.26f, 0.36f, 0.50f};
		constexpr float Slowest = 420.f, Gain = 57.5f;

		/** When lightning strikes in the dark, and how hard. */
		constexpr float Strikes[][2] = {{0.9f, 0.55f}, {1.95f, 0.9f}, {2.15f, 0.6f}, {3.3f, 1.0f}, {3.42f, 0.7f}, {4.55f, 0.75f}, {5.3f, 1.0f}, {5.45f, 0.8f}, {6.35f, 0.7f}, {7.0f, 0.9f}};
	}

	float Gate::Along(float Clock)
	{
		return Clock * (Slowest + 0.5f * Gain * Clock);
	}

	float Gate::Speed(float Clock)
	{
		return Slowest + Gain * Clock;
	}

	float Gate::Thunder(float Clock)
	{
		float Most = 0.f;
		for (const float (&Strike)[2] : Strikes)
		{
			const float T = Clock - Strike[0];
			if (T >= 0.f && T < 0.5f)
			{
				// Flickers, and then dies away
				Most = std::max(Most, Strike[1] * std::exp(-T * 9.f) * (0.72f + 0.28f * std::cos(T * 95.f)));
			}
		}
		return Most;
	}

	float Gate::Blank(float Clock)
	{
		return Clock < Mouth ? Smooth(Mouth - 0.42f, Mouth - 0.02f, Clock) : 0.95f * Sq(Clamp(1.f - (Clock - Mouth) / 0.22f, 0.f, 1.f));
	}

	void Gate::Set(float Clock, float Held)
	{
		Sparks.clear();
		Flash = Dawn = Open = Lamp = Shake = 0.f;
		bInside = Clock < Mouth;
		bOpen = !bInside && Clock < Shut;
		if (bInside)
		{
			Within(std::max(0.f, Clock));
		}
		else if (bOpen)
		{
			Without(Clock, Held);
		}
	}

	void Gate::Bolt(const V3& A, const V3& B, float Wide, float Wild, const V3& Colour, Random& Dice)
	{
		constexpr int Bits = 11;
		V3 Was = A;
		for (int I = 1; I <= Bits; ++I)
		{
			const float T = static_cast<float>(I) / Bits;
			V3 Next = Lerp(A, B, T);
			if (I < Bits)
			{
				Next = Next + Dice.Way() * (Wild * Dice.In(0.3f, 1.f));
			}
			const V3 Go = Next - Was;
			Sparks.push_back({(Was + Next) * 0.5f, Go.Unit(), Wide * 3.4f, Go.Length() * 1.35f, Colour * 0.30f});
			Sparks.push_back({(Was + Next) * 0.5f, Go.Unit(), Wide, Go.Length() * 1.20f, Pale * 1.6f});
			Was = Next;
		}
	}

	void Gate::Within(float Clock)
	{
		const float S = Along(Clock);
		// The ship stays where it is, and everything else goes past it in a dead straight line
		Lane = Place();
		Lane.At = {-S, 0.f, 0.f};
		const float Left = Length - S;
		const float Fast = Speed(Clock);
		Dawn = std::pow(Clamp(1.f - Left / 3400.f, 0.f, 1.f), 2.6f);
		Flash = Thunder(Clock);
		Shake = 0.10f + 0.5f * Flash + 1.1f * Dawn;

		// Something flickers, a long way off, and for a moment there are shapes in front of it
		for (int I = 0; I < static_cast<int>(sizeof(Strikes) / sizeof(Strikes[0])); ++I)
		{
			const float T = Clock - Strikes[I][0];
			if (T >= 0.f && T < 0.5f)
			{
				Random Where(static_cast<uint32_t>(900 + I));
				const float A = Where.In(0.f, 2.f * Pi), Off = Where.In(260.f, 620.f);
				const float Much = Strikes[I][1] * std::exp(-T * 7.f) * (0.72f + 0.28f * std::cos(T * 95.f));
				const V3 At{1500.f, std::cos(A) * Off, std::sin(A) * Off * 0.7f};
				Sparks.push_back({At, {}, 2600.f, 0.f, Lerp(Deep, Ice, 0.3f) * (0.30f * Much)});
				LampAt = {Where.In(60.f, 220.f), std::cos(A) * 60.f, std::sin(A) * 45.f};
			}
		}

		// Straight lines of light, every one of them pointing at the way out. A few to begin with, and then there is nothing else
		Random Line(19);
		constexpr float Reach = 1700.f;
		const float Many = 0.26f + 0.74f * Smooth(1.5f, Mouth - 0.6f, Clock);
		const float Rush = Sq(Clamp((Clock - (Mouth - 1.6f)) / 1.6f, 0.f, 1.f));
		for (int I = 0; I < 420; ++I)
		{
			const float R = 9.f + 300.f * std::pow(Line.Share(), 0.75f), A = Line.In(0.f, 2.f * Pi), From = Line.Share() * Reach, Pace_ = Line.In(1.1f, 2.2f), Turn = Line.Share(), Tint = Line.Share(), Size = Line.In(0.6f, 1.7f);
			if (Turn > Many)
			{
				continue;
			}
			float X = std::fmod(From - S * Pace_, Reach);
			X += X < 0.f ? Reach : 0.f;
			const float Long = (90.f + 0.24f * Fast) * Size * (1.f + 4.f * Rush);
			// Comes up out of nothing in the distance. Never thinner than a screen can show
			const float Seen = (1.f - Smooth(0.62f * Reach, Reach, X)) * Smooth(0.f, 0.05f, Many - Turn);
			const V3 Colour = Tint < 0.45f ? Deep : Tint < 0.90f ? Ice : Pale;
			Sparks.push_back({{X + Long * 0.3f, std::cos(A) * R, std::sin(A) * R}, {1.f, 0.f, 0.f}, (0.42f + 0.0042f * X) * (1.f + 0.8f * Rush), Long, Colour * (Seen * (1.9f + 1.2f * Dawn + 2.0f * Rush))});
		}

		// Ash. There is no air to carry it, and nothing to say how long it has been here
		Random Dice(41);
		constexpr float Deepest = 420.f;
		const V3 Lit = Lerp(Ash * 0.22f, Bright * 1.2f, Dawn) + Ice * (0.6f * Flash);
		for (int I = 0; I < 200; ++I)
		{
			const float R = 5.f + 110.f * std::sqrt(Dice.Share()), A = Dice.In(0.f, 2.f * Pi), From = Dice.Share() * Deepest, Light = Dice.In(0.25f, 1.f);
			float X = std::fmod(From - S * Dice.In(0.94f, 1.06f), Deepest);
			X += X < 0.f ? Deepest : 0.f;
			const float Seen = Smooth(0.f, 25.f, X) * (1.f - Smooth(270.f, Deepest, X));
			Sparks.push_back({{X, std::cos(A) * R, std::sin(A) * R}, {1.f, 0.f, 0.f}, 0.10f + 0.10f * Light, 0.8f + Fast * 0.010f, Lit * (Light * Seen)});
		}

		// The way out: a blue point, dead ahead the whole time, and then a light, and then everything
		const V3 End{std::min(Left, 2600.f), 0.f, 0.f};
		Sparks.push_back({End, {}, 26.f + 60.f * Smooth(0.f, 5.f, Clock) + 420.f * Dawn, 0.f, Pale * (0.55f + 2.6f * Dawn)});
		Sparks.push_back({End + V3{6.f, 0.f, 0.f}, {}, 170.f + 300.f * Smooth(1.f, 6.f, Clock) + 1500.f * Dawn, 0.f, Ice * (0.16f + 0.10f * Smooth(1.f, 6.f, Clock) + 1.1f * Dawn)});
		Sparks.push_back({End + V3{12.f, 0.f, 0.f}, {}, 700.f + 2600.f * Dawn, 0.f, Deep * (0.10f + 1.2f * Dawn)});

		LampColour = Lerp(Ice, Bright, Clamp(Dawn * 1.6f, 0.f, 1.f));
		if (Dawn > Flash * 0.5f)
		{
			LampAt = {std::min(Left, 160.f), 0.f, 34.f};
		}
		Lamp = 0.02f + 2.4f * Flash + 1.7f * Dawn;
	}

	void Gate::Without(float Clock, float Held)
	{
		const float T = Clock - Mouth;
		const float Real = Clock + Held;     // what turns goes by this, and what opens and shuts goes by the other
		// A pinprick, then it tears open too far and settles. At the end it lets go all at once
		const float Tear = Smooth(0.18f, 0.42f, T) * 0.10f + (T > 0.34f ? 1.f - std::exp(-(T - 0.34f) * 4.6f) * std::cos((T - 0.34f) * 6.2f) : 0.f) * 0.90f;
		const float Closing = Smooth(Crossing - 0.9f, Shut - 0.45f, Clock);
		Open = std::max(0.f, Tear * (1.f - Closing * Closing));
		const float Breathe = 1.f + 0.035f * std::sin(Real * 5.1f) + 0.02f * std::sin(Real * 11.7f);
		const float R = Open * Breathe;
		const float Hot = 1.f + 1.5f * std::exp(-std::max(0.f, T - 0.34f) * 2.6f) + 0.9f * std::exp(-Sq(Clock - Out) * 9.f) + 1.4f * Closing;
		const float Spin = Real * 0.9f + 3.2f * Closing * Closing;
		Layers[0] = {Veil::Shapes::Funnel, {430.f * (0.4f + 0.6f * Open), 152.f * R, 152.f * R}, Spin, Real * 0.16f, Lerp(Ice, Deep, 0.35f) * (2.5f * Hot), 0.f};
		Layers[1] = {Veil::Shapes::Funnel, {330.f * (0.4f + 0.6f * Open), 118.f * R, 118.f * R}, Spin * 1.55f + 1.f, Real * 0.27f, Ice * (1.5f * Hot), 6.f};
		Layers[2] = {Veil::Shapes::Funnel, {210.f, 205.f * R, 205.f * R}, Spin * 0.62f + 2.f, Real * 0.09f, Deep * (2.6f * Hot), -16.f};
		Layers[3] = {Veil::Shapes::Disc, {1.f, 660.f * R, 660.f * R}, Spin * 0.45f, 0.f, Lerp(Ice, Deep, 0.55f) * (0.95f * Hot), -26.f};
		Layers[4] = {Veil::Shapes::Disc, {1.f, 420.f * R, 420.f * R}, Spin * 0.95f + 0.7f, 0.f, Ice * (0.85f * Hot), -12.f};
		Dark = 150.f * R;

		const auto Round = [](float Angle, float Out_, float X) { return V3{X, std::cos(Angle) * Out_, std::sin(Angle) * Out_}; };
		// Before anything: a crack of light, where there was nothing
		const float Prick = Smooth(0.f, 0.16f, T) * std::exp(-std::max(0.f, T - 0.30f) * 7.f);
		if (Prick > 0.01f)
		{
			Sparks.push_back({{}, {}, 60.f + 240.f * T, 0.f, Pale * (5.f * Prick)});
			Sparks.push_back({{}, V3{0.f, 0.92f, 0.38f}, 7.f, 700.f * T + 40.f, Ice * (6.f * Prick)});
			Sparks.push_back({{}, V3{0.f, -0.38f, 0.92f}, 4.f, 380.f * T + 20.f, Ice * (4.f * Prick)});
		}
		// The middle stays black. That is where the ship comes from
		Sparks.push_back({{-150.f, 0.f, 0.f}, {}, 1150.f * R, 0.f, Ice * (0.10f * Hot)});
		// Fire running round the lip, thickest where the arms leave it
		for (int I = 0; I < 40; ++I)
		{
			const float A = static_cast<float>(I) * 2.f * Pi / 40.f + 1.1f * Real;
			const float Much = std::max(0.f, 0.45f + 0.55f * std::sin(3.f * A - 2.6f * Real) * std::sin(5.f * A + 1.7f * Real));
			Sparks.push_back({Round(A, 138.f * R, -14.f), {}, 105.f * R, 0.f, Lerp(Deep, Bright, 0.5f + 0.5f * std::sin(2.f * A)) * (0.42f * Hot * Much)});
		}

		// What is thrown out: wound up in the throat, over the lip, and away
		Random Dice(63);
		for (int I = 0; I < 900; ++I)
		{
			const float Angle = Dice.In(0.f, 2.f * Pi), From = Dice.Share(), Life = Dice.In(1.0f, 2.4f), Kind = Dice.Share(), Off = Dice.In(0.75f, 1.35f), Big = Dice.In(0.7f, 2.4f);
			const float Age = T + Held - 0.30f - From * Life;
			if (Age < 0.f)
			{
				continue;
			}
			const float P = std::fmod(Age, Life) / Life;
			const auto At = [&](float Q) {
				const float Lip = Smooth(0.f, 0.45f, Q);
				return Round(Angle + 0.6f * Real + 4.4f * std::pow(Q, 0.65f), R * Off * (18.f + 128.f * Lip + 210.f * std::max(0.f, Q - 0.40f)), -300.f * (1.f - Lip) + 130.f * Off * std::max(0.f, Q - 0.36f));
			};
			const V3 Here = At(P), Next = At(std::min(1.f, P + 0.03f));
			const float Seen = Smooth(0.f, 0.10f, P) * (1.f - Smooth(0.55f, 1.f, P)) * Hot * std::min(1.f, Open * 1.4f);
			const V3 Colour = Kind < 0.42f ? Ice : Kind < 0.66f ? Bright : Kind < 0.76f ? Pale : Deep;
			Sparks.push_back({Here, (Next - Here).Unit(), 1.0f * Big, 5.f + (Next - Here).Length() * 1.25f, Colour * (3.4f * Seen)});
		}
		// Long straight rays, out from the throat past the camera
		Random Ray(19);
		for (int I = 0; I < 46; ++I)
		{
			const float Angle = Ray.In(0.f, 2.f * Pi) + 0.22f * Real, Pace_ = Ray.In(0.5f, 1.1f), From = Ray.Share(), Slope = Ray.In(0.30f, 0.62f);
			const float P = std::fmod(From + Real * Pace_, 1.f);
			const V3 Go = V3{1.f, std::cos(Angle) * Slope, std::sin(Angle) * Slope}.Unit();
			Sparks.push_back({V3{-330.f, 0.f, 0.f} + Go * (120.f + 420.f * P), Go, 2.4f, 190.f * Open, Lerp(Pale, Bright, From) * (0.42f * Open * Hot * std::sin(P * Pi))});
		}
		// Lightning round the lip
		if (Open > 0.12f)
		{
			for (int I = 0; I < 6; ++I)
			{
				const int Beat = static_cast<int>(Real * 5.f + static_cast<float>(I) * 0.37f);
				Random Where(static_cast<uint32_t>(Beat * 31 + I * 7));
				Random Shape(static_cast<uint32_t>(static_cast<int>(Real * 24.f) * 13 + I));
				if (Where.Share() < 0.62f + 0.3f * Closing)
				{
					const float A = Where.In(0.f, 2.f * Pi), B = A + Where.In(0.5f, 1.3f), Out_ = Where.In(0.92f, 1.5f);
					Bolt(Round(A, 142.f * R, -8.f), Round(B, 142.f * R * Out_, Where.In(-10.f, 60.f)), 1.1f, 12.f * R, Lerp(Ice, Deep, Where.Share()) * (3.2f * Hot), Shape);
				}
			}
		}
		// The ship coming through
		const float Since = Clock - Out;
		if (Since > -0.5f && Since < 1.0f)
		{
			const float Burst = Since < 0.f ? Smooth(-0.5f, 0.f, Since) * 0.5f : std::exp(-Since * 5.f);
			Sparks.push_back({{0.f, 0.f, 0.f}, {}, 110.f + 340.f * Burst, 0.f, Bright * (3.2f * Burst)});
			Sparks.push_back({{0.f, 0.f, 0.f}, V3{0.f, 0.92f, 0.38f}, 5.f, 620.f * Burst, Ice * (4.f * Burst)});
		}
		// Shut: it falls in on itself, and lets go of what is left
		const float Gone = Clock - (Shut - 0.55f);
		if (Gone > -0.25f)
		{
			const float Bang = Gone < 0.f ? Smooth(-0.25f, 0.f, Gone) : std::exp(-Gone * 6.f);
			Sparks.push_back({{}, {}, 120.f + 700.f * Bang, 0.f, Pale * (4.5f * Bang)});
			Sparks.push_back({{}, V3{0.f, 0.92f, 0.38f}, 9.f, 1500.f * Bang, Ice * (5.f * Bang)});
		}
		LampAt = {40.f, 0.f, 0.f};
		LampColour = Lerp(Ice, Pale, 0.4f);
		Lamp = 1.6f * Open * Hot + (Gone > -0.25f ? 40.f * std::exp(-Sq(Gone) * 30.f) : 0.f);
	}
}
