// Loads the sculpted models in Content/Models. Tools/make_models.py makes them.
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

namespace CollapseMesh
{
	/**
	 * A model by name, for example Weapon_Pickaxe. Loaded once and then kept. Null if there is no such file.
	 * Its vertex colours are the colour, with the glow in the alpha; its texture coordinates are how metallic
	 * and how rough it is, which is what the M_Model and M_Tile materials expect.
	 */
	UStaticMesh* Load(const FString& Name);
	/** True if there is a model with this name. */
	bool Exists(const FString& Name);
}
