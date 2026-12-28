// Puts the parts of a bike and its rider where they belong: hands on the bars, feet on the pegs, or not. No Unreal types in here.
// The measurements go with Tools/models/bike.py.
#pragma once

#include "Race/Race.h"

#include <array>

namespace moto
{
	enum Part
	{
		PartBody, PartSwing, PartFront, PartFork, PartWheelFront, PartWheelRear,
		PartTorso, PartHead, PartUpperArmL, PartUpperArmR, PartForeArmL, PartForeArmR, PartThighL, PartThighR, PartShinL, PartShinR,
		// The number, four times over
		PartNumberFront, PartNumberLeft, PartNumberRight, PartNumberBack,
		PartCount
	};

	/** The model each part uses, in Content/Models. */
	const char* PartModel(int Which);

	struct Pose
	{
		std::array<Place, PartCount> At; // metres, in the world
	};

	/** Bike is where the bike is: Race::BikeAt. Seconds is only for things that wave about. */
	Pose Arrange(const Rider& R, const Place& Bike, float Seconds);
}
