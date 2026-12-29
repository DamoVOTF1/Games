#include "Look/Effects.h"

namespace circuit
{
	void Effects::Clear()
	{
		Changed.clear();
		for (int I = 0; I < MostMarks; ++I)
		{
			if (Marks[I].Dark > 0.f)
			{
				Marks[I] = Mark();
				Changed.push_back(I);
			}
		}
		Bits.clear();
		Trails.clear();
		Harms.clear();
		Next = 0;
	}

	void Effects::Add(const Bit& One)
	{
		if (Bits.size() < MostBits)
		{
			Bits.push_back(One);
		}
	}

	void Effects::Throw(Speck Kind, const V3& From, const V2& Going, float Wild, const V3& Colour, float Life)
	{
		Bit B;
		B.Kind = Kind;
		B.At = From;
		B.Going = {Going.X + Dice.In(-Wild, Wild), Going.Y + Dice.In(-Wild, Wild), Dice.In(1.5f, 2.f + Wild * 0.8f)};
		B.Life = Life * Dice.In(0.8f, 1.2f);
		B.Turn = Dice.In(-Pi, Pi);
		B.Size = Kind == Speck::Tyre ? 1.f : Dice.In(0.6f, 1.25f);
		B.Colour = Colour;
		Add(B);
	}

	void Effects::Update(float Dt, const Race& R)
	{
		Changed.clear();
		const Land& Hills = R.On().Hills();
		Trails.resize(R.Cars.size());
		Harms.resize(R.Cars.size());
		for (Bit& B : Bits)
		{
			B.Age += Dt;
			const float Low = Hills.Height({B.At.X, B.At.Y}) + (B.Kind == Speck::Tyre ? 0.12f : 0.03f);
			B.At = {B.At.X + B.Going.X * Dt, B.At.Y + B.Going.Y * Dt, std::max(Low, B.At.Z + B.Going.Z * Dt)};
			B.Size += B.Grow * Dt;
			if (B.IsSolid())
			{
				if (B.At.Z > Low + 0.01f)
				{
					B.Going.Z -= Gravity * Dt;
				}
				else
				{
					// Down. The heavy things bounce once or twice, and everything slides to a stop.
					B.Going.Z = B.Kind != Speck::Clod && B.Going.Z < -1.5f ? -0.4f * B.Going.Z : 0.f;
					const float Slow = std::exp(-3.2f * Dt);
					B.Going.X *= Slow;
					B.Going.Y *= Slow;
				}
				B.Turn += (B.Kind == Speck::Clod ? 9.f : std::min(9.f, 1.4f * V2{B.Going.X, B.Going.Y}.Length())) * Dt;
			}
			else
			{
				// Smoke slows down and then goes with the breeze.
				const float Slow = std::exp(-2.6f * Dt);
				B.Going = {0.9f + (B.Going.X - 0.9f) * Slow, -0.4f + (B.Going.Y + 0.4f) * Slow, B.Going.Z * Slow};
			}
		}
		Bits.erase(std::remove_if(Bits.begin(), Bits.end(), [](const Bit& B) { return B.Age >= B.Life; }), Bits.end());

		for (size_t I = 0; I < R.Cars.size(); ++I)
		{
			const Car& C = R.Cars[I].Machine;
			const V2 Ahead = Facing(C.Yaw);
			const V2 Right = Ahead.Right();
			for (int K = 0; K < 4; ++K)
			{
				const Wheel& W = C.Wheels[K];
				Trail& T = Trails[I][K];
				const V2 P = C.Where + Ahead * (K < 2 ? C.Made.ToFront : -C.Made.ToRear) + Right * (K % 2 == 0 ? -C.Made.Side : C.Made.Side);
				const bool bLoose = W.On == Ground::Grass || W.On == Ground::Gravel;
				const float Speed = C.Speed();
				const float Loaded = Clamp(W.Load / (C.Made.UsualLoad * 1.4f), 0.f, 1.3f);
				// Sliding on the road leaves rubber, and off it even rolling leaves a rut.
				const float Slide = Smooth(0.92f, 1.6f, W.Slip) * Loaded * Smooth(1.5f, 5.f, std::max(Speed, std::fabs(W.Spin) * C.Made.WheelRadius * 0.5f));
				const float Dark = bLoose ? 0.34f * Smooth(0.5f, 3.f, Speed) : 0.75f * Slide;
				if (Dark > 0.06f)
				{
					const V2 Along = P - T.From;
					const float Long = Along.Length();
					if (!T.bOn || Long > 3.f)
					{
						T.From = P;
						T.bOn = true;
					}
					else if (Long > 0.55f)
					{
						const V2 Middle = (P + T.From) * 0.5f;
						Marks[Next] = {R.On().On(Middle, C.At.S), R.On().SlopeOf(Middle, C.At.S), std::atan2(Along.Y, Along.X), Long * 1.04f, C.Made.WheelRadius * (K < 2 ? 0.80f : 1.12f), std::min(0.8f, Dark)};
						Changed.push_back(Next);
						Next = (Next + 1) % MostMarks;
						T.From = P;
					}
				}
				else
				{
					T.bOn = false;
				}

				// Smoke, or whatever it is ploughing through
				const float Rate = bLoose ? (W.On == Ground::Gravel ? 26.f : 9.f) * Smooth(2.f, 14.f, Speed) : 24.f * Smooth(1.15f, 2.2f, W.Slip) * Loaded * Smooth(2.f, 7.f, Speed);
				T.Due = std::min(3.f, T.Due + Rate * Dt);
				while (T.Due >= 1.f)
				{
					T.Due -= 1.f;
					Bit B;
					B.At = {P.X + Dice.In(-0.15f, 0.15f), P.Y + Dice.In(-0.15f, 0.15f), C.Level + 0.15f};
					B.Going = {C.Going.X * 0.28f + Dice.In(-0.7f, 0.7f), C.Going.Y * 0.28f + Dice.In(-0.7f, 0.7f), Dice.In(0.4f, 1.1f)};
					B.Turn = Dice.In(-Pi, Pi);
					B.Life = Dice.In(0.7f, 1.3f);
					B.Size = 0.65f;
					B.Grow = Dice.In(1.6f, 2.8f);
					B.Strength = bLoose ? 0.42f : 0.34f;
					B.Colour = bLoose ? R.On().Dust(W.On) : V3{0.92f, 0.92f, 0.94f};
					Add(B);
					if (bLoose && Dice.Next() < 0.6f)
					{
						B.Kind = Speck::Clod;
						B.Going = {C.Going.X * 0.35f + Dice.In(-2.5f, 2.5f), C.Going.Y * 0.35f + Dice.In(-2.5f, 2.5f), Dice.In(1.5f, 4.f)};
						B.Life = Dice.In(0.6f, 1.1f);
						B.Size = Dice.In(0.7f, 1.7f);
						B.Grow = 0.f;
						B.Colour = R.On().Lumps(W.On);
						Add(B);
					}
				}
			}
		}

		for (size_t I = 0; I < R.Cars.size(); ++I)
		{
			const Car& C = R.Cars[I].Machine;
			const V2 Ahead = Facing(C.Yaw);
			const V2 Right = Ahead.Right();
			Harm& H = Harms[I];
			const V2 Places[] = {Ahead * (C.Made.Length * 0.45f), Ahead * (C.Made.Length * -0.42f), Right * (C.Made.Width * -0.45f), Right * (C.Made.Width * 0.45f)};
			for (size_t Z = 0; Z < H.Was.size(); ++Z)
			{
				const float Worse = C.Damage[Z] - H.Was[Z];
				const V2 P = C.Where + Places[Z];
				for (int K = std::min(9, static_cast<int>(Worse * 16.f)); K > 0; --K)
				{
					Throw(Speck::Shard, {P.X, P.Y, C.Level + 0.3f}, C.Going * 0.5f, 3.5f, Dice.Next() < 0.7f ? R.Cars[I].Body : V3{0.12f, 0.12f, 0.13f}, 7.f);
				}
				H.Was[Z] = C.Damage[Z];
			}
			// An engine that has been hit smokes, more and darker the worse it is.
			const float Sick = Smooth(0.30f, 0.90f, C.HurtAt(Zone::Rear));
			H.Due = std::min(2.f, H.Due + (Sick > 0.f ? 4.f + 12.f * Sick : 0.f) * Dt);
			while (H.Due >= 1.f)
			{
				H.Due -= 1.f;
				const V2 P = C.Where + Ahead * (C.Made.Length * -0.28f) + Right * (C.Made.Width * 0.25f);
				Bit B;
				B.At = {P.X, P.Y, C.Level + 0.6f};
				B.Going = {C.Going.X * 0.35f + Dice.In(-0.4f, 0.4f), C.Going.Y * 0.35f + Dice.In(-0.4f, 0.4f), Dice.In(0.8f, 1.6f)};
				B.Turn = Dice.In(-Pi, Pi);
				B.Life = Dice.In(1.0f, 1.8f);
				B.Size = 0.55f;
				B.Grow = Dice.In(1.0f, 1.7f);
				B.Strength = 0.25f + 0.35f * Sick;
				const float Grey = Mix(0.62f, 0.16f, Sick);
				B.Colour = {Grey, Grey, Grey * 1.03f};
				Add(B);
			}
		}

		for (const Event& E : R.Events)
		{
			if (E.What == Happening::Wall && E.More > 0.12f && E.Who < static_cast<int>(R.Cars.size()))
			{
				// A tyre wall comes apart
				const Car& C = R.Cars[E.Who].Machine;
				const Spot Place = R.On().Find(E.At, C.At.S);
				if (R.Walls.KindAt(Place.S, Place.D) == WallKind::Tyres)
				{
					for (int K = std::min(7, 1 + static_cast<int>(E.More * 7.f)); K > 0; --K)
					{
						Throw(Speck::Tyre, {E.At.X, E.At.Y, C.Level + Dice.In(0.3f, 0.8f)}, C.Going * 0.25f, 3.2f, Dice.Next() < 0.3f ? V3{0.85f, 0.85f, 0.82f} : V3{0.07f, 0.07f, 0.075f}, 11.f);
					}
				}
			}
			if (E.What == Happening::PitDone)
			{
				// Wheels spinning, as they always do
				const V2 P = R.Cars[E.Who].Machine.Where;
				for (int K = 0; K < 5; ++K)
				{
					Bit B;
					B.At = {P.X + Dice.In(-0.6f, 0.6f), P.Y + Dice.In(-0.6f, 0.6f), Hills.Height(P) + 0.15f};
					B.Going = {Dice.In(-1.f, 1.f), Dice.In(-1.f, 1.f), 0.6f};
					B.Size = 0.7f;
					B.Grow = 1.8f;
					B.Strength = 0.3f;
					Add(B);
				}
			}
			if (E.What == Happening::Hit || E.What == Happening::Wall)
			{
				const V2 With = R.Cars[E.Who].Machine.Going;
				const int Many = std::min(22, static_cast<int>(E.Amount * 2.4f));
				for (int K = 0; K < Many; ++K)
				{
					Bit B;
					B.Kind = Speck::Flash;
					B.At = {E.At.X, E.At.Y, R.Cars[E.Who].Machine.Level + 0.35f};
					B.Going = {With.X * 0.7f + Dice.In(-6.f, 6.f), With.Y * 0.7f + Dice.In(-6.f, 6.f), Dice.In(0.f, 3.f)};
					B.Life = Dice.In(0.15f, 0.45f);
					B.Size = Dice.In(0.14f, 0.30f);
					B.Grow = -0.2f;
					B.Colour = {1.f, 0.62f, 0.22f};
					Add(B);
				}
			}
			else if (E.What == Happening::ShiftUp)
			{
				const Car& C = R.Cars[E.Who].Machine;
				const V2 Pipe = C.Where + Facing(C.Yaw) * (C.Made.Length * -0.47f);
				Bit B;
				B.Kind = Speck::Flash;
				B.At = {Pipe.X, Pipe.Y, C.Level + 0.36f};
				B.Going = {C.Going.X * 0.8f, C.Going.Y * 0.8f, 0.f};
				B.Life = 0.10f;
				B.Size = 0.75f;
				B.Colour = {1.f, 0.55f, 0.18f};
				Add(B);
			}
		}
	}
}
