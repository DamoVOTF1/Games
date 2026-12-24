// The body of one hero, enemy or boss, built from basic shapes or a mesh set in Models.ini.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseCharacterModel.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class ACollapseCharacterModel : public AActor
{
	GENERATED_BODY()

public:
	ACollapseCharacterModel();

	void Build(const collapse::Tuning& Tune, const collapse::Unit& Unit, const collapse::Stats& Stats);
	/** Moves and animates the body to match the simulation. */
	void Follow(const collapse::Unit& Unit, float DeltaSeconds);

private:
	UStaticMeshComponent* AddPart(const collapse::Tuning& Tune, USceneComponent* Parent, const TCHAR* ShapeName,
		const FLinearColor& Colour, const FVector& Offset, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator);

	/** Turns, bobs and falls over; the actor itself only moves. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Figure;

	/** Swings when attacking or digging. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Arm;

	float Stride = 0.f;
	float Heading = 0.f;
	bool bPlaced = false;
};
