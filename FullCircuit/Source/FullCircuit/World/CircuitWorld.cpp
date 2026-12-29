#include "World/CircuitWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Look/Bridges.h"
#include "World/Bridge.h"

ACircuitWorld::ACircuitWorld()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->ForwardShadingPriority = 1;
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 1.f;

	Air = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Air"));
	Air->SetupAttachment(RootComponent);

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;
}

UStaticMeshComponent* ACircuitWorld::AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(RootComponent);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(bShadow);
	Part->SetStaticMesh(Mesh);
	Part->SetMaterial(0, Skin);
	Part->RegisterComponent();
	Parts.Add(Part);
	return Part;
}

FTransform ACircuitWorld::Stand(const circuit::Copy& One)
{
	const double Size = One.Size;
	return FTransform(FRotator(Bridge::Degrees(One.Climb), Bridge::Degrees(One.Yaw), 0.0), Bridge::ToWorld(One.At), FVector(Size * One.Stretch, Size, Size));
}

void ACircuitWorld::Paint(UInstancedStaticMeshComponent& Copies, int32 Which, const circuit::Copy& One)
{
	const FLinearColor Main = Bridge::ToColour(One.Main);
	const FLinearColor Second = Bridge::ToColour(One.Second);
	const float Data[6] = {Main.R, Main.G, Main.B, Second.R, Second.G, Second.B};
	Copies.SetCustomData(Which, MakeArrayView(Data, 6), false);
}

UInstancedStaticMeshComponent* ACircuitWorld::AddCopies(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, const std::vector<circuit::Copy>& Copies)
{
	UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this);
	Made->SetupAttachment(RootComponent);
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCastShadow(true);
	Made->SetNumCustomDataFloats(6);
	Made->SetStaticMesh(Mesh);
	Made->SetMaterial(0, Skin);
	Made->RegisterComponent();
	TArray<FTransform> Where;
	Where.Reserve(static_cast<int32>(Copies.size()));
	for (const circuit::Copy& One : Copies)
	{
		Where.Add(Stand(One));
	}
	Made->AddInstances(Where, false, true);
	for (int32 I = 0; I < Where.Num(); ++I)
	{
		Paint(*Made, I, Copies[I]);
	}
	Made->MarkRenderStateDirty();
	Parts.Add(Made);
	return Made;
}

void ACircuitWorld::ShowWalls(const circuit::Scenery& Around, circuit::Barriers& Walls)
{
	const int32 Many = static_cast<int32>(Walls.Pieces.size());
	if (WallCopies.Num() != Many)
	{
		// The first time: sort them into one lot for each kind.
		std::vector<circuit::Copy> Sorted[static_cast<size_t>(circuit::WallKind::Count)];
		WallCopies.Reset();
		for (const circuit::WallPiece& Piece : Walls.Pieces)
		{
			std::vector<circuit::Copy>& Kind = Sorted[static_cast<size_t>(Piece.Kind)];
			WallCopies.Add(static_cast<int32>(Kind.size()));
			Kind.push_back(Around.Draw(Piece));
		}
		UMaterialInstanceDynamic* Painted = Bridge::Material(this, TEXT("Prop"));
		WallKinds.Reset();
		for (int32 Kind = 0; Kind < static_cast<int32>(circuit::WallKind::Count); ++Kind)
		{
			WallKinds.Add(AddCopies(Bridge::Model(Bridge::ToFString(circuit::Scenery::ModelOf(static_cast<circuit::WallKind>(Kind)))), Painted, Sorted[Kind]));
		}
		Walls.Changed.clear();
		return;
	}
	if (Walls.Changed.empty())
	{
		return;
	}
	for (const int I : Walls.Changed)
	{
		const circuit::WallPiece& Piece = Walls.Pieces[I];
		const circuit::Copy One = Around.Draw(Piece);
		UInstancedStaticMeshComponent* Kind = WallKinds[static_cast<int32>(Piece.Kind)];
		Kind->UpdateInstanceTransform(WallCopies[I], Stand(One), true, false, true);
		Paint(*Kind, WallCopies[I], One);
	}
	Walls.Changed.clear();
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Kind : WallKinds)
	{
		Kind->MarkRenderStateDirty();
	}
}

void ACircuitWorld::Sharpen(float Climbed)
{
	// There are four shadow maps. Up high they share the distance evenly, so that the whole circuit is in the last one. Down by the
	// karts they only reach a little way, most of them close by.
	if (FMath::Abs(Climbed - Sharpened) < 0.002f && !(Climbed >= 1.f && Sharpened < 1.f))
	{
		return;
	}
	Sharpened = Climbed;
	const float Reach = FMath::Lerp(9000.f, FarShadows, FMath::Clamp(Climbed * 1.05f, 0.f, 1.f));
	Sun->SetDynamicShadowDistanceMovableLight(Reach);
	Sun->SetCascadeDistributionExponent(FMath::Lerp(2.6f, 1.f, FMath::Clamp(Climbed * 6.f, 0.f, 1.f)));
}

void ACircuitWorld::Build(const circuit::Tuning& Tune, const std::string& Area, const circuit::Scenery& Around, const circuit::Track& On, float CameraHeight)
{
	for (const TObjectPtr<UPrimitiveComponent>& Part : Parts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	Parts.Reset();
	WallKinds.Reset();
	WallCopies.Reset();

	// ---- Ground, with holes where the water is
	TArray<FVector4> Holes;
	for (const circuit::Pool& Pool : Around.Pools)
	{
		Holes.Add(FVector4(Pool.X0, Pool.Y0, Pool.X1, Pool.Y1));
	}
	UMaterialInstanceDynamic* Earth = Bridge::Material(this, TEXT("Ground"));
	Earth->SetTextureParameterValue(TEXT("Surface"), Bridge::Picture(TEXT("Ground_") + Bridge::ToFString(Area)));
	Earth->SetTextureParameterValue(TEXT("Grain"), Bridge::Picture(TEXT("Grain_N")));
	// The finer picture of where everybody lines up says for itself where it goes.
	FString Where;
	if (FFileHelper::LoadFileToString(Where, *(FPaths::ProjectContentDir() / TEXT("Textures/Grid_") + Bridge::ToFString(Area) + TEXT(".ini"))))
	{
		circuit::Tuning Finer;
		Finer.Load("Grid", std::string(TCHAR_TO_UTF8(*Where)));
		const std::vector<float> At = Finer.Numbers("Grid", "Place", "At");
		if (At.size() == 4)
		{
			Earth->SetTextureParameterValue(TEXT("Fine"), Bridge::Picture(TEXT("Grid_") + Bridge::ToFString(Area)));
			Earth->SetVectorParameterValue(TEXT("Spot"), FLinearColor(At[0] * 100.f, At[1] * 100.f, 0.f));
			Earth->SetVectorParameterValue(TEXT("SpotSize"), FLinearColor(At[2] * 100.f, At[3] * 100.f, 1.f));
		}
	}
	const std::vector<float> Beyond = Tune.Numbers(Area, "Light", "Beyond");
	if (Beyond.size() == 3)
	{
		Earth->SetVectorParameterValue(TEXT("Beyond"), Bridge::ToColour({Beyond[0] / 255.f, Beyond[1] / 255.f, Beyond[2] / 255.f}));
	}
	AddPart(Bridge::Ground(Holes, On.Hills()), Earth, false);
	if (!Holes.IsEmpty())
	{
		AddPart(Bridge::Quay(Holes), Bridge::Material(this, TEXT("Stone")), false);
		UMaterialInstanceDynamic* Water = Bridge::Material(this, TEXT("Sea"));
		Water->SetTextureParameterValue(TEXT("Bumps"), Bridge::Picture(TEXT("Waves_N")));
		UStaticMeshComponent* Sea = AddPart(Bridge::Sheet(), Water, false);
		Sea->SetRelativeTransform(FTransform(FQuat::Identity, FVector(0.0, 0.0, Around.WaterLevel * Bridge::Metre), FVector(800.0, 800.0, 1.0)));
	}

	// ---- What stands on it
	UMaterialInstanceDynamic* Painted = Bridge::Material(this, TEXT("Prop"));
	UMaterialInstanceDynamic* Green = Bridge::Material(this, TEXT("Plant"));
	const std::vector<circuit::Slab> Slabs = circuit::BuildBridges(On, Around.Paint[0].size() > 2 ? Around.Paint[0][2] : circuit::V3{0.8f, 0.2f, 0.2f});
	if (!Slabs.empty())
	{
		AddPart(Bridge::Slabs(Slabs), Bridge::Material(this, TEXT("Car")), true);
	}
	for (const circuit::Batch& Batch : Around.Batches)
	{
		UStaticMesh* Model = Bridge::Model(Bridge::ToFString(Batch.Model));
		if (!Model)
		{
			continue;
		}
		AddCopies(Model, Batch.bPlant ? Green : Painted, Batch.Copies);
	}

	// ---- Light. North is the top of the screen, which is towards less Y.
	const auto Number = [&Tune, &Area](const char* Key) { return Tune.Number(Area, "Light", Key); };
	const float From = FMath::DegreesToRadians(Number("SunFrom"));
	FRotator Way = FVector(-FMath::Sin(From), FMath::Cos(From), 0.0).Rotation();
	Way.Pitch = -Number("SunHeight");
	Sun->SetWorldRotation(Way);
	Sun->SetIntensity(Number("SunStrength"));
	Sun->SetLightColor(FLinearColor(1.f, 0.95f, 0.87f));
	FarShadows = static_cast<float>(CameraHeight * 1.16 * Bridge::Metre);
	Sharpened = -1.f;
	Sharpen(1.f);
	Sky->SetIntensity(Number("SkyStrength"));
}
