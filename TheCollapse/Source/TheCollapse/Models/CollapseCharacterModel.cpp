#include "Models/CollapseCharacterModel.h"

#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseAnimation.h"
#include "Models/CollapseMesh.h"
#include "Models/CollapseStyle.h"
#include "ReferenceSkeleton.h"

namespace
{
	// How tall the models are as sculpted, in units. Unreal's template bodies are 180 and face +Y.
	constexpr float PersonHeight = 180.f;
	constexpr float BeastHeight = 62.f;
	constexpr float WormHeight = 45.f;
	/** From a beast's hip to the ground. */
	constexpr float BeastLeg = 34.f;

	/** Bones that clothes can hang from. */
	const TCHAR* const Bones[] = {TEXT("head"), TEXT("spine_05"), TEXT("spine_03"), TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r"),
		TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"),
		TEXT("foot_l"), TEXT("foot_r")};

	/** Where a worm's six segments sit, head first. Tools/models/beasts.py has the same numbers. */
	const FVector WormJoints[] = {FVector(27.0, 0.0, 19.0), FVector(11.0, 0.0, 18.0), FVector(-5.0, 0.0, 17.0),
		FVector(-20.0, 0.0, 15.0), FVector(-34.0, 0.0, 12.0), FVector(-46.0, 0.0, 9.0)};
	/** How far behind each segment is the one after it, and how long that makes one whole ripple. */
	constexpr float WormLag = 0.9f;
	constexpr float WormRipple = UE_TWO_PI / WormLag * (27.f + 46.f) / 5.f;

	/** One leg of a beast at some point of its stride. */
	struct FLegStep
	{
		float Fore = 0.f;    // 1 = as far forward as it goes, -1 = as far back
		float Lift = 0.f;    // how much the knee is folded
		bool bDown = false;  // on the ground
	};

	/** While it is down the foot goes back at one steady speed, the same as the ground. Then it swings forward again. */
	FLegStep StepAt(float Phase, float Planted)
	{
		const float Turn = Phase / UE_TWO_PI - FMath::FloorToFloat(Phase / UE_TWO_PI);
		FLegStep Step;
		Step.bDown = Turn < Planted;
		const float Through = Step.bDown ? Turn / Planted : (Turn - Planted) / (1.f - Planted);
		Step.Fore = Step.bDown ? 1.f - 2.f * Through : -FMath::Cos(UE_PI * Through);
		Step.Lift = Step.bDown ? 0.f : FMath::Sin(UE_PI * Through);
		return Step;
	}

	/** Where in one animation the same foot is at the same point of its step as it is in another. */
	float SameStep(const UAnimSequenceBase* Old, const UAnimSequenceBase* New, float At)
	{
		const float OldLong = FMath::Max(0.01f, Old->GetPlayLength());
		const float NewLong = FMath::Max(0.01f, New->GetPlayLength());
		const UAnimSequence* OldSteps = Cast<UAnimSequence>(Old);
		const UAnimSequence* NewSteps = Cast<UAnimSequence>(New);
		if (OldSteps && NewSteps && OldSteps->AuthoredSyncMarkers.Num() > 1 && NewSteps->AuthoredSyncMarkers.Num() > 1)
		{
			// Marked with the moment each foot comes down.
			const TArray<FAnimSyncMarker>& Was = OldSteps->AuthoredSyncMarkers;
			const TArray<FAnimSyncMarker>& Will = NewSteps->AuthoredSyncMarkers;
			int32 Last = Was.Num() - 1;
			for (int32 I = 0; I < Was.Num() && Was[I].Time <= At; ++I)
			{
				Last = I;
			}
			const float OldGap = FMath::Fmod(Was[(Last + 1) % Was.Num()].Time - Was[Last].Time + OldLong, OldLong);
			const float Share = FMath::Clamp(FMath::Fmod(At - Was[Last].Time + OldLong, OldLong) / FMath::Max(0.01f, OldGap), 0.f, 1.f);
			for (int32 I = 0; I < Will.Num(); ++I)
			{
				if (Will[I].MarkerName == Was[Last].MarkerName)
				{
					const float NewGap = FMath::Fmod(Will[(I + 1) % Will.Num()].Time - Will[I].Time + NewLong, NewLong);
					return FMath::Fmod(Will[I].Time + Share * NewGap, NewLong);
				}
			}
		}
		return FMath::Clamp(At / OldLong, 0.f, 1.f) * NewLong;
	}

	/** Brings something to where it should be, without a jolt at either end, in about Settles seconds however long the frames
	    are. Off is how far it is from there, Pace how fast it goes, and GoalMoved how far the goal itself went this frame. */
	void Spring(float& Off, float& Pace, float GoalMoved, float Settles, float DeltaSeconds)
	{
		if (DeltaSeconds <= 0.f)
		{
			Off -= GoalMoved;
			return;
		}
		const float Stiff = 4.7f / FMath::Max(0.01f, Settles);
		const float GoalPace = GoalMoved / DeltaSeconds;
		const float Behind = -2.f * GoalPace / Stiff; // where it stays while the goal keeps moving
		const float Start = Off - Behind;
		const float Drift = Pace - GoalPace + Stiff * Start;
		const float Fade = FMath::Exp(-Stiff * DeltaSeconds);
		Off = (Start + Drift * DeltaSeconds) * Fade + Behind;
		Pace = (Pace - GoalPace - Stiff * Drift * DeltaSeconds) * Fade + GoalPace;
	}

	/** Reads some numbers with commas between them. False if they are not all there. */
	bool Numbers(const collapse::Tuning& Tune, const std::string& Section, const char* Key, float* Into, int32 Count)
	{
		if (!Tune.Has("Models", Section, Key))
		{
			return false;
		}
		TArray<FString> Parts;
		CollapseStyle::Text(Tune, "Models", Section.c_str(), Key).ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != Count)
		{
			return false;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			Into[I] = FCString::Atof(*Parts[I]);
		}
		return true;
	}

	/** Where a weapon goes, given the fist and the middle of the body. The numbers are the six that Models.ini explains. */
	FTransform Grasped(const FTransform& Fist, const FVector& Middle, const float* How, bool bLeft)
	{
		FVector Away = Fist.GetLocation() - Middle;
		Away.Z = 0.0;
		Away = Away.SizeSquared() > 16.0 ? Away.GetUnsafeNormal() : FVector(bLeft ? 1.0 : -1.0, 0.0, 0.0);
		const FVector Points = Fist.GetRotation().GetAxisZ();
		const FVector Goal = (Points + Away * How[0] + FVector(0.0, How[1], How[2])).GetSafeNormal(UE_SMALL_NUMBER, Points);
		const FQuat Turn = FQuat::FindBetweenNormals(Points, Goal) * Fist.GetRotation() * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(How[5]));
		return FTransform(Turn.GetNormalized(), Fist.GetLocation() + Away * How[3] + Goal * How[4]);
	}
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
	WalkMargin = Tune.Number("Models", "Animations", "WalkMargin");
	SlowestPlay = Tune.Number("Models", "Animations", "SlowestPlay");
	FastestPlay = Tune.Number("Models", "Animations", "FastestPlay");
	StandBelow = Tune.Number("Models", "Animations", "StandBelow");
	LegCatchUp = Tune.Number("Models", "Animations", "LegCatchUp");
	LegSwing = Tune.Number("Models", "Animations", "LegSwing");
	KneeFold = Tune.Number("Models", "Animations", "KneeFold");
	FullSwing = Tune.Number("Models", "Animations", "FullSwing");
	MostStrides = Tune.Number("Models", "Animations", "MostStrides");
	LeastPlanted = Tune.Number("Models", "Animations", "LeastPlanted");
	BoundHeight = Tune.Number("Models", "Animations", "BoundHeight");
	FullRipple = Tune.Number("Models", "Animations", "FullRipple");
	HeroTurn = Tune.Number("Models", "Animations", "HeroTurn");
	MonsterTurn = FMath::Min(Tune.Number("Models", "Animations", "MostTurn"), Height * Tune.Number("Models", "Animations", "MonsterTurn"));
	LeanTime = Tune.Number("Models", "Animations", "LeanTime");
	Skin = CollapseStyle::Sculpted(this, Tune, Glow);
	if (Body == TEXT("Beast"))
	{
		BuildBeast(Id);
	}
	else if (Body == TEXT("Worm"))
	{
		BuildWorm(Id);
	}
	else if (Body == TEXT("Puppet"))
	{
		BuildPuppet(Tune, Id);
		bBoils = Stats.Does == collapse::Manner::Boils;
		bPuddle = Stats.Does == collapse::Manner::Splits;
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
	for (int32 I = 0; I < MotionCount; ++I)
	{
		// Some of them really travel. They have to do it on the spot, or they would wander off and jump back with every loop.
		UAnimSequence* Steps = IsWalking(static_cast<EMotion>(I)) ? Cast<UAnimSequence>(Motions[I]) : nullptr;
		if (Steps && !Steps->bForceRootLock)
		{
			Steps->bForceRootLock = true;
		}
	}
	for (const std::string& Section : Tune.Sections("Models", "Held."))
	{
		FHeld& One = Holds.Add(CollapseStyle::ToFString(Section.substr(5)));
		One.bCarry = Numbers(Tune, Section, "Carry", One.Carry, 6);
		One.bSwing = Numbers(Tune, Section, "Swing", One.Swing, 6);
		One.bArm = Numbers(Tune, Section, "Arm", One.Arm, 2);
		One.bLift = Numbers(Tune, Section, "Lift", One.Lift, 2);
	}
	for (const std::string& Section : Tune.Sections("Weapons", "Weapon."))
	{
		Kinds.Add(CollapseStyle::ToFString(Section.substr(7)), CollapseStyle::Text(Tune, "Weapons", Section.c_str(), "Kind"));
	}
	HoldEase = Tune.Number("Models", "Held", "Ease");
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
	if (Tune.Number("Models", "Animations", "Blend") > 0.f)
	{
		TArray<UAnimSequenceBase*> Loops = {Motions[Idle]};
		for (int32 I = 0; I < 8; ++I)
		{
			UAnimSequenceBase* Walks = Motions[WalkForward + I % 4];
			UAnimSequenceBase* Runs = Motions[Forward + I % 4];
			Loops.Add((I < 4 && Walks) || !Runs ? Walks : Runs);
		}
		FCollapseBlends Blends;
		Blends.Start = Tune.Number("Models", "Animations", "BlendStart");
		Blends.Gait = Tune.Number("Models", "Animations", "BlendGait");
		Blends.Turn = Tune.Number("Models", "Animations", "BlendTurn");
		Blends.In = Tune.Number("Models", "Animations", "BlendIn");
		Blends.Out = Tune.Number("Models", "Animations", "BlendOut");
		Blends.Slowest = SlowestPlay;
		Blends.Fastest = FastestPlay;
		Blends.WalkSpeed = WalkSpeed;
		Blends.RunSpeed = StrideSpeed;
		Blends.Tall = PersonHeight;
		Person->SetAnimInstanceClass(UCollapseAnimation::StaticClass());
		Mixer = Cast<UCollapseAnimation>(Person->GetAnimInstance());
		if (Mixer && !Mixer->Begin(Loops, Blends))
		{
			Mixer = nullptr;
		}
	}
	// Without it, one at a time. This also puts the body back to playing them that way.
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
	if (Mixer && (bSit || bFallen))
	{
		Mixer->Move(0.f, 0.f, 0.f, true);
	}
	if (bFallen && !bDown)
	{
		bRising = false;
		Play(Death, false, 1.8f);
	}
	else if (bFallen && !bRising && Unit.StunFor < 0.6f && Person && Motions[Death])
	{
		// The same fall backwards.
		bRising = true;
		if (Mixer)
		{
			Mixer->Undo(0.6f);
		}
		else
		{
			const float Long = Motions[Death]->GetPlayLength();
			Person->PlayAnimation(Motions[Death], false);
			Person->SetPosition(Long, false);
			Person->SetPlayRate(-Long / 0.6f);
		}
	}
	if (bDown && !bFallen)
	{
		Playing = MotionCount; // so that it goes back to standing
		if (Mixer)
		{
			Mixer->Rest();
		}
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

void ACollapseCharacterModel::SetDye(const collapse::Tuning& Tune, const FLinearColor& Colour)
{
	Dye = CollapseStyle::Sculpted(this, Tune, Glow, Colour);
	Wearing.Reset(); // all of it again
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
			if (Dye)
			{
				Clothes.Last()->SetMaterial(0, Dye);
			}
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
			if (Dye && !bHead)
			{
				Clothes.Last()->SetMaterial(0, Dye); // nobody has a face that colour
			}
		}
	}
}

void ACollapseCharacterModel::ShowHeld(bool bShown)
{
	if (InHand && InHand->IsVisible() != bShown)
	{
		InHand->SetVisibility(bShown);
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
		Grip = bLeftHand ? FName(TEXT("HandGrip_L")) : FName(TEXT("HandGrip_R"));
		bGrips = Person->DoesSocketExist(Grip);
		bLeft = bLeftHand;
		InHand = AddPart(Person, Model, FTransform::Identity, bGrips ? Grip : bLeftHand ? FName(TEXT("hand_l")) : FName(TEXT("hand_r")));
		// By its kind, and then by its own.
		const FString* Kind = Kinds.Find(Weapon);
		Hands = FHeld();
		for (const FString& Which : {FString(TEXT("Melee")), Kind ? *Kind : FString(), Weapon})
		{
			if (const FHeld* Found = Holds.Find(Which))
			{
				const auto Take = [](bool bHas, bool& bMine, const float* From, float* To, int32 Count)
				{
					bMine = bMine || bHas;
					for (int32 I = 0; bHas && I < Count; ++I)
					{
						To[I] = From[I];
					}
				};
				Take(Found->bCarry, Hands.bCarry, Found->Carry, Hands.Carry, 6);
				Take(Found->bSwing, Hands.bSwing, Found->Swing, Hands.Swing, 6);
				Take(Found->bArm, Hands.bArm, Found->Arm, Hands.Arm, 2);
				Take(Found->bLift, Hands.bLift, Found->Lift, Hands.Lift, 2);
			}
		}
		Handle(0.f);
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
	if (Mixer)
	{
		if (!bLoop)
		{
			const bool bWhole = Motion == Jump || Motion == Death;
			Mixer->Act(Motions[Motion], Rate, Motion == Death ? -1.f : BusyFor, bWhole);
		}
		Playing = Motion;
		return;
	}
	if (Playing != Motion || !bLoop)
	{
		// From one way of walking to another without losing step.
		const bool bInStep = bLoop && IsWalking(Playing) && IsWalking(Motion) && Motions[Playing];
		const float From = bInStep ? SameStep(Motions[Playing], Motions[Motion], Person->GetPosition()) : 0.f;
		Playing = Motion;
		Person->PlayAnimation(Motions[Motion], bLoop);
		if (bInStep)
		{
			Person->SetPosition(From, false);
		}
	}
	Person->SetPlayRate(Rate);
}

bool ACollapseCharacterModel::IsWalking(EMotion Motion)
{
	return (Motion >= Forward && Motion <= Right) || (Motion >= WalkForward && Motion <= WalkRight);
}

float ACollapseCharacterModel::GroundSpeed(EMotion Motion) const
{
	// The animation knows how far it travels, though it is played on the spot. It is not the same all the way through,
	// so ask about the step it is in the middle of.
	const UAnimSequenceBase* Steps = Motions[Motion];
	const float Long = Steps->GetPlayLength();
	const float Start = FMath::Clamp(Person->GetPosition() - 0.15f, 0.f, FMath::Max(0.f, Long - 0.3f));
	const float End = FMath::Min(Long, Start + 0.3f);
	const double Far = Steps->ExtractRootMotionFromRange(Start, End, FAnimExtractContext(Start, true)).GetTranslation().Size2D();
	const float Speed = static_cast<float>(Far) / FMath::Max(0.01f, End - Start) * Steps->RateScale;
	// In units a second for a body as tall as it was made. One that stays where it is does not know.
	return Speed > 30.f ? Speed / PersonHeight : Motion >= WalkForward ? WalkSpeed : StrideSpeed;
}

void ACollapseCharacterModel::FindLegSpeed(const collapse::Unit& Unit, bool bSnap, float DeltaSeconds)
{
	const collapse::Vec Moved = Unit.Pos - LastPos;
	LastPos = Unit.Pos;
	if (bSnap)
	{
		Meant = Covered = LegSpeed = 0.f;
		return;
	}
	if (DeltaSeconds <= 0.f || Unit.JumpFor > 0.f)
	{
		return; // lands running
	}
	// Only ground it covers by itself counts. Not being shoved, and not running up against somebody.
	const float Speed = Unit.Vel.Length();
	const float Keep = FMath::Exp(-DeltaSeconds * LegCatchUp);
	Meant = Meant * Keep + Speed * DeltaSeconds;
	Covered = Covered * Keep + Moved.Dot(Unit.Vel.Unit());
	// A quarter to spare: the game moves in steps that do not fall evenly on the frames.
	const float Real = Meant > 1e-4f ? Speed * FMath::Clamp(1.25f * Covered / Meant, 0.f, 1.f) : 0.f;
	// Sets off at once, so that a runner does not start with a step of walking.
	LegSpeed = LegSpeed < StandBelow * Height ? Real : FMath::Lerp(Real, LegSpeed, Keep);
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
	if (Dye)
	{
		Dye->SetScalarParameterValue(TEXT("Glow"), 0.f);
		Dye->SetScalarParameterValue(TEXT("Flash"), 0.f);
	}
	if (Person)
	{
		if (Mixer)
		{
			Mixer->Move(0.f, 0.f, 0.f, true);
			Mixer->SetArm(true, FCollapseArm());
			Mixer->SetArm(false, FCollapseArm());
		}
		Play(Death, false, 1.4f);
	}
	else if (bPuppet)
	{
		DropPuppet();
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
	if (bSnap || DeltaSeconds > 0.f)
	{
		// Stays the same way behind whatever the frames do, so that it does not shake.
		const FVector Behind = bSnap ? FVector::ZeroVector : (Goal - LastGoal) / (25.0 * static_cast<double>(DeltaSeconds));
		SetActorLocation(bSnap ? Goal : Goal - Behind + (Here - LastGoal + Behind) * FMath::Exp(-25.0 * static_cast<double>(DeltaSeconds)));
		LastGoal = Goal;
	}

	const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(Unit.Facing.Y, Unit.Facing.X));
	Spring(HeadingOff, HeadingPace, FMath::FindDeltaAngleDegrees(LastWanted, Wanted), Unit.Kind == collapse::UnitKind::Hero ? HeroTurn : MonsterTurn, DeltaSeconds);
	HeadingOff = bSnap ? 0.f : FRotator::NormalizeAxis(HeadingOff); // the short way round
	HeadingPace = bSnap ? 0.f : HeadingPace;
	LastWanted = Wanted;
	Heading = FRotator::NormalizeAxis(Wanted + HeadingOff);
	bPlaced = true;

	const float InAir = Unit.JumpFor > 0.f ? FMath::Sin(UE_PI * FMath::Clamp(Unit.JumpFor / JumpTime, 0.f, 1.f)) : 0.f;
	Figure->SetRelativeLocation(FVector(0.f, 0.f, InAir * 55.f));
	// Worms have teeth for it. Everybody else leans back before they let you have it.
	const float Leans = !bWorm && Unit.BiteIn > 0.f && Stats.Windup > 0.f ? FMath::Sin(UE_PI * 0.5f * FMath::Clamp((Stats.Windup - Unit.BiteIn) / (0.7f * Stats.Windup), 0.f, 1.f)) : 0.f;
	Spring(LeanOff, LeanPace, Leans - LastLean, LeanTime, DeltaSeconds);
	LastLean = Leans;
	Figure->SetRelativeRotation(FRotator(24.f * (Leans + LeanOff), Heading, 0.f));
	Flash = Unit.SinceHurt < LastHurt ? 1.f : FMath::Max(0.f, Flash - DeltaSeconds * 7.f);
	if (Skin)
	{
		Skin->SetScalarParameterValue(TEXT("Flash"), Flash);
	}
	if (Dye)
	{
		Dye->SetScalarParameterValue(TEXT("Flash"), Flash);
	}
	FindLegSpeed(Unit, bSnap, DeltaSeconds);
	if (!Settle(Unit))
	{
		Animate(Unit, Stats, DeltaSeconds);
	}
	Handle(DeltaSeconds);
	LastSwing = Unit.SinceSwing;
	LastHurt = Unit.SinceHurt;
	LastJump = Unit.JumpFor;
}

void ACollapseCharacterModel::Handle(float DeltaSeconds)
{
	if (!Person || !InHand || !bGrips || !Hands.bCarry)
	{
		if (Mixer)
		{
			Mixer->SetArm(true, FCollapseArm());
			Mixer->SetArm(false, FCollapseArm());
		}
		return;
	}
	const bool bUses = Playing >= Attack && Playing <= Charged && BusyFor > 0.f;
	Using = FMath::FInterpConstantTo(Using, bUses ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(0.01f, HoldEase));
	const float Much = Using * Using * (3.f - 2.f * Using);
	// Where the fist was a moment ago is near enough: what is worked out here goes along with it.
	const FTransform Fist = Person->GetSocketTransform(Grip, RTS_Component);
	const FVector Middle = Person->GetSocketTransform(TEXT("spine_03"), RTS_Component).GetLocation();
	FTransform Place = Grasped(Fist, Middle, Hands.Carry, bLeft);
	if (Hands.bSwing && Much > 0.f)
	{
		const FTransform There = Grasped(Fist, Middle, Hands.Swing, bLeft);
		Place = FTransform(FQuat::Slerp(Place.GetRotation(), There.GetRotation(), Much).GetNormalized(), FMath::Lerp(Place.GetLocation(), There.GetLocation(), static_cast<double>(Much)));
	}
	FTransform Local = Place.GetRelativeTransform(Fist);
	Local.SetScale3D(FVector::OneVector);
	if (!Local.ContainsNaN())
	{
		InHand->SetRelativeTransform(Local);
	}
	if (Mixer)
	{
		FCollapseArm Moved;
		Moved.Out = FMath::Lerp(Hands.bArm ? Hands.Arm[0] : 0.f, Hands.bLift ? Hands.Lift[0] : 0.f, Much);
		Moved.Elbow = FMath::Lerp(Hands.bArm ? Hands.Arm[1] : 0.f, 0.f, Much);
		Moved.Lift = Hands.bLift ? Hands.Lift[1] * Much : 0.f;
		Moved.Still = Hands.bLift ? Much : 0.f;
		Mixer->SetArm(bLeft, Moved);
		Mixer->SetArm(!bLeft, FCollapseArm());
	}
}

void ACollapseCharacterModel::Animate(const collapse::Unit& Unit, const collapse::Stats& Stats, float DeltaSeconds)
{
	Clock += DeltaSeconds;
	BusyFor -= DeltaSeconds;
	// As tall as it is drawn: some elites are bigger than the rest of their kind.
	const float Tall = Height * static_cast<float>(GetActorScale3D().X);
	const float Lunge = FMath::Clamp(Unit.SinceSwing * Stats.Quick / 0.3f, 0.f, 1.f);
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
			BusyFor = FMath::Clamp(Stats.Interval, bSkill ? 0.45f : 0.3f, 0.7f / Stats.Quick);
			Play(Which, false, Motions[Which] ? FMath::Clamp(Motions[Which]->GetPlayLength() / BusyFor, 1.f, 3.f) : 1.f);
		}
		else if (Unit.JumpFor > 0.f && (LastJump <= 0.f || BusyFor <= 0.f))
		{
			if (Playing != Jump)
			{
				BusyFor = Unit.JumpFor;
				Play(Jump, false, 1.5f);
			}
			BusyFor = 0.f;
		}
		else if (bHit && BusyFor <= 0.f && Unit.Kind == collapse::UnitKind::Enemy)
		{
			BusyFor = 0.25f;
			Play(Hurt, false, 2.f);
		}
		else if (BusyFor <= 0.f && !Mixer && LegSpeed < StandBelow * Tall * (Playing == Idle ? 2.f : 1.f))
		{
			Play(Idle, true, 1.f);
			return;
		}
		const collapse::Vec Way = Unit.Vel.Unit();
		const float Along = Way.Dot(Unit.Facing);
		const float Across = Unit.Facing.X * Way.Y - Unit.Facing.Y * Way.X;
		if (Unit.Vel.Length() > StandBelow * Tall)
		{
			// Walks when it is slow, and runs when it is not.
			bWalks = LegSpeed < WalkBelow * Tall * (bWalks ? 1.f + WalkMargin : 1.f - WalkMargin);
		}
		if (Mixer)
		{
			// It mixes the directions itself, and carries on underneath whatever else is going on.
			bStands = LegSpeed < StandBelow * Tall * (bStands ? 2.f : 1.f);
			Mixer->Move(bStands ? 0.f : LegSpeed / Tall, Along, Across, bWalks);
			Playing = BusyFor <= 0.f && Unit.JumpFor <= 0.f ? Idle : Playing;
		}
		else if (BusyFor <= 0.f && Unit.JumpFor <= 0.f)
		{
			// Legs go the way the body is moving, whichever way it faces, and do not dither between two.
			const float Leaning[] = {Along, -Along, -Across, Across}; // forward, back, left, right
			for (int32 I = 0; I < 4 && Unit.Vel.Length() > StandBelow * Tall; ++I)
			{
				Going = Leaning[I] > Leaning[Going] + WalkMargin ? I : Going;
			}
			const EMotion Steps = static_cast<EMotion>((bWalks && Motions[WalkForward + Going] ? WalkForward : Forward) + Going);
			Play(Steps, true, 1.f);
			if (Motions[Steps])
			{
				Person->SetPlayRate(FMath::Clamp(LegSpeed / (GroundSpeed(Steps) * Tall), SlowestPlay, FastestPlay));
			}
		}
		return;
	}

	if (bPuppet)
	{
		AnimatePuppet(Unit, Stats, DeltaSeconds);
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
	const float Beat = FMath::Clamp(LegSpeed / ((bWorm ? FullRipple : FullSwing) * Tall), 0.f, 1.f);
	const float Reach = FMath::DegreesToRadians(LegSwing * Beat);
	// How many blocks one whole stride covers. Each foot is down for half of it, so that is two steps.
	const float Cover = Tall * (bWorm ? WormRipple / WormHeight : 4.f * BeastLeg * FMath::Sin(Reach) / BeastHeight);
	const float Strides = Unit.JumpFor > 0.f ? 0.f : LegSpeed / FMath::Max(0.01f, Cover);
	Stride += DeltaSeconds * UE_TWO_PI * FMath::Min(Strides, MostStrides);
	if (bWorm)
	{
		for (int32 I = 0; I < Joints.Num(); ++I)
		{
			// A wave runs down the body, side to side and up and down. The head rears up to bite.
			const float Phase = Stride - static_cast<float>(I) * WormLag;
			const float Idling = FMath::Sin(Clock * 2.f + static_cast<float>(I)) * 0.8f;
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
		// Too fast for that many strides: it bounds, with all four feet off the ground in between.
		const float Planted = FMath::Clamp(0.5f * MostStrides / FMath::Max(Strides, MostStrides), LeastPlanted, 0.5f);
		const float Aloft = FMath::Clamp((FMath::Fmod(Stride / UE_PI, 1.f) - 2.f * Planted) / FMath::Max(0.01f, 1.f - 2.f * Planted), 0.f, 1.f);
		float Rise = BeastLeg * (FMath::Cos(Reach) - 1.f + BoundHeight * (1.f - 2.f * Planted) * FMath::Sin(UE_PI * Aloft));
		for (int32 Leg = 0; Leg < 4; ++Leg)
		{
			// Added as right front, right back, left front, left back: diagonal pairs move together.
			const FLegStep Step = StepAt(Stride + (Leg == 0 || Leg == 3 ? 0.f : UE_PI), Planted);
			const float Angle = FMath::Asin(Step.Fore * FMath::Sin(Reach));
			const bool bFront = Leg % 2 == 0;
			Joints[Leg * 2]->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(Angle) + Swing * (bFront ? 30.f : -18.f), 0.f, 0.f));
			// The knee folds as the leg comes forward.
			Joints[Leg * 2 + 1]->SetRelativeRotation(FRotator(-Step.Lift * KneeFold * Beat, 0.f, 0.f));
			// A leg at a slant does not reach as far down, so the body comes down to it.
			Rise = Step.bDown ? BeastLeg * (FMath::Cos(Angle) - 1.f) : Rise;
		}
		Head->SetRelativeRotation(FRotator(FMath::Sin(Stride * 2.f) * 4.f * Beat - Swing * 24.f, FMath::Sin(Stride * 0.5f) * 5.f * Beat, 0.f));
		Tail->SetRelativeRotation(FRotator(-14.f + 26.f * Beat, FMath::Sin(Stride * 0.7f + Clock) * 16.f, 0.f));
		// Springs as it bites.
		Figure->SetRelativeLocation(FVector(FMath::Cos(FMath::DegreesToRadians(Heading)), FMath::Sin(FMath::DegreesToRadians(Heading)), 0.35f) * (Swing * 30.f) + FVector(0.f, 0.f, Rise * Height * CollapseStyle::Block / BeastHeight));
		return;
	}
	if (Arm)
	{
		Arm->SetRelativeRotation(FRotator(-100.f * Swing, 0.f, 0.f));
	}
}
