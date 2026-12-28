// Small maths used everywhere in the rules. No Unreal types in here.
// Metres. X is east, Y is south and Z is up, so right of (x, y) is (-y, x), the way Unreal has it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace moto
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
		Place operator*(const Place& In) const { return {Point(In.At), Way(In.X), Way(In.Y), Way(In.Z)}; }
	};

	/** Faces along Forward, with its top as near to Up as that allows. */
	inline Place Facing(const V3& At, const V3& Forward, const V3& Up = {0.f, 0.f, 1.f})
	{
		Place P;
		P.At = At;
		P.X = Forward.Unit();
		P.Y = Cross(Up, P.X).Unit();
		P.Z = Cross(P.X, P.Y);
		return P;
	}

	/** Turned about its own axes, in radians: to the right, nose up, and leaning over to the right. */
	inline Place Turned(float Yaw, float Pitch, float Roll, const V3& At = {})
	{
		const float Cy = std::cos(Yaw), Sy = std::sin(Yaw), Cp = std::cos(Pitch), Sp = std::sin(Pitch), Cr = std::cos(Roll), Sr = std::sin(Roll);
		Place P;
		P.At = At;
		P.X = {Cp * Cy, Cp * Sy, Sp};
		const V3 Side{-Sy, Cy, 0.f};
		const V3 Top = Cross(P.X, Side);
		P.Y = Side * Cr - Top * Sr;
		P.Z = Top * Cr + Side * Sr;
		return P;
	}

	inline float Clamp(float A, float Low, float High) { return std::max(Low, std::min(High, A)); }
	inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }
	inline V3 Lerp(const V3& A, const V3& B, float T) { return A + (B - A) * T; }
	inline float Smooth(float Low, float High, float A)
	{
		const float T = Clamp((A - Low) / (High - Low), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
	/** Goes from A towards B, faster the further off it is, whatever the frame rate. */
	inline float Ease(float A, float B, float Speed, float Dt) { return B + (A - B) * std::exp(-Speed * Dt); }
	inline float Wrap(float Angle) { return std::atan2(std::sin(Angle), std::cos(Angle)); }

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
		int Pick(int Count) { return static_cast<int>(Next() % static_cast<uint32_t>(Count)); }

	private:
		uint32_t State;
	};

	/** Smooth noise from -1 to 1, with lumps about 1 across. */
	float Noise(float X, float Y, uint32_t Seed = 0);
	/** Several sizes of it on top of each other. */
	float Fractal(float X, float Y, int Octaves, uint32_t Seed = 0);
}
