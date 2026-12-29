// The close view: from one side and above, over about a third of the circuit, and always looking up the road from your kart.
#pragma once

#include "Look/Arrival.h"
#include "Track/Track.h"

namespace circuit
{
	class Car;

	class Chase
	{
	public:
		/** Reads how it should look, from Camera.ini. */
		explicit Chase(const Tuning& Tune);

		/** Goes straight to where it belongs. */
		void Jump(const Car& Mine, const Track& On);
		/** Moves on by Dt seconds. Shape is the width of the screen for a height of 1. */
		void Follow(float Dt, const Car& Mine, const Track& On);
		Shot Look(float Shape) const;

		/** Which way the camera faces along the ground. Up on the screen. */
		V2 Facing_() const { return Facing(Heading); }
		/** The way from the top of something to the bit of ground it hides, for each metre it is tall. */
		static V2 Hides(const Tuning& Tune);

	private:
		V2 Wanted(const Car& Mine, const Track& On) const;
		float Level(const Track& On, const Car& Mine) const;

		float Heading;
		float Tilt;
		float Lens;
		float Wide;
		float WiderFast;
		float Ahead;
		float AheadTime;
		float Lead;
		float Settle;

		V2 At;
		V2 Moving;
		float High = 0.f; // of the ground it looks at
		float Fast = 0.f;
	};
}
