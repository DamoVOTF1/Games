// The lie of the land: how high it is everywhere. Each corner of a circuit says how high it is, the road climbs and falls between them and leans into its
// bends, and the ground in between goes from one bit of road to the next in steep banks. Everything else asks this: the physics, the ground you
// see, and whatever stands on it.
#pragma once

#include "Rules/Maths.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace circuit
{
	/** A place on the road, which the ground has to go through. */
	struct RoadPoint
	{
		V2 At;
		V2 Right;
		float Left = 0.f; // how far the road and what is beside it goes each way
		float Rightward = 0.f;
		float High = 0.f;
		float Bank = 0.f; // how much it climbs for each metre to the right
	};

	class Land
	{
	public:
		Land() = default;
		Land(const Tuning& Tune, const std::string& Area, const std::vector<RoadPoint>& Road);

		/** Metres above where the start is. */
		float Height(const V2& P) const;
		/** How much it climbs for each metre along X and along Y. */
		V2 Slope(const V2& P) const;
		V3 On(const V2& P, float Up = 0.f) const { return {P.X, P.Y, Height(P) + Up}; }
		/** The lowest it gets under something this long and this wide, which is where a building has to stand. */
		float Lowest(const V2& P, float Yaw, float HalfLong, float HalfWide) const;

		/** Digs it out at one place, if it is higher than this. */
		void Lower(const V2& P, float Most);

		/** How far out it goes. Past that it stays as high as it was. */
		static constexpr int Across = 230;
		static constexpr int Deep = 170;

	private:
		float At(int X, int Y) const;

		std::vector<float> Grid; // every metre
	};
}
