// What to call the player: their name on Steam.
#pragma once

#include "CoreMinimal.h"

namespace CollapsePlayerName
{
	/** The name of whoever is using Steam on this computer, or empty without Steam. */
	FString OnSteam();
}
