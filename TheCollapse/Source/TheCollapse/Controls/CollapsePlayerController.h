// Turns keys and mouse into game input, using the key names in Controls.ini.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/Simulation.h"
#include "CollapsePlayerController.generated.h"

UCLASS()
class ACollapsePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACollapsePlayerController();

	bool Pressed(const collapse::Tuning& Tune, const char* Action) const;
	bool Held(const collapse::Tuning& Tune, const char* Action) const;
	/** Which of the number keys 1 to 9 was just pressed, counting from 0, or -1. */
	int32 PressedNumber() const;

	/** Move is worked out from the way the camera faces, so W is always up the screen. */
	collapse::PlayerInput ReadInput(const collapse::Tuning& Tune, collapse::Vec PlayerPos) const;

protected:
	virtual void BeginPlay() override;

private:
	static FKey KeyFor(const collapse::Tuning& Tune, const char* Action);
};
