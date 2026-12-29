// The karts and cars you see. Every wheel turns, steers and goes up and down by itself, the body leans on its springs, the driver
// steers and leans, and broken bodywork bends and comes off, all straight from the physics.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "CarModels.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

USTRUCT()
struct FCarParts
{
	GENERATED_BODY()

	/** Whatever moves together with the body. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shell;
	/** What can be bent and come off, in the order of circuit::Zone. A car has none, only a kart. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Panels;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Helmet;
	/** Your head, for when the helmet is off. Nobody else has one. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Bare;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Driver;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Steering;
	/** The brake lamps, and the red they throw on the ground behind. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Light;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shine;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ShineSkin;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Skin;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Glow;
	float Head = 0.f; // how far the driver leans
	float Lifted = 0.f; // on the crew's jack
	float Lit = 0.f; // the brake lamps
};

UCLASS()
class ACarModels : public AActor
{
	GENERATED_BODY()

public:
	ACarModels();

	/** Makes as many cars as there are, in everybody's colours. */
	void Dress(const circuit::Race& Race);
	void Show(const circuit::Tuning& Tune, const circuit::Race& Race, float DeltaSeconds, bool bMarkYours, bool bHelmetOff);

private:
	UStaticMeshComponent* AddPart(const FString& Model, UMaterialInstanceDynamic* Skin, bool bShadow);
	void Clear();

	UPROPERTY()
	TArray<FCarParts> Cars;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RingSkin;
	/** Kart or Car: what the models' names start with. */
	FString Kind;
	float Clock = 0.f;
};
