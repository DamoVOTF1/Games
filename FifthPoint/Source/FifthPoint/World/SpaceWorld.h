// Everything you can see but the display: the ships, the sky, the sun, engine fire, lights, and the dust going past.
#pragma once

#include "CoreMinimal.h"
#include "Flight/Gate.h"
#include "GameFramework/Actor.h"
#include "Mission/Mission.h"
#include "SpaceWorld.generated.h"

class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ASpaceWorld : public AActor
{
	GENERATED_BODY()

public:
	ASpaceWorld();

	/** The sky and the lights. Once, and again if the tuning is reloaded. */
	void Build(const fp::Tuning& Tune);
	/** The ships of a mission, in place of the last one's. */
	void Fill(const fp::Mission& M);
	/** Puts everything where it is now. Eye and Turn are the camera's. bInside draws the cockpit and not the ship. */
	void Show(const fp::Mission& M, const FVector& Eye, const FQuat& Turn, bool bInside, bool bFlying, float Seconds, float DeltaSeconds);
	/** One ship by itself, far from everything, for the ship viewer. An empty name puts it away. */
	void Display(const FString& Model);
	static FVector DisplayAt() { return FVector(-3000000.0, 2000000.0, 300000.0); }

private:
	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow);
	UInstancedStaticMeshComponent* AddSprites(const TCHAR* Picture, int32 Order);
	UDirectionalLightComponent* AddSun(const TCHAR* Name);
	void Sprite(UInstancedStaticMeshComponent* To, const FTransform& At, const FLinearColor& Colour);
	void Glow(const FVector& At, float Metres, const FLinearColor& Colour);
	void Fire(const FVector& At, const FVector& Way, float Long, float Wide, float Much);
	void Dust(const fp::Mission& M, const FVector& Eye, bool bShow);
	/** The crossing, and how bright everything else is while it lasts. */
	void Cross(float Clock);

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> FromNebula;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> FromGiant;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyGlow;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Hull;
	/** The dome, the giant, the moon and the sun. They go wherever the camera does. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Far;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Stars;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Glows;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Fires;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Rims;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Specks;

	/** Goes with Mission::Things. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ships;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mine;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seat;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shown;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps; // in the launch bay

	/** The crossing: its walls, what is lying about in it, the turning light round the way out, and the dark in the middle of that. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Walls;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WallSkin;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wrecks;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Veils;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> VeilSkins;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Dark;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Embers;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Storm;
	fp::Gate Gate;
	float Strengths[4] = {0.f, 0.f, 0.f, 0.f}; // of the sun, the sky's two lights, and what is reflected
	bool bCrossing = false;

	FString ShownModel;
	TArray<FVector> FarWay;
	TArray<float> FarSize;
	TArray<FVector> Motes;
	FVector Eyes = FVector::ZeroVector;
	FQuat Facing = FQuat::Identity;
	float Mirror = 0.f; // until the sky is looked at again for reflections
	int32 Looked = 0;
	bool bSprites = false;
};
