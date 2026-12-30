#include "Flight/Gate.h"

namespace fp
{
	namespace
	{
		const V3 Ice{0.34f, 0.72f, 1.0f}, Gold{1.0f, 0.58f, 0.20f}, Violet{0.42f, 0.30f, 1.0f}, Pale{0.86f, 0.94f, 1.0f}, Ash{0.36f, 0.40f, 0.46f};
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

	V3 Gate::Middle(float S)
	{
		const float Still = 1.f - Smooth(3300.f, 4500.f, S);
		return {S, 150.f * Still * std::sin(S / 560.f), 95.f * Still * std::sin(S / 730.f + 0.9f)};
	}

	Place Gate::Way(float S)
	{
		return Facing(Middle(S), Middle(S + 20.f) - Middle(S - 20.f));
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

	void Gate::Set(float Clock)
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
			Without(Clock);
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
		const Place Here = Way(S);
		// The ship stays where it is, and the passage goes past it
		const V3 Zero = Here.InsideWay(V3{} - Here.At);
		Passage = {Zero, Here.InsideWay({1.f, 0.f, 0.f}), Here.InsideWay({0.f, 1.f, 0.f}), Here.InsideWay({0.f, 0.f, 1.f})};
		const float Left = Length - S;
		const float Fast = Speed(Clock);
		Dawn = std::pow(Clamp(1.f - Left / 3400.f, 0.f, 1.f), 2.6f);
		Flash = Thunder(Clock);
		Shake = 0.12f + 0.9f * Flash + 1.1f * Dawn;

		// Lightning from one wall to another, somewhere ahead
		for (int I = 0; I < static_cast<int>(sizeof(Strikes) / sizeof(Strikes[0])); ++I)
		{
			const float T = Clock - Strikes[I][0];
			if (T >= 0.f && T < 0.24f)
			{
				Random Where(static_cast<uint32_t>(900 + I));
				Random Dice(static_cast<uint32_t>(5000 + I * 64 + static_cast<int>(T * 26.f)));
				const float At = Along(Strikes[I][0]) + Where.In(480.f, 820.f);
				const Place P = Way(At);
				const float A = Where.In(0.f, 2.f * Pi), B = A + Where.In(1.2f, 2.6f);
				const float R = Radius * 0.93f;
				const auto On = [&](float Angle, float Along_) { return Passage.Point(P.Point({Along_, std::cos(Angle) * R, std::sin(Angle) * R})); };
				const float Much = (1.f - T / 0.24f) * Strikes[I][1];
				Bolt(On(A, 0.f), On(B, Where.In(-90.f, 160.f)), 0.9f, 13.f, Ice * (4.0f * Much), Dice);
				Bolt(On(A + 0.2f, 20.f), On(A + 0.9f, Where.In(40.f, 220.f)), 0.55f, 9.f, Violet * (3.6f * Much), Dice);
				Sparks.push_back({On(A, 0.f), {}, 130.f, 0.f, Ice * (0.8f * Much)});
				Sparks.push_back({On(B, 0.f), {}, 100.f, 0.f, Violet * (0.8f * Much)});
				LampAt = On(A, 0.f) * 0.86f;
			}
		}

		// Ash. There is no air to carry it, and nothing to say how long it has been here
		Random Dice(41);
		constexpr float Deep = 520.f;
		const V3 Lit = Lerp(Ash * 0.16f, Lerp(Gold, Pale, 0.35f) * 1.5f, Dawn) + Ice * (0.55f * Flash);
		for (int I = 0; I < 330; ++I)
		{
			const float R = 5.f + 92.f * std::sqrt(Dice.Share()), A = Dice.In(0.f, 2.f * Pi), From = Dice.Share() * Deep, Bright = Dice.In(0.25f, 1.f);
			float X = std::fmod(From - S * Dice.In(0.94f, 1.06f), Deep);
			X += X < 0.f ? Deep : 0.f;
			const V3 At{X, std::cos(A) * R, std::sin(A) * R};
			const float Seen = Smooth(0.f, 25.f, X) * (1.f - Smooth(330.f, Deep, X));
			Sparks.push_back({At, {1.f, 0.f, 0.f}, 0.10f + 0.10f * Bright, 0.8f + Fast * 0.012f * (0.6f + Dawn), Lit * (Bright * Seen)});
		}
		// The way out: a point, and then a light with a shape, and then everything
		const V3 End = Passage.Point({Length, 0.f, 0.f});
		const float Near = Smooth(2300.f, 300.f, Left);
		Sparks.push_back({End, {}, 90.f + 560.f * Dawn, 0.f, Lerp(Ice, Pale, Dawn) * (0.35f + 2.2f * Dawn)});
		Sparks.push_back({End, {}, 330.f + 1500.f * Dawn, 0.f, Gold * (0.10f + 0.85f * Dawn)});
		// Light running back down the walls to meet the ship
		if (Near > 0.f)
		{
			Random Ray(77);
			for (int I = 0; I < 90; ++I)
			{
				const float A = Ray.In(0.f, 2.f * Pi) + 0.55f * Clock, Rate = Ray.In(0.7f, 1.5f), From = Ray.Share();
				float P = std::fmod(From + Clock * Rate, 1.f);
				const float X = Lerp(Left, 20.f, P), R = Radius * Lerp(0.97f, 0.80f, P);
				const float Twist = A + X * 0.0022f;
				Sparks.push_back({{X, std::cos(Twist) * R, std::sin(Twist) * R}, V3{1.f, -std::sin(Twist) * 0.24f, std::cos(Twist) * 0.24f}.Unit(), 1.5f, 60.f + 120.f * Dawn, Lerp(Gold, Ice, From) * (1.1f * Near * std::sin(P * Pi))});
			}
		}
		LampColour = Lerp(Ice, Lerp(Gold, Pale, 0.55f), Clamp(Dawn * 1.6f, 0.f, 1.f));
		if (Dawn > Flash * 0.5f)
		{
			LampAt = {std::min(Left, 160.f), 22.f, 30.f};
		}
		Lamp = 0.012f + 1.0f * Flash + 1.5f * Dawn;
	}

	void Gate::Without(float Clock)
	{
		const float T = Clock - Mouth;
		// A pinprick, then it tears open too far and settles. At the end it lets go all at once
		const float Tear = Smooth(0.18f, 0.42f, T) * 0.10f + (T > 0.34f ? 1.f - std::exp(-(T - 0.34f) * 4.6f) * std::cos((T - 0.34f) * 6.2f) : 0.f) * 0.90f;
		const float Closing = Smooth(Crossing - 0.9f, Shut - 0.45f, Clock);
		Open = std::max(0.f, Tear * (1.f - Closing * Closing));
		const float Breathe = 1.f + 0.035f * std::sin(Clock * 5.1f) + 0.02f * std::sin(Clock * 11.7f);
		const float R = Open * Breathe;
		const float Hot = 1.f + 1.5f * std::exp(-std::max(0.f, T - 0.34f) * 2.6f) + 0.9f * std::exp(-Sq(Clock - Out) * 9.f) + 1.4f * Closing;
		const float Spin = Clock * 0.9f + 3.2f * Closing * Closing;
		Layers[0] = {Veil::Shapes::Funnel, {430.f * (0.4f + 0.6f * Open), 152.f * R, 152.f * R}, Spin, Clock * 0.16f, Ice * (2.6f * Hot), 0.f};
		Layers[1] = {Veil::Shapes::Funnel, {330.f * (0.4f + 0.6f * Open), 118.f * R, 118.f * R}, Spin * 1.55f + 1.f, Clock * 0.27f, Gold * (1.7f * Hot), 6.f};
		Layers[2] = {Veil::Shapes::Funnel, {210.f, 205.f * R, 205.f * R}, Spin * 0.62f + 2.f, Clock * 0.09f, Violet * (1.5f * Hot), -16.f};
		Layers[3] = {Veil::Shapes::Disc, {1.f, 660.f * R, 660.f * R}, Spin * 0.45f, 0.f, Lerp(Ice, Violet, 0.35f) * (0.75f * Hot), -26.f};
		Layers[4] = {Veil::Shapes::Disc, {1.f, 420.f * R, 420.f * R}, Spin * 0.95f + 0.7f, 0.f, Lerp(Gold, Pale, 0.3f) * (0.75f * Hot), -12.f};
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
			const float A = static_cast<float>(I) * 2.f * Pi / 40.f + 1.1f * Clock;
			const float Much = std::max(0.f, 0.45f + 0.55f * std::sin(3.f * A - 2.6f * Clock) * std::sin(5.f * A + 1.7f * Clock));
			Sparks.push_back({Round(A, 138.f * R, -14.f), {}, 105.f * R, 0.f, Lerp(Ice, Gold, 0.5f + 0.5f * std::sin(2.f * A)) * (0.42f * Hot * Much)});
		}

		// What is thrown out: wound up in the throat, over the lip, and away
		Random Dice(63);
		for (int I = 0; I < 900; ++I)
		{
			const float Angle = Dice.In(0.f, 2.f * Pi), From = Dice.Share(), Life = Dice.In(1.0f, 2.4f), Kind = Dice.Share(), Off = Dice.In(0.75f, 1.35f), Big = Dice.In(0.7f, 2.4f);
			const float Age = T - 0.30f - From * Life;
			if (Age < 0.f)
			{
				continue;
			}
			const float P = std::fmod(Age, Life) / Life;
			const auto At = [&](float Q) {
				const float Lip = Smooth(0.f, 0.45f, Q);
				return Round(Angle + 0.6f * Clock + 4.4f * std::pow(Q, 0.65f), R * Off * (18.f + 128.f * Lip + 210.f * std::max(0.f, Q - 0.40f)), -300.f * (1.f - Lip) + 130.f * Off * std::max(0.f, Q - 0.36f));
			};
			const V3 Here = At(P), Next = At(std::min(1.f, P + 0.03f));
			const float Seen = Smooth(0.f, 0.10f, P) * (1.f - Smooth(0.55f, 1.f, P)) * Hot * std::min(1.f, Open * 1.4f);
			const V3 Colour = Kind < 0.46f ? Ice : Kind < 0.80f ? Gold : Kind < 0.93f ? Pale : Violet;
			Sparks.push_back({Here, (Next - Here).Unit(), 1.0f * Big, 5.f + (Next - Here).Length() * 1.25f, Colour * (3.4f * Seen)});
		}
		// Long straight rays, out from the throat past the camera
		Random Ray(19);
		for (int I = 0; I < 46; ++I)
		{
			const float Angle = Ray.In(0.f, 2.f * Pi) + 0.22f * Clock, Rate = Ray.In(0.5f, 1.1f), From = Ray.Share(), Slope = Ray.In(0.30f, 0.62f);
			const float P = std::fmod(From + Clock * Rate, 1.f);
			const V3 Go = V3{1.f, std::cos(Angle) * Slope, std::sin(Angle) * Slope}.Unit();
			Sparks.push_back({V3{-330.f, 0.f, 0.f} + Go * (120.f + 420.f * P), Go, 2.4f, 190.f * Open, Lerp(Pale, Gold, From) * (0.42f * Open * Hot * std::sin(P * Pi))});
		}
		// Lightning round the lip
		if (Open > 0.12f)
		{
			for (int I = 0; I < 6; ++I)
			{
				const int Beat = static_cast<int>(Clock * 5.f + static_cast<float>(I) * 0.37f);
				Random Where(static_cast<uint32_t>(Beat * 31 + I * 7));
				Random Shape(static_cast<uint32_t>(static_cast<int>(Clock * 24.f) * 13 + I));
				if (Where.Share() < 0.62f + 0.3f * Closing)
				{
					const float A = Where.In(0.f, 2.f * Pi), B = A + Where.In(0.5f, 1.3f), Out_ = Where.In(0.92f, 1.5f);
					Bolt(Round(A, 142.f * R, -8.f), Round(B, 142.f * R * Out_, Where.In(-10.f, 60.f)), 1.1f, 12.f * R, Lerp(Ice, Violet, Where.Share()) * (3.2f * Hot), Shape);
				}
			}
		}
		// The ship coming through
		const float Since = Clock - Out;
		if (Since > -0.5f && Since < 1.0f)
		{
			const float Burst = Since < 0.f ? Smooth(-0.5f, 0.f, Since) * 0.5f : std::exp(-Since * 5.f);
			Sparks.push_back({{0.f, 0.f, 0.f}, {}, 110.f + 340.f * Burst, 0.f, Pale * (3.6f * Burst)});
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
