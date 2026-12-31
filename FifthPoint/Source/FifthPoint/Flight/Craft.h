// How a small ship flies. It turns like an aeroplane and drifts like a spaceship, a little.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

namespace fp
{
	/** What the pilot is doing. Each from -1 to 1 unless it says otherwise. */
	struct Hands
	{
		float Right = 0.f;  // nose to the right
		float Up = 0.f;     // nose up
		float Lean = 0.f;   // right wing down
		float Side = 0.f;   // the whole ship to the right, without turning
		float Power = 0.f;  // throttle being opened or closed
		int Set = -1;       // throttle put straight to so many tenths
		bool bBurn = false;
		bool bDrift = false; // engines off, and keep going the way it was going
		bool bMatch = false; // pressed the key that matches the leader's speed, or lets go of it
		bool bForm = false;  // pressed the key that has the computer hold the formation, or let go of it
		bool bGun = false;
		bool bMissile = false;
		bool bNext = false;  // the next target
		bool bNear = false;  // the nearest one
		bool bWho = false;   // whoever is after the player
	};

	/** The numbers for one kind of ship, from Flight.ini. */
	struct Handling
	{
		float Cruise = 120.f, Burn = 320.f, Gain = 0.7f, BurnGain = 1.4f, Grip = 1.6f;
		float TurnRate = 0.9f, PitchRate = 1.0f, RollRate = 2.2f, Answer = 4.f;
		float Slide = 45.f, SlideGain = 2.6f, Jets = 90.f;   // sideways: how fast, and how quickly it gets there
		float BurnFor = 12.f, BurnBack = 9.f;
		float Radius = 4.f;

		void Read(const Tuning& Tune, const std::string& Ship);
	};

	struct Craft
	{
		Place Now;
		V3 Going;            // metres a second
		V3 Spin;             // radians a second: right, up, lean
		V3 Twist, Push;      // how fast those are changing, in its own axes: what the jets are being asked for
		float Throttle = 0.f;
		float Fuel = 1.f;    // for the burner
		bool bBurning = false;
		bool bDry = false;   // burnt out, and waiting for some to come back
		/** No faster than this, when somebody else has the throttle. */
		float Limit = 1e9f;
		/** Holding this speed to stay with somebody, burner and all. Less than 0 when flying by hand. */
		float Hold = -1.f;

		float Speed() const { return Going.Length(); }
		void Fly(const Handling& Is, const Hands& Do, float Dt);
	};
}
