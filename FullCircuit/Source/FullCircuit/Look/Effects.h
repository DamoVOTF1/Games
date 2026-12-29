// Tyre marks, smoke, dust, dirt and sparks. Works out where they are; World/Dirt draws them.
#pragma once

#include "Race/Race.h"

#include <array>
#include <vector>

namespace circuit
{
	/** A short stretch of tyre mark. */
	struct Mark
	{
		V3 At;
		V2 Slope; // of the ground there
		float Yaw = 0.f;
		float Long = 0.f;
		float Wide = 0.25f;
		float Dark = 0.f; // 0 is not there
	};

	enum class Speck
	{
		Smoke,
		Flash, // shines: sparks, and flames out of the exhaust
		Clod,
		Shard, // of somebody's bodywork
		Tyre, // out of a wall
		Kinds
	};

	struct Bit
	{
		Speck Kind = Speck::Smoke;
		V3 At;
		V3 Going;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 0.5f;
		float Grow = 0.f;
		float Turn = 0.f;
		float Strength = 1.f;
		V3 Colour{1.f, 1.f, 1.f};

		bool IsSolid() const { return Kind == Speck::Clod || Kind == Speck::Shard || Kind == Speck::Tyre; }
		/** How much of it can be seen now. */
		float Seen() const { return Strength * std::min(1.f, Age * 14.f) * Square(1.f - Age / Life); }
	};

	class Effects
	{
	public:
		static constexpr int MostMarks = 4096;
		static constexpr size_t MostBits = 520;

		Effects() : Marks(MostMarks) {}

		void Clear();
		void Update(float Dt, const Race& R);

		/** The oldest are drawn over by the newest. */
		std::vector<Mark> Marks;
		/** Which marks are different from last time. */
		std::vector<int> Changed;
		std::vector<Bit> Bits;

	private:
		void Add(const Bit& One);
		void Throw(Speck Kind, const V3& From, const V2& Going, float Wild, const V3& Colour, float Life);

		struct Trail
		{
			V2 From;
			bool bOn = false;
			float Due = 0.f; // smoke still owed
		};
		std::vector<std::array<Trail, 4>> Trails;
		struct Harm
		{
			std::array<float, static_cast<size_t>(Zone::Count)> Was{};
			float Due = 0.f;
		};
		std::vector<Harm> Harms;
		int Next = 0;
		Random Dice{9};
	};
}
