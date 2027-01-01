// The star map: every catalogued system within fifty light years of the Sun, and which of them a ship can cross between.
// The files are in Content/Stars, and Tools/make_stars.py says where they come from.
#pragma once

#include "Rules/Basics.h"

#include <string>
#include <vector>

namespace fp
{
	struct System
	{
		std::string Name;
		V3 At;                 // light years from the Sun: towards the middle of the galaxy, the way it turns, and its north
		float Far = 0.f;
		float Bright = 5.f;    // absolute magnitude: smaller is brighter
		float Colour = 0.6f;   // from -0.3, blue, to 2, red
		std::string Kind;      // what the star is, the way astronomers write it
		int Stars = 1;
		bool bNamed = false;   // whether it has a name and not only a number
		/** What the Lagrange point is between. A system without one cannot be crossed to. */
		enum class Gates { None, Pair, Giant } Gate = Gates::None;
		std::string Between;
		int Jumps = -1;        // crossings from Sol, or -1 if there is no way
		std::vector<int> Links;

		// ---- What the story adds, from Stars/Story.csv
		enum class Sides { Nobody, UTA, Kral } Side = Sides::Nobody;
		int Since = 1;                     // which mission it is from
		bool bHome = false;                // where the Kral come from. Nobody in the game knows, so nothing that is drawn may give it away
		std::vector<std::string> Places;   // planets and stations, each with something about it after a colon
		std::string About;
	};

	struct Link
	{
		int A = 0, B = 0;
		float Long = 0.f;
	};

	class Chart
	{
	public:
		bool Read(const std::string& Systems, const std::string& Links);
		/** What the story says about some of them. Read comes first. */
		bool Tell(const std::string& Story);
		int Find(const std::string& Name) const;
		/** Everything that has these letters in its name, or in the name of somewhere in it, whatever case they are in: best first. */
		std::vector<int> Search(const std::string& Letters, size_t Most) const;
		/** Whose it is, as far as the fleet knows by that mission, counting from 1. The Kral are only known about where they touch UTA space. */
		System::Sides Known(int Which, int Mission) const;
		/** The fewest crossings from one to another, and the shortest of those. Both ends are in it. Empty if there is no way. */
		std::vector<int> Route(int From, int To) const;

		std::vector<System> All;    // nearest first, so Sol is 0
		std::vector<Link> Lines;
	};

	/** Somebody looking at the chart from outside it. */
	struct Watcher
	{
		V3 Middle;            // what they are looking at
		float Round = 0.7f, Up = 0.45f, Out = 88.f;

		/** Where something is: right and up of the middle of the view, as a share of half its height, and how far in front. False if behind. */
		bool Sees(const V3& At, float& Right, float& Top, float& Deep) const;
		void Turn(float Right, float Top);
		void Closer(float Steps);
	};

	/** The colour of a star, from its colour index. */
	V3 StarColour(float Index);
}
