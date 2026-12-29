// The marshals round the track, their flags, and what has fallen off the karts.
//
// There is a post every so often, behind the wall. Yellow means trouble between that post and the next: somebody stopped, somebody the wrong way round,
// something on the road, or a marshal out there fetching it. Blue is for somebody about to be lapped, green says that the trouble is over, and the chequered
// one is at the line. When there is a big enough gap in the race, the nearest marshal runs out for whatever is lying there and takes it away.
#pragma once

#include "Track/Track.h"

#include <array>
#include <string>
#include <vector>

namespace circuit
{
	struct Entrant;

	enum class Flag
	{
		None,
		Green,
		Blue,
		Yellow, // held out: the trouble is after the next post
		Waved, // yellow as well, and the trouble is right after this one
		Chequered
	};

	/** Where a marshal stands. */
	struct Post
	{
		float S = 0.f;
		float Side = 1.f; // which side of the track, 1 for the right
		V2 At;
		float High = 0.f;
		bool bLine = false; // the one with the chequered flag
	};

	/** Somewhere to stand every so often that is out of the way of everything. */
	std::vector<Post> FindPosts(const Tuning& Tune, const std::string& Area, const Track& On);

	struct Marshal
	{
		Post Home;
		Flag Shows = Flag::None;
		float For = 0.f; // seconds it has been showing that
		V2 Where;
		float Yaw = 0.f;
		int Fetching = -1; // which bit, by its number
		bool bBack = false; // on the way home
		bool bRunning = false;
		bool bCarrying = false;
	};

	/** Something that has come off a kart. */
	struct Litter
	{
		static constexpr int Chunk = 4; // of Which: a lump of bodywork, and not a whole panel

		int Number = 0;
		int Which = Chunk; // or which panel it was, by Zone
		int Of = 0; // whose it was
		V3 Main;
		V3 Second;
		V2 At;
		V2 Going;
		float Up = 0.f; // over the ground
		float Rise = 0.f;
		float Yaw = 0.f;
		float Spin = 0.f;
		float Age = 0.f;
		float Hidden = 0.f; // seconds until it can be hit again
		Spot Place;
		bool bCarried = false;

		bool IsStill() const { return Up <= 0.f && Going.Dot(Going) < 0.04f; }
		/** How far it reaches. */
		float Size() const { return Which == Chunk ? 0.28f : 0.60f; }
	};

	class Marshals
	{
	public:
		Marshals(const Tuning& Tune, const std::string& Area, const Track& On);

		void Reset();
		/** Something falls off at a place, going somewhere. */
		void Drop(const Litter& What);
		void Step(float Dt, const std::vector<Entrant>& Cars, bool bRacing, float Clock);

		/** Whether somebody there is in sight of trouble: no passing, and slow down. */
		bool IsYellow(float S) const;
		/** Whoever this is should let somebody by. */
		bool IsBlue(int Who) const { return Who >= 0 && Who < static_cast<int>(Blues.size()) && Blues[static_cast<size_t>(Who)]; }
		/** Where the nearest trouble is, in metres ahead of somewhere, or more than 1000 if there is none. */
		float TroubleAhead(float S) const;

		std::vector<Marshal> Posts;
		std::vector<Litter> Lying;

		static constexpr float RunsAt = 5.2f; // metres a second

	private:
		/** Metres from one place to another, going forwards. */
		float Ahead(float From, float To) const;
		/** Seconds until the next kart gets to somewhere. */
		float Until(float S, const std::vector<Entrant>& Cars) const;
		void Run(Marshal& M, float Dt, const std::vector<Entrant>& Cars);
		void Fly(Litter& L, float Dt) const;

		const Track& Road;
		std::vector<float> Troubles; // where they are
		std::vector<float> Slow; // how long each kart has been in the way
		std::vector<bool> Blues;
		int Numbers = 0;
	};
}
