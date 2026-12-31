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

		enum class Ways { Still, Drift, Route, Lead, Wing, Round, Parked, Turning, Emerge, Post } Does = Ways::Still;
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

		Place Rest;         // where it belongs: the place it waits at, where it comes to a stop, or where it is in its parent
		float From = 0.f;   // coming out of subspace: how far back the way out is, and how long it takes to slow down
		float Slow = 1.f;
		bool bWaits = false; // not here until a step says so

		// ---- Being shot at
		bool bMark = false;  // there is something left to do to it
		int Hits = 0, Need = 0;
		float Hull = 100.f;
		float Struck = 9.f;  // seconds since it was last hit

		// ---- Fighting. Team is 0 for whoever is not
		int Team = 0;
		float Skill = 0.5f;
		bool bOut = false;   // it would have been destroyed
		int Kills = 0;
		int Foe = -2;        // which thing it is after: -1 is the player, and -2 is nobody
		int Rockets = 0;
		int Rounds = 0;      // left in this burst
		float Think = 0.f, Trigger = 0.f, Rocket = 0.f, Dodge = 0.f;
		V3 Jink;
	};
}
