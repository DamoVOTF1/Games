// Turns the mouse, keys and a controller into what the pilot does, using the names in Controls.ini.
#pragma once

#include "CoreMinimal.h"
#include "Flight/Craft.h"
#include "GameFramework/PlayerController.h"
#include "PilotController.generated.h"

UCLASS()
class APilotController : public APlayerController
{
	GENERATED_BODY()

public:
	APilotController();

	fp::Hands Read(const fp::Tuning& Tune, bool bInvert, float DeltaSeconds);
	bool Pressed(const fp::Tuning& Tune, const char* Action) const;
	bool Held(const fp::Tuning& Tune, const char* Action) const;
	/** Where the mouse is on the screen, in pixels. */
	FVector2D Cursor() const;
	/** The mouse is a stick while flying, and a pointer the rest of the time. */
	void SetFlying(bool bNow);
	/** How far the pilot has turned their head while the key for it is held, in degrees to the right and up. Nothing as soon as it is not. */
	const FVector2D& GetHead() const { return Head; }
	/** Where the mouse has the stick, for the display. */
	FVector2D GetStick() const { return Stick; }
	void Centre() { Stick = FVector2D::ZeroVector; }

protected:
	virtual void BeginPlay() override;

private:
	static TArray<FKey> KeysFor(const fp::Tuning& Tune, const char* Action);
	static float Bend(float Raw);

	FVector2D Stick = FVector2D::ZeroVector;
	FVector2D Head = FVector2D::ZeroVector;
	bool bFlying = false;
	bool bSet = false;
};
