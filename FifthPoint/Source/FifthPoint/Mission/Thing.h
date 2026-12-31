// Something in space besides the player: a ship, a station, a rock, or something to shoot at.
#pragma once

#include "Flight/Walls.h"
#include "Rules/Basics.h"

#include <memory>
#include <string>
#include <vector>

namespace fp
{
	struct Thing
	{
		std::string Name;   // what the display calls it
		std::string Id;     // its section in the file, without "Thing "
		std::string Model;
		Place Now;
		V3 Going;
		float Long = 10.f;  // metres
		float Plume = 0.f;  // how hard its engines are working, 0 to 1
		bool bShown = true; // whether it is on the display
		bool bHere = true;  // whether it has arrived yet

		enum class Ways { Still, Drift, Route, Lead, Wing, Round, Parked, Turning, Emerge } Does = Ways::Still;
		std::vector<V3> Route;
		float Speed = 0.f;
		float Along = 0.f;
		V3 Slot;            // where in the formation, or in its parent
		float Wide = 0.f;
		int Parent = -1;
		float Age = 0.f;
		float Lean = 0.f;
		std::shared_ptr<Walls> Solid;

		// ---- How it is being pushed about, which is what its jets are for. In its own axes
		V3 Spin;            // radians a second: right, up, lean
		V3 Twist;           // how fast that is changing
		V3 Push;            // metres a second, every second

		/** Where it is, and what it does, on each side of the jump, if the mission has one. */
		struct Stay
		{
			bool bIn = false;
			bool bWaits = false;   // not until a step says so
			Place Now;
			Ways Does = Ways::Still;
		};
		Stay Stays[2];

		// ---- Being shot at
		bool bMark = false;  // there is something left to do to it
		int Hits = 0, Need = 0;
		float Hull = 100.f;
		float Struck = 9.f;  // seconds since it was last hit
	};
}
