// Everything you can see but the bikes: the land, the sea, the sky, the scenery, and dust and fire.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "Scenery/Effects.h"
#include "Scenery/Layout.h"
#include "MotoWorld.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPrimitiveComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

UCLASS()
class AMotoWorld : public AActor
{
	GENERATED_BODY()

public:
	AMotoWorld();

	/** Builds the whole place. Once, when the game starts, and again if the tuning is reloaded. */
	void Build(const moto::Tuning& Tune, const moto::Track& On);
	/** Share is how much of the race has gone, from 0 to 1: the sun goes down as it does. */
	void Light(const moto::Tuning& Tune, float Share);
	/** Seconds never stops. GateDown is 0 to 1. Eye and Turn are the camera's, for what always faces it. */
	void Animate(float Seconds, float DeltaSeconds, const moto::Race& Race, const std::vector<moto::Event>& Events, float GateDown, const FVector& Eye, const FQuat& Turn, bool bShow);

	const moto::Layout* GetLayout() const { return Things.Get(); }
	/** 0 in the day and 1 at night. */
	float HowDark() const { return Dark; }
	/** Whether a rocket has just gone off. */
	bool HasBang() const { return Dust && Dust->bBang; }

private:
	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow);
	UInstancedStaticMeshComponent* AddCopies(const FString& Model, UMaterialInstanceDynamic* Skin, int32 Numbers, bool bShadow);
	UMaterialInstanceDynamic* SkinFor(moto::Stuff Made);
	void Clear();

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyGlow;
	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Air;
	UPROPERTY()
	TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Mist;

	UPROPERTY()
	TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	UPROPERTY()
	TArray<TObjectPtr<UPrimitiveComponent>> Moving; // goes with Layout::Movers
	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> Lamps;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Fires; // goes with Layout::Flames
	UPROPERTY()
	TObjectPtr<USpotLightComponent> Beam; // the lighthouse
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Skins; // one for each moto::Stuff
	/** Puffs of dust, clods, fire, sparks, confetti, and the glow of the lamps. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Specks;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Glows;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DustSkin;

	TUniquePtr<moto::Land> Ground;
	TUniquePtr<moto::Layout> Things;
	TUniquePtr<moto::Effects> Dust;
	float Dark = 0.f;
	float SunNow = -100.f;
	float LampPower = 0.f;
};
