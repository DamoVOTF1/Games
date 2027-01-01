// The launch bay of the Warthog: ten stalls, five along each side with a lane between them, and the way out of each. In her own metres:
// X forwards, Y to the right, which is out of the door, and Z up. The same places are in Tools/models/warthog.py.
#pragma once

#include "Rules/Basics.h"

namespace fp
{
	namespace Stalls
	{
		constexpr int Count = 10;
		constexpr float Lane = -5.f;          // the middle of the lane, and of the door
		constexpr float Floor = -11.40f;      // where a fighter is when it stands on its gear
		constexpr float DoorY = 118.f;        // clear of the frame

		/** Counting from 1. Odd ones are forward of the lane, and even ones aft of it. 1 and 2 are nearest the door. */
		inline float Side(int Which) { return Which % 2 ? 1.f : -1.f; }
		inline V3 At(int Which)
		{
			const int Row = (Which - 1) / 2;
			return {Lane + 39.5f * Side(Which), 80.f - 22.f * static_cast<float>(Row), Floor};
		}
		/** Standing in it, with the nose to the lane. */
		inline Place Stand(int Which) { return Facing(At(Which), {-Side(Which), 0.f, 0.f}); }

		/** Along the way out: up off the floor first, by Up from 0 to 1, then across to the lane, round, and out of the door. Along is in metres,
		 *  and past the end of the curve it is a straight line. */
		inline Place WayOut(int Which, float Up, float Along)
		{
			const V3 From = At(Which);
			const float To = Lane + 9.f * Side(Which);                 // each side has its own half of the lane
			const V3 A = From, B{Lerp(From.X, To, 0.80f), From.Y, 0.f}, C{To, From.Y + 4.f, 0.f}, D{To, From.Y + 25.f, 0.f};
			const auto On = [&](float T) {
				const float U = 1.f - T;
				return V3{U * U * U * A.X + 3.f * U * U * T * B.X + 3.f * U * T * T * C.X + T * T * T * D.X,
					U * U * U * A.Y + 3.f * U * U * T * B.Y + 3.f * U * T * T * C.Y + T * T * T * D.Y, 0.f};
			};
			V3 Was = On(0.f), P = Was, Way{-Side(Which), 0.f, 0.f};
			float Gone = 0.f;
			constexpr int Bits = 48;
			bool bIn = false;
			for (int I = 1; I <= Bits && !bIn; ++I)
			{
				const V3 Next = On(static_cast<float>(I) / Bits);
				const float Long = (Next - Was).Length();
				if (Gone + Long >= Along)
				{
					P = Lerp(Was, Next, Long > 1e-5f ? (Along - Gone) / Long : 0.f);
					bIn = true;
				}
				Way = (Next - Was).Unit();
				Gone += Long;
				Was = Next;
			}
			if (!bIn)
			{
				P = Was + V3{0.f, 1.f, 0.f} * (Along - Gone);
				Way = {0.f, 1.f, 0.f};
			}
			// Smoothly round, and not one bit of the curve at a time
			const float Before = Clamp(Along / 6.f, 0.f, 1.f);
			Way = Lerp(V3{-Side(Which), 0.f, 0.f}, Way, Before).Unit();
			P.Z = Floor + 4.25f * Smooth(0.f, 1.f, Up) + 7.2f * Smooth(16.f, 62.f, Along);
			return Facing(P, Way);
		}
	}
}
