// The camera: behind the bike, further back, in the helmet, or wandering round the track by itself.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "MotoCamera.generated.h"

class UCameraComponent;

UCLASS()
class AMotoCamera : public AActor
{
	GENERATED_BODY()

public:
	AMotoCamera();

	void Setup(const moto::Tuning& Tune);
	/** Behind somebody. */
	void Follow(const moto::Tuning& Tune, const moto::Race& Race, int32 Who, const std::vector<moto::Event>& Events, float DeltaSeconds);
	/** Beside the track, cutting from place to place, for the start screen and once you have finished. */
	void Watch(const moto::Race& Race, int32 Who, float DeltaSeconds);
	/** Along the line of bikes before the start. Share is how far through that it is. */
	void Parade(const moto::Race& Race, float Share);
	void NextView() { View = (View + 1) % 3; Snap(); }
	void Snap() { bSnap = true; }
	bool IsInHelmet() const { return View == 2 && bFollowing; }

private:
	void Look(const FVector& From, const FVector& At, float Roll, float Wide);

	UPROPERTY()
	TObjectPtr<UCameraComponent> Lens;

	int32 View = 0;
	bool bSnap = true;
	bool bFollowing = false;
	float Way = 0.f;   // the direction it is following in
	float Rise = 0.f;  // height, which it is slow to change
	float Jolt = 0.f;
	float Sway = 0.f;
	float Clock = 0.f;
	float Shot = 0.f;  // seconds left of this one
	int32 Kind = 0;
	moto::V3 Stand;
	moto::Random Dice{5};
};
