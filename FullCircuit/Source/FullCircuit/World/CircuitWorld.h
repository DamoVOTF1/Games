// The place itself: ground, sea, walls, buildings, trees, sun and sky. Built from the tuning files when a circuit is chosen.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Look/Scenery.h"
#include "CircuitWorld.generated.h"

class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ACircuitWorld : public AActor
{
	GENERATED_BODY()

public:
	ACircuitWorld();

	/** CameraHeight is in metres, and is where shadows need to be sharpest. */
	void Build(const circuit::Tuning& Tune, const std::string& Area, const circuit::Scenery& Around, const circuit::Track& On, float CameraHeight);
	/** Moves the pieces of wall that have changed. */
	void ShowWalls(const circuit::Scenery& Around, circuit::Barriers& Walls);
	/** Puts the sharpest shadows where the camera is looking. Climbed is 0 near the ground and 1 high above it. */
	void Sharpen(float Climbed);

private:
	UInstancedStaticMeshComponent* AddCopies(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, const std::vector<circuit::Copy>& Copies);
	static FTransform Stand(const circuit::Copy& One);
	static void Paint(UInstancedStaticMeshComponent& Copies, int32 Which, const circuit::Copy& One);
	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow);

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Air;
	UPROPERTY()
	TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	/** One for each kind of wall, in order, and which copy each piece of wall is. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> WallKinds;
	TArray<int32> WallCopies;
	float FarShadows = 50000.f;
	float Sharpened = -1.f;
};
