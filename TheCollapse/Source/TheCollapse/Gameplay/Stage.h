// The scene behind the start screen: a small cave with the way out glowing in it, and everyone you can
// start as standing in front. It is a simulation that never runs, so it is drawn like any other floor.
#pragma once

#include "Gameplay/Simulation.h"

namespace collapse
{
	/** Turns a fresh simulation into the start screen's scene. */
	void SetStage(Simulation& Sim, float CameraTurn);
}
