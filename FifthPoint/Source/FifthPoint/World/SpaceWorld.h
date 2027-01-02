// Everything you can see but the display: the ships, the sky, the sun, engine fire, lights, and the dust going past.
#pragma once

#include "CoreMinimal.h"
#include "Flight/Gate.h"
#include "GameFramework/Actor.h"
#include "Mission/Mission.h"
#include "SpaceWorld.generated.h"

class UDirectionalLightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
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

	/** The sky and the lights of one place. Once for each, and again if the tuning is reloaded. Which is the second word of its sections in
	 *  World.ini, or nothing for the first of them. */
	void Build(const fp::Tuning& Tune, const FString& Which = FString());
	const FString& GetSky() const { return SkyName; }
	/** The ships of a mission, in place of the last one's. */
	void Fill(const fp::Mission& M);
	/** Puts everything where it is now. Eye and Turn are the camera's. bInside draws the cockpit and not the ship. */
	void Show(const fp::Mission& M, const FVector& Eye, const FQuat& Turn, bool bInside, bool bFlying, float Seconds, float DeltaSeconds);
	/** One ship by itself, far from everything, for the ship viewer. An empty name puts it away. */
	void Display(const FString& Model);
	/** A small picture of a ship made of light, for the pilot's display: 0 is the player's own, and 1 is whoever is being aimed at. Null if there is not one. */
	UTextureRenderTarget2D* GetScope(int32 Which) const { return Which >= 0 && Which < 2 && bScope[Which] ? Screens[Which].Get() : nullptr; }
	static FVector DisplayAt() { return FVector(-3000000.0, 2000000.0, 300000.0); }

private:
	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow);
	UInstancedStaticMeshComponent* AddSprites(const TCHAR* Picture, int32 Order);
	UDirectionalLightComponent* AddSun(const TCHAR* Name);
	void Sprite(UInstancedStaticMeshComponent* To, const FTransform& At, const FLinearColor& Colour);
	void Glow(const FVector& At, float Metres, const FLinearColor& Colour);
	void Fire(const FVector& At, const FVector& Way, float Long, float Wide, float Much, bool bBlue = false);
	/** Takes one of those pictures. Turn is how it is seen, from behind something that looks along X. */
	void Scope(int32 Which, const FString& Model, const FQuat& Turn, const FLinearColor& Tint);
	/** The parts of a ship that go round by themselves. On is which thing it is, or -1 for the one in the viewer. */
	void AddTurning(const FString& Model, int32 On);
	/** The landing gear of one ship, and the pieces of hull that get out of its way. On is which thing it belongs to, or -1 for the player's. */
	void AddLegs(const FString& Model, int32 On);
	void MoveLegs(const fp::Mission& M);
	/** The small jets, for whatever way it is being pushed. bOnlyAhead leaves out the ones the pilot could not see from the seat. */
	void Puffs(const FString& Model, const FTransform& At, const fp::V3& Push, const fp::V3& Twist, float Seconds, bool bOnlyAhead);
	void Shots(const fp::Mission& M, float Seconds);
	/** Sparks, and whatever is leaking, on a ship that has been hit. */
	void Hurt(const std::vector<fp::Ball>& Balls, const fp::Damage& State, const FTransform& At, float Seconds, int32 Seed);
	void Dust(const fp::Mission& M, const FVector& Eye, bool bShow);
	/** The crossing, and how bright everything else is while it lasts. */
	void Cross(float Clock, float Held = 0.f, const fp::Place& At = fp::Place(), float Size = 1.f);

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
	/** The same, but only the part of it that is out of subspace. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Half;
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

	/** What has been fired, and what it has met. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Tracers;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Missiles;
	/** Pieces of whatever has been destroyed. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shards;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Stone;
	/** Goes with Mission::Things. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Ships;
	/** What goes round on some of them. Which ship, and which line of the table, go with it. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Turning;
	TArray<int32> TurningOn;
	TArray<int32> TurningHow;
	/** Names, for ships of a class that only has one model. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Badges;
	TArray<int32> BadgesOn;
	/** Nine for each ship that has legs: two halves of hull and a leg, three times. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Legs;
	/** Both kinds of hull, so that neither has to be read again while somebody is flying. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Kept;
	TArray<int32> LegsOn;
	TArray<int32> LegsHow;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> Lenses[2];
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> Screens[2];
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Figures[2];
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Ghosts[2];
	FString FigureIs[2];
	bool bScope[2] = {false, false};
	uint32 Frame = 0;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mine;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seat;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shown;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps; // in the launch bay

	/** The crossing: what is lying about in it, the turning light round the way out, and the dark in the middle of that. */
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
	FString SkyName;
	FString Flown;
	std::vector<float> Working; // how hard each jet of one ship is
	TArray<FVector> FarWay;
	TArray<float> FarSize;
	TArray<FVector> Motes;
	FVector Eyes = FVector::ZeroVector;
	FQuat Facing = FQuat::Identity;
	float Mirror = 0.f; // until the sky is looked at again for reflections
	int32 Looked = 0;
	bool bSprites = false;
};
