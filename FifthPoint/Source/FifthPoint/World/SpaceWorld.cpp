#include "World/SpaceWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Map/Chart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/PilotCamera.h"
#include "World/Style.h"

namespace
{
	/** How far off the painted things are, in metres. Further than anybody can fly. */
	constexpr double DomeFar = 400000.0;
	constexpr double PlanetFar = 200000.0;
	constexpr double StarsFar = 390000.0;
	constexpr double SunFar = 380000.0;
	constexpr int32 Lamps_ = 6;

	const FLinearColor Ember(1.0f, 0.42f, 0.12f);
	const FLinearColor Beam(0.25f, 0.85f, 1.0f);

	/** Where the engines of the small ships are: the nozzles, then how wide and how long the fire is. Mirrored if it is off the middle. */
	struct FEngine
	{
		const TCHAR* Model;
		FVector At;
		float Wide;
		float Long;
	};
	const FEngine Engines[] = {
		{TEXT("Chiron"), FVector(-7.0, 0.0, -0.10), 1.5f, 7.f},
		{TEXT("Harpy"), FVector(-6.3, 0.0, 1.42), 1.4f, 10.f},
		{TEXT("Harpy"), FVector(-6.3, 0.0, -1.42), 1.4f, 10.f},
		{TEXT("Griffin"), FVector(-10.1, 1.05, 0.0), 1.6f, 10.f},
		{TEXT("Hydra"), FVector(-18.0, 1.45, 1.35), 2.3f, 15.f},
		{TEXT("Hydra"), FVector(-18.0, 1.45, -1.35), 2.3f, 15.f},
		{TEXT("Iris"), FVector(-10.2, 3.9, -0.9), 1.5f, 6.f},
		{TEXT("Atlas"), FVector(-117.0, 8.0, 0.0), 10.f, 60.f},
		{TEXT("Stoat"), FVector(-228.0, 29.0, -2.0), 26.f, 110.f},
		{TEXT("Stoat"), FVector(-224.0, 0.0, -2.0), 23.f, 100.f},
		{TEXT("Pelican"), FVector(-272.0, 20.0, 13.0), 17.f, 80.f},
		{TEXT("Pelican"), FVector(-272.0, 20.0, -14.0), 17.f, 80.f},
		{TEXT("Pelican"), FVector(-170.0, 118.0, -14.0), 11.f, 55.f},
		{TEXT("Pelican"), FVector(-274.0, 0.0, 0.0), 14.f, 70.f},
		{TEXT("Warthog"), FVector(-396.0, 27.0, -5.0), 40.f, 170.f},
		{TEXT("Warthog"), FVector(-387.0, 66.0, -3.0), 25.f, 120.f},
		{TEXT("Bison"), FVector(-942.0, 78.0, 30.0), 70.f, 320.f},
		{TEXT("Bison"), FVector(-930.0, 78.0, -52.0), 59.f, 280.f},
		{TEXT("Bison"), FVector(-946.0, 178.0, -4.0), 80.f, 340.f},
		{TEXT("Lion"), FVector(-1538.0, 82.0, 74.0), 100.f, 470.f},
		{TEXT("Lion"), FVector(-1538.0, 82.0, -78.0), 100.f, 470.f},
		{TEXT("Lion"), FVector(-1520.0, 190.0, -2.0), 80.f, 400.f},
		{TEXT("Lion"), FVector(-842.0, 470.0, 0.0), 76.f, 380.f},
		{TEXT("Mammoth"), FVector(-1626.0, 86.0, 78.0), 114.f, 520.f},
		{TEXT("Mammoth"), FVector(-1626.0, 86.0, -88.0), 114.f, 520.f},
		{TEXT("Mammoth"), FVector(-1616.0, 222.0, -6.0), 104.f, 480.f},
	};

	/** Lights that wink. Where on which ship, how big, what colour, how often, when in its turn, and whether the other side has one too. */
	struct FWink
	{
		const TCHAR* Model;
		FVector At;
		float Size;
		FLinearColor Colour;
		float Every;
		float Phase;
		bool bBoth = false;
	};
	const FWink Winks[] = {
		{TEXT("Warthog"), FVector(-24.4, 0.0, 152.0), 26.f, FLinearColor(1.f, 0.10f, 0.05f), 2.4f, 0.0f},
		{TEXT("Warthog"), FVector(396.5, 0.0, 26.8), 22.f, FLinearColor(0.8f, 0.9f, 1.f), 2.4f, 0.5f},
		{TEXT("Warthog"), FVector(-300.0, 97.0, 11.0), 20.f, FLinearColor(0.10f, 1.f, 0.35f), 2.4f, 0.25f},
		{TEXT("Warthog"), FVector(-300.0, -97.0, 11.0), 20.f, FLinearColor(1.f, 0.10f, 0.05f), 2.4f, 0.25f},
		{TEXT("Station"), FVector(0.0, 0.0, 136.8), 18.f, FLinearColor(1.f, 0.10f, 0.05f), 3.0f, 0.0f},
		{TEXT("Station"), FVector(0.0, 0.0, -94.0), 14.f, FLinearColor(1.f, 0.10f, 0.05f), 3.0f, 0.5f},
		{TEXT("Buoy"), FVector(0.0, 0.0, 4.5), 15.f, FLinearColor(1.f, 0.60f, 0.15f), 1.5f, 0.0f},
		{TEXT("Atlas"), FVector(-96.0, 0.0, 11.4), 12.f, FLinearColor(1.f, 0.60f, 0.15f), 1.8f, 0.0f},
		{TEXT("Iris"), FVector(-6.4, 0.0, 2.9), 5.f, FLinearColor(1.f, 0.60f, 0.15f), 1.3f, 0.0f},
		{TEXT("Harpy"), FVector(-4.2, 0.95, 1.42), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Chiron"), FVector(-3.2, 2.35, 0.3), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Griffin"), FVector(-7.3, 2.15, 0.0), 3.0f, FLinearColor(0.9f, 0.95f, 1.f), 1.7f, 0.0f, true},
		{TEXT("Hydra"), FVector(-9.2, 5.5, 0.0), 4.5f, FLinearColor(0.9f, 0.95f, 1.f), 1.9f, 0.0f, true},
		{TEXT("Stoat"), FVector(77.7, 0.0, 88.5), 16.f, FLinearColor(1.f, 0.10f, 0.05f), 2.2f, 0.0f},
		{TEXT("Stoat"), FVector(-150.0, 55.0, 12.0), 12.f, FLinearColor(0.9f, 0.95f, 1.f), 2.2f, 0.5f, true},
		{TEXT("Pelican"), FVector(40.7, 0.0, 131.0), 16.f, FLinearColor(1.f, 0.10f, 0.05f), 2.0f, 0.0f},
		{TEXT("Pelican"), FVector(200.0, 126.0, 20.0), 10.f, FLinearColor(1.f, 0.60f, 0.15f), 2.0f, 0.5f, true},
		{TEXT("Lion"), FVector(-415.0, 0.0, 754.0), 70.f, FLinearColor(1.f, 0.10f, 0.05f), 3.2f, 0.0f},
		{TEXT("Lion"), FVector(-1500.0, 150.0, 170.0), 55.f, FLinearColor(0.9f, 0.95f, 1.f), 3.2f, 0.5f, true},
		{TEXT("Lion"), FVector(1004.0, 590.0, 92.0), 42.f, FLinearColor(0.9f, 0.95f, 1.f), 3.2f, 0.25f, true},
		{TEXT("Bison"), FVector(-280.5, 0.0, 443.0), 50.f, FLinearColor(1.f, 0.10f, 0.05f), 2.8f, 0.0f},
		{TEXT("Bison"), FVector(926.0, 202.0, 52.0), 42.f, FLinearColor(0.9f, 0.95f, 1.f), 2.8f, 0.5f, true},
		{TEXT("Mammoth"), FVector(-316.5, 0.0, 860.0), 80.f, FLinearColor(1.f, 0.10f, 0.05f), 3.4f, 0.0f},
		{TEXT("Mammoth"), FVector(1590.0, 60.0, 74.0), 60.f, FLinearColor(0.9f, 0.95f, 1.f), 3.4f, 0.3f, true},
		{TEXT("Mammoth"), FVector(-1200.0, 330.0, 60.0), 60.f, FLinearColor(0.9f, 0.95f, 1.f), 3.4f, 0.6f, true},
	};
}

ASpaceWorld::ASpaceWorld()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sun = AddSun(TEXT("Sun"));
	Sun->ForwardShadingPriority = 1;
	Sun->DynamicShadowDistanceMovableLight = 300000.f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 3.4f;
	FromNebula = AddSun(TEXT("FromNebula"));
	FromNebula->SetCastShadows(false);
	FromGiant = AddSun(TEXT("FromGiant"));
	FromGiant->SetCastShadows(false);

	SkyGlow = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyGlow"));
	SkyGlow->SetupAttachment(RootComponent);
	SkyGlow->SetMobility(EComponentMobility::Movable);
	SkyGlow->bLowerHemisphereIsBlack = false;
}

UDirectionalLightComponent* ASpaceWorld::AddSun(const TCHAR* Name)
{
	UDirectionalLightComponent* Light = CreateDefaultSubobject<UDirectionalLightComponent>(Name);
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	return Light;
}

UStaticMeshComponent* ASpaceWorld::AddPart(UStaticMesh* Mesh, UMaterialInstanceDynamic* Skin, bool bShadow)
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

UInstancedStaticMeshComponent* ASpaceWorld::AddSprites(const TCHAR* Picture, int32 Order)
{
	UMaterialInstanceDynamic* Skin = Style::Material(this, TEXT("Glow"));
	Skin->SetTextureParameterValue(TEXT("Surface"), Style::Picture(Picture));
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetNumCustomDataFloats(3);
	Mesh->SetTranslucentSortPriority(Order);
	Mesh->SetStaticMesh(Style::Sheet());
	Mesh->SetMaterial(0, Skin);
	Mesh->RegisterComponent();
	// Without its material a sprite would be a solid square.
	Mesh->SetVisibility(bSprites);
	return Mesh;
}

void ASpaceWorld::Sprite(UInstancedStaticMeshComponent* To, const FTransform& At, const FLinearColor& Colour)
{
	const int32 Instance = To->AddInstance(At, true);
	const float Data[3] = {Colour.R, Colour.G, Colour.B};
	To->SetCustomData(Instance, MakeArrayView(Data, 3), false);
}

void ASpaceWorld::Build(const fp::Tuning& Tune)
{
	const auto Drop = [](auto& One) {
		if (One)
		{
			One->DestroyComponent();
			One = nullptr;
		}
	};
	for (TObjectPtr<UStaticMeshComponent>& One : Far)
	{
		Drop(One);
	}
	Far.Reset();
	FarWay.Reset();
	FarSize.Reset();
	Drop(Stars);
	Drop(Glows);
	Drop(Fires);
	Drop(Rims);
	Drop(Specks);
	Drop(Embers);
	bSprites = Style::HasMaterial(TEXT("Glow"));

	const auto Light = [&Tune](const char* Key) { return Tune.Number("World", "Light", Key); };
	const auto Sky = [&Tune](const char* Key) { return Tune.Number("World", "Sky", Key); };
	const auto Colour = [&Tune](const char* Key) {
		const FVector C = Style::Three(Tune, "World", "Light", Key);
		return FLinearColor(static_cast<float>(C.X), static_cast<float>(C.Y), static_cast<float>(C.Z));
	};
	const FVector ToSun = Style::Three(Tune, "World", "Light", "SunWay").GetSafeNormal();
	const FVector ToGiant = Style::Three(Tune, "World", "Sky", "GiantWay").GetSafeNormal();
	const FVector ToMoon = Style::Three(Tune, "World", "Sky", "MoonWay").GetSafeNormal();
	Sun->SetWorldRotation((-ToSun).Rotation());
	Strengths[0] = Light("SunStrength");
	Strengths[1] = Light("NebulaStrength");
	Strengths[2] = Light("GiantStrength");
	Strengths[3] = Light("SkyStrength");
	Sun->SetIntensity(Strengths[0]);
	Sun->SetLightColor(Colour("SunColour"));
	FromNebula->SetWorldRotation((-Style::Three(Tune, "World", "Light", "NebulaWay")).Rotation());
	FromNebula->SetIntensity(Strengths[1]);
	FromNebula->SetLightColor(Colour("NebulaColour"));
	FromGiant->SetWorldRotation((-ToGiant).Rotation());
	FromGiant->SetIntensity(Strengths[2]);
	FromGiant->SetLightColor(Colour("GiantColour"));
	SkyGlow->SetIntensity(Strengths[3]);

	Hull = Style::Material(this, TEXT("Hull"));
	Hull->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Hull_D")));
	Hull->SetTextureParameterValue(TEXT("Bumps"), Style::Picture(TEXT("Hull_N")));
	Hull->SetTextureParameterValue(TEXT("Grime"), Style::Picture(TEXT("Grime_D")));
	Hull->SetScalarParameterValue(TEXT("Glow"), Light("Windows"));

	// ---- What is painted on the sky
	UMaterialInstanceDynamic* Paint = Style::Material(this, TEXT("Sky"));
	Paint->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Sky")));
	Paint->SetScalarParameterValue(TEXT("Strength"), Sky("Strength"));
	Far.Add(AddPart(Style::Dome(), Paint, false));
	FarWay.Add(FVector::ZeroVector);
	FarSize.Add(static_cast<float>(DomeFar));
	const auto Hang = [&](const TCHAR* Kind, const TCHAR* Picture, const FVector& Way, double Off, float Degrees, float Strength, int32 Order) {
		UMaterialInstanceDynamic* Skin = Style::Material(this, Kind);
		Skin->SetTextureParameterValue(TEXT("Surface"), Style::Picture(Picture));
		Skin->SetScalarParameterValue(TEXT("Strength"), Strength);
		UStaticMeshComponent* One = AddPart(Style::Sheet(), Skin, false);
		One->SetTranslucentSortPriority(Order);
		One->SetVisibility(Style::HasMaterial(Kind));
		Far.Add(One);
		FarWay.Add(Way * Off);
		FarSize.Add(static_cast<float>(2.0 * Off * FMath::Tan(FMath::DegreesToRadians(Degrees * 0.5))));
	};
	Hang(TEXT("Shine"), TEXT("Flare"), ToSun, SunFar, Sky("SunWide"), 5.f, -4);
	Hang(TEXT("Shine"), TEXT("Glow"), ToSun, SunFar, Sky("SunWide") * 0.24f, 40.f, -4);
	Hang(TEXT("Far"), TEXT("Giant"), ToGiant, PlanetFar, Sky("GiantWide"), Sky("GiantStrength"), -3);
	Hang(TEXT("Far"), TEXT("Moon"), ToMoon, PlanetFar, Sky("MoonWide"), Sky("MoonStrength"), -3);

	// ---- The real stars: everything that can be seen from the Sun without a telescope, which is where they are seen from here too
	Stars = AddSprites(TEXT("Glow"), -5);
	fp::Random Dice(77);
	const float Strength = Sky("StarStrength");
	const FVector Core = Style::Three(Tune, "World", "Sky", "CoreWay").GetSafeNormal();
	const FVector Off = Style::Three(Tune, "World", "Sky", "NorthWay");
	const FVector North = (Off - Core * FVector::DotProduct(Off, Core)).GetSafeNormal();
	const FVector Left = -FVector::CrossProduct(North, Core);
	TArray<FTransform> Where;
	TArray<FLinearColor> Shine;
	TArray<FString> Rows;
	Style::ToFString(Style::Text(TEXT("Stars/Sky.csv"))).ParseIntoArrayLines(Rows);
	for (const FString& Row : Rows)
	{
		TArray<FString> Cells;
		Row.ParseIntoArray(Cells, TEXT(","));
		if (Row.StartsWith(TEXT(";")) || Cells.Num() < 5)
		{
			continue;
		}
		const FVector Way = (Core * FCString::Atod(*Cells[1]) + Left * FCString::Atod(*Cells[2]) + North * FCString::Atod(*Cells[3])).GetSafeNormal();
		// Each magnitude is two and a half times as bright as the next, which is more than a screen can show, so it is squeezed
		const float Bright = FMath::Pow(10.f, -0.30f * (FCString::Atof(*Cells[0]) + 1.f));
		const fp::V3 Tint = fp::StarColour(FCString::Atof(*Cells[4]));
		const float Degrees = 0.15f + 0.46f * FMath::Sqrt(FMath::Min(1.2f, Bright));
		Where.Add(FTransform(FQuat(FRotationMatrix::MakeFromX(-Way)), Way * (StarsFar * Style::Metre), FVector(StarsFar * FMath::Tan(FMath::DegreesToRadians(Degrees)))));
		Shine.Add(FLinearColor(Tint.X, Tint.Y, Tint.Z) * ((0.35f + 7.f * Bright) * Strength));
	}
	Stars->AddInstances(Where, false, false);
	for (int32 I = 0; I < Shine.Num(); ++I)
	{
		const float Data[3] = {Shine[I].R, Shine[I].G, Shine[I].B};
		Stars->SetCustomData(I, MakeArrayView(Data, 3), false);
	}
	Stars->MarkRenderStateDirty();

	Rims = AddSprites(TEXT("Rim"), 1);
	Fires = AddSprites(TEXT("Plume"), 2);
	Glows = AddSprites(TEXT("Glow"), 3);
	Specks = AddSprites(TEXT("Glow"), 4);
	Embers = AddSprites(TEXT("Glow"), 6);
	Motes.Reset();
	for (int32 I = 0; I < FMath::RoundToInt32(Tune.Number("World", "Camera", "Dust")); ++I)
	{
		Motes.Add(FVector(Dice.Share(), Dice.Share(), Dice.Share()));
	}
	Looked = 0;
	Mirror = 0.3f;

	// ---- The crossing
	Drop(Walls);
	Drop(Dark);
	Drop(Storm);
	for (TObjectPtr<UStaticMeshComponent>& One : Wrecks)
	{
		Drop(One);
	}
	for (TObjectPtr<UStaticMeshComponent>& One : Veils)
	{
		Drop(One);
	}
	Wrecks.Reset();
	Veils.Reset();
	VeilSkins.Reset();
	WallSkin = Style::Material(this, TEXT("Hole"));
	WallSkin->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Passage_D")));
	Walls = AddPart(Style::Model(TEXT("Passage")), WallSkin, false);
	// Whatever is in there has been dead for a long time, so its windows are dark
	UMaterialInstanceDynamic* Dead = Style::Material(this, TEXT("Hull"));
	Dead->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Hull_D")));
	Dead->SetTextureParameterValue(TEXT("Bumps"), Style::Picture(TEXT("Hull_N")));
	Dead->SetTextureParameterValue(TEXT("Grime"), Style::Picture(TEXT("Grime_D")));
	Dead->SetScalarParameterValue(TEXT("Glow"), 0.f);
	for (const TCHAR* Name : {TEXT("Debris"), TEXT("Atlas"), TEXT("Stoat")})
	{
		Wrecks.Add(AddPart(Style::Model(Name), Dead, false));
	}
	for (int32 I = 0; I < fp::Gate::Veils; ++I)
	{
		const bool bDisc = I >= 3;
		UMaterialInstanceDynamic* Skin = Style::Material(this, TEXT("Veil"));
		Skin->SetTextureParameterValue(TEXT("Surface"), Style::Picture(bDisc ? TEXT("Spiral") : TEXT("Swirl")));
		UStaticMeshComponent* One = AddPart(bDisc ? Style::Sheet() : Style::Model(TEXT("Funnel")), Skin, false);
		One->SetTranslucentSortPriority(bDisc ? 1 : 2);
		VeilSkins.Add(Skin);
		Veils.Add(One);
	}
	UMaterialInstanceDynamic* Black = Style::Material(this, TEXT("Far"));
	Black->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Dark")));
	Dark = AddPart(Style::Sheet(), Black, false);
	Dark->SetTranslucentSortPriority(4);
	Storm = NewObject<UPointLightComponent>(this);
	Storm->SetupAttachment(RootComponent);
	Storm->SetMobility(EComponentMobility::Movable);
	Storm->SetIntensityUnits(ELightUnits::Candelas);
	Storm->SetCastShadows(false);
	Storm->SetAttenuationRadius(120000.f);
	Storm->SetSourceRadius(400.f);
	Storm->RegisterComponent();
	bCrossing = true;
	Cross(1000.f);

	// ---- Lights in the launch bay, which are put in their places by Show
	for (TObjectPtr<UPointLightComponent>& Lamp : Lamps)
	{
		Drop(Lamp);
	}
	Lamps.Reset();
	for (int32 I = 0; I < Lamps_; ++I)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(Light("HangarLight"));
		Lamp->SetCastShadows(false);
		Lamp->SetAttenuationRadius(5200.f);
		Lamp->SetSourceRadius(300.f);
		Lamp->SetLightColor(I % 2 ? FLinearColor(1.f, 0.86f, 0.68f) : FLinearColor(0.84f, 0.93f, 1.f));
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
	}
}

void ASpaceWorld::Fill(const fp::Mission& M)
{
	const auto Drop = [](TObjectPtr<UStaticMeshComponent>& One) {
		if (One)
		{
			One->DestroyComponent();
			One = nullptr;
		}
	};
	for (TObjectPtr<UStaticMeshComponent>& One : Ships)
	{
		Drop(One);
	}
	Ships.Reset();
	Drop(Mine);
	Drop(Seat);
	for (const fp::Thing& T : M.Things)
	{
		Ships.Add(AddPart(Style::Model(Style::ToFString(T.Model)), Hull, true));
	}
	Mine = AddPart(Style::Model(TEXT("Chiron")), Hull, true);
	Seat = AddPart(Style::Model(TEXT("Cockpit")), Hull, true);
}

void ASpaceWorld::Display(const FString& Model)
{
	if (Shown)
	{
		Shown->DestroyComponent();
		Shown = nullptr;
	}
	if (!Model.IsEmpty())
	{
		Shown = AddPart(Style::Model(Model), Hull, true);
		Shown->SetWorldLocation(DisplayAt());
	}
	ShownModel = Model;
}

void ASpaceWorld::Glow(const FVector& At, float Metres, const FLinearColor& Colour)
{
	// Turned to face the camera, and brought a little towards it so that it does not cut into whatever it is on
	const FVector Way = Eyes - At;
	const double Away = Way.Size();
	const double Near = FMath::Min(Metres * Style::Metre * 0.35, Away * 0.5);
	Sprite(Glows, FTransform(Facing, At + Way * (Near / FMath::Max(Away, 1.0)), FVector(Metres)), Colour);
}

void ASpaceWorld::Fire(const FVector& At, const FVector& Way, float Long, float Wide, float Much)
{
	if (Much < 0.01f)
	{
		return;
	}
	// Its top is at the nozzle and it lies along the ship, turned about that to face the camera
	const FVector Middle = At - Way * (Long * Style::Metre * 0.5);
	const FQuat Turn(FRotationMatrix::MakeFromZX(Way, Eyes - Middle));
	Sprite(Fires, FTransform(Turn, Middle, FVector(1.0, Wide, Long)), Ember * (7.f * Much));
	Glow(At, Wide * 3.6f, Ember * (1.6f * Much));
}

void ASpaceWorld::Dust(const fp::Mission& M, const FVector& Eye, bool bShow)
{
	Specks->ClearInstances();
	const FVector Going = Style::ToWay(M.Me.Going);
	const double Speed = Going.Size();
	if (bShow && Speed > 1.0)
	{
		// The same few specks over and over, in a box that goes along with the camera
		constexpr double Size = 170.0 * Style::Metre;
		const FVector Way = Going / Speed;
		const float Long = 0.10f + static_cast<float>(Speed) * 0.011f;
		for (const FVector& Mote : Motes)
		{
			FVector Off = Mote * Size - Eye;
			Off.X -= FMath::FloorToDouble(Off.X / Size) * Size;
			Off.Y -= FMath::FloorToDouble(Off.Y / Size) * Size;
			Off.Z -= FMath::FloorToDouble(Off.Z / Size) * Size;
			Off -= FVector(Size * 0.5);
			const float Away = static_cast<float>(Off.Size() / (Size * 0.5));
			const float Seen = FMath::Clamp((1.f - Away) * 2.5f, 0.f, 1.f) * FMath::Clamp((Away - 0.05f) * 12.f, 0.f, 1.f);
			if (Seen > 0.01f)
			{
				const FQuat Turn(FRotationMatrix::MakeFromZX(Way, -Off));
				Sprite(Specks, FTransform(Turn, Eye + Off, FVector(1.0, 0.055, Long)), FLinearColor(0.75f, 0.88f, 1.f) * (0.42f * Seen * FMath::Clamp(static_cast<float>(Speed) / 60.f, 0.f, 1.f)));
			}
		}
	}
	Specks->MarkRenderStateDirty();
}

void ASpaceWorld::Cross(float Clock)
{
	const bool bNow = Clock < fp::Gate::Shut;
	if (!bNow && !bCrossing)
	{
		return;
	}
	bCrossing = bNow;
	Gate.Set(Clock);
	Embers->ClearInstances();
	for (const fp::Spark& S : Gate.Sparks)
	{
		const FVector At = Style::ToWorld(S.At);
		const FLinearColor Colour(S.Colour.X, S.Colour.Y, S.Colour.Z);
		if (S.Long > 0.f)
		{
			Sprite(Embers, FTransform(FQuat(FRotationMatrix::MakeFromZX(Style::ToWay(S.Way), Eyes - At)), At, FVector(1.0, S.Wide, S.Long)), Colour);
		}
		else
		{
			Sprite(Embers, FTransform(Facing, At, FVector(S.Wide)), Colour);
		}
	}
	Embers->MarkRenderStateDirty();

	Walls->SetVisibility(Gate.bInside && Style::HasMaterial(TEXT("Hole")));
	Walls->SetWorldTransform(Style::ToTransform(Gate.Passage));
	WallSkin->SetScalarParameterValue(TEXT("Veins"), 0.30f + 0.5f * Gate.Dawn);
	WallSkin->SetScalarParameterValue(TEXT("Flash"), Gate.Flash);
	WallSkin->SetScalarParameterValue(TEXT("Dawn"), 0.35f + 3.4f * Gate.Dawn);
	// Two ships that went in and never came out: one drifting, and one up against the wall
	const fp::Place Lying[] = {fp::Place(), fp::Facing(fp::Gate::Middle(1750.f) + fp::V3{0.f, -46.f, 24.f}, {0.72f, 0.55f, -0.42f}, {0.3f, 0.5f, 0.8f}), fp::Facing(fp::Gate::Middle(3050.f) + fp::V3{0.f, 74.f, -62.f}, {-0.93f, 0.30f, 0.20f}, {0.1f, -0.8f, 0.5f})};
	for (int32 I = 0; I < Wrecks.Num(); ++I)
	{
		Wrecks[I]->SetVisibility(Gate.bInside);
		Wrecks[I]->SetWorldTransform(Style::ToTransform(Gate.Passage * Lying[I]));
	}
	for (int32 I = 0; I < Veils.Num(); ++I)
	{
		const fp::Veil& V = Gate.Layers[I];
		const bool bShow = Gate.bOpen && Gate.Open > 0.002f && Style::HasMaterial(TEXT("Veil"));
		Veils[I]->SetVisibility(bShow);
		if (bShow)
		{
			fp::Place P;
			P.At = {V.X, 0.f, 0.f};
			P.Y = {0.f, FMath::Cos(V.Turn), FMath::Sin(V.Turn)};
			P.Z = {0.f, -FMath::Sin(V.Turn), FMath::Cos(V.Turn)};
			FTransform At = Style::ToTransform(P);
			At.SetScale3D(FVector(V.Size.X, V.Size.Y, V.Size.Z));
			Veils[I]->SetWorldTransform(At);
			VeilSkins[I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(V.Colour.X, V.Colour.Y, V.Colour.Z));
			VeilSkins[I]->SetScalarParameterValue(TEXT("Slide"), FMath::Frac(V.Slide));
		}
	}
	Dark->SetVisibility(Gate.bOpen && Gate.Dark > 0.1f && Style::HasMaterial(TEXT("Far")));
	Dark->SetWorldTransform(FTransform(FQuat::Identity, FVector(-60.0 * Style::Metre, 0.0, 0.0), FVector(FMath::Max(0.1f, Gate.Dark))));
	Storm->SetVisibility(bNow);
	Storm->SetWorldLocation(Style::ToWorld(Gate.LampAt));
	Storm->SetLightColor(FLinearColor(Gate.LampColour.X, Gate.LampColour.Y, Gate.LampColour.Z));
	Storm->SetIntensity(7000.f * Gate.Lamp);
	// The sun does not shine in there
	const float Day = Gate.bInside ? 0.4f * Gate.Dawn : 1.f;
	Sun->SetIntensity(Strengths[0] * Day);
	FromNebula->SetIntensity(Strengths[1] * Day);
	FromGiant->SetIntensity(Strengths[2] * Day);
	SkyGlow->SetIntensity(Strengths[3] * (Gate.bInside ? 0.05f + 0.4f * Gate.Dawn : 1.f));
}

void ASpaceWorld::Show(const fp::Mission& M, const FVector& Eye, const FQuat& Turn, bool bInside, bool bFlying, float Seconds, float DeltaSeconds)
{
	Eyes = Eye;
	Facing = FQuat(FRotationMatrix::MakeFromXZ(-Turn.GetForwardVector(), Turn.GetUpVector()));

	// ---- The sky comes too
	for (int32 I = 0; I < Far.Num(); ++I)
	{
		const FQuat Look = I == 0 ? FQuat::Identity : FQuat(FRotationMatrix::MakeFromXZ(-FarWay[I], FVector::UpVector));
		Far[I]->SetWorldTransform(FTransform(Look, Eye + FarWay[I] * Style::Metre, FVector(FarSize[I])));
	}
	Stars->SetWorldLocation(Eye);
	Mirror -= DeltaSeconds;
	if (Mirror <= 0.f && Looked < 3)
	{
		// The pictures take a moment to arrive, so it is looked at more than once.
		SkyGlow->RecaptureSky();
		++Looked;
		Mirror = 1.5f;
	}

	Cross(bFlying ? M.Clock : 1000.f);

	Glows->ClearInstances();
	Fires->ClearInstances();
	Rims->ClearInstances();

	// ---- Ships
	const auto Light = [&](const FString& Model, const FTransform& At, float Plume, float Offset) {
		for (const FEngine& E : Engines)
		{
			if (Model == E.Model)
			{
				for (int32 Side = E.At.Y > 0.01 ? -1 : 1; Side <= 1; Side += 2)
				{
					const float Flicker = 1.f + 0.08f * FMath::Sin(Seconds * 47.f + Offset * 3.f + Side);
					Fire(At.TransformPosition(FVector(E.At.X, E.At.Y * Side, E.At.Z) * Style::Metre), At.GetUnitAxis(EAxis::X), E.Long * (0.35f + 0.65f * Plume) * Flicker, E.Wide, Plume);
				}
			}
		}
		for (const FWink& W : Winks)
		{
			if (Model == W.Model)
			{
				const float T = FMath::Frac(Seconds / W.Every + W.Phase + Offset * 0.37f);
				const float On = T < 0.09f ? 1.f : T > 0.16f && T < 0.22f ? 0.6f : 0.f;
				if (On > 0.f)
				{
					for (int32 Side = W.bBoth ? -1 : 1; Side <= 1; Side += 2)
					{
						Glow(At.TransformPosition(FVector(W.At.X, W.At.Y * Side, W.At.Z) * Style::Metre), W.Size, W.Colour * (2.4f * On));
					}
				}
			}
		}
	};
	for (int32 I = 0; I < Ships.Num() && I < static_cast<int32>(M.Things.size()); ++I)
	{
		const fp::Thing& T = M.Things[I];
		const FTransform At = Style::ToTransform(T.Now);
		Ships[I]->SetWorldTransform(At);
		const bool bSeen = T.bHere && !Gate.bInside;
		Ships[I]->SetVisibility(bSeen);
		if (bSeen && T.Does != fp::Thing::Ways::Parked)
		{
			Light(Style::ToFString(T.Model), At, T.Plume, static_cast<float>(I));
		}
		if (T.Id == "Warthog" && bSeen)
		{
			for (int32 L = 0; L < Lamps.Num(); ++L)
			{
				Lamps[L]->SetWorldLocation(At.TransformPosition(FVector(L % 2 ? 26.0 : -36.0, -8.0 + 42.0 * (L / 2), 11.0) * Style::Metre));
			}
			// Her engines are only ticking over, and the beam cannon is asleep but not switched off
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				Glow(At.TransformPosition(FVector(-398.0, 27.0 * Side, -5.0) * Style::Metre), 84.f, Ember * 0.55f);
				Glow(At.TransformPosition(FVector(-389.0, 66.0 * Side, -3.0) * Style::Metre), 54.f, Ember * 0.45f);
			}
			Glow(At.TransformPosition(FVector(325.0, 0.0, -40.7) * Style::Metre), 34.f, Beam * (0.30f + 0.12f * FMath::Sin(Seconds * 1.1f)));
		}
	}

	if (Shown)
	{
		Light(ShownModel, FTransform(FQuat::Identity, DisplayAt(), FVector(1.0)), 0.4f, 0.f);
	}

	// ---- The player
	// Until it is through, it is still on its way up the throat
	const bool bArrived = M.Clock >= fp::Gate::Out - 0.6f;
	fp::Place Seen = M.Me.Now;
	Seen.At = Seen.Point({M.Clock > fp::Gate::Mouth ? fp::Gate::Behind(M.Clock) : 0.f, 0.f, 0.f});
	const FTransform Me = Style::ToTransform(Seen);
	Mine->SetWorldTransform(Me);
	Mine->SetVisibility(!bInside && bArrived);
	Seat->SetWorldTransform(FTransform(Me.GetRotation(), Me.TransformPosition(Style::ToWorld(APilotCamera::Eyes))));
	Seat->SetVisibility(bInside);
	if (!bInside && bArrived)
	{
		const float Work = M.Dock > 0.f ? 0.25f * (1.f - M.Dock) : M.Me.bBurning ? 1.5f : 0.25f + 0.6f * M.Me.Throttle;
		Light(TEXT("Chiron"), Me, Work, 0.f);
	}

	Dust(M, Eye, bFlying && M.Clock >= fp::Gate::Out && M.Dock <= 0.24f);
	Glows->MarkRenderStateDirty();
	Fires->MarkRenderStateDirty();
	Rims->MarkRenderStateDirty();
}
