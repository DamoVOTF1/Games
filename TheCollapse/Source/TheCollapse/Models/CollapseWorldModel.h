// Draws the floor: blocks, ore, gates, lava, shots, slam markers, rubble and lights.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseWorldModel.generated.h"

class ACollapseCharacterModel;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;
class UTexture2D;

UCLASS()
class ACollapseWorldModel : public AActor
{
	GENERATED_BODY()

public:
	ACollapseWorldModel();

	/** Throws away the old floor and draws the new one. */
	void ShowFloor(const collapse::Tuning& Tune, const collapse::Simulation& Sim);
	/** Catches up with one frame of the simulation. HighlightCell is the block under the cursor, or -1. */
	void Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const std::vector<int>& ChangedCells,
		const std::vector<collapse::Event>& Events, int32 HighlightCell, float DeltaSeconds);
	void Clear();

private:
	/** Each look is one instanced mesh with one colour. */
	enum ELook
	{
		Rock, RockAlt, RockThird, Ground, GroundAlt, Bedrock, Unseen, GoldBit, GemBit, GateBar, Lava, ExitGate,
		// From here on the instances are rebuilt every frame.
		FirstMoving,
		SlamMark = FirstMoving, SlamFill, HeroShot, MagicShot, EnemyShot, Highlight, Chip, GoldChip, GemChip,
		LootCommon, LootRare, LootUnique, LootLegendary, LootMap,
		LookCount
	};

	struct FPiece
	{
		int32 Look;
		int32 Instance;
	};

	/** A bit of flying rubble. */
	struct FRubble
	{
		FVector Pos;
		FVector Vel;
		float Life;
		int32 Look;
	};

	void AddLook(int32 Look, UStaticMesh* Shape, bool bShadow);
	/** Gives a look one of the textures, with a shade over it. */
	void TextureLook(const collapse::Tuning& Tune, int32 Look, const char* Theme, const char* Shade, const char* TextureKey);
	void PaintLook(const collapse::Tuning& Tune, int32 Look, const FLinearColor& Colour, float Glow = 0.f);
	void AddPiece(int32 Cell, int32 Look, const FVector& Center, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator);
	void DrawCell(const collapse::FloorMap& Map, int32 Cell);
	void RemoveCell(int32 Cell);
	void Burst(collapse::Vec At, float Height, int32 Look, int32 Count);
	void FollowTorch(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	void FollowUnits(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Looks;

	UPROPERTY()
	TMap<int32, TObjectPtr<ACollapseCharacterModel>> Bodies;

	UPROPERTY()
	TMap<FString, TObjectPtr<UTexture2D>> Pictures;

	/** Bodies of the fallen, which remove themselves after a while. */
	UPROPERTY()
	TArray<TObjectPtr<ACollapseCharacterModel>> Corpses;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Fill;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Torch;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> ExitLight;

	TArray<TArray<FPiece>> Pieces; // what is drawn in each cell
	TArray<FRubble> Rubble;
	float Flicker = 0.f;
	float Clock = 0.f;
};
