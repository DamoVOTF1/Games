#include "Look/Arrival.h"

namespace circuit
{
	namespace
	{
		V3 Mixed(const V3& A, const V3& B, float Share)
		{
			return {Mix(A.X, B.X, Share), Mix(A.Y, B.Y, Share), Mix(A.Z, B.Z, Share)};
		}

		/** Starts and stops without a jerk. */
		float Gently(float T)
		{
			return T * T * T * (T * (T * 6.f - 15.f) + 10.f);
		}
	}

	Shot Whole(const Framing& Above)
	{
		Shot Out;
		Out.Eye = Above.Eye;
		Out.At = {Above.Eye.X, Above.Eye.Y - std::tan(Above.Tilt) * Above.Eye.Z, 0.f};
		Out.Up = {0.f, -1.f, 0.35f};
		Out.FieldOfView = Above.FieldOfView;
		return Out;
	}

	Shot Between(const Shot& From, const Shot& To, float Share)
	{
		// Each second takes it so many times higher, not so many metres, which is what looks steady.
		const float Eased = Gently(Clamp(Share, 0.f, 1.f));
		const float Height = From.Eye.Z * std::pow(To.Eye.Z / From.Eye.Z, Eased);
		const float Whole_ = To.Eye.Z - From.Eye.Z;
		const float Risen = std::fabs(Whole_) > 1.f ? Clamp((Height - From.Eye.Z) / Whole_, 0.f, 1.f) : Eased;
		const float Across = Mix(Eased, Risen, 0.6f);
		Shot Out;
		Out.Eye = Mixed(From.Eye, To.Eye, Across);
		Out.Eye.Z = Height;
		Out.At = Mixed(From.At, To.At, Across);
		Out.Up = Mixed(From.Up, To.Up, Across);
		Out.FieldOfView = Mix(From.FieldOfView, To.FieldOfView, Risen);
		Out.Climbed = Mix(From.Climbed, To.Climbed, Risen);
		return Out;
	}

	Shot Stand(float Seconds, float Shape, const V2& Yours, float Yaw)
	{
		const float Wider = Clamp(Shape / (16.f / 9.f), 0.75f, 2.5f);
		const float Side = std::cos(Yaw) < 0.f ? -1.f : 1.f;
		// From the lane, with the crew behind it, and far enough back to leave room for what is written on both sides
		const float A = Yaw + Side * (0.46f + 0.16f * std::sin(Seconds * 0.11f));
		Shot Out;
		Out.Eye = {Yours.X + std::cos(A) * 6.6f, Yours.Y + std::sin(A) * 6.6f, 1.75f + 0.20f * std::sin(Seconds * 0.17f)};
		Out.At = {Yours.X, Yours.Y, 0.42f};
		Out.FieldOfView = 2.f * std::atan(std::tan(50.f * Pi / 360.f) * Wider) * 180.f / Pi;
		Out.Stop = 2.2f;
		Out.Climbed = 0.f;
		Out.Part = 1;
		return Out;
	}

	Shot Arrive(float Share, const Shot& End, float Shape, const V2& Yours, float Yaw, const V2& First, const V2& Last)
	{
		// A wide screen sees more at the sides, and a tall one is kept from losing them.
		const float Wider = Clamp(Shape / (16.f / 9.f), 0.75f, 2.5f);
		const auto Open = [Wider](float Degrees) { return 2.f * std::atan(std::tan(Degrees * Pi / 360.f) * Wider) * 180.f / Pi; };
		Shot Out;
		if (Share < AlongUntil)
		{
			// Past everybody from the back to the front, low, with the pit wall behind them. Always looking down enough to
			// keep the edge of the world out of it.
			const float T = Share / AlongUntil;
			const V2 Run = First - Last;
			const V2 Way = Run.Unit();
			const V2 By = Last + Run * (0.05f + 0.72f * T);
			Out.Eye = {By.X - Way.X * 0.6f, (First.Y + Last.Y) * 0.5f + 6.1f, 2.7f - 0.35f * T};
			const V2 Look = By + Way * 2.9f;
			Out.At = {Look.X, (First.Y + Last.Y) * 0.5f, 0.30f};
			Out.FieldOfView = Open(46.f);
			Out.Stop = 2.4f;
			Out.Climbed = 0.f;
			Out.Part = 0;
			return Out;
		}
		// In front of your kart and to one side, going round to the other shoulder.
		const float Near = Yaw + (std::cos(Yaw) < 0.f ? -1.f : 1.f) * 0.62f;
		const auto Round = [&](float T) {
			const float A = Near + (std::cos(Yaw) < 0.f ? -1.f : 1.f) * 0.75f * T;
			const float Far = 5.0f + 0.5f * T;
			return V3{Yours.X + std::cos(A) * Far, Yours.Y + std::sin(A) * Far, 1.75f + 0.25f * T};
		};
		if (Share < RoundUntil)
		{
			const float T = (Share - AlongUntil) / (RoundUntil - AlongUntil);
			Out.Eye = Round(T);
			Out.At = {Yours.X, Yours.Y, 0.42f};
			Out.FieldOfView = Open(40.f);
			Out.Stop = 2.0f;
			Out.Climbed = 0.f;
			Out.Part = 1;
			return Out;
		}

		// Up, starting on the near side of the track, so that up on the screen stays up all the way.
		const float T = (Share - RoundUntil) / (1.f - RoundUntil);
		Shot Low;
		Low.Eye = {Yours.X, Yours.Y + 6.5f, 4.2f};
		Low.At = {Yours.X, Yours.Y, 0.f};
		Low.Up = {0.f, -0.3f, 1.f};
		Low.FieldOfView = Open(44.f);
		Low.Climbed = 0.f;
		Out = Between(Low, End, T);
		Out.Stop = T < 0.35f ? 2.4f + 40.f * T : 0.f;
		Out.Part = 2;
		return Out;
	}
}
