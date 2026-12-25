// The body of one hero, enemy or boss: an animated person, or a beast or worm made of shapes.
// Which one, and its size, colours and weapon, come from Models.ini.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseCharacterModel.generated.h"

class UAnimSequenceBase;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class ACollapseCharacterModel : public AActor
{
	GENERATED_BODY()

public:
	ACollapseCharacterModel();

	void Build(const collapse::Tuning& Tune, const collapse::Unit& Unit, const collapse::Stats& Stats);
	/** Puts something else in its hands. Look is Pickaxe, Club, Sword, Axe, Bow, Staff or None. */
	void Hold(const collapse::Tuning& Tune, const FString& Look, const FLinearColor& Tint);
	/** Moves and animates the body to match the simulation. */
	void Follow(const collapse::Unit& Unit, const collapse::Stats& Stats, float JumpTime, float DeltaSeconds);
	/** Falls down and stays down. */
	void Die();

private:
	enum EMotion { Idle, Forward, Back, Left, Right, Jump, Attack, AttackTwo, Hurt, Death, MotionCount };

	UStaticMeshComponent* AddPart(const collapse::Tuning& Tune, USceneComponent* Parent, const TCHAR* ShapeName, const FLinearColor& Colour,
		const FVector& Offset, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator, float Glow = 0.f, FName Bone = NAME_None);
	USceneComponent* AddJoint(USceneComponent* Parent, const FVector& Offset);
	bool BuildPerson(const collapse::Tuning& Tune, const char* Id, const FString& Sex, bool bHero, float Tall, float Bulk);
	void BuildSimplePerson(const collapse::Tuning& Tune, const char* Id, bool bHero, float Tall, float Wide);
	void BuildBeast(const collapse::Tuning& Tune, const char* Id, float Tall, float Wide);
	void BuildWorm(const collapse::Tuning& Tune, const char* Id, float Tall, float Wide);
	/** Where a point on the resting body is, measured from one of its bones. */
	FVector FromBone(FName Bone, const FVector& OnBody, FQuat& OutUpright) const;
	void Play(EMotion Motion, bool bLoop, float Rate);
	void Animate(const collapse::Unit& Unit, const collapse::Stats& Stats, float Speed, float DeltaSeconds);

	/** Turns and falls over; the actor itself only moves. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Figure;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Person;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequenceBase>> Motions;

	/** Legs of a beast or segments of a worm. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Joints;

	/** Swings on a body with no animations. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Arm;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> WeaponParts;

	FString Weapon;
	FLinearColor WeaponTint = FLinearColor::Black;
	FName RightHand;
	FName LeftHand;
	float WeaponSize = 180.f;
	EMotion Playing = MotionCount;
	float StrideSpeed = 3.f;
	float Height = 1.f;
	float Stride = 0.f;
	float Heading = 0.f;
	float BusyFor = 0.f; // an attack or flinch still showing
	float LastSwing = 9.f;
	float LastHurt = 9.f;
	bool bWorm = false;
	bool bOtherSwing = false;
	bool bPlaced = false;
	bool bDead = false;
};
