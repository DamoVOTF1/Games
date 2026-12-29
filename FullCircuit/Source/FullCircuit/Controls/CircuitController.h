// Turns keys and a controller into what the driver does, using the names in Controls.ini.
#pragma once

#include "CoreMinimal.h"
#include "Cars/Car.h"
#include "GameFramework/PlayerController.h"
#include "CircuitController.generated.h"

UCLASS()
class ACircuitController : public APlayerController
{
	GENERATED_BODY()

public:
	ACircuitController();

	circuit::Controls Read(const circuit::Tuning& Tune, float DeltaSeconds);
	bool Pressed(const circuit::Tuning& Tune, const char* Action) const;
	bool Held(const circuit::Tuning& Tune, const char* Action) const;
	/** Where the mouse is on the screen, in pixels. */
	FVector2D Cursor() const;

protected:
	virtual void BeginPlay() override;

private:
	static TArray<FKey> KeysFor(const circuit::Tuning& Tune, const char* Action);
	float Turned = 0.f; // keys turn the wheel quickly, but not all at once
};
