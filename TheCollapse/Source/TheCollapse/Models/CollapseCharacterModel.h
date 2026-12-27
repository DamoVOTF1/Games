// The body of one hero, enemy or boss: an animated person in sculpted clothes, a beast or a worm.
// Which one, and its size and weapon, come from Models.ini. The models are in Content/Models.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseCharacterModel.generated.h"

class UAnimSequenceBase;
class UMaterialInstanceDynamic;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class ACollapseCharacterModel : public AActor
{
	GENERATED_BODY()

public:
	ACollapseCharacterModel();

	void Build(const collapse::Tuning& Tune, const collapse::Stats& Stats);
	/** Puts on a set of clothes: the models called Outfit_head, Outfit_pelvis and so on. Things go over them, or in place
	    of what is there: the models called Worn_Thing_Male_head, or Worn_Thing_head if everyone wears the same one. */
	void Wear(const collapse::Tuning& Tune, const FString& Outfit, const TArray<FString>& Things = TArray<FString>());
	/** False if it was last asked about the same clothes, so there is nothing to change. */
	bool HasChanged(uint32 Clothing);
	/** Puts something else in its hands: the name of a weapon, or None. */
	void Hold(const FString& Weapon, bool bLeftHand);
	/** Moves and animates the body to match the simulation. */
	void Follow(const collapse::Unit& Unit, const collapse::Stats& Stats, float JumpTime, float DeltaSeconds);
	/** How fast its animations go, next to the usual. */
	void SetPace(float Pace);
	/** Falls down and stays down. */
	void Die();

private:
	enum EMotion { Idle, Forward, Back, Left, Right, Jump, Attack, AttackTwo, AttackThree, Charged, Hurt, Death, WalkForward, WalkBack, WalkLeft, WalkRight, MotionCount };

	UStaticMeshComponent* AddPart(USceneComponent* Parent, const FString& Model, const FTransform& Where, FName Bone = NAME_None);
	USceneComponent* AddJoint(USceneComponent* Parent, const FVector& Offset);
	bool BuildPerson(const collapse::Tuning& Tune, const FString& Sex);
	void BuildSimplePerson(const collapse::Tuning& Tune, float Wide);
	void BuildBeast(const FString& Id);
	void BuildWorm(const FString& Id);
	void Play(EMotion Motion, bool bLoop, float Rate);
	static bool IsWalking(EMotion Motion);
	/** How fast the ground goes by under a walk or a run, in blocks a second for somebody one block tall. */
	float GroundSpeed(EMotion Motion) const;
	/** Works out how fast its legs should be carrying it. */
	void FindLegSpeed(const collapse::Unit& Unit, bool bSnap, float DeltaSeconds);
	/** Sits it down, lays it out or stands it up. True while that is all it is doing. */
	bool Settle(const collapse::Unit& Unit);
	void Animate(const collapse::Unit& Unit, const collapse::Stats& Stats, float DeltaSeconds);

	/** Turns and falls over; the actor itself only moves. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Figure;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Person;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequenceBase>> Motions;

	/** How each skill is swung, once it has been learnt. In the order of Skills.ini. */
	TArray<int32> SkillMotions;

	/** Legs of a beast (upper half then lower half, four times), or segments of a worm. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Joints;

	UPROPERTY()
	TObjectPtr<USceneComponent> Head;
	/** The two halves of a grub's other mouth. */
	UPROPERTY()
	TObjectPtr<USceneComponent> JawUp;
	UPROPERTY()
	TObjectPtr<USceneComponent> JawDown;
	float Teeth = 0.f; // how much of it is out

	UPROPERTY()
	TObjectPtr<USceneComponent> Tail;

	/** Swings on a body with no animations. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Arm;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Clothes;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> InHand;

	/** The whole body sitting down, for those who do. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Seated;

	/** Shared by every sculpted part, so the whole body can flash and go dark together. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Skin;

	FString Holding;
	FString Wearing;
	uint32 LastClothing = 0;
	bool bDressed = false;
	EMotion Playing = MotionCount;
	float StrideSpeed = 3.3f;
	float WalkSpeed = 1.5f;
	float WalkBelow = 1.8f;
	float WalkMargin = 0.1f;
	float SlowestPlay = 0.35f;
	float FastestPlay = 1.8f;
	float StandBelow = 0.15f;
	float LegCatchUp = 15.f;
	float LegSwing = 34.f;
	float KneeFold = 46.f;
	float FullSwing = 1.5f;
	float MostStrides = 3.4f;
	float LeastPlanted = 0.2f;
	float BoundHeight = 0.5f;
	float FullRipple = 0.5f;
	collapse::Vec LastPos;
	float LegSpeed = 0.f; // blocks per second
	float Meant = 0.f;    // how far it was trying to go lately, and how far it got
	float Covered = 0.f;
	int32 Going = 0;      // forward, back, left or right
	bool bWalks = true;   // and not running
	float Glow = 1.f;
	float Height = 1.f;
	float Stride = 0.f;
	float Heading = 0.f;
	float Flash = 0.f;
	float BusyFor = 0.f; // an attack or flinch still showing
	float LastSwing = 9.f;
	float LastHurt = 9.f;
	float LastJump = 0.f;
	bool bWorm = false;
	bool bLump = false;
	bool bOtherSwing = false;
	bool bPlaced = false;
	bool bDead = false;
	bool bSitting = false;
	bool bDown = false;
	bool bRising = false;
};
