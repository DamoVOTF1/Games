// The bikes and riders you see. What they are doing comes from Race, and how that looks from Pose.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "MotoPack.generated.h"

class UStaticMeshComponent;

UCLASS()
class AMotoPack : public AActor
{
	GENERATED_BODY()

public:
	AMotoPack();

	/** Makes one of everything for each rider. Kit is what the player is wearing, one of [Kits] in Riders.ini. */
	void Dress(const moto::Tuning& Tune, const moto::Race& Race, int32 Kit);
	/** Puts everybody where they are. */
	void Show(const moto::Race& Race, float Seconds, const FVector& Eye, bool bInHelmet);
	/** The two colours of a rider, for the display. */
	const moto::V3& MainOf(int32 Rider) const { return Mains[Rider]; }

	/** What the kits are called. */
	static TArray<FString> KitNames(const moto::Tuning& Tune);

private:
	/** Rider after rider, with moto::PartCount for each. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	std::vector<moto::V3> Mains;
};
