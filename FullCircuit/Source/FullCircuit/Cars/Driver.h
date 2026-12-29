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
			float Drift = 0.f; // how fast it is moving across, to the right
		};
		/** Something to go round: bits of bodywork, or somebody who has stopped. */
		struct Hazard
		{
			float Ahead;
			float D;
			float Half; // how far it reaches each way
		};
		Controls Drive(const Car& Me, const Track& On, const std::vector<Other>& Others, float Dt, const std::vector<Hazard>& Hazards = {});
		/** What the marshals are showing it: trouble ahead, so no passing, and somebody a lap ahead to let by. */
		bool bYellow = false;
		bool bBlue = false;
		/** How hard it is to get past, and how late it brakes to get past somebody else. From 0 to 1. */
		float Bold = 0.5f;
		/** How often it gets a corner wrong, for each one. Somebody right behind makes it worse. */
		float Slips = 0.f;
		/** What it is doing about the others, for finding out why. */
		enum class Mind
		{
			Free,
			Follows, // behind somebody, out of the wind
			Passes,
			Defends,
			Yields
		};
		Mind Doing() const { return Thinks; }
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
		float Skill = 1.f; // of the speed that there is grip for
		Random Dice{1};
		float Wrong = 0.f; // how much too fast it is going into this corner, because it got it wrong
		float WrongFor = 0.f;
		float Runs = 0.f; // which side it runs out to when it does
		bool bSpins = false; // or the back steps out instead
		float WasTo = 0.f;
		float Aside = 0.f; // how far where it is trying to be is from the best line
		Mind Thinks = Mind::Free;
		float Side = 0.f; // which side of somebody it is going past on, or 0
		float Kept = 0.f; // seconds since it made up its mind
		float Shut = 0.f; // where across the track it has moved to, to close the door
		bool bShut = false; // already moved for this corner, and once is all you get
		float Phase;
		float Clock = 0.f;
		bool bStarted = false;
	};
}
