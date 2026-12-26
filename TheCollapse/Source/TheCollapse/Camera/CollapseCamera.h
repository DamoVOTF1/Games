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

	/** Reads Camera.ini. Can be called again at any time. */
	void Setup(const collapse::Tuning& Tune);
	void Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, collapse::Vec Aim,
		const std::vector<collapse::Event>& Events, float DeltaSeconds);
	/** Looks at the start screen's scene, swaying slowly. */
	void WatchStage(const collapse::Tuning& Tune, const collapse::Simulation& Stage, float DeltaSeconds);
	void Zoom(const collapse::Tuning& Tune, float Steps);
	/** Goes back to the usual distance, and jumps to the player on the next frame instead of gliding there. */
	void Snap(const collapse::Tuning& Tune);

private:
	UPROPERTY()
	TObjectPtr<UCameraComponent> Lens;

	FVector Focus = FVector::ZeroVector;
	float Distance = 2000.f;
	float Shake = 0.f;
	float Clock = 0.f;
	bool bSnap = true;
};
