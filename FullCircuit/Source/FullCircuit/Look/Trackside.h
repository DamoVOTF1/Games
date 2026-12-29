// Where the marshals, their flags and the wreckage are, and how they are turned, for whatever draws them.
#pragma once

#include "Race/Race.h"

#include <vector>

namespace circuit
{
	enum class Prop
	{
		Marshal,
		Waves, // the same with an arm up
		Runs,
		Flag,
		Chequered,
		Nose, // and the rest of a kart's bodywork, in the order of Zone
		Rear,
		PodLeft,
		PodRight,
		Shard,
		Count
	};

	struct Figure
	{
		Prop Which = Prop::Marshal;
		V3 At;
		float Yaw = 0.f; // Unreal's ways round: right, nose up, and right side down
		float Pitch = 0.f;
		float Roll = 0.f;
		float Size = 1.f;
		bool bMirror = false; // left for right
		V3 Main{1.f, 1.f, 1.f};
		V3 Second{1.f, 1.f, 1.f};
	};

	/** The model that each is drawn with. */
	const char* ModelOf(Prop Which);
	/** Everybody and everything beside the track now. Clock keeps them moving. */
	std::vector<Figure> Trackside(const Race& R, float Clock);
	V3 ColourOf(Flag Which);
}
