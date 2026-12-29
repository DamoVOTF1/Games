// The camera before a race: along the grid, round your kart, and then up to where it is raced from.
#pragma once

#include "Look/Framing.h"

namespace circuit
{
	struct Shot
	{
		V3 Eye;
		V3 At;
		/** Which way is up on the screen. */
		V3 Up{0.f, 0.f, 1.f};
		float FieldOfView = 40.f; // from side to side, in degrees
		/** How blurred things are that are nearer or further than At: a camera's f-number, and 0 for not at all. */
		float Stop = 0.f;
		/** 0 down by the karts and 1 up where the whole circuit can be seen, which is what decides where shadows are sharpest. */
		float Climbed = 1.f;
		int Part = 2; // which of the three this is
	};

	/** High enough for the whole circuit. */
	Shot Whole(const Framing& Above);
	/** Share goes from 0 to 1, and End is where it has to be by then. Yours is your kart, which way it faces, and the grid goes from its first place to its last. */
	Shot Arrive(float Share, const Shot& End, float Shape, const V2& Yours, float Yaw, const V2& First, const V2& Last);
	/** From one to the other, by way of the air in between. */
	Shot Between(const Shot& From, const Shot& To, float Share);
	/** Standing beside your kart in the pits between races, for so many seconds, and shifting from one foot to the other. */
	Shot Stand(float Seconds, float Shape, const V2& Yours, float Yaw);
	/** When each of the first two ends. */
	constexpr float AlongUntil = 0.30f;
	constexpr float RoundUntil = 0.60f;
}
