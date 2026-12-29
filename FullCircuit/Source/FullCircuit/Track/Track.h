// A circuit: where it goes, how wide it is, what is beside it and where the walls are.
//
// A place on it is S, how far round from the start line, and D, how far to the right of the middle.
#pragma once

#include "Rules/Maths.h"
#include "Rules/Tuning.h"
#include "Track/Land.h"

#include <string>
#include <vector>

namespace circuit
{
	enum class Ground
	{
		Tarmac,
		Kerb,
		Grass,
		Gravel,
		Paved // run-off that has been painted, which is nearly as good as the track
	};

	/** What a wheel is on. */
	struct Surface
	{
		Ground Kind = Ground::Tarmac;
		float Grip = 1.f;
		float Drag = 0.f; // part of the weight on the wheel that holds it back
		float Rough = 0.f; // height of the bumps, in metres
	};

	struct Spot
	{
		float S = 0.f;
		float D = 0.f;
	};

	/** A pit lane beside the start straight. Places along it are metres from the start line, less than 0 before it. How far across is
	 *  measured from the middle of the track towards the pits, whichever side that is. */
	struct PitLane
	{
		bool bThere = false;
		float Side = 1.f; // 1 is on the right
		float Opens = 0.f; // where the gap to go in starts
		float WallFrom = 0.f; // the wall between the lane and the track
		float WallTo = 0.f;
		float Closes = 0.f;
		float WallNear = 0.f; // across: the wall, from the track's side of it to the lane's
		float WallFar = 0.f;
		float Lane = 0.f; // the middle of the lane for driving along
		float Boxes = 0.f; // the middle of where cars stop
		float Outer = 0.f; // the far side of it all
		float Limit = 10.f; // metres a second
		float BoxFrom = 0.f;
		float BoxApart = 7.f;
		static constexpr int Many = 8;
	};

	/** Where the road goes over another part of itself on a bridge. Places are along the road on top. */
	struct Deck
	{
		float From = 0.f;
		float To = 0.f;
		float Over = 0.f; // where the middle of the road below is
		float Below = 0.f; // and where that is along the road below
		float Clear = 0.f; // metres between the two roads
		/** This much of each end lies on the ground, and the rest is in the air. */
		static constexpr float Lap = 3.f;
	};

	class Track
	{
	public:
		/** How far apart the points it is made of are, near enough. */
		static constexpr float Step = 0.5f;

		Track(const Tuning& Tune, const std::string& Area);

		const std::string& Name() const { return Called; }
		float Lap() const { return Length; }
		float Half() const { return HalfWidth; }
		int Count() const { return static_cast<int>(Middles.size()); }

		V2 Middle(float S) const;
		/** The way it goes there. */
		V2 Way(float S) const;
		/** How much it bends there, one over the radius. To the right is positive. */
		float Bend(float S) const;
		V2 At(float S, float D) const;
		/** How far from the middle the wall is, on the right for a positive side. */
		float Wall(float S, float Side) const;
		/** How strongly there is a kerb on that side, from 0 to 1. */
		float Kerb(float S, float Side) const;
		bool IsGravel(float S, float Side) const;

		/** Where on the track something is. Near is the S it had a moment ago, or less than 0 to look everywhere. */
		Spot Find(const V2& P, float Near = -1.f) const;
		Surface Under(const Spot& At) const;

		/** The quickest way round for something this far from the edges. */
		const std::vector<float>& Line() const { return Best; }
		float LineAt(float S) const { return Read(Best, S); }
		/** How much the quickest way round bends. */
		float LineBend(float S) const { return Read(BestBend, S); }

		const Land& Hills() const { return Ground_; }
		const std::vector<Deck>& Decks() const { return Bridges; }
		/** The bridge that part of the road is on, or null. In the air leaves out the ends, which lie on the ground. */
		const Deck* DeckAt(float S, bool bInTheAir = false) const;
		/** Whether something on the road there has a bridge over it. */
		bool IsUnder(const V2& P, float S) const;
		/** How high it is under something that is on this part of the road: the bridge, if that is what it is on, and the ground otherwise. */
		float High(const V2& P, float S) const;
		V2 SlopeOf(const V2& P, float S) const;
		V3 On(const V2& P, float S, float Up = 0.f) const { return {P.X, P.Y, High(P, S) + Up}; }
		/** How much it climbs along the quickest way round there, for each metre, and how much that is changing. A dip is more than 0. */
		float Climb(float S) const { return Read(Climbs, S); }
		float Dip(float S) const { return Read(Dips, S); }
		/** How much the road leans into the bend there, for each metre across. One that leans out, which throws you wide, is less than 0. */
		float Lean(float S) const { return Read(Leans, S); }

		const PitLane& Pits() const { return Lane; }
		/** Metres from the start line, less than 0 before it. */
		float FromLine(float S) const { return S > Length * 0.5f ? S - Length : S; }
		/** Somewhere in the pit lane, including the ways in and out. */
		bool InPits(const Spot& At) const;
		/** Where one car's crew waits for it, as S and D. */
		Spot PitBox(int Which) const;
		/** What flies up from somewhere: the colour of the dust, and of the lumps in it. */
		const V3& Dust(Ground On) const { return On == Ground::Gravel ? Loose[1] : Loose[0]; }
		const V3& Lumps(Ground On) const { return On == Ground::Gravel ? Loose[3] : Loose[2]; }
		/** Which class of car races here: a tuning file. */
		const std::string& Class() const { return Races; }

		/** Where a car lines up. Row 0 is pole. Comes back as S before the line, and D. */
		Spot Grid(int Place) const;

		static constexpr float KerbWide = 0.95f;

	private:
		void Lay(const std::vector<V2>& Corners, const std::vector<float>& Radii);
		void PutUpWalls(const Tuning& Tune, const std::string& Area);
		void PutInPits(const Tuning& Tune, const std::string& Area);
		void FindLine();
		/** How high the road is all the way round, and where that takes it over itself. */
		void Climb_(const Tuning& Tune, const std::string& Area, const std::vector<V2>& Corners, const std::vector<float>& Highs);
		void Raise(const Tuning& Tune, const std::string& Area);
		float Read(const std::vector<float>& From, float S) const;
		int Index(int I) const;

		std::string Called;
		std::string Races;
		PitLane Lane;
		float GridGap = 5.6f;
		float Length = 0.f;
		float HalfWidth = 5.f;
		float Spacing = Step;
		bool bPaved = false;
		std::vector<V2> Middles;
		std::vector<V2> Ways;
		std::vector<float> Bends;
		std::vector<float> Walls[2]; // left, then right
		std::vector<float> Kerbs[2];
		std::vector<float> Gravel[2];
		std::vector<float> Best;
		std::vector<float> BestBend;
		std::vector<float> Climbs;
		std::vector<float> Dips;
		std::vector<float> Leans;
		std::vector<float> Heights; // of the middle of the road, on the ground or not
		std::vector<float> Banks; // how much it climbs for each metre to the right
		std::vector<Deck> Bridges;
		Land Ground_;
		V3 Loose[4] = {{0.52f, 0.47f, 0.30f}, {0.80f, 0.66f, 0.45f}, {0.26f, 0.36f, 0.13f}, {0.72f, 0.62f, 0.45f}};
	};
}
