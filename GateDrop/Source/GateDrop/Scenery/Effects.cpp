#include "Scenery/Effects.h"

namespace moto
{
	float Bit::Now() const
	{
		const float T = Age / Life;
		switch (Kind)
		{
		case Speck::Dust: return Strength * Smooth(0.f, 0.12f, T) * (1.f - T) * (1.f - T);
		case Speck::Fire: return Strength * Smooth(0.f, 0.15f, T) * (1.f - T);
		case Speck::Spark: return Strength * (1.f - T * T);
		default: return 1.f;
		}
	}

	void Effects::Add(const Bit& B)
	{
		if (Bits.size() < 1000)
		{
			Bits.push_back(B);
		}
	}

	V3 Effects::DirtAt(const Track& On, float S) const
	{
		const Place P = On.Middle(S);
		const float Beach = Smooth(-52.f, -26.f, Track::Offshore(P.At.X, P.At.Y));
		return Lerp(Lerp(Paint.Dirt, Paint.RedDirt, On.Canyon(S - On.Lap() * std::floor(S / On.Lap()))), Paint.Sand, Beach * 0.85f);
	}

	void Effects::Update(float Dt, const Race& R, const std::vector<Event>& Events, const Layout& Place_, const V3& Eye, bool bShow)
	{
		const Track& On = R.On();
		Owed.resize(R.Riders.size(), 0.f);
		Burning.resize(Place_.Flames.size(), 0.f);
		bBang = false;

		for (size_t I = 0; I < Bits.size();)
		{
			Bit& B = Bits[I];
			B.Age += Dt;
			if (B.Age >= B.Life)
			{
				B = Bits.back();
				Bits.pop_back();
				continue;
			}
			const bool bHeavy = B.Kind == Speck::Dirt || B.Kind == Speck::Spark;
			B.Speed.Z -= (bHeavy ? (B.Kind == Speck::Dirt ? 12.f : 4.f) : B.Kind == Speck::Paper ? 1.2f : -0.25f) * Dt;
			const float Drag = std::exp(-(B.Kind == Speck::Dust ? 1.7f : B.Kind == Speck::Spark ? 1.3f : B.Kind == Speck::Paper ? 1.5f : 0.15f) * Dt);
			B.Speed = B.Speed * Drag;
			B.At = B.At + B.Speed * Dt;
			B.Size += B.Grow * Dt;
			B.Turn += B.Spin * Dt;
			++I;
		}

		// In the middle of a crowd everybody throws up less, or you would see nothing else.
		int Crowd = 0;
		for (const Rider& A : R.Riders)
		{
			Crowd += (On.At(A.S, A.D, A.Z) - Eye).Length() < 45.f;
		}
		const float Each = std::min(1.f, 9.f / static_cast<float>(std::max(1, Crowd)));
		for (const Rider& A : R.Riders)
		{
			const V3 At = On.At(A.S, A.D, A.Z);
			const float Away = (At - Eye).Length();
			if (Away > 95.f || R.Clock < 0.f)
			{
				continue;
			}
			const Place Bike = R.BikeAt(A);
			const V3 Tail = Bike.Point({-0.95f, 0.f, 0.08f});
			const V3 Flat = V3{Bike.X.X, Bike.X.Y, 0.f}.Unit();
			const V3 Dirt = DirtAt(On, A.S);
			const float Near = Clamp(1.4f - Away / 80.f, 0.25f, 1.f);
			if (!A.InAir && A.Speed > 1.5f)
			{
				const float Work = Clamp(A.Spin, 0.f, 1.6f) * Clamp(A.Speed / 9.f, 0.3f, 1.4f) + (A.IsDown() ? 1.2f : 0.f);
				Owed[static_cast<size_t>(A.Id)] += (6.f + 26.f * Work) * Near * Each * Dt;
				while (Owed[static_cast<size_t>(A.Id)] >= 1.f)
				{
					Owed[static_cast<size_t>(A.Id)] -= 1.f;
					Bit B;
					B.At = Tail + V3{Dice.In(-0.2f, 0.2f), Dice.In(-0.2f, 0.2f), Dice.In(0.f, 0.25f)};
					if (Dice.Share() < 0.42f && Away < 45.f)
					{
						B.Kind = Speck::Dirt;
						B.Speed = Flat * (A.Speed * 0.35f - Dice.In(3.f, 9.f) * Work) + Bike.Y * Dice.In(-1.8f, 1.8f) + V3{0.f, 0.f, Dice.In(2.f, 6.f)};
						B.Speed = B.Speed - Bike.Y * (A.Yaw * 7.f);
						B.Colour = Dirt * Dice.In(0.35f, 0.6f);
						B.Size = Dice.In(0.4f, 1.5f);
						B.Life = Dice.In(0.4f, 0.9f);
						B.Spin = Dice.In(-12.f, 12.f);
					}
					else
					{
						B.Speed = Flat * (A.Speed * 0.22f) - Bike.Y * (A.Yaw * 3.f) + V3{Dice.In(-0.8f, 0.8f), Dice.In(-0.8f, 0.8f), Dice.In(0.4f, 1.8f)};
						B.Colour = Lerp(Dirt, {0.75f, 0.66f, 0.55f}, 0.35f);
						B.Size = Dice.In(0.5f, 1.0f);
						B.Grow = Dice.In(1.2f, 2.6f);
						B.Life = Dice.In(0.7f, 1.7f);
						B.Turn = Dice.In(0.f, 6.f);
						B.Spin = Dice.In(-0.8f, 0.8f);
						B.Strength = 0.30f + 0.14f * Work;
					}
					Add(B);
				}
			}
			if (A.Boosting && Away < 60.f && Dice.Share() < Dt * 60.f)
			{
				Bit B;
				B.Kind = Speck::Fire;
				B.At = Bike.Point({-0.82f, 0.17f, 0.90f});
				B.Speed = Flat * (A.Speed * 0.72f) + V3{Dice.In(-0.4f, 0.4f), Dice.In(-0.4f, 0.4f), Dice.In(0.f, 0.6f)};
				B.Colour = {0.35f, 0.75f, 1.6f};
				B.Size = Dice.In(0.18f, 0.32f);
				B.Life = 0.16f;
				B.Turn = Dice.In(0.f, 6.f);
				B.Strength = 3.f;
				Add(B);
			}
		}

		for (const Event& E : Events)
		{
			const Rider& A = R.Riders[static_cast<size_t>(E.Who)];
			const V3 At = On.At(A.S, A.D, A.Z);
			const bool bFell = E.What == Happening::Crashed;
			if ((E.What == Happening::Landed || bFell) && (At - Eye).Length() < 90.f)
			{
				const int Many = static_cast<int>(Clamp(E.Amount * (bFell ? 2.4f : 1.5f), 3.f, 22.f));
				for (int I = 0; I < Many; ++I)
				{
					const float Way = Dice.In(0.f, 2.f * Pi);
					Bit B;
					B.At = At + V3{std::cos(Way) * 0.5f, std::sin(Way) * 0.5f, 0.1f};
					B.Speed = V3{std::cos(Way), std::sin(Way), 0.f} * Dice.In(1.f, 4.5f) + V3{0.f, 0.f, Dice.In(0.5f, 2.4f)};
					B.Colour = Lerp(DirtAt(On, A.S), {0.75f, 0.66f, 0.55f}, 0.3f);
					B.Size = Dice.In(0.7f, 1.4f);
					B.Grow = Dice.In(1.5f, 3.f);
					B.Life = Dice.In(0.6f, 1.6f);
					B.Turn = Dice.In(0.f, 6.f);
					B.Strength = 0.42f;
					Add(B);
				}
			}
			if (E.What == Happening::Finished && E.Who == 0)
			{
				for (int I = 0; I < 260; ++I)
				{
					Bit B;
					B.Kind = Speck::Paper;
					B.At = On.At(On.Finish() + Dice.In(-4.f, 22.f), Dice.In(-9.f, 9.f), A.Z + Dice.In(5.f, 14.f));
					B.Speed = {Dice.In(-2.f, 2.f), Dice.In(-2.f, 2.f), Dice.In(-1.f, 3.f)};
					B.Colour = I % 3 == 0 ? V3{0.8f, 0.09f, 0.05f} : I % 3 == 1 ? V3{0.9f, 0.55f, 0.03f} : V3{0.02f, 0.3f, 0.38f};
					B.Size = 1.f;
					B.Life = Dice.In(3.f, 6.f);
					B.Spin = Dice.In(-9.f, 9.f);
					Add(B);
				}
			}
		}

		// Fire beside the big jumps as people go over them.
		for (size_t I = 0; I < Place_.Flames.size(); ++I)
		{
			const Layout::Flame& F = Place_.Flames[I];
			bool bGo = false;
			for (const Rider& A : R.Riders)
			{
				const float Lap = On.Lap();
				const float Gap = F.S - (A.S - Lap * std::floor(A.S / Lap));
				bGo = bGo || (Gap > -3.f && Gap < 7.f && A.Place <= 40 && R.Clock > 0.f);
			}
			Burning[I] = Ease(Burning[I], bGo ? 1.f : 0.f, bGo ? 14.f : 3.5f, Dt);
			if (Burning[I] > 0.1f && (F.At - Eye).Length() < 260.f)
			{
				for (int K = 0; K < 2; ++K)
				{
					Bit B;
					B.Kind = Speck::Fire;
					B.At = F.At + V3{Dice.In(-0.2f, 0.2f), Dice.In(-0.2f, 0.2f), 0.9f};
					B.Speed = {Dice.In(-0.7f, 0.7f), Dice.In(-0.7f, 0.7f), Dice.In(7.f, 12.f) * Burning[I]};
					B.Colour = {1.f, 1.f, 1.f};
					B.Size = Dice.In(1.0f, 1.7f);
					B.Grow = 2.4f;
					B.Life = Dice.In(0.25f, 0.5f);
					B.Turn = Dice.In(-0.3f, 0.3f);
					B.Strength = 5.f * Burning[I];
					Add(B);
				}
			}
		}

		if (bShow)
		{
			NextRocket -= Dt;
			if (NextRocket <= 0.f)
			{
				NextRocket = Dice.In(0.25f, 0.8f);
				bBang = true;
				static const V3 Shades[] = {{2.4f, 0.4f, 0.2f}, {0.2f, 1.6f, 2.0f}, {2.2f, 1.5f, 0.3f}, {0.6f, 2.0f, 0.5f}, {2.0f, 0.6f, 1.4f}};
				const V3 Shade = Shades[Dice.Pick(5)];
				const V3 Middle = Place_.Fireworks + V3{Dice.In(-55.f, 55.f), Dice.In(-55.f, 55.f), Dice.In(42.f, 78.f)};
				for (int I = 0; I < 90; ++I)
				{
					const float Z = Dice.In(-1.f, 1.f);
					const float Way = Dice.In(0.f, 2.f * Pi);
					const float Side = std::sqrt(1.f - Z * Z);
					Bit B;
					B.Kind = Speck::Spark;
					B.At = Middle;
					B.Speed = V3{std::cos(Way) * Side, std::sin(Way) * Side, Z} * Dice.In(24.f, 30.f);
					B.Colour = Shade;
					B.Size = Dice.In(1.1f, 1.8f);
					B.Life = Dice.In(1.1f, 2.0f);
					B.Strength = 6.f;
					Add(B);
				}
			}
		}
	}
}
