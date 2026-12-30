// The parts of big ships that can be flown into, as triangles from Content/Models/*.wall.
#pragma once

#include "Rules/Basics.h"

#include <array>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace fp
{
	class Walls
	{
	public:
		/** False if that is not what the file holds. */
		bool Read(const uint8_t* Bytes, size_t Count);
		bool IsEmpty() const { return Sides.empty(); }

		struct Touch
		{
			bool bHit = false;
			V3 Out;           // which way is off it
			float Deep = 0.f; // how far in
		};
		/** A ball against everything near it, in the ship's own metres. */
		Touch Meet(const V3& At, float Radius) const;
		/** How far to the nearest thing, up to Far. */
		float Room(const V3& At, float Far) const;

	private:
		using Side = std::array<V3, 3>;
		static constexpr float Cell = 24.f;
		static uint64_t Key(int X, int Y, int Z);
		static V3 Nearest(const Side& S, const V3& P);
		template <typename F>
		void Around(const V3& At, float Radius, F&& Do) const;

		std::vector<Side> Sides;
		std::unordered_map<uint64_t, std::vector<int>> Cells;
	};
}
