// Small maths used by everything that does not need Unreal.
//
// Directions are Unreal's, seen from above with the top of the screen as north: X goes right across the screen, Y goes
// down it, Z comes up out of the ground. Turning right (clockwise) is positive. Distances are metres.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace circuit
{
	constexpr float Pi = 3.14159265358979f;
	constexpr float Gravity = 9.81f;

	struct V2
	{
		float X = 0.f;
		float Y = 0.f;

		V2 operator+(const V2& O) const { return {X + O.X, Y + O.Y}; }
		V2 operator-(const V2& O) const { return {X - O.X, Y - O.Y}; }
		V2 operator*(float S) const { return {X * S, Y * S}; }
		V2& operator+=(const V2& O) { X += O.X; Y += O.Y; return *this; }
		V2& operator-=(const V2& O) { X -= O.X; Y -= O.Y; return *this; }
		float Dot(const V2& O) const { return X * O.X + Y * O.Y; }
		float Cross(const V2& O) const { return X * O.Y - Y * O.X; }
		float Length() const { return std::sqrt(X * X + Y * Y); }
		/** A quarter turn to the right. */
		V2 Right() const { return {-Y, X}; }
		V2 Unit() const
		{
			const float L = Length();
			return L > 1e-6f ? V2{X / L, Y / L} : V2{1.f, 0.f};
		}
	};

	struct V3
	{
		float X = 0.f;
		float Y = 0.f;
		float Z = 0.f;
	};

	inline V2 Facing(float Yaw) { return {std::cos(Yaw), std::sin(Yaw)}; }
	inline float Clamp(float V, float Low, float High) { return V < Low ? Low : V > High ? High : V; }
	inline float Mix(float A, float B, float T) { return A + (B - A) * T; }
	inline float Sign(float V) { return V < 0.f ? -1.f : 1.f; }
	inline float Square(float V) { return V * V; }
	/** 0 below Low, 1 above High, and smooth between. */
	inline float Smooth(float Low, float High, float V)
	{
		const float T = Clamp((V - Low) / (High - Low), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
	/** An angle between minus and plus half a turn. */
	inline float Wrap(float A)
	{
		A = std::fmod(A + Pi, 2.f * Pi);
		return A < 0.f ? A + Pi : A - Pi;
	}
	/** Moves towards something at the same pace whatever the frame rate. */
	inline float Ease(float From, float To, float Rate, float Dt) { return To + (From - To) * std::exp(-Rate * Dt); }
	/** Moves towards something by no more than Most. */
	inline float Towards(float From, float To, float Most) { return From + Clamp(To - From, -Most, Most); }

	/** The same numbers every time for the same seed. */
	class Random
	{
	public:
		explicit Random(uint32_t Seed = 1) : State(Seed * 2654435761u + 0x9E3779B9u) {}

		float Next()
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			return static_cast<float>(State >> 8) / 16777216.f;
		}
		float In(float Low, float High) { return Low + (High - Low) * Next(); }

	private:
		uint32_t State;
	};
}
