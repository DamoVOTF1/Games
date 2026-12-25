// The shape of a map tile: a hexagon with two flat sides facing along map X.
// Rows run along X, and every other row is shifted half a tile.
#pragma once

#include "Rules/Basics.h"

#include <algorithm>

namespace collapse
{
	namespace Hex
	{
		/** Flat side to flat side, in blocks. Wide enough for anyone to squeeze between two tiles. */
		constexpr float Width = 1.2f;
		/** Length of one side. */
		constexpr float Side = Width * 0.57735f;
		/** Distance between rows. */
		constexpr float RowStep = Width * 0.866025f;

		/** Direction out of one of the six sides. */
		inline Vec SideNormal(int Which)
		{
			constexpr float X[6] = {1.f, 0.5f, -0.5f, -1.f, -0.5f, 0.5f};
			constexpr float Y[6] = {0.f, 0.866025f, 0.866025f, 0.f, -0.866025f, -0.866025f};
			return {X[Which], Y[Which]};
		}

		/** How far a point is from the edge of a tile, given its offset from the tile's centre.
		    Negative inside. Away is the shortest way out. */
		inline float Gap(Vec Offset, Vec& Away)
		{
			int Nearest = 0;
			float Out = -1e9f;
			for (int I = 0; I < 6; ++I)
			{
				const float Beyond = Offset.Dot(SideNormal(I)) - Width * 0.5f;
				if (Beyond > Out)
				{
					Out = Beyond;
					Nearest = I;
				}
			}
			const Vec Normal = SideNormal(Nearest);
			if (Out <= 0.f)
			{
				Away = Normal;
				return Out;
			}
			const Vec Along{-Normal.Y, Normal.X};
			const float Slip = std::max(-Side * 0.5f, std::min(Side * 0.5f, Offset.Dot(Along)));
			const Vec From = Offset - (Normal * (Width * 0.5f) + Along * Slip);
			Away = From.Length() > 1e-5f ? From.Unit() : Normal;
			return From.Length();
		}
	}
}
