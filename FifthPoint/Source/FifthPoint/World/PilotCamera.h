// The camera: in the cockpit, behind the ship, or somewhere outside for the arrival, the landing and the menus.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Mission/Mission.h"
#include "PilotCamera.generated.h"

class UCameraComponent;

UCLASS()
class APilotCamera : public AActor
{
	GENERATED_BODY()

public:
	APilotCamera();

	void Setup(const fp::Tuning& Tune);
	/** With the player. bGlance turns their head towards whatever they have been sent to. Head is where they are looking by themselves, in degrees to the
	 *  right and up, and nothing when they are not. */
	void Fly(const fp::Mission& M, bool bGlance, const FVector2D& Head, float DeltaSeconds);
	/** Slowly round something, in metres. */
	void Circle(const FVector& Middle, float Out, float Up, float Seconds, float Shift, float DeltaSeconds);
	void NextView() { bChase = !bChase; bSnap = bCut = true; }
	void Snap() { bSnap = bCut = true; Shaking = 0.f; }
	void Jolt(float Hard) { Shaking = FMath::Max(Shaking, Hard); }
	/** Whether the cockpit should be drawn, and not the ship. */
	bool IsInside() const { return bInside; }

	/** Where the pilot's eyes are in the trainer, in metres. */
	static constexpr fp::V3 Eyes{3.0f, 0.f, 1.18f};

private:
	void Look(const FVector& From, const FQuat& Turn, float Wide);
	static FQuat Towards(const FVector& Way, const FVector& Up);

	UPROPERTY()
	TObjectPtr<UCameraComponent> Lens;

	bool bChase = false;
	bool bInside = false;
	bool bSnap = true;
	bool bCut = true;
	bool bLost = false;
	bool bWatched = false;
	bool bWasFar = false;
	float Side = 0.f;
	float Shaking = 0.f;
	float Glance = 0.f;
	FVector2D Turned = FVector2D::ZeroVector;
	float View = 78.f;
	float Back = 24.f;
	float Rise = 6.5f;
	float ShakeBy = 1.f;
	float Clock = 0.f;
	FQuat Trail = FQuat::Identity;
	FVector Lag = FVector::ZeroVector;
};
