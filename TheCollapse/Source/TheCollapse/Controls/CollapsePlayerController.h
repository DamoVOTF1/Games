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

	bool Pressed(const collapse::Tuning& Tune, const char* Action, bool bNotMouse = false) const;
	bool Held(const collapse::Tuning& Tune, const char* Action) const;
	/** Which of the number keys was just pressed: 0 to 8 for the keys 1 to 9, 9 for the key 0, or -1. */
	int32 PressedNumber() const;

	/** Whatever key or button was just pressed, or an invalid one. */
	FKey PressedAny() const;
	/** Where the mouse is on the screen, in pixels. */
	FVector2D Cursor() const;

	/** Move is worked out from the way the camera faces, so W is always up the screen. */
	collapse::PlayerInput ReadInput(const collapse::Tuning& Tune, collapse::Vec PlayerPos) const;

protected:
	virtual void BeginPlay() override;

private:
	/** The keys for an action; there can be several, with commas between them. */
	static TArray<FKey> KeysFor(const collapse::Tuning& Tune, const char* Action);
};
