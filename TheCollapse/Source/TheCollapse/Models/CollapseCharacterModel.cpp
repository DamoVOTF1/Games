#include "Models/CollapseCharacterModel.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseStyle.h"

ACollapseCharacterModel::ACollapseCharacterModel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<USceneComponent>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
	Arm = CreateDefaultSubobject<USceneComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Figure);
}

UStaticMeshComponent* ACollapseCharacterModel::AddPart(const collapse::Tuning& Tune, USceneComponent* Parent, const TCHAR* ShapeName,
	const FLinearColor& Colour, const FVector& Offset, const FVector& Size, const FRotator& Turn)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetStaticMesh(CollapseStyle::Shape(ShapeName));
	Part->SetMaterial(0, CollapseStyle::Paint(this, Tune, Colour));
	// Basic shapes are one block across, so Size in units / 100 is the scale.
	Part->SetRelativeTransform(FTransform(Turn, Offset, Size / CollapseStyle::Block));
	Part->RegisterComponent();
	return Part;
}

void ACollapseCharacterModel::Build(const collapse::Tuning& Tune, const collapse::Unit& Unit, const collapse::Stats& Stats)
{
	const std::string Section = "Character." + Stats.Id;
	const char* Id = Section.c_str();
	const float Tall = Tune.Number("Models", Section, "Height") * CollapseStyle::Block;
	const float Wide = Stats.Radius * 2.f * CollapseStyle::Block;
	const FLinearColor Body = CollapseStyle::Colour(Tune, "Models", Id, "Body");
	const FLinearColor Head = CollapseStyle::Colour(Tune, "Models", Id, "Head");
	const FString Weapon = CollapseStyle::Text(Tune, "Models", Id, "Weapon");
	const bool bHorns = Tune.Whole("Models", Section, "Horns") != 0;
	const FString MeshPath = CollapseStyle::Text(Tune, "Models", Id, "Mesh");

	const FLinearColor Wood(0.16f, 0.08f, 0.03f);
	const FLinearColor Steel(0.45f, 0.48f, 0.52f);
	Arm->SetRelativeLocation(FVector(Wide * 0.2f, Wide * 0.55f, Tall * 0.55f));

	UStaticMesh* Custom = MeshPath.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *MeshPath);
	if (Custom)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetupAttachment(Figure);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Custom);
		Part->RegisterComponent();
		return;
	}

	const float HeadSize = FMath::Min(Tall * 0.42f, Wide * 0.95f);
	AddPart(Tune, Figure, TEXT("Cylinder"), Body, FVector(0.f, 0.f, Tall * 0.34f), FVector(Wide * 0.85f, Wide * 0.95f, Tall * 0.62f));
	AddPart(Tune, Figure, TEXT("Sphere"), Head, FVector(Wide * 0.08f, 0.f, Tall * 0.78f), FVector(HeadSize));
	for (const float Side : {-1.f, 1.f})
	{
		AddPart(Tune, Figure, TEXT("Sphere"), FLinearColor(0.01f, 0.01f, 0.01f),
			FVector(Wide * 0.08f + HeadSize * 0.44f, Side * HeadSize * 0.2f, Tall * 0.81f), FVector(HeadSize * 0.16f));
		if (bHorns)
		{
			AddPart(Tune, Figure, TEXT("Cone"), Body, FVector(0.f, Side * HeadSize * 0.38f, Tall * 0.78f + HeadSize * 0.5f),
				FVector(HeadSize * 0.25f, HeadSize * 0.25f, HeadSize * 0.6f), FRotator(0.f, 0.f, Side * 20.f));
		}
	}

	if (Weapon == TEXT("Pickaxe"))
	{
		AddPart(Tune, Arm, TEXT("Cube"), Wood, FVector(0.f, 0.f, Tall * 0.25f), FVector(6.f, 6.f, Tall * 0.75f));
		AddPart(Tune, Arm, TEXT("Cube"), Steel, FVector(0.f, 0.f, Tall * 0.6f), FVector(Tall * 0.6f, 8.f, 9.f));
	}
	else if (Weapon == TEXT("Bow"))
	{
		AddPart(Tune, Arm, TEXT("Cube"), Wood, FVector(Wide * 0.3f, 0.f, 0.f), FVector(6.f, 5.f, Tall * 0.7f));
	}
	else if (Weapon == TEXT("Staff"))
	{
		AddPart(Tune, Arm, TEXT("Cylinder"), Wood, FVector(0.f, 0.f, Tall * 0.05f), FVector(6.f, 6.f, Tall * 1.1f));
		AddPart(Tune, Arm, TEXT("Sphere"), Head, FVector(0.f, 0.f, Tall * 0.62f), FVector(Wide * 0.35f));
	}
	else
	{
		AddPart(Tune, Arm, TEXT("Sphere"), Head, FVector(Wide * 0.1f, 0.f, 0.f), FVector(Wide * 0.4f));
	}
}

void ACollapseCharacterModel::Follow(const collapse::Unit& Unit, float DeltaSeconds)
{
	const FVector Goal = CollapseStyle::ToWorld(Unit.Pos);
	const FVector Here = GetActorLocation();
	const bool bJump = !bPlaced || FVector::Dist(Here, Goal) > 2.f * CollapseStyle::Block;
	SetActorLocation(bJump ? Goal : FMath::VInterpTo(Here, Goal, DeltaSeconds, 25.f));

	const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(Unit.Facing.Y, Unit.Facing.X));
	Heading = bJump ? Wanted : Heading + FMath::FindDeltaAngleDegrees(Heading, Wanted) * FMath::Min(1.f, DeltaSeconds * 14.f);
	bPlaced = true;

	const float Speed = Unit.Vel.Length();
	Stride += DeltaSeconds * Speed * 3.2f;
	const float Bob = Speed > 0.3f ? FMath::Abs(FMath::Sin(Stride)) * 7.f : 0.f;
	const float Flinch = FMath::Max(0.f, 1.f - Unit.SinceHurt / 0.15f);

	// Fallen heroes lie on the floor until they are revived.
	Figure->SetRelativeLocation(FVector(0.f, 0.f, Unit.Alive ? Bob : 20.f));
	Figure->SetRelativeRotation(FRotator(Unit.Alive ? Flinch * 14.f : 90.f, Heading, 0.f));
	Figure->SetRelativeScale3D(FVector(1.f + Flinch * 0.12f));

	const float Swing = FMath::Clamp(Unit.SinceSwing / 0.28f, 0.f, 1.f);
	Arm->SetRelativeRotation(FRotator(Swing < 1.f ? -100.f * FMath::Sin(Swing * UE_PI) : 0.f, 0.f, 0.f));
}
