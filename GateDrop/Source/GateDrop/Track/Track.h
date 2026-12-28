// The circuit: where it goes, how wide it is, its jumps and berms, and the land round it.
// A place on it is how far along (S, metres) and how far to the right of the middle (D). The start straight has S below 0,
// joins the lap at 0, and is only ridden once.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace moto
{
	struct Jump
	{
		std::string Name;
		std::string Kind; // Table, Double, Triple or Whoops
		float At = 0.f;   // where it starts, in metres into the lap
		float Height = 0.f;
		float Up = 0.f;
		float Flat = 0.f; // the top, or the gap
		float Down = 0.f;
		float Count = 1.f; // bumps, for whoops
		int Buses = 0;     // parked in the gap. Come up short and you ride over the roofs
		float Long() const;
		/** Height above the ground, T metres after it starts. */
		float Shape(float T, bool bBare = false) const; // bBare leaves out the buses
	};

	class Track
	{
	public:
		explicit Track(const Tuning& Tune);

		float Lap() const { return Length; }
		float Chute() const { return ChuteLength; }
		/** Where the finish line is, in metres into the lap. */
		float Finish() const { return FinishAt; }
		const std::vector<Jump>& Jumps() const { return AllJumps; }

		/** The middle of the track at ground level, facing along it. S may be any number of laps on. */
		Place Middle(float S) const;
		/** Metres to each side of the middle. */
		float Half(float S) const;
		/** How sharply it turns: 1 over the radius, more than 0 to the right. */
		float Bend(float S) const;
		/** 0 to 1: how much of a berm there is on the outside. */
		float Berm(float S) const;
		/** How high the ground is. */
		float Ground(float S, float D) const;
		/** The same, but what is under the buses instead of their roofs. */
		float Dirt(float S, float D) const;
		/** Whether there are whoops there, which a bike skims across the top of. */
		bool Whoops(float S) const;
		/** As fast as the corners and jumps allow, going by how a good rider would take them. */
		float Pace(float S) const;
		/** That place in the world. */
		V3 At(float S, float D, float Z) const;

		/** The land by itself, without the track. */
		float Land(float X, float Y) const;
		struct Near
		{
			float S = 0.f;
			float Away = 1e9f;
			bool Chute = false;
		};
		/** The nearest part of the track. Skip leaves out anything within that many metres along of Except. */
		Near Nearest(float X, float Y, float Except = 0.f, float Skip = 0.f) const;
		/** 0 to 1: how much of a canyon it is there. */
		float Canyon(float S) const;
		/** How far out to sea. Less than 0 is on land. */
		static float Offshore(float X, float Y);

	private:
		struct Sample
		{
			float X, Y, Tx, Ty, Bend, Base, Half, Jump, Bare, Berm, Pace;
		};
		float WallAt(float X, float Y, float Low) const;
		float BareLand(float X, float Y) const;
		float Read(float S, float Sample::*What) const;
		float JumpAt(float S, bool bBare) const;
		float Surface(float S, float D, float Sample::*Which) const;
		void FindPace(const Tuning& Tune);

		static constexpr float Step = 0.25f;
		std::vector<Sample> Samples; // the lap
		std::vector<Jump> AllJumps;
		float Length = 0.f;
		float ChuteLength = 0.f;
		float ChuteHalf = 0.f;
		float Usual = 0.f;
		float FinishAt = 0.f;
		float BermHeight = 0.f;
		float CanyonFrom = 0.f;
		float CanyonTo = 0.f;
		float CanyonHeight = 0.f;
		// Which samples are in each square, to find the nearest quickly.
		static constexpr float Cell = 24.f;
		int CellsX = 0;
		int CellsY = 0;
		float LowX = 0.f;
		float LowY = 0.f;
		std::vector<std::vector<int>> Grid;
	};
}
