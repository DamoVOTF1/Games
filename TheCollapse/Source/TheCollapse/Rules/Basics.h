// Small building blocks shared by all the rules code. No Unreal types in here.
#pragma once

#include <string>
#include <cmath>
#include <cstdint>
#include <random>

namespace collapse
{
	struct Vec
	{
		float X = 0.f;
		float Y = 0.f;

		Vec operator+(Vec O) const { return {X + O.X, Y + O.Y}; }
		Vec operator-(Vec O) const { return {X - O.X, Y - O.Y}; }
		Vec operator*(float S) const { return {X * S, Y * S}; }
		float Dot(Vec O) const { return X * O.X + Y * O.Y; }
		float Length() const { return std::sqrt(X * X + Y * Y); }
		Vec Unit() const
		{
			const float L = Length();
			return L > 1e-5f ? Vec{X / L, Y / L} : Vec{};
		}
	};

	/** Seeded random numbers that give the same result on every platform. */
	class Random
	{
	public:
		explicit Random(uint32_t Seed = 1) : Engine(Seed) {}

		/** 0 up to but not including 1. */
		float Unit() { return static_cast<float>(Engine() >> 8) / 16777216.f; }
		float Range(float Low, float High) { return Low + (High - Low) * Unit(); }
		/** Low to High, both included. */
		int Int(int Low, int High)
		{
			return High <= Low ? Low : Low + static_cast<int>(Engine() % static_cast<uint32_t>(High - Low + 1));
		}
		bool Chance(float Probability) { return Unit() < Probability; }

	private:
		std::mt19937 Engine;
	};

	enum class Biome : uint8_t { Stone, Ice, Lava };

	/** "a Miner", but "an Archer". */
	inline std::string WithA(const std::string& Word)
	{
		return (!Word.empty() && std::string("AEIOUaeiou").find(Word[0]) != std::string::npos ? "an " : "a ") + Word;
	}
}
