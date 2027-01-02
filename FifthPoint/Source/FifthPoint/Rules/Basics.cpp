#include "Rules/Basics.h"

namespace fp
{
	static Place Squared(const Place& P)
	{
		// Turning it a little every frame lets small errors build up, so its axes are put back at right angles.
		Place Out;
		Out.At = P.At;
		Out.X = P.X.Unit();
		Out.Y = (P.Y - Out.X * Dot(P.Y, Out.X)).Unit();
		Out.Z = Cross(Out.X, Out.Y);
		return Out;
	}

	Place Turned(const Place& P, float Right, float Up, float Lean)
	{
		const auto Spin = [](V3& A, V3& B, float Angle) {
			const V3 Was = A;
			A = A * std::cos(Angle) + B * std::sin(Angle);
			B = B * std::cos(Angle) - Was * std::sin(Angle);
		};
		Place Out = P;
		Spin(Out.X, Out.Y, Right);
		Spin(Out.X, Out.Z, Up);
		Spin(Out.Y, Out.Z, -Lean);
		return Squared(Out);
	}

	Place Blend(const Place& A, const Place& B, float T)
	{
		Place Out;
		Out.At = Lerp(A.At, B.At, T);
		Out.X = Lerp(A.X, B.X, T);
		Out.Y = Lerp(A.Y, B.Y, T);
		if (Out.X.Length() < 1e-3f)
		{
			Out.X = A.X + A.Y * 0.01f;
		}
		return Squared(Out);
	}

	float Glance(float Now, int Who)
	{
		constexpr float Every = 6.5f;
		const float At = Now / Every + static_cast<float>(Who % 17) * 0.37f;
		const float Turn = std::floor(At);
		Random Dice(static_cast<uint32_t>(Turn + 1000.f) * 31u + static_cast<uint32_t>(Who));
		if (Dice.Share() > 0.55f)
		{
			return 0.f;
		}
		const float Long = Dice.In(1.0f, 2.1f);
		const float For = (At - Turn) * Every - Dice.In(0.4f, Every - Long - 0.4f);
		return 2.f * Smooth(0.f, 0.34f, For) * (1.f - Smooth(Long - 0.34f, Long, For));
	}
}
