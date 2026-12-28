// Turns keys and a controller into what the rider does, using the names in Controls.ini.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Race/Race.h"
#include "MotoController.generated.h"

UCLASS()
class AMotoController : public APlayerController
{
	GENERATED_BODY()

public:
	AMotoController();

	moto::Controls Read(const moto::Tuning& Tune, float DeltaSeconds);
	bool Pressed(const moto::Tuning& Tune, const char* Action) const;
	bool Held(const moto::Tuning& Tune, const char* Action) const;
	/** Where the mouse is on the screen, in pixels. */
	FVector2D Cursor() const;

protected:
	virtual void BeginPlay() override;

private:
	static TArray<FKey> KeysFor(const moto::Tuning& Tune, const char* Action);
	float Bars = 0.f; // keys turn the handlebars quickly, but not all at once
};
