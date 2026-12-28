// Small building blocks shared by all the rules code. No Unreal types in here.
#pragma once

#include <string>
#include <cmath>
#include <cstdint>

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
	/** The Mersenne twister, like std::mt19937, but ours, so that it is a plain lump of memory that can be sent to somebody. */
	struct Twister
	{
		static constexpr int Size = 624;
		uint32_t State[Size];
		int At = Size;

		explicit Twister(uint32_t Seed)
		{
			State[0] = Seed;
			for (int I = 1; I < Size; ++I)
			{
				State[I] = 1812433253u * (State[I - 1] ^ (State[I - 1] >> 30)) + static_cast<uint32_t>(I);
			}
		}

		uint32_t operator()()
		{
			if (At >= Size)
			{
				for (int I = 0; I < Size; ++I)
				{
					const uint32_t Y = (State[I] & 0x80000000u) | (State[(I + 1) % Size] & 0x7FFFFFFFu);
					State[I] = State[(I + 397) % Size] ^ (Y >> 1) ^ (Y & 1u ? 0x9908B0DFu : 0u);
				}
				At = 0;
			}
			uint32_t Y = State[At++];
			Y ^= Y >> 11;
			Y ^= (Y << 7) & 0x9D2C5680u;
			Y ^= (Y << 15) & 0xEFC60000u;
			return Y ^ (Y >> 18);
		}
	};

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
		friend struct Fields;
		Twister Engine;
	};

	enum class Biome : uint8_t { Stone, Ice, Lava };

	/** "a Miner", but "an Archer". */
	inline std::string WithA(const std::string& Word)
	{
		return (!Word.empty() && std::string("AEIOUaeiou").find(Word[0]) != std::string::npos ? "an " : "a ") + Word;
	}
}
