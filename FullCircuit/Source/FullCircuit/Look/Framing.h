// Where the camera has to be for the whole circuit to fit on the screen, whatever shape the screen is.
#pragma once

#include "Rules/Maths.h"

namespace circuit
{
	class Framing
	{
	public:
		/** The part of the ground that always has to be seen, in metres, with the middle at nought. */
		static constexpr float Wide = 200.f;
		static constexpr float High = 112.f;

		/** Shape is the width of the screen for a height of 1. Lens is how much it takes in from side to side of a 16:9 screen, and Tilt how far it leans back
		 *  from straight down, both in degrees. */
		Framing(float Shape, float Lens, float Tilt);

		/** Where on the screen something is seen, from 0 at the top left to 1 at the bottom right. */
		V2 Look(const V3& P) const;
		/** Whether the display would be drawn on top of something seen there on a 16:9 screen. P comes from Look. */
		static bool InDisplay(const V2& P);

		V3 Eye;
		float FieldOfView; // from side to side, in degrees
		float Tilt; // in radians
		float Shape;

	private:
		float Zoom; // one over the tangent of half the field of view
	};
}
