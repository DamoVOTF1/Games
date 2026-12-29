// The walls, piece by piece. Hit one hard enough and it gives: tyres a lot, steel some, and concrete hardly at all. It stays bent
// for the rest of the race.
#pragma once

#include "Track/Track.h"

#include <array>
#include <string>
#include <vector>

namespace circuit
{
	enum class WallKind
	{
		Steel,
		Tyres,
		Concrete,
		Count
	};

	/** About two metres of wall. */
	struct WallPiece
	{
		WallKind Kind = WallKind::Steel;
		V2 At;
		float High = 0.f; // of the ground under the middle of it
		float Yaw = 0.f;
		float Climb = 0.f; // nose up, in radians
		float Long = 2.f;
		float Bent = 0.f; // how far it has been pushed back, in metres
		float Scar = 0.f; // how knocked about it looks, from 0 to 1
		int Paint = 0; // which one along it is, for its colour
	};

	class Barriers
	{
	public:
		Barriers(const Tuning& Tune, const std::string& Area, const Track& On);

		/** How far from the middle the wall is now. */
		float Wall(float S, float Side) const { return Road->Wall(S, Side) + Read(Dents[Side < 0.f ? 0 : 1], S); }
		WallKind KindAt(float S, float Side) const;
		/** Hits it, going so many metres a second straight at it. Heavy is 1 for a kart. Says how much it gave, in metres. */
		float Hit(float S, float Side, float Speed, float Heavy);
		/** How much the wall softens a blow, where 1 is not at all. */
		float Hard(WallKind Kind) const { return Hards[static_cast<size_t>(Kind)]; }

		std::vector<WallPiece> Pieces;
		/** Which pieces have moved since somebody last emptied this. */
		std::vector<int> Changed;

	private:
		struct Post
		{
			V2 At;
			V2 Out; // away from the track
			float S;
		};
		float Read(const std::vector<float>& From, float S) const;
		void Shape(int Piece);

		const Track* Road;
		std::array<std::vector<float>, 2> Dents; // every half metre or so along the track, left and then right
		std::array<std::vector<float>, 2> Room; // how far each could go before it meets another part of the track
		std::array<std::vector<Post>, 2> Posts;
		std::array<int, 2> First{}; // where each side's pieces start
		std::array<float, 3> Gives{};
		std::array<float, 3> Hards{};
		float From = 3.f;
	};
}
