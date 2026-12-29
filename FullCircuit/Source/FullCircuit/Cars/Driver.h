// A rival. It uses the same car and the same three controls as you do, and gets no help from the race.
#pragma once

#include "Cars/Car.h"

#include <vector>

namespace circuit
{
	/** How fast a car can be going at each place, if whoever drives it uses this much of what it can do. */
	class Plan
	{
	public:
		Plan(const Track& On, const Spec& Made, float Fuel, float Pace);
		float SpeedAt(float S) const;
		/** How long a lap takes at those speeds. */
		float LapTime() const { return Time; }

	private:
		std::vector<float> Speeds;
		float Lap = 1.f;
		float Time = 0.f;
	};

	class Driver
	{
	public:
		Driver(const Track& On, const Spec& Made, float Pace, float Wander, uint32_t Seed);

		/** Who is where, for keeping out of each other's way. */
		struct Other
		{
			float Ahead; // metres along the track, less than 0 behind
			float D;
			float Speed;
			float Room = 1.f; // how much to leave them. Less than 1 is closer than most would dare
		};
		Controls Drive(const Car& Me, const Track& On, const std::vector<Other>& Others, float Dt);
		/** Takes it easy, for after the finish. */
		bool bCruising = false;
		/** Going to the pits, for this box, next time round. */
		bool bPitting = false;
		int Box = 0;
		/** How much it leaves you, which is less from somebody who does not like you. */
		float RoomForYou = 1.f;
		/** The crew has finished, so it can go. */
		bool bServed = false;
		/** How fast it would go round by itself. */
		const Plan& Speeds() const { return Fast; }

	private:
		/** Where across the track to be in the pit lane, and how fast. False if it is not there yet. */
		bool PitPlan(const Track& On, const Car& Me, float S, float& D, float& Speed) const;

		Plan Fast;
		float Wander;
		float Aim = 0.f; // where across the track it is trying to be
		float Aside = 0.f; // how far that is from the best line
		float Phase;
		float Clock = 0.f;
		bool bStarted = false;
	};
}
