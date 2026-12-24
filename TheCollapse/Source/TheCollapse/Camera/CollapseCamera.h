// The isometric camera: follows the player, zooms and shakes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseCamera.generated.h"

class UCameraComponent;

UCLASS()
class ACollapseCamera : public AActor
{
	GENERATED_BODY()

public:
	ACollapseCamera();

	/** Reads Camera.ini. */
	void Setup(const collapse::Tuning& Tune);
	void Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, collapse::Vec Aim,
		const std::vector<collapse::Event>& Events, float DeltaSeconds);
	void Zoom(const collapse::Tuning& Tune, float Steps);
	/** Jumps to the player on the next frame instead of gliding there. */
	void Snap() { bSnap = true; }

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Lens;

	FVector Focus = FVector::ZeroVector;
	float Distance = 2000.f;
	float Shake = 0.f;
	bool bSnap = true;
};
