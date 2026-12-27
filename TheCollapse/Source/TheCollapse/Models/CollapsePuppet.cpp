// The monsters that are neither people nor beasts: a few pieces each, moved from here. Part of ACollapseCharacterModel.
#include "Models/CollapseCharacterModel.h"

#include "Characters/Roster.h"
#include "Components/StaticMeshComponent.h"
#include "Gameplay/Simulation.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseStyle.h"
#include "Rules/Tuning.h"

void ACollapseCharacterModel::BuildPuppet(const collapse::Tuning& Tune, const FString& Id)
{
	bPuppet = true;
	const std::string Section = "Character." + std::string(TCHAR_TO_UTF8(*Id));
	const TCHAR* const Names[LimbCount] = {TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("WingL"), TEXT("WingR"), TEXT("LegL"), TEXT("LegR"), TEXT("Lid")};
	TArray<FString> Given;
	CollapseStyle::Text(Tune, "Models", Section.c_str(), "Parts").ParseIntoArray(Given, TEXT(";"));
	// Bats come as a crowd.
	const int32 Crowd = Tune.Has("Models", Section, "Crowd") ? Tune.Whole("Models", Section, "Crowd") : 1;
	Limbs.Init(nullptr, Crowd * LimbCount);
	Figure->SetRelativeScale3D(FVector(Height));
	for (int32 One = 0; One < Crowd; ++One)
	{
		USceneComponent* const Root = Crowd > 1 ? AddJoint(Figure, FVector::ZeroVector) : Figure.Get();
		Crowded.Add(Root);
		for (const FString& Entry : Given)
		{
			FString Name;
			FString Where;
			TArray<FString> At;
			if (!Entry.Split(TEXT(":"), &Name, &Where) || Where.ParseIntoArray(At, TEXT(",")) != 3)
			{
				continue;
			}
			for (int32 Limb = 0; Limb < LimbCount; ++Limb)
			{
				if (Name == Names[Limb])
				{
					USceneComponent* const Joint = AddJoint(Root, FVector(FCString::Atof(*At[0]), FCString::Atof(*At[1]), FCString::Atof(*At[2])));
					AddPart(Joint, Id + TEXT("_") + Name, FTransform::Identity);
					Limbs[One * LimbCount + Limb] = Joint;
				}
			}
		}
	}
}

void ACollapseCharacterModel::Pose(int32 Limb, const FRotator& Turn, int32 One)
{
	if (USceneComponent* const Joint = Limbs.IsValidIndex(One * LimbCount + Limb) ? Limbs[One * LimbCount + Limb].Get() : nullptr)
	{
		Joint->SetRelativeRotation(Turn);
	}
}

void ACollapseCharacterModel::AnimatePuppet(const collapse::Unit& Unit, const collapse::Stats& Stats, float DeltaSeconds)
{
	using collapse::Manner;
	StageFor = Unit.Stage == LastStage ? StageFor + DeltaSeconds : 0.f;
	LastStage = Unit.Stage;
	const float Swung = Unit.SinceSwing * Stats.Quick / 0.35f;
	const float Swing = Swung < 1.f ? FMath::Sin(UE_PI * Swung) : 0.f;
	const float Beat = FMath::Clamp(LegSpeed / 1.2f, 0.f, 1.f);
	Stride += DeltaSeconds * (4.f + 7.f * Beat) * Beat;
	const float Step = FMath::Sin(Stride);
	const float Hop = FMath::Abs(Step);
	const FVector Ahead(FMath::Cos(FMath::DegreesToRadians(Heading)), FMath::Sin(FMath::DegreesToRadians(Heading)), 0.f);
	// Where the whole thing goes, and how it is squashed. Each of them changes what it needs to.
	FVector At = Ahead * (Swing * 26.f);
	FRotator Turn(-14.f * Swing, Heading, 7.f * Step * Beat);
	FVector Squash(1.f);
	switch (Stats.Does)
	{
	case Manner::Burrows:
	{
		// Up out of the ground, and then a good deal of digging at whoever is there.
		const float Up = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(StageFor / 0.28f, 0.f, 1.f), 2.f);
		At.Z += -70.f * (1.f - Up) + 5.f * Hop * Beat;
		const float Dig = FMath::Sin(Clock * 9.f) * (0.25f + Beat) * 26.f;
		Pose(ArmLeft, FRotator(0.f, Dig + 65.f * Swing, 0.f));
		Pose(ArmRight, FRotator(0.f, Dig - 65.f * Swing, 0.f));
		Pose(HeadLimb, FRotator(FMath::Sin(Clock * 3.f) * 5.f, FMath::Sin(Clock * 1.3f) * 14.f, 0.f));
		break;
	}
	case Manner::Swarms:
		for (int32 I = 0; I < Crowded.Num(); ++I)
		{
			// Each on a ring of its own, at a height of its own, and flapping as if it were late.
			const float Of = static_cast<float>(I);
			const float Round = Clock * (2.6f + 0.35f * FMath::Sin(Of * 2.1f)) * (I % 2 == 0 ? 1.f : -1.f) + Of * 0.9f;
			const float Wide = 30.f + 9.f * FMath::Sin(Of * 1.7f + Clock * 1.3f);
			Crowded[I]->SetRelativeLocation(FVector(Wide * FMath::Cos(Round), Wide * FMath::Sin(Round), 74.f + 20.f * FMath::Sin(Of * 2.9f) + 9.f * FMath::Sin(Clock * 3.1f + Of)));
			Crowded[I]->SetRelativeRotation(FRotator(-8.f, FMath::RadiansToDegrees(Round) + (I % 2 == 0 ? 90.f : -90.f), I % 2 == 0 ? 16.f : -16.f));
			const float Flap = 10.f + 42.f * FMath::Sin(Clock * 27.f + Of * 2.3f);
			Pose(WingLeft, FRotator(0.f, 0.f, Flap), I);
			Pose(WingRight, FRotator(0.f, 0.f, -Flap), I);
		}
		Turn = FRotator(0.f, Heading, 0.f);
		break;
	case Manner::Pretends:
	{
		if (Unit.Stage == 0)
		{
			At = FVector::ZeroVector;
			Turn = FRotator(0.f, Heading, 0.f);
			break;
		}
		if (Unit.Stage == 2)
		{
			// Only a chest after all: the honest one takes its place.
			if (!bHonest)
			{
				bHonest = true;
				for (const TObjectPtr<USceneComponent>& Limb : Limbs)
				{
					if (Limb)
					{
						Limb->SetVisibility(false, true);
					}
				}
				AddPart(Figure, TEXT("Chest_Body"), FTransform::Identity);
				HonestLid = Limbs[LidLimb] ? AddJoint(Figure, Limbs[LidLimb]->GetRelativeLocation()) : nullptr;
				if (HonestLid)
				{
					AddPart(HonestLid, TEXT("Chest_Lid"), FTransform::Identity);
				}
			}
			if (HonestLid)
			{
				HonestLid->SetRelativeRotation(FRotator(105.f * FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(StageFor / 0.6f, 0.f, 1.f), 2.f), 0.f, 0.f));
			}
			At = FVector::ZeroVector;
			Turn = FRotator(0.f, Heading, 0.f);
			break;
		}
		// Hops after you with its mouth open, and shuts it on you.
		const float Wide = 105.f * FMath::Clamp(StageFor / 0.12f, 0.f, 1.f);
		const float Chews = 0.65f + 0.35f * FMath::Cos(Stride * 2.f);
		Pose(LidLimb, FRotator(Swing > 0.f ? Wide * (1.f - FMath::Clamp(Swing * 1.6f, 0.f, 1.f)) : Wide * Chews, 0.f, 0.f));
		At.Z += 26.f * Hop * Beat;
		Turn.Pitch += 9.f * FMath::Cos(Stride * 2.f) * Beat;
		break;
	}
	case Manner::Stares:
		if (Unit.Stage == 1)
		{
			return; // exactly as he was
		}
		// Slides, leaning, and his head is always on you.
		At.Z += 3.f * Hop * Beat;
		Turn = FRotator(-9.f * Beat - 16.f * Swing, Heading, 4.f * Step * Beat);
		Pose(HeadLimb, FRotator(8.f * Beat, 6.f * FMath::Sin(Clock * 1.7f), 9.f * Beat));
		Pose(ArmLeft, FRotator(0.f, 60.f * FMath::Max(Beat, Swing), 0.f));
		Pose(ArmRight, FRotator(0.f, -60.f * FMath::Max(Beat, Swing), 0.f));
		break;
	case Manner::Slides:
	{
		float Flap = 8.f + 14.f * Hop * Beat;
		if (Unit.StunFor > 0.f)
		{
			Turn.Roll = 14.f * FMath::Sin(Clock * 11.f); // sees stars
		}
		else if (Unit.Stage == 1)
		{
			Flap = 45.f + 35.f * FMath::Sin(Clock * 38.f);
			At.Z += 7.f * FMath::Abs(FMath::Sin(Clock * 19.f));
		}
		else if (Unit.Stage == 2)
		{
			Flap = 75.f;
			Turn = FRotator(-82.f, Heading, 5.f * FMath::Sin(Clock * 17.f));
			At.Z += 17.f;
		}
		else
		{
			Turn.Roll = 13.f * Step * Beat;
		}
		Pose(WingLeft, FRotator(0.f, 0.f, Flap));
		Pose(WingRight, FRotator(0.f, 0.f, -Flap));
		Pose(LegLeft, FRotator(30.f * Step * Beat, 0.f, 0.f));
		Pose(LegRight, FRotator(-30.f * Step * Beat, 0.f, 0.f));
		break;
	}
	case Manner::Drops:
	{
		At = FVector::ZeroVector;
		Turn = FRotator(0.f, Heading, 0.f);
		float Legs = 0.f;
		if (Unit.Stage == 1)
		{
			At.Z = 640.f * FMath::Square(FMath::Max(0.f, Unit.SpecialFor) / 0.7f); // all of the way in the time there is
		}
		else if (Unit.Stage == 2)
		{
			// Quivers, tries to get out, and then does.
			const float Shock = FMath::Exp(-StageFor * 5.f);
			Turn.Roll = 9.f * Shock * FMath::Sin(StageFor * 60.f) + (StageFor > 0.7f ? 6.f * FMath::Sin(Clock * 14.f) : 0.f);
			Legs = StageFor > 0.7f ? -55.f + 50.f * FMath::Sin(Clock * 16.f) : 0.f;
			const float Leaves = FMath::Clamp(1.f - Unit.SpecialFor / 0.35f, 0.f, 1.f);
			At.Z = 620.f * FMath::Square(Leaves);
		}
		Pose(LegLeft, FRotator(Legs, 0.f, 0.f));
		Pose(LegRight, FRotator(Unit.Stage == 2 && StageFor > 0.7f ? -110.f - Legs : Legs, 0.f, 0.f));
		break;
	}
	case Manner::Splits:
	{
		// Up and along, and down with a slap.
		const float Bounce = FMath::Lerp(FMath::Sin(Clock * 2.6f) * 0.06f, FMath::Cos(Stride * 2.f) * -0.2f, Beat) - 0.25f * Swing;
		Squash = FVector(1.f - 0.5f * Bounce, 1.f - 0.5f * Bounce, 1.f + Bounce);
		At.Z += 15.f * Hop * Beat;
		Turn.Roll = 0.f;
		break;
	}
	case Manner::Boils:
	{
		const float Boil = Unit.Stage == 1 ? FMath::Clamp(StageFor / 1.5f, 0.f, 1.f) : 0.f;
		Pose(LegLeft, FRotator(42.f * FMath::Sin(Stride * 1.6f) * Beat, 0.f, 0.f));
		Pose(LegRight, FRotator(-42.f * FMath::Sin(Stride * 1.6f) * Beat, 0.f, 0.f));
		if (USceneComponent* const Lid = Limbs[LidLimb])
		{
			Lid->SetRelativeRotation(FRotator(11.f * Boil * FMath::Sin(Clock * 47.f), 0.f, 11.f * Boil * FMath::Sin(Clock * 39.f)));
			Lid->SetRelativeScale3D(FVector(1.f, 1.f, 1.f + 0.1f * Boil * FMath::Abs(FMath::Sin(Clock * 31.f))));
		}
		Turn.Roll += 7.f * Boil * FMath::Sin(Clock * 41.f);
		Turn.Pitch += 5.f * Boil * FMath::Sin(Clock * 53.f);
		Squash = FVector(1.f + 0.16f * Boil * Boil);
		At.Z += 5.f * Hop * Beat;
		if (Skin && Boil > 0.f)
		{
			Skin->SetScalarParameterValue(TEXT("Flash"), 0.45f * Boil * (0.6f + 0.4f * FMath::Sin(Clock * (10.f + 25.f * Boil))));
		}
		break;
	}
	case Manner::Haunts:
		At.Z += 9.f + 8.f * FMath::Sin(Clock * 1.9f);
		Turn = FRotator(-10.f * Beat - 14.f * Swing, Heading, 4.f * FMath::Sin(Clock * 1.3f));
		Pose(ArmLeft, FRotator(0.f, 35.f + 14.f * FMath::Sin(Clock * 2.3f) + 30.f * Swing, 0.f));
		Pose(ArmRight, FRotator(0.f, -35.f - 14.f * FMath::Sin(Clock * 2.3f + 0.9f) - 30.f * Swing, 0.f));
		break;
	default:
		At.Z += 6.f * Hop * Beat;
		break;
	}
	Figure->SetRelativeLocation(At);
	Figure->SetRelativeRotation(Turn);
	Figure->SetRelativeScale3D(Squash * Height);
}

void ACollapseCharacterModel::DropPuppet()
{
	if (Crowded.Num() > 1)
	{
		// All over the floor.
		for (int32 I = 0; I < Crowded.Num(); ++I)
		{
			const FVector Was = Crowded[I]->GetRelativeLocation();
			Crowded[I]->SetRelativeLocation(FVector(Was.X, Was.Y, 8.f));
			Crowded[I]->SetRelativeRotation(FRotator(0.f, 51.f * static_cast<float>(I), 170.f));
		}
		Figure->SetRelativeLocation(FVector::ZeroVector);
		return;
	}
	if (LastStage == 1 && bBoils)
	{
		SetActorHiddenInGame(true); // there is nothing left of it
		return;
	}
	if (bPuddle)
	{
		Figure->SetRelativeScale3D(FVector(1.35f, 1.35f, 0.16f) * Height);
		Figure->SetRelativeRotation(FRotator(0.f, Heading, 0.f));
		Figure->SetRelativeLocation(FVector::ZeroVector);
		return;
	}
	Figure->SetRelativeRotation(FRotator(0.f, Heading, 85.f));
	Figure->SetRelativeLocation(FVector(0.f, 0.f, Height * 20.f));
}
