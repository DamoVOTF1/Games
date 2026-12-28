#include "World/MotoWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/MotoStyle.h"

namespace
{
	/** Two colours and which picture, which is what every copy of anything brings with it. */
	constexpr int32 CopyNumbers = 7;

	void Tell(UInstancedStaticMeshComponent* Mesh, int32 Instance, const moto::Copy& C)
	{
		const float Data[CopyNumbers] = {C.Main.X, C.Main.Y, C.Main.Z, C.Second.X, C.Second.Y, C.Second.Z, static_cast<float>(C.Picture)};
		Mesh->SetCustomData(Instance, MakeArrayView(Data, CopyNumbers), false);
	}
}

AMotoWorld::AMotoWorld()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->ForwardShadingPriority = 1;
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 17000.f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 2.6f;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-48.f, 205.f, 0.f));
	Moon->SetCastShadows(false);
	Moon->SetIntensity(0.f);

	Air = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Air"));
	Air->SetupAttachment(RootComponent);

	SkyGlow = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyGlow"));
	SkyGlow->SetupAttachment(RootComponent);
	SkyGlow->SetMobility(EComponentMobility::Movable);
	SkyGlow->bRealTimeCapture = true;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);

	Mist = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Mist"));
	Mist->SetupAttachment(RootComponent);
}

UStaticMeshComponent* AMotoWorld::AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(RootComponent);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(bShadow);
	Part->SetStaticMesh(Mesh);
	Part->SetMaterial(0, Skin);
	Part->RegisterComponent();
	return Part;
}

UInstancedStaticMeshComponent* AMotoWorld::AddCopies(const FString& Model, UMaterialInstanceDynamic* Skin, int32 Numbers, bool bShadow)
{
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow);
	Mesh->SetNumCustomDataFloats(Numbers);
	Mesh->SetStaticMesh(MotoStyle::Model(Model));
	Mesh->SetMaterial(0, Skin);
	Mesh->RegisterComponent();
	return Mesh;
}

UMaterialInstanceDynamic* AMotoWorld::SkinFor(moto::Stuff Made)
{
	return Skins[static_cast<int32>(Made)];
}

void AMotoWorld::Clear()
{
	const auto Drop = [](auto& List) {
		for (const auto& One : List)
		{
			if (One)
			{
				One->DestroyComponent();
			}
		}
		List.Reset();
	};
	Drop(Parts);
	Drop(Moving);
	Drop(Lamps);
	Drop(Fires);
	Drop(Specks);
	if (Glows)
	{
		Glows->DestroyComponent();
		Glows = nullptr;
	}
	if (Beam)
	{
		Beam->DestroyComponent();
		Beam = nullptr;
	}
	Skins.Reset();
}

void AMotoWorld::Build(const moto::Tuning& Tune, const moto::Track& On)
{
	Clear();
	Ground = MakeUnique<moto::Land>(Tune, On);
	Things = MakeUnique<moto::Layout>(Tune, On, *Ground);
	Dust = MakeUnique<moto::Effects>(Tune);

	// ---- What things are made of
	for (const TCHAR* Name : {TEXT("Prop"), TEXT("Leaves"), TEXT("People"), TEXT("Cloth"), TEXT("Sign"), TEXT("Lamp")})
	{
		Skins.Add(MotoStyle::Material(this, Name));
	}
	SkinFor(moto::Stuff::Sign)->SetTextureParameterValue(TEXT("Surface"), MotoStyle::Picture(TEXT("Signs")));

	// ---- The ground
	UMaterialInstanceDynamic* Earth = MotoStyle::Material(this, TEXT("Ground"));
	Earth->SetTextureParameterValue(TEXT("Surface"), MotoStyle::Picture(TEXT("Ground")));
	Earth->SetTextureParameterValue(TEXT("SurfaceBumps"), MotoStyle::Picture(TEXT("Ground_N")));
	Earth->SetTextureParameterValue(TEXT("Ruts"), MotoStyle::Picture(TEXT("Ruts")));
	Earth->SetTextureParameterValue(TEXT("RutBumps"), MotoStyle::Picture(TEXT("Ruts_N")));
	for (const moto::Mesh& Piece : Ground->TrackPieces())
	{
		Parts.Add(AddPart(MotoStyle::Build(Piece), Earth, true));
	}
	for (const moto::Mesh& Piece : Ground->LandPieces())
	{
		Parts.Add(AddPart(MotoStyle::Build(Piece), Earth, true));
	}
	UMaterialInstanceDynamic* Water = MotoStyle::Material(this, TEXT("Sea"));
	Water->SetTextureParameterValue(TEXT("Bumps"), MotoStyle::Picture(TEXT("Water_N")));
	UStaticMeshComponent* Sea = AddPart(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")), Water, false);
	Sea->SetRelativeTransform(FTransform(FQuat::Identity, FVector(0.0, 0.0, -250.0), FVector(12000.0)));
	Parts.Add(Sea);

	// ---- What stands on it
	for (const moto::Batch& Batch : Things->Batches)
	{
		UInstancedStaticMeshComponent* Mesh = AddCopies(MotoStyle::ToFString(Batch.Model), SkinFor(Batch.Made), CopyNumbers, Batch.bShadow);
		if (Batch.Far > 0.f)
		{
			Mesh->SetCullDistances(static_cast<int32>(Batch.Far * MotoStyle::Metre * 0.85f), static_cast<int32>(Batch.Far * MotoStyle::Metre));
		}
		TArray<FTransform> Where;
		Where.Reserve(static_cast<int32>(Batch.Copies.size()));
		for (const moto::Copy& C : Batch.Copies)
		{
			Where.Add(MotoStyle::ToTransform(C.At, C.Size));
		}
		Mesh->AddInstances(Where, false, true);
		for (int32 I = 0; I < Where.Num(); ++I)
		{
			Tell(Mesh, I, Batch.Copies[I]);
		}
		Mesh->MarkRenderStateDirty();
		Parts.Add(Mesh);
	}
	for (const moto::Batch& Mover : Things->Movers)
	{
		// One copy each, so that they can bring their colours along the same way.
		UInstancedStaticMeshComponent* Mesh = AddCopies(MotoStyle::ToFString(Mover.Model), SkinFor(Mover.Made), CopyNumbers, Mover.bShadow);
		Mesh->AddInstance(FTransform::Identity, false);
		Tell(Mesh, 0, Mover.Copies[0]);
		Mesh->SetWorldTransform(MotoStyle::ToTransform(Mover.Copies[0].At, Mover.Copies[0].Size));
		Mesh->MarkRenderStateDirty();
		Moving.Add(Mesh);
	}

	// ---- Lights
	for (const moto::Lamp& Lamp : Things->Lamps)
	{
		USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
		Spot->SetupAttachment(RootComponent);
		Spot->SetMobility(EComponentMobility::Movable);
		Spot->SetIntensityUnits(ELightUnits::Candelas);
		Spot->SetCastShadows(false);
		Spot->SetOuterConeAngle(64.f);
		Spot->SetInnerConeAngle(30.f);
		Spot->SetAttenuationRadius(8500.f);
		Spot->SetLightColor(FLinearColor(1.f, 0.90f, 0.74f));
		Spot->SetVolumetricScatteringIntensity(1.6f);
		Spot->SetVisibility(false);
		Spot->SetWorldLocationAndRotation(MotoStyle::ToWorld(Lamp.At), MotoStyle::ToWay(Lamp.Way).Rotation());
		Spot->RegisterComponent();
		Lamps.Add(Spot);
	}
	for (const moto::Layout::Flame& Flame : Things->Flames)
	{
		UPointLightComponent* Fire = NewObject<UPointLightComponent>(this);
		Fire->SetupAttachment(RootComponent);
		Fire->SetMobility(EComponentMobility::Movable);
		Fire->SetIntensityUnits(ELightUnits::Candelas);
		Fire->SetCastShadows(false);
		Fire->SetAttenuationRadius(2600.f);
		Fire->SetLightColor(FLinearColor(1.f, 0.42f, 0.10f));
		Fire->SetVisibility(false);
		Fire->SetWorldLocation(MotoStyle::ToWorld(Flame.At) + FVector(0.0, 0.0, 260.0));
		Fire->RegisterComponent();
		Fires.Add(Fire);
	}
	Beam = NewObject<USpotLightComponent>(this);
	Beam->SetupAttachment(RootComponent);
	Beam->SetMobility(EComponentMobility::Movable);
	Beam->SetIntensityUnits(ELightUnits::Candelas);
	Beam->SetCastShadows(false);
	Beam->SetOuterConeAngle(7.f);
	Beam->SetInnerConeAngle(3.f);
	Beam->SetAttenuationRadius(42000.f);
	Beam->SetVolumetricScatteringIntensity(6.f);
	Beam->SetVisibility(false);
	Beam->SetWorldLocation(MotoStyle::ToWorld(Things->LightHouse));
	Beam->RegisterComponent();

	// ---- Dust, dirt, fire, sparks and confetti, in the order of moto::Speck
	const TCHAR* const Pictures[] = {TEXT("Puff"), nullptr, TEXT("Flame"), TEXT("Glow"), nullptr};
	const TCHAR* const Models[] = {TEXT("Sheet"), TEXT("Clod"), TEXT("Sheet"), TEXT("Sheet"), TEXT("Clod")};
	const TCHAR* const Kinds[] = {TEXT("Dust"), TEXT("Prop"), TEXT("Haze"), TEXT("Haze"), TEXT("Prop")};
	for (int32 I = 0; I < static_cast<int32>(moto::Speck::Kinds); ++I)
	{
		UMaterialInstanceDynamic* Skin = MotoStyle::Material(this, Kinds[I]);
		if (Pictures[I])
		{
			Skin->SetTextureParameterValue(TEXT("Surface"), MotoStyle::Picture(Pictures[I]));
		}
		if (I == 0)
		{
			DustSkin = Skin;
		}
		UInstancedStaticMeshComponent* Mesh = AddCopies(Models[I], Skin, Pictures[I] ? 4 : CopyNumbers, false);
		// Without its material a sheet would be a solid square.
		Mesh->SetVisibility(!Pictures[I] || MotoStyle::HasMaterial(Kinds[I]));
		Specks.Add(Mesh);
	}
	UMaterialInstanceDynamic* Halo = MotoStyle::Material(this, TEXT("Haze"));
	Halo->SetTextureParameterValue(TEXT("Surface"), MotoStyle::Picture(TEXT("Glow")));
	Glows = AddCopies(TEXT("Sheet"), Halo, 4, false);
	Glows->SetVisibility(MotoStyle::HasMaterial(TEXT("Haze")));

	const bool bClouds = Tune.Number("World", "Light", "Clouds") > 0.5f;
	Clouds->SetVisibility(bClouds);
	Mist->SetFogHeightFalloff(0.045f);
	Mist->SetFogInscatteringColor(FLinearColor::Black); // the sky gives it its colour
	Mist->SetVolumetricFog(true);
	Mist->SetVolumetricFogDistance(14000.f);
	Mist->SetFogDensity(Tune.Number("World", "Light", "Fog"));
	Mist->SetRelativeLocation(FVector(0.0, 0.0, -200.0));
	SkyGlow->SetIntensity(Tune.Number("World", "Light", "SkyStrength"));
	SunNow = -100.f;
	Light(Tune, 0.f);
}

void AMotoWorld::Light(const moto::Tuning& Tune, float Share)
{
	const auto Number = [&Tune](const char* Key) { return Tune.Number("World", "Light", Key); };
	const std::vector<std::string> Heights = Tune.List("World", "Light", "SunHeights");
	float High = 30.f;
	if (!Heights.empty())
	{
		const float At = FMath::Clamp(Share, 0.f, 1.f) * static_cast<float>(Heights.size() - 1);
		const int32 From = FMath::Min(static_cast<int32>(At), static_cast<int32>(Heights.size()) - 1);
		const int32 To = FMath::Min(From + 1, static_cast<int32>(Heights.size()) - 1);
		High = FMath::Lerp(FCString::Atof(*MotoStyle::ToFString(Heights[From])), FCString::Atof(*MotoStyle::ToFString(Heights[To])), At - static_cast<float>(From));
	}
	if (FMath::IsNearlyEqual(High, SunNow, 0.004f))
	{
		return;
	}
	SunNow = High;
	// Light travels away from the sun. North is towards -Y.
	const float From = FMath::DegreesToRadians(Number("SunFrom"));
	const FVector ToSun(FMath::Sin(From), -FMath::Cos(From), 0.0);
	FRotator Way = (-ToSun).Rotation();
	Way.Pitch = -High;
	Sun->SetWorldRotation(Way);
	Sun->SetIntensity(Number("SunStrength") * FMath::Clamp((High + 5.f) / 6.f, 0.f, 1.f));
	Sun->SetLightColor(FLinearColor(1.f, 0.96f, 0.90f));
	Dark = 1.f - FMath::SmoothStep(-5.f, 5.f, High);
	Moon->SetIntensity(Number("MoonStrength") * Dark);
	Moon->SetLightColor(FLinearColor(0.42f, 0.58f, 1.f));

	const float On = Number("LampsOn");
	const float Lit = 1.f - FMath::SmoothStep(On - 4.f, On, High);
	LampPower = Lit;
	for (const TObjectPtr<USpotLightComponent>& Lamp : Lamps)
	{
		Lamp->SetVisibility(Lit > 0.01f);
		Lamp->SetIntensity(Number("LampStrength") * Lit * FMath::Lerp(0.35f, 1.f, Dark));
	}
	Beam->SetVisibility(Lit > 0.01f);
	Beam->SetIntensity(60000.f * Lit);
	if (UMaterialInstanceDynamic* Bulbs = SkinFor(moto::Stuff::Light))
	{
		Bulbs->SetScalarParameterValue(TEXT("Glow"), 0.6f + 22.f * Lit);
	}
	if (DustSkin)
	{
		// Dust has no light of its own, so it is given what the evening would.
		const FLinearColor Day(1.55f, 1.48f, 1.38f);
		const FLinearColor Dusk(0.95f, 0.62f, 0.42f);
		const FLinearColor Night(0.30f, 0.27f, 0.25f);
		const float Low = 1.f - FMath::SmoothStep(3.f, 20.f, High);
		DustSkin->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FMath::Lerp(Day, Dusk, Low), Night, Dark));
	}
}

void AMotoWorld::Animate(float Seconds, float DeltaSeconds, const moto::Race& Race, const std::vector<moto::Event>& Events, float GateDown, const FVector& Eye, const FQuat& Turn, bool bShow)
{
	if (!Things)
	{
		return;
	}
	const moto::Rider& First = Race.Riders[Race.Order[0]];
	Things->Move(Seconds, Race.On().At(First.S, First.D, First.Z), GateDown);
	for (int32 I = 0; I < Moving.Num(); ++I)
	{
		const moto::Copy& C = Things->Movers[I].Copies[0];
		Moving[I]->SetWorldTransform(MotoStyle::ToTransform(C.At, C.Size));
	}

	const moto::V3 From{static_cast<float>(Eye.X) / MotoStyle::Metre, static_cast<float>(Eye.Y) / MotoStyle::Metre, static_cast<float>(Eye.Z) / MotoStyle::Metre};
	Dust->Update(DeltaSeconds, Race, Events, *Things, From, bShow);

	// A sheet looks along its X, so it is turned to face back at the camera.
	const FQuat Facing = Turn * FQuat(FVector::UpVector, UE_DOUBLE_PI);
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Mesh : Specks)
	{
		Mesh->ClearInstances();
	}
	for (const moto::Bit& Bit : Dust->Bits)
	{
		UInstancedStaticMeshComponent* Mesh = Specks[static_cast<int32>(Bit.Kind)];
		const float Now = Bit.Now();
		const bool bSolid = Bit.Kind == moto::Speck::Dirt || Bit.Kind == moto::Speck::Paper;
		const FQuat Spun = bSolid ? FQuat(FVector(0.3, 0.7, 0.64).GetSafeNormal(), Bit.Turn) : Facing * FQuat(FVector::ForwardVector, Bit.Turn);
		const FVector Size = Bit.Kind == moto::Speck::Paper ? FVector(1.2, 1.2, 0.08) : Bit.Kind == moto::Speck::Fire && Bit.Grow > 0.f ? FVector(Bit.Size, Bit.Size, Bit.Size * 1.5) : FVector(Bit.Size);
		const int32 Instance = Mesh->AddInstance(FTransform(Spun, MotoStyle::ToWorld(Bit.At), Size), true);
		if (bSolid)
		{
			moto::Copy C;
			C.Main = C.Second = Bit.Colour;
			Tell(Mesh, Instance, C);
		}
		else
		{
			const float Shine = Bit.Kind == moto::Speck::Dust ? 1.f : Now;
			const float Data[4] = {Bit.Colour.X * Shine, Bit.Colour.Y * Shine, Bit.Colour.Z * Shine, FMath::Min(Now, 1.f)};
			Mesh->SetCustomData(Instance, MakeArrayView(Data, 4), false);
		}
	}
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Mesh : Specks)
	{
		Mesh->MarkRenderStateDirty();
	}

	for (int32 I = 0; I < Fires.Num(); ++I)
	{
		const float Burning = I < static_cast<int32>(Dust->Burning.size()) ? Dust->Burning[I] : 0.f;
		Fires[I]->SetVisibility(Burning > 0.03f);
		Fires[I]->SetIntensity(900.f * Burning * (1.f + 0.3f * FMath::Sin(Seconds * 31.f + I * 2.f)) * FMath::Lerp(0.6f, 1.f, Dark));
	}

	// The glow round the lamps, and the lighthouse going round.
	Glows->ClearInstances();
	if (LampPower > 0.01f)
	{
		const auto Glow = [this, &Facing](const FVector& At, float Size, const FLinearColor& Colour) {
			const int32 Instance = Glows->AddInstance(FTransform(Facing, At, FVector(Size)), true);
			const float Data[4] = {Colour.R, Colour.G, Colour.B, 1.f};
			Glows->SetCustomData(Instance, MakeArrayView(Data, 4), false);
		};
		for (const moto::Lamp& Lamp : Things->Lamps)
		{
			const FVector At = MotoStyle::ToWorld(Lamp.At) + MotoStyle::ToWay(Lamp.Way) * 60.0;
			// Bright when you are in front of it.
			const double Front = FVector::DotProduct((Eye - At).GetSafeNormal(), MotoStyle::ToWay(Lamp.Way));
			const float Strength = LampPower * FMath::Clamp(0.12f + 0.9f * static_cast<float>(Front), 0.f, 1.f);
			Glow(At, 9.f, FLinearColor(1.1f, 0.92f, 0.68f) * (0.65f * Strength));
		}
		const float Round = Seconds * 0.7f;
		const FVector Way(FMath::Cos(Round), FMath::Sin(Round), -0.04);
		Beam->SetWorldRotation(Way.Rotation());
		const FVector Top = MotoStyle::ToWorld(Things->LightHouse);
		const float Seen = FMath::Pow(FMath::Clamp(static_cast<float>(FVector::DotProduct((Eye - Top).GetSafeNormal2D(), Way.GetSafeNormal2D())), 0.f, 1.f), 60.f);
		Glow(Top, 14.f + 40.f * Seen, FLinearColor(1.2f, 1.1f, 0.85f) * (LampPower * (0.3f + 3.f * Seen)));
	}
	Glows->MarkRenderStateDirty();
}
