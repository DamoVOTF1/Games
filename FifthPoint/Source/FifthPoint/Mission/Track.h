// The line a formation flies along: a smooth curve through some points, with a speed at each.
#pragma once

#include "Rules/Basics.h"

#include <vector>

namespace fp
{
	class Track
	{
	public:
		struct Point
		{
			V3 At;
			float Speed = 60.f;
		};

		void Build(const std::vector<Point>& Points);
		bool IsEmpty() const { return Bits.size() < 2; }
		float Length() const { return IsEmpty() ? 0.f : Step * static_cast<float>(Bits.size() - 1); }
		/** So many metres along: which way it goes there, leaning into the turns. Before the start and after the end it goes straight on. */
		Place At(float Along) const;
		float Speed(float Along) const;
		/** How far along the nearest part of it is, looking only that far either side of a guess. */
		float Nearest(const V3& To, float Guess, float Far) const;
		/** How far along one of the points is. The first is 0. */
		float Corner(int Which) const;

	private:
		static constexpr float Step = 8.f;
		V3 Spot(float Along) const;
		std::vector<Point> Bits;      // every Step metres
		std::vector<float> Corners;
	};
}
