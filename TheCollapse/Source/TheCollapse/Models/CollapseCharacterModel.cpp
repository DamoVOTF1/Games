#include "Models/CollapseCharacterModel.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseMesh.h"
#include "Models/CollapseStyle.h"
#include "ReferenceSkeleton.h"

namespace
{
	// How tall the models are as sculpted, in units. Unreal's template bodies are 180 and face +Y.
	constexpr float PersonHeight = 180.f;
	constexpr float BeastHeight = 62.f;
	constexpr float WormHeight = 45.f;

	/** Bones that clothes can hang from. */
	const TCHAR* const Bones[] = {TEXT("head"), TEXT("spine_05"), TEXT("spine_03"), TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r"),
		TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"),
		TEXT("foot_l"), TEXT("foot_r")};

	/** Where a worm's six segments sit, head first. Tools/models/beasts.py has the same numbers. */
	const FVector WormJoints[] = {FVector(27.0, 0.0, 19.0), FVector(11.0, 0.0, 18.0), FVector(-5.0, 0.0, 17.0),
		FVector(-20.0, 0.0, 15.0), FVector(-34.0, 0.0, 12.0), FVector(-46.0, 0.0, 9.0)};
}

ACollapseCharacterModel::ACollapseCharacterModel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
}

UStaticMeshComponent* ACollapseCharacterModel::AddPart(USceneComponent* Parent, const FString& Model, const FTransform& Where, FName Bone)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent, Bone);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetStaticMesh(CollapseMesh::Load(Model));
	Part->SetMaterial(0, Skin);
	Part->SetLightingChannels(true, true, false);
	Part->SetRelativeTransform(Where);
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

void ACollapseCharacterModel::Build(const collapse::Tuning& Tune, const collapse::Stats& Stats)
{
	const std::string Section = "Character." + Stats.Id;
	const FString Id = CollapseStyle::ToFString(Stats.Id);
	const FString Body = CollapseStyle::Text(Tune, "Models", Section.c_str(), "Body");
	Height = Tune.Number("Models", Section, "Height");
	Glow = Tune.Number("Models", "World.Shared", "ModelGlow");
	StrideSpeed = Tune.Number("Models", "Animations", "StrideSpeed");
	WalkSpeed = Tune.Number("Models", "Animations", "WalkSpeed");
	WalkBelow = Tune.Number("Models", "Animations", "WalkBelow");
	Skin = CollapseStyle::Sculpted(this, Tune, Glow);
	if (Body == TEXT("Beast"))
	{
		BuildBeast(Id);
	}
	else if (Body == TEXT("Worm"))
	{
		BuildWorm(Id);
	}
	else if (Body == TEXT("Lump"))
	{
		// Just sits there.
		bLump = true;
		Figure->SetRelativeScale3D(FVector(Height));
		AddPart(Figure, Id + TEXT("_0"), FTransform::Identity);
	}
	else if (!BuildPerson(Tune, Body))
	{
		BuildSimplePerson(Tune, Stats.Radius * 2.f * CollapseStyle::Block);
	}
	if (CollapseMesh::Exists(Id + TEXT("_Seated")))
	{
		Seated = AddPart(Figure, Id + TEXT("_Seated"), FTransform(FRotator(0.f, -90.f, 0.f), FVector::ZeroVector, FVector(Height * CollapseStyle::Block / PersonHeight)));
		Seated->SetVisibility(false);
	}
}

bool ACollapseCharacterModel::BuildPerson(const collapse::Tuning& Tune, const FString& Sex)
{
	const FString MeshPath = CollapseStyle::Text(Tune, "Models", "Bodies", Sex == TEXT("Female") ? "Female" : "Male");
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return false;
	}
	const char* const Names[MotionCount] = {"Idle", "Forward", "Back", "Left", "Right", "Jump", "Attack", "AttackTwo", "AttackThree", "Charged", "Hurt", "Death", "WalkForward", "WalkBack", "WalkLeft", "WalkRight"};
	for (const char* Name : Names)
	{
		Motions.Add(LoadObject<UAnimSequenceBase>(nullptr, *CollapseStyle::Text(Tune, "Models", "Animations", Name), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	for (const std::string& Section : Tune.Sections("Skills", "Skill."))
	{
		const std::string Wanted = Tune.Text("Models", Section, "Motion");
		int32 Which = Attack;
		for (int32 I = 0; I < MotionCount; ++I)
		{
			Which = Wanted == Names[I] ? I : Which;
		}
		SkillMotions.Add(Which);
	}
	Person = NewObject<USkeletalMeshComponent>(this);
	Person->SetupAttachment(Figure);
	Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Person->SetSkeletalMeshAsset(Mesh);
	Person->SetLightingChannels(true, true, false);
	// The same size every way: clothes on a turned bone would come out skewed otherwise.
	Person->SetRelativeTransform(FTransform(FRotator(0.f, -90.f, 0.f), FVector::ZeroVector, FVector(Height * CollapseStyle::Block / PersonHeight)));
	Person->RegisterComponent();
	Play(Idle, true, 1.f);
	return true;
}

bool ACollapseCharacterModel::Settle(const collapse::Unit& Unit)
{
	using collapse::Posture;
	const bool bSit = Unit.Pose == Posture::Seated && Seated;
	if (bSit != bSitting)
	{
		bSitting = bSit;
		Seated->SetVisibility(bSit);
		if (Person)
		{
			Person->SetVisibility(!bSit, true);
		}
	}
	const bool bFallen = Unit.Pose == Posture::Down;
	if (bFallen && !bDown)
	{
		bRising = false;
		Play(Death, false, 1.8f);
	}
	else if (bFallen && !bRising && Unit.StunFor < 0.6f && Person && Motions[Death])
	{
		// The same fall backwards.
		bRising = true;
		const float Long = Motions[Death]->GetPlayLength();
		Person->PlayAnimation(Motions[Death], false);
		Person->SetPosition(Long, false);
		Person->SetPlayRate(-Long / 0.6f);
	}
	if (bDown && !bFallen)
	{
		Playing = MotionCount; // so that it goes back to standing
		BusyFor = 0.f;
	}
	bDown = bFallen;
	return bSit || bFallen;
}

bool ACollapseCharacterModel::HasChanged(uint32 Clothing)
{
	const bool bChanged = !bDressed || Clothing != LastClothing;
	bDressed = true;
	LastClothing = Clothing;
	return bChanged;
}

void ACollapseCharacterModel::Wear(const collapse::Tuning& Tune, const FString& Outfit, const TArray<FString>& Things)
{
	const FString Everything = Outfit + TEXT(" ") + FString::Join(Things, TEXT(" "));
	if (!Person || Everything == Wearing)
	{
		return;
	}
	Wearing = Everything;
	for (UStaticMeshComponent* Piece : Clothes)
	{
		Piece->DestroyComponent();
	}
	Clothes.Reset();

	// What shows of the body underneath: legs and arms in one colour, trunk and hands in the other.
	const std::string Section = "Outfit." + std::string(TCHAR_TO_UTF8(*Outfit));
	FLinearColor Under[2] = {CollapseStyle::Colour(Tune, "Models", Section.c_str(), "Limbs"), CollapseStyle::Colour(Tune, "Models", Section.c_str(), "Trunk")};
	for (const FString& Thing : Things)
	{
		const std::string Gloves = "Worn." + std::string(TCHAR_TO_UTF8(*Thing));
		if (Tune.Has("Models", Gloves, "Hands"))
		{
			Under[1] = CollapseStyle::Colour(Tune, "Models", Gloves.c_str(), "Hands");
		}
	}
	for (int32 Slot = 0; Slot < FMath::Min(2, Person->GetNumMaterials()); ++Slot)
	{
		Person->SetMaterial(Slot, CollapseStyle::Paint(this, Tune, Under[Slot]));
	}

	TArray<FString> Over;
	CollapseStyle::Text(Tune, "Models", "Worn", "Over").ParseIntoArray(Over, TEXT(","));
	FString Sex;
	Outfit.Split(TEXT("_"), &Sex, nullptr);
	const FReferenceSkeleton& Skeleton = Person->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform>& Pose = Skeleton.GetRefBonePose();
	for (const TCHAR* Bone : Bones)
	{
		int32 Index = Skeleton.FindBoneIndex(FName(Bone));
		if (Index < 0)
		{
			continue;
		}
		// Each piece is sculpted in place on the resting body, so take away where its bone rests.
		FTransform Resting = FTransform::Identity;
		for (; Index >= 0; Index = Skeleton.GetParentIndex(Index))
		{
			Resting = Resting * Pose[Index];
		}
		const FTransform Where = Resting.Inverse();
		bool bCovered = false;
		for (const FString& Thing : Things)
		{
			FString Model = TEXT("Worn_") + Thing + TEXT("_") + Sex + TEXT("_") + Bone;
			if (!CollapseMesh::Exists(Model))
			{
				Model = TEXT("Worn_") + Thing + TEXT("_") + Bone;
				if (!CollapseMesh::Exists(Model))
				{
					continue;
				}
			}
			Clothes.Add(AddPart(Person, Model, Where, FName(Bone)));
			bCovered = bCovered || !Over.Contains(Thing);
		}
		// Under a hat there is still a head.
		const bool bHead = FCString::Strcmp(Bone, TEXT("head")) == 0;
		const FString Bare = Outfit + TEXT("_Bare");
		const bool bBare = bHead && (bCovered || Tune.Number("Models", "Worn", "OwnHat") <= 0.f) && CollapseMesh::Exists(Bare);
		const FString Model = bBare ? Bare : Outfit + TEXT("_") + Bone;
		if ((!bCovered || bHead) && CollapseMesh::Exists(Model))
		{
			Clothes.Add(AddPart(Person, Model, Where, FName(Bone)));
		}
	}
}

void ACollapseCharacterModel::Hold(const FString& Weapon, bool bLeftHand)
{
	if (Weapon == Holding)
	{
		return;
	}
	Holding = Weapon;
	if (InHand)
	{
		InHand->DestroyComponent();
		InHand = nullptr;
	}
	if (Weapon == TEXT("None") || Weapon.IsEmpty())
	{
		return;
	}
	const FString Model = TEXT("Weapon_") + Weapon;
	if (Person)
	{
		const FName Grip = bLeftHand ? FName(TEXT("HandGrip_L")) : FName(TEXT("HandGrip_R"));
		const FName Hand = bLeftHand ? FName(TEXT("hand_l")) : FName(TEXT("hand_r"));
		InHand = AddPart(Person, Model, FTransform::Identity, Person->DoesSocketExist(Grip) ? Grip : Hand);
	}
	else if (Arm)
	{
		InHand = AddPart(Arm, Model, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Height * CollapseStyle::Block / PersonHeight)));
	}
}

void ACollapseCharacterModel::BuildSimplePerson(const collapse::Tuning& Tune, float Wide)
{
	// Stands in when Unreal's template bodies are not there.
	const float Tall = Height * CollapseStyle::Block;
	const float HeadSize = FMath::Min(Tall * 0.36f, Wide * 0.8f);
	const auto Add = [&](const TCHAR* ShapeName, const FVector& Offset, const FVector& Size)
	{
		UStaticMeshComponent* Part = AddPart(Figure, TEXT("Plain"), FTransform(FQuat::Identity, Offset, Size / CollapseStyle::Block));
		Part->SetStaticMesh(CollapseStyle::Shape(ShapeName));
		Part->SetMaterial(0, CollapseStyle::Paint(this, Tune, FLinearColor(0.35f, 0.18f, 0.08f)));
	};
	Add(TEXT("Cylinder"), FVector(0.f, 0.f, Tall * 0.36f), FVector(Wide * 0.6f, Wide * 0.85f, Tall * 0.66f));
	Add(TEXT("Sphere"), FVector(0.f, 0.f, Tall * 0.82f), FVector(HeadSize));
	Arm = AddJoint(Figure, FVector(Wide * 0.2f, Wide * 0.55f, Tall * 0.5f));
}

void ACollapseCharacterModel::BuildBeast(const FString& Id)
{
	Figure->SetRelativeScale3D(FVector(Height * CollapseStyle::Block / BeastHeight));
	AddPart(Figure, Id + TEXT("_Body"), FTransform::Identity);
	Head = AddJoint(Figure, FVector(42.f, 0.f, 61.f));
	AddPart(Head, Id + TEXT("_Head"), FTransform::Identity);
	Tail = AddJoint(Figure, FVector(-34.f, 0.f, 44.f));
	AddPart(Tail, Id + TEXT("_Tail"), FTransform::Identity);
	for (const float Side : {1.f, -1.f})
	{
		// The other side is the same leg in a mirror.
		const FTransform Mirror(FQuat::Identity, FVector::ZeroVector, FVector(1.f, Side, 1.f));
		for (const bool bFront : {true, false})
		{
			const FString End = bFront ? TEXT("_Front") : TEXT("_Back");
			USceneComponent* Upper = AddJoint(Figure, FVector(bFront ? 22.f : -23.f, Side * 8.5f, 34.f));
			AddPart(Upper, Id + End + TEXT("Upper"), Mirror);
			USceneComponent* Lower = AddJoint(Upper, FVector(bFront ? 3.f : -1.f, 0.f, -18.5f));
			AddPart(Lower, Id + End + TEXT("Lower"), Mirror);
			Joints.Add(Upper);
			Joints.Add(Lower);
		}
	}
}

void ACollapseCharacterModel::BuildWorm(const FString& Id)
{
	bWorm = true;
	Figure->SetRelativeScale3D(FVector(Height * CollapseStyle::Block / WormHeight));
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(WormJoints)); ++I)
	{
		USceneComponent* Segment = AddJoint(Figure, WormJoints[I]);
		AddPart(Segment, Id + FString::Printf(TEXT("_%d"), I), FTransform::Identity);
		Joints.Add(Segment);
	}
	if (Id == TEXT("Grub"))
	{
		// A mouth that is put away until it is wanted.
		JawUp = AddJoint(Joints[0], FVector(6.0, 0.0, -1.0));
		JawDown = AddJoint(Joints[0], FVector(6.0, 0.0, -1.0));
		AddPart(JawUp, Id + TEXT("_upper"), FTransform::Identity);
		AddPart(JawDown, Id + TEXT("_lower"), FTransform::Identity);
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
	if (Skin)
	{
		// The light goes out of its eyes.
		Skin->SetScalarParameterValue(TEXT("Glow"), 0.f);
		Skin->SetScalarParameterValue(TEXT("Flash"), 0.f);
	}
	if (Person)
	{
		Play(Death, false, 1.4f);
	}
	else
	{
		Figure->SetRelativeRotation(FRotator(0.f, Heading, 85.f));
		Figure->SetRelativeLocation(FVector(0.f, 0.f, Height * 20.f));
	}
}

void ACollapseCharacterModel::SetPace(float Pace)
{
	if (Person)
	{
		Person->GlobalAnimRateScale = Pace;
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
	// Worms have teeth for it. Everybody else leans back before they let you have it.
	const float Leans = !bWorm && Unit.BiteIn > 0.f && Stats.Windup > 0.f ? FMath::Sin(UE_PI * 0.5f * FMath::Clamp((Stats.Windup - Unit.BiteIn) / (0.7f * Stats.Windup), 0.f, 1.f)) : 0.f;
	Figure->SetRelativeRotation(FRotator(24.f * Leans, Heading, 0.f));
	Flash = Unit.SinceHurt < LastHurt ? 1.f : FMath::Max(0.f, Flash - DeltaSeconds * 7.f);
	if (Skin)
	{
		Skin->SetScalarParameterValue(TEXT("Flash"), Flash);
	}
	if (!Settle(Unit))
	{
		Animate(Unit, Stats, Unit.Vel.Length(), DeltaSeconds);
	}
	LastSwing = Unit.SinceSwing;
	LastHurt = Unit.SinceHurt;
	LastJump = Unit.JumpFor;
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
		if (bSwung)
		{
			// Fit the whole swing into the time before the next one. A skill that has been learnt has a swing of its own.
			bOtherSwing = !bOtherSwing;
			const bool bSkill = Unit.SkillLook >= 0 && Unit.SinceDig > Unit.SinceSwing && SkillMotions.IsValidIndex(Unit.Skill);
			const EMotion Which = bSkill ? static_cast<EMotion>(SkillMotions[Unit.Skill]) : bOtherSwing ? Attack : AttackTwo;
			BusyFor = FMath::Clamp(Stats.Interval, bSkill ? 0.45f : 0.3f, 0.7f);
			Play(Which, false, Motions[Which] ? FMath::Clamp(Motions[Which]->GetPlayLength() / BusyFor, 1.f, 3.f) : 1.f);
		}
		else if (Unit.JumpFor > 0.f && (LastJump <= 0.f || BusyFor <= 0.f))
		{
			if (Playing != Jump)
			{
				Play(Jump, false, 1.5f);
			}
			BusyFor = 0.f;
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
			// Walks when it is slow, and runs when it is not.
			const bool bWalking = Speed < WalkBelow * Height && Motions[WalkForward + (Which - Forward)];
			Play(bWalking ? static_cast<EMotion>(WalkForward + (Which - Forward)) : Which, true, FMath::Clamp(Speed / ((bWalking ? WalkSpeed : StrideSpeed) * Height), 0.5f, 2.2f));
		}
		return;
	}

	if (bLump)
	{
		// It rocks harder and harder until whatever is in there gets out.
		const float Soon = FMath::Clamp(1.f - Unit.SpecialFor / 2.f, 0.f, 1.f);
		Figure->SetRelativeRotation(FRotator(9.f * Soon * FMath::Sin(Unit.SpecialFor * 21.f), Heading, 7.f * Soon * FMath::Sin(Unit.SpecialFor * 17.f)));
		Figure->SetRelativeScale3D(FVector(Height) * (1.f + 0.05f * FMath::Sin(Unit.SpecialFor * 5.f)));
		return;
	}
	const float Beat = FMath::Clamp(Speed / 1.5f, 0.f, 1.f);
	if (bWorm)
	{
		for (int32 I = 0; I < Joints.Num(); ++I)
		{
			// A wave runs down the body, side to side and up and down. The head rears up to bite.
			const float Phase = Stride * 0.8f - static_cast<float>(I) * 0.9f;
			const float Idling = FMath::Sin(Unit.SinceSwing * 2.f + static_cast<float>(I)) * 0.8f;
			const float Rear = I == 0 ? 1.f : I == 1 ? 0.45f : 0.f;
			Joints[I]->SetRelativeLocation(WormJoints[I] + FVector(Swing * 9.f * Rear, FMath::Sin(Phase) * 5.f * Beat,
				FMath::Max(0.f, FMath::Sin(Phase * 2.f)) * 3.f * Beat + Idling + Swing * 9.f * Rear));
			Joints[I]->SetRelativeRotation(FRotator(Swing * 32.f * Rear, FMath::Cos(Phase) * 11.f * Beat, 0.f));
		}
		if (JawUp && JawDown)
		{
			// Out come the teeth, wide open and shaking, and they snap shut when it bites.
			const float Shows = Unit.BiteIn > 0.f && Stats.Windup > 0.f ? FMath::Clamp((Stats.Windup - Unit.BiteIn) / 0.18f, 0.f, 1.f) : 0.f;
			const bool bShuts = Unit.BiteIn <= 0.f && Unit.SinceSwing < 0.3f;
			Teeth = bShuts ? 1.f : FMath::Max(Shows, Teeth - DeltaSeconds * 6.f);
			const float Size = FMath::Max(0.02f, 1.25f * FMath::InterpEaseOut(0.f, 1.f, Teeth, 2.5f));
			const float Open = bShuts ? 40.f * FMath::Max(0.f, 1.f - Unit.SinceSwing / 0.07f) : 40.f * Shows + 4.f * FMath::Sin(Unit.BiteIn * 60.f) * Shows;
			JawUp->SetRelativeScale3D(FVector(Size));
			JawDown->SetRelativeScale3D(FVector(Size));
			JawUp->SetRelativeRotation(FRotator(Open, 0.f, 0.f));
			JawDown->SetRelativeRotation(FRotator(-Open, 0.f, 0.f));
			Joints[0]->AddRelativeLocation(FVector(-5.f, 0.f, 9.f) * Shows);
			Joints[0]->AddRelativeRotation(FRotator(14.f * Shows, 0.f, 0.f));
		}
		return;
	}
	if (Head)
	{
		for (int32 Leg = 0; Leg < 4; ++Leg)
		{
			// Added as right front, right back, left front, left back: diagonal pairs move together.
			const float Phase = Stride + (Leg == 0 || Leg == 3 ? 0.f : UE_PI);
			const bool bFront = Leg % 2 == 0;
			Joints[Leg * 2]->SetRelativeRotation(FRotator(FMath::Sin(Phase) * 34.f * Beat + Swing * (bFront ? 30.f : -18.f), 0.f, 0.f));
			// The knee folds as the leg comes forward.
			Joints[Leg * 2 + 1]->SetRelativeRotation(FRotator(-FMath::Max(0.f, FMath::Cos(Phase)) * 46.f * Beat, 0.f, 0.f));
		}
		Head->SetRelativeRotation(FRotator(FMath::Sin(Stride * 2.f) * 4.f * Beat - Swing * 24.f, FMath::Sin(Stride * 0.5f) * 5.f * Beat, 0.f));
		Tail->SetRelativeRotation(FRotator(-14.f + 26.f * Beat, FMath::Sin(Stride * 0.7f + Unit.SinceSwing) * 16.f, 0.f));
		// Bounds as it runs and springs as it bites.
		Figure->SetRelativeLocation(FVector(Unit.Facing.X, Unit.Facing.Y, 0.35f) * (Swing * 30.f) + FVector(0.f, 0.f, FMath::Abs(FMath::Sin(Stride)) * 4.f * Beat));
		return;
	}
	if (Arm)
	{
		Arm->SetRelativeRotation(FRotator(-100.f * Swing, 0.f, 0.f));
	}
}
