// What damage looks like: how far each piece of bodywork has been pushed out of place, how scraped it is, and whether it is still on.
#pragma once

#include "Cars/Car.h"

#include <array>

namespace circuit
{
	struct Panel
	{
		V3 Pivot; // what it hangs from, from the middle of the kart
		V3 Move;
		float Yaw = 0.f; // Unreal's ways round: right, nose up, and right side down
		float Pitch = 0.f;
		float Roll = 0.f;
		float Shade = 1.f; // of its paint
		bool bGone = false;
	};

	/** One for each Zone, in the same order. Clock makes the loose ones rattle. */
	std::array<Panel, static_cast<size_t>(Zone::Count)> Panels(const Car& Which, float Clock);
	/** A panel this broken falls off. */
	constexpr float FallsOff = 0.90f;
}
