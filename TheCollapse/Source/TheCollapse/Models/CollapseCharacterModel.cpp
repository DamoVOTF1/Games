#include "Models/CollapseCharacterModel.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseStyle.h"
#include "ReferenceSkeleton.h"

namespace
{
	// Unreal's template bodies are 180 units tall and face +Y.
	constexpr float PersonHeight = 180.f;

	const FLinearColor Wood(0.10f, 0.05f, 0.02f);
	const FLinearColor Steel(0.40f, 0.43f, 0.48f);
	const FLinearColor Bone(0.45f, 0.40f, 0.30f);
}

ACollapseCharacterModel::ACollapseCharacterModel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
}

UStaticMeshComponent* ACollapseCharacterModel::AddPart(const collapse::Tuning& Tune, USceneComponent* Parent, const TCHAR* ShapeName,
	const FLinearColor& Colour, const FVector& Offset, const FVector& Size, const FRotator& Turn, float Glow, FName BoneName)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent, BoneName);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetStaticMesh(CollapseStyle::Shape(ShapeName));
	Part->SetMaterial(0, CollapseStyle::Paint(this, Tune, Colour, Glow));
	// Things that shine should not throw a shadow from the torch.
	Part->SetCastShadow(Glow <= 0.f);
	// Basic shapes are one block across, so Size in units / 100 is the scale.
	Part->SetRelativeTransform(FTransform(Turn, Offset, Size / CollapseStyle::Block));
	Part->RegisterComponent();
	return Part;
}

USceneComponent* ACollapseCharacterModel::AddJoint(USceneComponent* Parent, const FVector& Offset)
{
	USceneComponent* Joint = NewObject<USceneComponent>(this);
	Joint->SetupAttachment(Parent);
	Joint->SetRelativeLocation(Offset);
	Joint->RegisterComponent();
	return Joint;
}

// ---- Building ---------------------------------------------------------------------

void ACollapseCharacterModel::Build(const collapse::Tuning& Tune, const collapse::Unit& Unit, const collapse::Stats& Stats)
{
	const std::string Section = "Character." + Stats.Id;
	const char* Id = Section.c_str();
	const FString Body = CollapseStyle::Text(Tune, "Models", Id, "Body");
	const float Bulk = Tune.Number("Models", Section, "Bulk");
	const bool bHero = Unit.Kind == collapse::UnitKind::Hero;
	Height = Tune.Number("Models", Section, "Height");
	StrideSpeed = Tune.Number("Models", "Animations", "StrideSpeed");

	const float Tall = Height * CollapseStyle::Block;
	const float Wide = Stats.Radius * 2.f * CollapseStyle::Block * Bulk;
	if (Body == TEXT("Beast"))
	{
		BuildBeast(Tune, Id, Tall, Wide);
	}
	else if (Body == TEXT("Worm"))
	{
		BuildWorm(Tune, Id, Tall, Wide);
	}
	else if (!BuildPerson(Tune, Id, Body, bHero, Tall, Bulk))
	{
		BuildSimplePerson(Tune, Id, bHero, Tall, Wide);
	}
}

FVector ACollapseCharacterModel::FromBone(FName BoneName, const FVector& OnBody, FQuat& OutUpright) const
{
	const FReferenceSkeleton& Skeleton = Person->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform>& Pose = Skeleton.GetRefBonePose();
	FTransform Resting = FTransform::Identity;
	for (int32 Index = Skeleton.FindBoneIndex(BoneName); Index >= 0; Index = Skeleton.GetParentIndex(Index))
	{
		Resting = Resting * Pose[Index];
	}
	OutUpright = Resting.GetRotation().Inverse();
	return Resting.InverseTransformPosition(OnBody);
}

bool ACollapseCharacterModel::BuildPerson(const collapse::Tuning& Tune, const char* Id, const FString& Sex, bool bHero, float Tall, float Bulk)
{
	const FString MeshPath = CollapseStyle::Text(Tune, "Models", "Bodies", Sex == TEXT("Female") ? "Female" : "Male");
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return false;
	}
	const char* const Names[MotionCount] = {"Idle", "Forward", "Back", "Left", "Right", "Jump", "Attack", "AttackTwo", "Hurt", "Death"};
	for (const char* Name : Names)
	{
		Motions.Add(LoadObject<UAnimSequenceBase>(nullptr, *CollapseStyle::Text(Tune, "Models", "Animations", Name), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}

	const float Scale = Tall / PersonHeight;
	Person = NewObject<USkeletalMeshComponent>(this);
	Person->SetupAttachment(Figure);
	Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Person->SetSkeletalMeshAsset(Mesh);
	Person->SetRelativeTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector::ZeroVector, FVector(Scale * Bulk, Scale * Bulk, Scale)));
	Person->RegisterComponent();

	const FString Skin = CollapseStyle::Text(Tune, "Models", Id, "Colour");
	if (!Skin.IsEmpty())
	{
		UMaterialInstanceDynamic* Paint = CollapseStyle::Paint(this, Tune, FLinearColor(FColor::FromHex(Skin)));
		for (int32 Slot = 0; Slot < Person->GetNumMaterials(); ++Slot)
		{
			Person->SetMaterial(Slot, Paint);
		}
	}

	const FName HeadBone(TEXT("head"));
	const FLinearColor EyeColour = CollapseStyle::Colour(Tune, "Models", Id, "Eyes");
	const float EyeGlow = Tune.Number("Models", "World.Shared", "EyeGlow");
	const auto OnHead = [&](const TCHAR* ShapeName, const FLinearColor& Colour, const FVector& OnBody, const FVector& Size, const FRotator& Turn, float Glow)
	{
		FQuat Upright;
		const FVector Offset = FromBone(HeadBone, OnBody, Upright);
		return AddPart(Tune, Person, ShapeName, Colour, Offset, Size, (Upright * Turn.Quaternion()).Rotator(), Glow, HeadBone);
	};
	if (bHero)
	{
		// A lamp on the forehead.
		Eyes.Add(OnHead(TEXT("Sphere"), EyeColour, FVector(0.f, 12.f, 174.f), FVector(8.f, 6.f, 8.f), FRotator::ZeroRotator, EyeGlow));
	}
	else
	{
		for (const float Side : {-1.f, 1.f})
		{
			Eyes.Add(OnHead(TEXT("Sphere"), EyeColour, FVector(Side * 4.5f, 12.5f, 167.f), FVector(6.f, 5.f, 5.f), FRotator::ZeroRotator, EyeGlow));
			if (Tune.Whole("Models", Id, "Horns") != 0)
			{
				OnHead(TEXT("Cone"), Bone, FVector(Side * 11.f, 2.f, 186.f), FVector(8.f, 8.f, 30.f), FRotator(Side * -28.f, 0.f, 0.f), 0.f);
			}
		}
	}

	RightHand = Person->DoesSocketExist(TEXT("HandGrip_R")) ? TEXT("HandGrip_R") : TEXT("hand_r");
	LeftHand = Person->DoesSocketExist(TEXT("HandGrip_L")) ? TEXT("HandGrip_L") : TEXT("hand_l");
	WeaponSize = PersonHeight;
	Play(Idle, true, 1.f);
	return true;
}

void ACollapseCharacterModel::Hold(const collapse::Tuning& Tune, const FString& Look, const FLinearColor& Tint)
{
	if (Look == Weapon && Tint == WeaponTint)
	{
		return;
	}
	Weapon = Look;
	WeaponTint = Tint;
	for (UStaticMeshComponent* Part : WeaponParts)
	{
		Part->DestroyComponent();
	}
	WeaponParts.Reset();
	USceneComponent* Parent = Person ? static_cast<USceneComponent*>(Person) : Arm.Get();
	if (!Parent)
	{
		return; // beasts and worms have no hands
	}

	// Built along the hand's up axis, for someone 180 units tall.
	const float S = WeaponSize / PersonHeight;
	const auto Add = [&](const TCHAR* ShapeName, const FLinearColor& Colour, const FVector& Offset, const FVector& Size,
		float Lean = 0.f, float Glow = 0.f, bool bLeft = false)
	{
		WeaponParts.Add(AddPart(Tune, Parent, ShapeName, Colour, Offset * S, Size * S, FRotator(Lean, 0.f, 0.f), Glow, bLeft ? LeftHand : RightHand));
	};
	const float Shine = Tune.Number("Models", "World.Shared", "WeaponGlow");
	if (Look == TEXT("Pickaxe"))
	{
		Add(TEXT("Cylinder"), Wood, FVector(0.f, 0.f, 26.f), FVector(5.f, 5.f, 90.f));
		Add(TEXT("Cube"), Steel, FVector(0.f, 0.f, 68.f), FVector(16.f, 9.f, 11.f));
		for (const float End : {-1.f, 1.f})
		{
			Add(TEXT("Cone"), Steel, FVector(End * 24.f, 0.f, 65.f), FVector(9.f, 9.f, 36.f), End * -100.f);
		}
	}
	else if (Look == TEXT("Club"))
	{
		Add(TEXT("Cylinder"), Wood, FVector(0.f, 0.f, 18.f), FVector(7.f, 7.f, 66.f));
		Add(TEXT("Sphere"), Tint, FVector(0.f, 0.f, 58.f), FVector(23.f, 23.f, 32.f));
	}
	else if (Look == TEXT("Sword"))
	{
		Add(TEXT("Cylinder"), Wood, FVector::ZeroVector, FVector(5.f, 5.f, 22.f));
		Add(TEXT("Cube"), Steel, FVector(0.f, 0.f, 13.f), FVector(28.f, 6.f, 5.f));
		Add(TEXT("Cube"), Tint, FVector(0.f, 0.f, 56.f), FVector(10.f, 2.5f, 82.f), 0.f, Shine);
		Add(TEXT("Cone"), Tint, FVector(0.f, 0.f, 104.f), FVector(10.f, 2.5f, 16.f), 0.f, Shine);
	}
	else if (Look == TEXT("Axe"))
	{
		Add(TEXT("Cylinder"), Wood, FVector(0.f, 0.f, 30.f), FVector(7.f, 7.f, 120.f));
		for (const float End : {-1.f, 1.f})
		{
			Add(TEXT("Cylinder"), Steel, FVector(End * 15.f, 0.f, 76.f), FVector(34.f, 6.f, 46.f));
			Add(TEXT("Cube"), Tint, FVector(End * 33.f, 0.f, 76.f), FVector(4.f, 5.f, 40.f), 0.f, Shine);
		}
	}
	else if (Look == TEXT("Staff"))
	{
		Add(TEXT("Cylinder"), Wood, FVector(0.f, 0.f, 10.f), FVector(5.f, 5.f, 150.f));
		Add(TEXT("Sphere"), Tint, FVector(0.f, 0.f, 92.f), FVector(16.f), 0.f, Shine * 2.f);
	}
	else if (Look == TEXT("Bow"))
	{
		for (const float End : {-1.f, 1.f})
		{
			Add(TEXT("Cylinder"), Tint, FVector(6.f, 0.f, End * 22.f), FVector(4.5f, 4.5f, 46.f), End * 14.f, 0.f, true);
			Add(TEXT("Cylinder"), Tint, FVector(-7.f, 0.f, End * 56.f), FVector(3.5f, 3.5f, 34.f), End * 32.f, 0.f, true);
		}
		Add(TEXT("Cylinder"), Bone, FVector(-16.f, 0.f, 0.f), FVector(1.2f, 1.2f, 140.f), 0.f, 0.f, true);
	}
}

void ACollapseCharacterModel::BuildSimplePerson(const collapse::Tuning& Tune, const char* Id, bool bHero, float Tall, float Wide)
{
	const FString Skin = CollapseStyle::Text(Tune, "Models", Id, "Colour");
	const FLinearColor Body = Skin.IsEmpty() ? FLinearColor(0.35f, 0.18f, 0.08f) : FLinearColor(FColor::FromHex(Skin));
	const FLinearColor EyeColour = CollapseStyle::Colour(Tune, "Models", Id, "Eyes");
	const float EyeGlow = Tune.Number("Models", "World.Shared", "EyeGlow");
	const float HeadSize = FMath::Min(Tall * 0.36f, Wide * 0.8f);
	AddPart(Tune, Figure, TEXT("Cylinder"), Body, FVector(0.f, 0.f, Tall * 0.36f), FVector(Wide * 0.6f, Wide * 0.85f, Tall * 0.66f));
	AddPart(Tune, Figure, TEXT("Sphere"), Body * 1.3f, FVector(0.f, 0.f, Tall * 0.82f), FVector(HeadSize));
	for (const float Side : {-1.f, 1.f})
	{
		const float Across = bHero ? 0.f : Side * HeadSize * 0.2f;
		Eyes.Add(AddPart(Tune, Figure, TEXT("Sphere"), EyeColour, FVector(HeadSize * 0.46f, Across, Tall * 0.85f), FVector(HeadSize * 0.16f), FRotator::ZeroRotator, EyeGlow));
	}
	Arm = AddJoint(Figure, FVector(Wide * 0.2f, Wide * 0.55f, Tall * 0.5f));
	WeaponSize = Tall;
}

void ACollapseCharacterModel::BuildBeast(const collapse::Tuning& Tune, const char* Id, float Tall, float Wide)
{
	const FLinearColor Fur = CollapseStyle::Colour(Tune, "Models", Id, "Colour");
	const FLinearColor Dark = Fur * 0.6f;
	const float EyeGlow = Tune.Number("Models", "World.Shared", "EyeGlow");
	const float Long = Wide * 1.5f;
	// Chest, haunches, neck, head, snout, ears and tail, facing +X.
	AddPart(Tune, Figure, TEXT("Sphere"), Fur, FVector(Long * 0.24f, 0.f, Tall * 0.62f), FVector(Long * 0.62f, Wide * 0.62f, Tall * 0.58f));
	AddPart(Tune, Figure, TEXT("Sphere"), Fur, FVector(-Long * 0.26f, 0.f, Tall * 0.58f), FVector(Long * 0.62f, Wide * 0.50f, Tall * 0.48f));
	AddPart(Tune, Figure, TEXT("Sphere"), Dark, FVector(Long * 0.50f, 0.f, Tall * 0.80f), FVector(Long * 0.34f, Wide * 0.36f, Tall * 0.44f), FRotator(-35.f, 0.f, 0.f));
	AddPart(Tune, Figure, TEXT("Sphere"), Fur, FVector(Long * 0.66f, 0.f, Tall * 0.88f), FVector(Long * 0.32f, Wide * 0.38f, Tall * 0.36f));
	AddPart(Tune, Figure, TEXT("Cone"), Dark, FVector(Long * 0.86f, 0.f, Tall * 0.82f), FVector(Wide * 0.20f, Wide * 0.20f, Long * 0.30f), FRotator(-90.f, 0.f, 0.f));
	AddPart(Tune, Figure, TEXT("Cone"), Dark, FVector(-Long * 0.70f, 0.f, Tall * 0.66f), FVector(Wide * 0.20f, Wide * 0.20f, Long * 0.55f), FRotator(70.f, 0.f, 0.f));
	for (const float Side : {-1.f, 1.f})
	{
		AddPart(Tune, Figure, TEXT("Cone"), Dark, FVector(Long * 0.60f, Side * Wide * 0.12f, Tall * 1.10f), FVector(Wide * 0.12f, Wide * 0.12f, Tall * 0.24f));
		Eyes.Add(AddPart(Tune, Figure, TEXT("Sphere"), CollapseStyle::Colour(Tune, "Models", Id, "Eyes"),
			FVector(Long * 0.78f, Side * Wide * 0.11f, Tall * 0.95f), FVector(Wide * 0.09f), FRotator::ZeroRotator, EyeGlow));
		for (const float End : {1.f, -1.f})
		{
			USceneComponent* Leg = AddJoint(Figure, FVector(End * Long * 0.34f, Side * Wide * 0.20f, Tall * 0.46f));
			AddPart(Tune, Leg, TEXT("Cylinder"), Dark, FVector(0.f, 0.f, -Tall * 0.23f), FVector(Wide * 0.13f, Wide * 0.13f, Tall * 0.46f));
			Joints.Add(Leg);
		}
	}
}

void ACollapseCharacterModel::BuildWorm(const collapse::Tuning& Tune, const char* Id, float Tall, float Wide)
{
	bWorm = true;
	const FLinearColor Flesh = CollapseStyle::Colour(Tune, "Models", Id, "Colour");
	const float EyeGlow = Tune.Number("Models", "World.Shared", "EyeGlow");
	for (int32 I = 0; I < 6; ++I)
	{
		const float Size = 1.f - 0.12f * static_cast<float>(I);
		USceneComponent* Segment = AddJoint(Figure, FVector(Wide * (0.35f - 0.32f * static_cast<float>(I)), 0.f, Tall * 0.42f * Size));
		AddPart(Tune, Segment, TEXT("Sphere"), I % 2 == 0 ? Flesh : Flesh * 0.7f, FVector::ZeroVector, FVector(Wide * 0.5f, Wide * 0.8f, Tall * 0.9f) * Size);
		if (I == 0)
		{
			for (const float Side : {-1.f, 1.f})
			{
				Eyes.Add(AddPart(Tune, Segment, TEXT("Sphere"), CollapseStyle::Colour(Tune, "Models", Id, "Eyes"),
					FVector(Wide * 0.20f, Side * Wide * 0.18f, Tall * 0.24f), FVector(Wide * 0.10f), FRotator::ZeroRotator, EyeGlow));
				// Jaws.
				AddPart(Tune, Segment, TEXT("Cone"), Bone, FVector(Wide * 0.34f, Side * Wide * 0.16f, -Tall * 0.06f),
					FVector(Wide * 0.10f, Wide * 0.10f, Wide * 0.34f), FRotator(-90.f, Side * -18.f, 0.f));
			}
		}
		Joints.Add(Segment);
	}
}

// ---- Moving -----------------------------------------------------------------------

void ACollapseCharacterModel::Play(EMotion Motion, bool bLoop, float Rate)
{
	if (!Person || !Motions.IsValidIndex(Motion) || !Motions[Motion])
	{
		return;
	}
	if (Playing != Motion || !bLoop)
	{
		Playing = Motion;
		Person->PlayAnimation(Motions[Motion], bLoop);
	}
	Person->SetPlayRate(Rate);
}

void ACollapseCharacterModel::Die()
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	for (UStaticMeshComponent* Eye : Eyes)
	{
		Eye->SetVisibility(false);
	}
	if (Person)
	{
		Play(Death, false, 1.4f);
	}
	else
	{
		Figure->SetRelativeRotation(FRotator(0.f, Heading, 85.f));
		Figure->SetRelativeLocation(FVector(0.f, 0.f, 14.f));
	}
}

void ACollapseCharacterModel::Follow(const collapse::Unit& Unit, const collapse::Stats& Stats, float JumpTime, float DeltaSeconds)
{
	if (!Unit.Alive)
	{
		Die();
		return;
	}
	const FVector Goal = CollapseStyle::ToWorld(Unit.Pos);
	const FVector Here = GetActorLocation();
	const bool bSnap = !bPlaced || FVector::Dist(Here, Goal) > 2.f * CollapseStyle::Block;
	SetActorLocation(bSnap ? Goal : FMath::VInterpTo(Here, Goal, DeltaSeconds, 25.f));

	const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(Unit.Facing.Y, Unit.Facing.X));
	Heading = bSnap ? Wanted : Heading + FMath::FindDeltaAngleDegrees(Heading, Wanted) * FMath::Min(1.f, DeltaSeconds * 14.f);
	bPlaced = true;

	const float InAir = Unit.JumpFor > 0.f ? FMath::Sin(UE_PI * FMath::Clamp(Unit.JumpFor / JumpTime, 0.f, 1.f)) : 0.f;
	Figure->SetRelativeLocation(FVector(0.f, 0.f, InAir * 55.f));
	Figure->SetRelativeRotation(FRotator(0.f, Heading, 0.f));
	Animate(Unit, Stats, Unit.Vel.Length(), DeltaSeconds);
	LastSwing = Unit.SinceSwing;
	LastHurt = Unit.SinceHurt;
}

void ACollapseCharacterModel::Animate(const collapse::Unit& Unit, const collapse::Stats& Stats, float Speed, float DeltaSeconds)
{
	BusyFor -= DeltaSeconds;
	Stride += DeltaSeconds * Speed * 5.f / FMath::Max(Height, 0.3f);
	const float Lunge = FMath::Clamp(Unit.SinceSwing / 0.3f, 0.f, 1.f);
	const float Swing = Lunge < 1.f ? FMath::Sin(Lunge * UE_PI) : 0.f;

	if (Person)
	{
		const bool bSwung = Unit.SinceSwing < LastSwing;
		const bool bHit = Unit.SinceHurt < LastHurt;
		if (Unit.JumpFor > 0.f)
		{
			if (Playing != Jump)
			{
				Play(Jump, false, 1.5f);
			}
			BusyFor = 0.f;
		}
		else if (bSwung)
		{
			// Fit the whole swing into the time before the next one.
			bOtherSwing = !bOtherSwing;
			const EMotion Which = bOtherSwing ? Attack : AttackTwo;
			BusyFor = FMath::Clamp(Stats.Interval, 0.3f, 0.7f);
			Play(Which, false, Motions[Which] ? FMath::Clamp(Motions[Which]->GetPlayLength() / BusyFor, 1.f, 3.f) : 1.f);
		}
		else if (bHit && BusyFor <= 0.f && Unit.Kind == collapse::UnitKind::Enemy)
		{
			BusyFor = 0.25f;
			Play(Hurt, false, 2.f);
		}
		else if (BusyFor <= 0.f)
		{
			if (Speed < 0.3f)
			{
				Play(Idle, true, 1.f);
				return;
			}
			// Legs go the way the body is moving, whichever way it faces.
			const collapse::Vec Way = Unit.Vel.Unit();
			const float Along = Way.Dot(Unit.Facing);
			const float Across = Unit.Facing.X * Way.Y - Unit.Facing.Y * Way.X;
			const EMotion Which = FMath::Abs(Along) >= FMath::Abs(Across) ? (Along >= 0.f ? Forward : Back) : (Across > 0.f ? Right : Left);
			Play(Which, true, FMath::Clamp(Speed / (StrideSpeed * Height), 0.5f, 2.2f));
		}
		return;
	}

	for (int32 I = 0; I < Joints.Num(); ++I)
	{
		if (bWorm)
		{
			// A wave runs down the body; the head rears up to bite.
			const float Phase = Stride * 0.8f - static_cast<float>(I) * 0.9f;
			FVector At = Joints[I]->GetRelativeLocation();
			At.Y = FMath::Sin(Phase) * 7.f;
			Joints[I]->SetRelativeLocation(At);
			Joints[I]->SetRelativeRotation(FRotator(I == 0 ? Swing * 45.f : 0.f, FMath::Cos(Phase) * 12.f, 0.f));
		}
		else
		{
			// Legs were added as left front, left back, right front, right back: diagonal pairs move together.
			const float Phase = I == 0 || I == 3 ? 0.f : UE_PI;
			Joints[I]->SetRelativeRotation(FRotator(FMath::Sin(Stride + Phase) * (Speed > 0.3f ? 38.f : 0.f), 0.f, 0.f));
		}
	}
	if (Arm)
	{
		Arm->SetRelativeRotation(FRotator(-100.f * Swing, 0.f, 0.f));
	}
	else if (!bWorm)
	{
		Figure->SetRelativeLocation(FVector(Unit.Facing.X, Unit.Facing.Y, 0.35f) * (Swing * 28.f));
	}
}
