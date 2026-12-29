// What a bridge is made of: the deck, its sides, what holds it up and the walls it rests on. Flat pieces with a colour each, for whatever draws them.
#pragma once

#include "Track/Track.h"

#include <array>
#include <vector>

namespace circuit
{
	/** Four corners, going round so that the front is on the left of the way round as seen from in front, a colour as it looks on a screen, and how rough it is. */
	struct Slab
	{
		std::array<V3, 4> At;
		V3 Colour;
		float Rough = 0.9f;
	};

	/** Every bridge on a circuit. Paint is for the stripe along the sides. */
	std::vector<Slab> BuildBridges(const Track& On, const V3& Paint);
}
