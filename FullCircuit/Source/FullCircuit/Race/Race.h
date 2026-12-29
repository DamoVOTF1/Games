// A race: who is in it, the start, cars hitting each other and the walls, laps and places.
#pragma once

#include "Cars/Car.h"
#include "Cars/Driver.h"
#include "Race/Marshals.h"
#include "Track/Barriers.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace circuit
{
	enum class Stage
	{
		Grid, // waiting
		Lights,
		Racing
	};

	enum class Happening
	{
		Light, // Amount is how many are on
		Go,
		Lap, // Amount is the time
		BestLap, // the quickest anybody has done in this race
		LastLap,
		Finished,
		Hit, // Amount is how hard, in metres a second
		YouHurt, // you broke something of theirs, and Amount is how much
		HurtYou, // the other way round
		Wall, // and More is how far the wall gave, in metres
		PitStop, // the crew starts
		PitDone,
		Fell, // a bit of somebody's bodywork came off
		RanOver, // somebody hit it
		ShiftUp,
		PutBack
	};

	struct Event
	{
		Happening What;
		int Who = 0;
		float Amount = 0.f;
		V2 At;
		float More = 0.f;
	};

	struct Entrant
	{
		std::string Name;
		std::string Short;
		V3 Body; // colours, from 0 to 1 as they look on a screen
		V3 Wing;
		Car Machine;
		Driver Brain;
		float Late = 0.f; // seconds to react to the lights

		float Gone = 0.f; // metres since the start line, less than 0 before it
		int Lap = 0; // how many are done
		float LapStart = 0.f;
		float LastLap = 0.f;
		float BestLap = 0.f;
		float FinishTime = 0.f;
		int Place = 1;
		/** Seconds behind whoever is leading, and behind whoever is next. */
		float Behind = 0.f;
		float Gap = 0.f;
		/** How the last lap compares with the best before it. Less than 0 is quicker. */
		float Better = 0.f;
		float PitLeft = 0.f; // seconds until the crew has finished
		float PitLong = 0.f; // out of this many
		int Stops = 0;
		float Stuck = 0.f;
		std::vector<float> Splits{}; // when it got to each bit of a lap, for the gaps
		std::array<float, 4> WasHurt{}; // to see when something breaks
		float Harmed = 0.f; // how much of it you broke by running into it
		float HarmedYou = 0.f; // and how much of yours it broke

		/** Driven on another computer, which says where it is. */
		bool bFar = false;
		/** How far from where it is said to be it is shown, which soon goes away. */
		V2 Astray{};
		float Twisted = 0.f;
		float Unheard = 0.f; // seconds since anything was said about it

		bool HasFinished() const { return FinishTime > 0.f; }
	};

	/** Where a race has got to. */
	struct Timing
	{
		Stage Now = Stage::Grid;
		int Lights = 0;
		float Wait = 0.f; // until something happens to the lights
		float Clock = 0.f;
	};

	/** What another computer says about a kart that it drives. */
	struct Word
	{
		V2 Where;
		V2 Going;
		float Yaw = 0.f;
		float YawRate = 0.f;
		float Gone = 0.f;
		float S = 0.f;
		float Steered = 0.f;
		float Revs = 0.f;
		float Roll = 0.f;
		float Pitch = 0.f;
		float Heave = 0.f;
		float Gas = 0.f;
		float Braking = 0.f;
		float Loose = 0.f;
		int Gear = 0;
		bool bReverse = false;
		std::array<float, 4> Damage{};
		std::array<float, 4> Wear{};
		std::array<float, 4> Slip{};
		int Lap = 0;
		int Stops = 0;
		float LapStart = 0.f;
		float LastLap = 0.f;
		float BestLap = 0.f;
		float FinishTime = 0.f;
		float PitLeft = 0.f;
		float PitLong = 0.f;
	};

	/** What makes a race in a career different from any other. Anything left empty is as it always is. */
	struct LineUp
	{
		struct Look
		{
			std::string Name;
			std::string Short;
			V3 Body;
			V3 Wing;
		};
		std::vector<Look> Looks; // who they are, yours first
		std::vector<int> Start; // from pole to the back
		std::vector<Parts> Fitted; // for each car, yours first
		std::vector<float> Pace; // how close each gets to the most its car can do. Yours is not used
		std::vector<float> Room; // how much each leaves you. 1 is usual, and less is closer
		std::array<float, 4> Damage{}; // what yours starts with
		std::array<float, 4> Wear{};
		/** How much of your damage the crew can put right in the pits. */
		float CrewMends = 1.f;
		int Many = 0; // how many race. 0 is as many as usual
		std::vector<int> Far; // the ones driven on another computer
		int Box = 0; // your place in the pits. Whoever would have had it gets yours
	};

	class Race
	{
	public:
		static constexpr float Tick = 1.f / 600.f;

		Race(const Tuning& Tune, const std::string& Area, const Track& On);

		/** Lines everybody up. Level is a section of Race.ini. Fitted is what every car is built with. */
		void Line(const std::string& Level, int Laps, uint32_t Seed, const Parts& Fitted = Parts());
		void Line(const std::string& Level, int Laps, uint32_t Seed, const LineUp& Who);
		/** Turns the lights on. */
		void Begin();
		/** Yours goes to car 0, unless somebody else is driving it. */
		void Advance(float Seconds, const Controls& Yours);
		/** Puts a car back in the middle of the track, facing the right way. */
		void PutBack(int Who);

		const Track& On() const { return Road; }

		// ---- With somebody on another computer
		Timing When() const { return {Now, Lights, Wait, Clock}; }
		/** Keeps time with theirs, which was right this many seconds ago. */
		void Keep(const Timing& Theirs, float Ago);
		/** Something about a kart that is driven there, which was right this many seconds ago. */
		void Heard(int Who, const Word& What, float Ago);
		/** The computer drives everything that was driven somewhere else from now on, here. */
		void TakeOver();
		/** Only that one. */
		void TakeOver(int Who);
		/** The lights and the clock are worked here from now on. */
		void Lead();
		/** Walls that karts driven here have run into since somebody last emptied this. */
		struct Knock
		{
			float S = 0.f;
			float D = 0.f;
			float Speed = 0.f;
			float Heavy = 1.f;
		};
		std::vector<Knock> Knocks;
		/** Karts driven there that one driven here has run into. */
		struct Shove
		{
			int Who = 0;
			V2 Local; // where it was hit: how far forward and how far right of its middle
			V2 Impulse;
			float In = 0.f; // how fast they came together
		};
		std::vector<Shove> Shoves;
		/** What has fallen off karts driven here. */
		std::vector<Litter> Fallen;
		void HeardLitter(Litter What);
		void HeardShove(const Shove& What);
		Barriers Walls;
		Marshals Crew;
		/** When a car got to somewhere, in metres from its first crossing of the line. */
		float WhenAt(const Entrant& E, float Gone) const;
		/** Nobody at the wheel of car 0 but the computer. */
		bool bWatching = false;
		Stage Now = Stage::Grid;
		int Lights = 0;
		float Clock = 0.f; // since the lights went out
		int Laps = 5;
		std::vector<Entrant> Cars;
		std::vector<int> Order;
		std::vector<Event> Events;
		float Quickest = 0.f;

		bool HaveAllFinished() const { return Done >= static_cast<int>(Cars.size()); }

	private:
		void Step(const Controls& Yours);
		void HitWalls(int Who);
		void HitPitWall(int Who);
		void Pit(int Who, Controls& Hands_);
		void Bump(int Who, const V2& Point, const V2& Out, const V2& Way, float Bounce, float Scrape);
		void HitEachOther(int A, int B);
		/** Pushes one of them, or says that it should be. Says how much worse for it that is. */
		float Shoved(int Who, const V2& Local, const V2& Impulse, float In);
		void Count(int Who, float Before);
		void Split(Entrant& E);
		void Drops(int Who);
		void RunOver(int Who);
		void Coast(Entrant& E);
		void Rank();

		const Tuning& Tune;
		const std::string Area;
		const Track& Road;
		Random Dice{1};
		float CrewMends = 1.f;
		std::vector<Controls> Hands;
		std::vector<float> Quiet; // seconds until each may report another knock
		float Spare = 0.f;
		float Wait = 0.f;
		float StuckAfter = 2.5f;
		int Ticks = 0;
		int Done = 0;
		bool bFollows = false; // somebody else works the lights
	};
}
