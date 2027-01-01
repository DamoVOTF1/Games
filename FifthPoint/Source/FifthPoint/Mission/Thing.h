// Something in space besides the player: a ship, a station, a rock, or something to shoot at.
#pragma once

#include "Flight/Walls.h"
#include "Rules/Basics.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace fp
{
	/** Where a ship was hit, as whoever is in it would say. Middle is from above or below. */
	enum class Part { Nose, Tail, Left, Right, Middle, Count };
	inline Part PartOf(const Place& Ship, const V3& At)
	{
		const V3 In = Ship.InsideWay(At - Ship.At);
		const float X = std::fabs(In.X), Y = std::fabs(In.Y) * 1.15f, Z = std::fabs(In.Z);
		return X >= Y && X >= Z ? (In.X > 0.f ? Part::Nose : Part::Tail) : Y >= Z ? (In.Y > 0.f ? Part::Right : Part::Left) : Part::Middle;
	}

	struct Thing
	{
		std::string Name;   // what the display calls it
		std::string Id;     // its section in the file, without "Thing "
		std::string Model;
		std::string Kind;   // what sort of ship that is, in words
		std::string Badge;  // a part with its name on it, for one of several ships that are otherwise the same
		Place Now;
		V3 Going;
		float Long = 10.f;  // metres
		float Plume = 0.f;  // how hard its engines are working, 0 to 1
		bool bShown = true; // whether it is on the display
		bool bHere = true;  // whether it has arrived yet

		enum class Ways { Still, Drift, Route, Lead, Wing, Round, Parked, Turning, Emerge, Post, Bomber, Torpedo, Ferry } Does = Ways::Still;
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
		bool bStall = false; // still in its stall in the bay, or on its way out of it
		int Bay = 0;         // which stall is its own, counting from 1
		float Lift = 0.f;    // off the floor: 0 to 1
		float Gone = 0.f;    // how far along the way out it is, and how fast it is going there
		float Pace = 0.f;
		float Gear = 0.f;    // its landing gear: 0 is folded away, and 1 is down and locked

		// ---- Taking somebody from one ship to another. It goes with the wing in between
		enum class Trip { Aboard, Leaving, With, Going, Docking, There } Stage = Trip::Aboard;
		int Host = -1;       // the ship it is for, and the place in it
		Place Berth;
		Place Began;         // where it was when the way in began
		float InStage = 0.f;

		// ---- A torpedo on its way
		V3 Aim;              // the place it is going for, inside the ship it is going for
		float Trail = 0.f;   // seconds since it last left some of its trail behind
		int Loose = 0;       // for a bomber: how many it has let go

		// ---- Being shot at
		bool bMark = false;  // there is something left to do to it
		int Hits = 0, Need = 0;
		int Parts[static_cast<int>(Part::Count)] = {};   // the same hits, by where they were
		int Last = -1;       // and where the last one was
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
		float Think = 0.f, Trigger = 0.f, Rocket = 0.f, Dodge = 0.f, Idle = 0.f;
		V3 Jink;
	};
}
