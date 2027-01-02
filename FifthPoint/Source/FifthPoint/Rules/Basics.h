// Small maths used everywhere in the rules. No Unreal types in here.
// Metres. X is forwards, Y right and Z up, the way Unreal has it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fp
{
	constexpr float Pi = 3.14159265f;

	struct V3
	{
		float X = 0.f;
		float Y = 0.f;
		float Z = 0.f;

		V3 operator+(const V3& B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
		V3 operator-(const V3& B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
		V3 operator*(float S) const { return {X * S, Y * S, Z * S}; }
		V3 operator-() const { return {-X, -Y, -Z}; }
		float Length() const { return std::sqrt(X * X + Y * Y + Z * Z); }
		V3 Unit() const
		{
			const float L = Length();
			return L > 1e-6f ? *this * (1.f / L) : V3{1.f, 0.f, 0.f};
		}
	};

	inline float Dot(const V3& A, const V3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline V3 Cross(const V3& A, const V3& B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }

	/** Where something is and which way it faces: X forwards, Y right, Z up. */
	struct Place
	{
		V3 At;
		V3 X{1.f, 0.f, 0.f};
		V3 Y{0.f, 1.f, 0.f};
		V3 Z{0.f, 0.f, 1.f};

		V3 Point(const V3& P) const { return At + X * P.X + Y * P.Y + Z * P.Z; }
		V3 Way(const V3& P) const { return X * P.X + Y * P.Y + Z * P.Z; }
		/** The other way: somewhere in the world, as this sees it. */
		V3 Inside(const V3& P) const { return InsideWay(P - At); }
		V3 InsideWay(const V3& P) const { return {Dot(P, X), Dot(P, Y), Dot(P, Z)}; }
		Place operator*(const Place& In) const { return {Point(In.At), Way(In.X), Way(In.Y), Way(In.Z)}; }
	};

	/** Faces along Forward, with its top as near to Up as that allows. */
	inline Place Facing(const V3& At, const V3& Forward, const V3& Up = {0.f, 0.f, 1.f})
	{
		Place P;
		P.At = At;
		P.X = Forward.Unit();
		const V3 Side = Cross(Up, P.X);
		P.Y = Side.Length() > 1e-4f ? Side.Unit() : Cross(V3{1.f, 0.f, 0.f}, P.X).Unit();
		P.Z = Cross(P.X, P.Y);
		return P;
	}

	/** Turned a little about its own axes, in radians: nose to the right, nose up, and right wing down. */
	Place Turned(const Place& P, float Right, float Up, float Lean);

	// Written out, and not as a max of a min. The Windows compiler loses the inner one of those when it is fitted into a longer line,
	// and then reads from nowhere: v0.003 stopped as soon as it was opened because of it.
	inline float Clamp(float A, float Low, float High) { return A > Low ? (A < High ? A : High) : Low; }
	inline int Within(int A, int Low, int High) { return A > Low ? (A < High ? A : High) : Low; }
	inline float Sq(float A) { return A * A; }
	inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }
	inline V3 Lerp(const V3& A, const V3& B, float T) { return A + (B - A) * T; }
	inline float Smooth(float Low, float High, float A)
	{
		const float T = Clamp((A - Low) / (High - Low), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
	/** Goes from A towards B, faster the further off it is, whatever the frame rate. */
	inline float Ease(float A, float B, float Speed, float Dt) { return B + (A - B) * std::exp(-Speed * Dt); }
	inline V3 Ease(const V3& A, const V3& B, float Speed, float Dt) { return B + (A - B) * std::exp(-Speed * Dt); }
	/** Part of the way from facing one way to facing another. */
	Place Blend(const Place& A, const Place& B, float T);

	/** How far somebody on the display is looking away from us: 0 is at us, and 2 is right off the screen. They do it now and again, and not for long.
	    Who is any number that is theirs, so that two of them do not do it together. */
	float Glance(float Now, int Who);

	class Random
	{
	public:
		explicit Random(uint32_t Seed = 1) : State(Seed * 2654435761u + 1u) {}
		uint32_t Next()
		{
			State += 0x9E3779B9u;
			uint32_t Z = State;
			Z = (Z ^ (Z >> 16)) * 0x85EBCA6Bu;
			Z = (Z ^ (Z >> 13)) * 0xC2B2AE35u;
			return Z ^ (Z >> 16);
		}
		float Share() { return static_cast<float>(Next() >> 8) / 16777216.f; }
		float In(float Low, float High) { return Low + (High - Low) * Share(); }
		V3 Way()
		{
			const float Z = In(-1.f, 1.f);
			const float A = In(0.f, 2.f * Pi);
			const float R = std::sqrt(std::max(0.f, 1.f - Z * Z));
			return {R * std::cos(A), R * std::sin(A), Z};
		}

	private:
		uint32_t State;
	};
}
