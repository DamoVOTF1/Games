// Builds the hexagon blocks when the game starts. Unreal has no hexagon among its basic shapes.
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

namespace CollapseHexMesh
{
	/**
	 * A block 100 units from flat side to flat side and 100 tall, centred on its middle.
	 * Bevel is how far the top edge is cut back, and Chipped how broken its sides and top are.
	 * Different seeds give different breaks.
	 */
	UStaticMesh* Make(UObject* Owner, int32 Seed, float Bevel, float Chipped);
}
