// Holds the camera where Look/Arrival or Look/Framing says: before a race that goes along the grid and up, and then it stays above.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Look/Arrival.h"
#include "Rules/Tuning.h"
#include "CircuitCamera.generated.h"

class UCameraComponent;

UCLASS()
class ACircuitCamera : public AActor
{
	GENERATED_BODY()

public:
	ACircuitCamera();

	void Setup(const circuit::Tuning& Tune);
	void Look(const circuit::Shot& From);

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Lens;
};
