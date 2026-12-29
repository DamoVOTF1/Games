#include "World/Dirt.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Look/Trackside.h"
#include "World/Bridge.h"

ADirt::ADirt()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UInstancedStaticMeshComponent* ADirt::AddCopies(UStaticMesh* Mesh, const TCHAR* Material, const TCHAR* Picture, int32 Numbers, int32 Order)
{
	UMaterialInstanceDynamic* Skin = Bridge::Material(this, Material);
	if (Picture)
	{
		Skin->SetTextureParameterValue(TEXT("Surface"), Bridge::Picture(Picture));
	}
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(this);
	Copies->SetupAttachment(RootComponent);
	Copies->SetMobility(EComponentMobility::Movable);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCastShadow(false);
	Copies->SetNumCustomDataFloats(Numbers);
	Copies->SetStaticMesh(Mesh);
	Copies->SetMaterial(0, Skin);
	Copies->SetTranslucentSortPriority(Order);
	// Without its material a sheet would be a solid square.
	Copies->SetVisibility(Bridge::HasMaterial(Material));
	Copies->RegisterComponent();
	return Copies;
}

void ADirt::Setup()
{
	if (!Specks.IsEmpty())
	{
		return;
	}
	TArray<FTransform> Nowhere;
	Nowhere.Init(FTransform(FQuat::Identity, FVector(0.0, 0.0, -300.0), FVector(0.001)), PieceSize);
	for (int32 I = 0; I < circuit::Effects::MostMarks / PieceSize; ++I)
	{
		UInstancedStaticMeshComponent* Piece = AddCopies(Bridge::Sheet(), TEXT("Mark"), nullptr, 4, 0);
		Piece->AddInstances(Nowhere, false, true);
		MarkPieces.Add(Piece);
	}
	// In the order of circuit::Speck
	Specks.Add(AddCopies(Bridge::Sheet(), TEXT("Smoke"), TEXT("Puff"), 4, 5));
	Specks.Add(AddCopies(Bridge::Sheet(), TEXT("Flash"), TEXT("Puff"), 4, 6));
	for (const TCHAR* Model : {TEXT("Clod"), TEXT("Shard"), TEXT("LooseTyre")})
	{
		UInstancedStaticMeshComponent* Solid = AddCopies(Bridge::Model(Model), TEXT("Prop"), nullptr, 6, 0);
		Solid->SetCastShadow(true);
		Specks.Add(Solid);
	}
	for (int32 I = 0; I < static_cast<int32>(circuit::Prop::Count); ++I)
	{
		UInstancedStaticMeshComponent* Copies = AddCopies(Bridge::Model(Bridge::ToFString(circuit::ModelOf(static_cast<circuit::Prop>(I)))), TEXT("Prop"), nullptr, 6, 0);
		Copies->SetCastShadow(true);
		Props.Add(Copies);
	}
}

void ADirt::Clear()
{
	Setup();
	Effects.Clear();
	ShowMarks();
}

void ADirt::ShowMarks()
{
	uint32 Touched = 0;
	for (const int32 I : Effects.Changed)
	{
		const circuit::Mark& Mark = Effects.Marks[I];
		UInstancedStaticMeshComponent* Piece = MarkPieces[I / PieceSize];
		const bool bThere = Mark.Dark > 0.f;
		const FTransform Where(Bridge::Upright(Mark.Slope) * FRotator(0.0, Bridge::Degrees(Mark.Yaw), 0.0).Quaternion(), bThere ? Bridge::ToWorld(Mark.At) + FVector(0.0, 0.0, 1.6) : FVector(0.0, 0.0, -300.0), bThere ? FVector(Mark.Long, Mark.Wide, 1.0) : FVector(0.001));
		Piece->UpdateInstanceTransform(I % PieceSize, Where, true, false, true);
		const float Data[4] = {1.f, 1.f, 1.f, Mark.Dark};
		Piece->SetCustomData(I % PieceSize, MakeArrayView(Data, 4), false);
		Touched |= 1u << (I / PieceSize);
	}
	static_assert(circuit::Effects::MostMarks / PieceSize <= 32, "Touched has room for 32 pieces");
	for (int32 I = 0; I < MarkPieces.Num(); ++I)
	{
		if (Touched & (1u << I))
		{
			MarkPieces[I]->MarkRenderStateDirty();
		}
	}
}

void ADirt::Show(const circuit::Race& Race, float DeltaSeconds)
{
	Setup();
	Effects.Update(DeltaSeconds, Race);
	ShowMarks();
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : Specks)
	{
		Kind->ClearInstances();
	}
	for (const circuit::Bit& Bit : Effects.Bits)
	{
		const bool bSolid = Bit.IsSolid();
		UInstancedStaticMeshComponent* Kind = Specks[static_cast<int32>(Bit.Kind)];
		const FQuat Turn = Bit.Kind == circuit::Speck::Clod ? FQuat(FVector(0.35, 0.60, 0.72).GetSafeNormal(), Bit.Turn) : FQuat(FVector::UpVector, Bit.Turn);
		// Solid things shrink away at the end instead of fading.
		const float Size = bSolid ? Bit.Size * FMath::Clamp((Bit.Life - Bit.Age) * 3.f, 0.f, 1.f) : Bit.Size;
		const int32 At = Kind->AddInstance(FTransform(Turn, Bridge::ToWorld(Bit.At), FVector(FMath::Max(Size, 0.01f))), true);
		if (bSolid)
		{
			const FLinearColor Colour = Bridge::ToColour(Bit.Colour);
			const float Data[6] = {Colour.R, Colour.G, Colour.B, Colour.R, Colour.G, Colour.B};
			Kind->SetCustomData(At, MakeArrayView(Data, 6), false);
		}
		else
		{
			const FLinearColor Colour = Bridge::ToColour(Bit.Colour);
			const float Data[4] = {Colour.R, Colour.G, Colour.B, Bit.Seen()};
			Kind->SetCustomData(At, MakeArrayView(Data, 4), false);
		}
	}
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : Specks)
	{
		Kind->MarkRenderStateDirty();
	}

	Clock += DeltaSeconds;
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : Props)
	{
		Kind->ClearInstances();
	}
	for (const circuit::Figure& One : circuit::Trackside(Race, Clock))
	{
		UInstancedStaticMeshComponent* Kind = Props[static_cast<int32>(One.Which)];
		const FRotator Turn(Bridge::Degrees(One.Pitch), Bridge::Degrees(One.Yaw), Bridge::Degrees(One.Roll));
		const int32 At = Kind->AddInstance(FTransform(Turn, Bridge::ToWorld(One.At), FVector(One.Size, One.bMirror ? -One.Size : One.Size, One.Size)), true);
		const FLinearColor Main = Bridge::ToColour(One.Main);
		const FLinearColor Second = Bridge::ToColour(One.Second);
		const float Data[6] = {Main.R, Main.G, Main.B, Second.R, Second.G, Second.B};
		Kind->SetCustomData(At, MakeArrayView(Data, 6), false);
	}
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : Props)
	{
		Kind->MarkRenderStateDirty();
	}
}
