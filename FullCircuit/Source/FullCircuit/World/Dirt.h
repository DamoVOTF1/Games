// Draws the tyre marks, smoke, dirt and sparks that Look/Effects works out, and the marshals and wreckage from Look/Trackside.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Look/Effects.h"
#include "Dirt.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;

UCLASS()
class ADirt : public AActor
{
	GENERATED_BODY()

public:
	ADirt();

	void Clear();
	void Show(const circuit::Race& Race, float DeltaSeconds);

private:
	UInstancedStaticMeshComponent* AddCopies(UStaticMesh* Mesh, const TCHAR* Material, const TCHAR* Picture, int32 Numbers, int32 Order);
	void Setup();
	void ShowMarks();

	/** Marks stay for a long time, so they are kept in pieces, and only a piece that has changed is sent to the graphics card again. */
	static constexpr int32 PieceSize = 256;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> MarkPieces;
	/** One for each kind of speck, in order. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Specks;

	/** Marshals, flags and wreckage: one for each circuit::Prop, in order. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Props;
	float Clock = 0.f;

	circuit::Effects Effects;
};
