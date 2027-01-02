#include "World/SpaceWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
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
		bool bBlue = false;
	};
	const FEngine Engines[] = {
		{TEXT("Chiron"), FVector(-7.0, 0.0, -0.10), 1.5f, 7.f},
		{TEXT("Ulysses"), FVector(-6.1, 1.68, 0.0), 1.15f, 9.f},
		{TEXT("Odysseus"), FVector(-12.0, 1.75, 0.52), 1.7f, 13.f},
		{TEXT("Hermes"), FVector(-8.4, 2.55, -0.35), 1.4f, 9.f},
		{TEXT("Torpedo"), FVector(-5.8, 0.0, 0.0), 2.3f, 26.f, true},
		{TEXT("Owl"), FVector(-194.0, 15.0, 1.0), 19.f, 85.f},
		{TEXT("Owl"), FVector(-191.0, 0.0, -9.0), 14.f, 60.f},
		{TEXT("Hydra"), FVector(-18.0, 1.45, 1.35), 2.3f, 15.f},
		{TEXT("Hydra"), FVector(-18.0, 1.45, -1.35), 2.3f, 15.f},
		{TEXT("Iris"), FVector(-10.2, 1.05, -0.45), 1.5f, 8.f},
		{TEXT("Drone"), FVector(-4.5, 0.0, 0.0), 1.1f, 6.f},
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
		{TEXT("Jackal"), FVector(-521.0, 116.0, 0.0), 51.f, 230.f},
		{TEXT("Jackal"), FVector(-491.0, 44.0, 10.0), 47.f, 210.f},
		{TEXT("Jackal"), FVector(-485.0, 0.0, -30.0), 42.f, 190.f},
		{TEXT("Lion"), FVector(-1538.0, 82.0, 74.0), 100.f, 470.f},
		{TEXT("Lion"), FVector(-1538.0, 82.0, -78.0), 100.f, 470.f},
		{TEXT("Lion"), FVector(-1520.0, 190.0, -2.0), 80.f, 400.f},
		{TEXT("Lion"), FVector(-842.0, 470.0, 0.0), 76.f, 380.f},
		{TEXT("Mammoth"), FVector(-1626.0, 86.0, 78.0), 114.f, 520.f},
		{TEXT("Mammoth"), FVector(-1626.0, 86.0, -88.0), 114.f, 520.f},
		{TEXT("Mammoth"), FVector(-1616.0, 222.0, -6.0), 104.f, 480.f},
		{TEXT("Kestrel"), FVector(-35.6, 7.6, 0.0), 4.6f, 24.f},
		{TEXT("Kestrel"), FVector(-32.0, 0.0, 0.0), 5.4f, 26.f},
		{TEXT("Shrike"), FVector(-30.4, 14.2, -0.6), 6.4f, 32.f},
		{TEXT("Shrike"), FVector(-39.6, 2.9, 0.0), 5.0f, 26.f},
		{TEXT("Goshawk"), FVector(-52.4, 5.4, 1.6), 7.0f, 36.f},
		{TEXT("Goshawk"), FVector(-50.4, 0.0, -1.4), 4.8f, 26.f},
		{TEXT("Otter"), FVector(-121.0, 11.0, 1.5), 13.f, 62.f},
		{TEXT("Otter"), FVector(-118.0, 0.0, -6.5), 11.f, 54.f},
		{TEXT("Marten"), FVector(-192.0, 52.0, -2.0), 22.f, 110.f},
		{TEXT("Marten"), FVector(-142.0, 11.0, 0.0), 17.f, 84.f},
		{TEXT("Halcyon"), FVector(-161.0, 42.0, 0.0), 13.5f, 60.f},
		{TEXT("Halcyon"), FVector(-139.0, 0.0, 6.0), 9.5f, 44.f},
		{TEXT("Halcyon"), FVector(-139.0, 0.0, -7.0), 9.5f, 44.f},
		{TEXT("Bowser"), FVector(-109.0, 7.4, 5.0), 9.f, 44.f},
		{TEXT("Bowser"), FVector(-109.0, 0.0, -7.0), 9.f, 44.f},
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
		{TEXT("Iris"), FVector(-6.4, 0.0, 1.9), 5.f, FLinearColor(1.f, 0.60f, 0.15f), 1.3f, 0.0f},
		{TEXT("Ulysses"), FVector(-4.35, 2.42, 0.0), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Chiron"), FVector(-3.2, 2.35, 0.3), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Hermes"), FVector(-3.6, 3.42, -0.35), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.5f, 0.3f, true},
		{TEXT("Owl"), FVector(-112.0, 6.0, 66.0), 12.f, FLinearColor(1.f, 0.10f, 0.05f), 2.6f, 0.0f},
		{TEXT("Owl"), FVector(154.0, 0.0, 44.0), 10.f, FLinearColor(0.8f, 0.9f, 1.f), 2.6f, 0.5f},
		{TEXT("Yard"), FVector(0.0, 0.0, 1335.0), 230.f, FLinearColor(1.f, 0.10f, 0.05f), 3.6f, 0.0f},
		{TEXT("Yard"), FVector(3430.0, 0.0, 0.0), 200.f, FLinearColor(0.9f, 0.95f, 1.f), 3.6f, 0.3f},
		{TEXT("Yard"), FVector(-3430.0, 0.0, 0.0), 200.f, FLinearColor(0.9f, 0.95f, 1.f), 3.6f, 0.6f},
		{TEXT("Jackal"), FVector(-357.0, 0.0, 239.0), 34.f, FLinearColor(1.f, 0.10f, 0.05f), 2.5f, 0.0f},
		{TEXT("Jackal"), FVector(210.0, 157.0, -4.0), 26.f, FLinearColor(0.9f, 0.95f, 1.f), 2.5f, 0.5f, true},
		{TEXT("StandFast"), FVector(63.0, 0.0, 3000.0), 260.f, FLinearColor(1.f, 0.10f, 0.05f), 3.4f, 0.0f},
		{TEXT("StandFast"), FVector(2014.0, 834.0, 660.0), 220.f, FLinearColor(0.10f, 1.f, 0.35f), 3.4f, 0.4f, true},
		{TEXT("StandFast"), FVector(-2014.0, 834.0, 660.0), 220.f, FLinearColor(0.10f, 1.f, 0.35f), 3.4f, 0.6f, true},
		{TEXT("StandFast"), FVector(945.0, 2282.0, -560.0), 220.f, FLinearColor(1.f, 0.10f, 0.05f), 3.4f, 0.8f, true},
		{TEXT("StandFast"), FVector(-945.0, 2282.0, -560.0), 220.f, FLinearColor(1.f, 0.10f, 0.05f), 3.4f, 0.2f, true},
		{TEXT("Odysseus"), FVector(-6.3, 2.78, 0.52), 3.0f, FLinearColor(0.9f, 0.95f, 1.f), 1.7f, 0.0f, true},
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
		{TEXT("Kestrel"), FVector(-20.0, 10.6, 0.3), 7.f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Shrike"), FVector(-8.0, 21.5, 6.2), 8.f, FLinearColor(0.9f, 0.95f, 1.f), 1.7f, 0.0f, true},
		{TEXT("Goshawk"), FVector(-38.0, 10.9, 3.0), 9.f, FLinearColor(0.9f, 0.95f, 1.f), 1.8f, 0.0f, true},
		{TEXT("Otter"), FVector(-6.0, 39.2, 5.0), 13.f, FLinearColor(0.9f, 0.95f, 1.f), 2.0f, 0.4f, true},
		{TEXT("Marten"), FVector(-80.0, 66.6, -2.0), 16.f, FLinearColor(0.9f, 0.95f, 1.f), 2.1f, 0.4f, true},
		{TEXT("Halcyon"), FVector(-110.0, 51.3, 0.0), 16.f, FLinearColor(0.9f, 0.95f, 1.f), 2.6f, 0.0f, true},
		{TEXT("Halcyon"), FVector(146.0, 0.0, -4.0), 15.f, FLinearColor(1.f, 0.85f, 0.6f), 2.6f, 0.5f},
		{TEXT("Bowser"), FVector(-84.0, 15.5, 0.0), 15.f, FLinearColor(1.f, 0.60f, 0.15f), 1.8f, 0.0f, true},
	};

	/** What goes round on a ship: which model, where it is fixed, which way its own up points, and how many degrees a second. */
	struct FTurns
	{
		const TCHAR* Model;
		const TCHAR* Part;
		FVector At;
		FVector Up;
		float Rate;
	};
	const FTurns Turns[] = {
		{TEXT("Owl"), TEXT("OwlRing"), FVector(85.0, 0.0, 1.0), FVector(1.0, 0.0, 0.0), 11.f},
		{TEXT("Owl"), TEXT("OwlBar"), FVector(-66.0, 0.0, 67.0), FVector(0.0, 0.0, 1.0), 38.f},
		{TEXT("Owl"), TEXT("OwlDrum"), FVector(-96.0, 0.0, -35.0), FVector(0.0, 0.0, 1.0), -19.f},
		{TEXT("Station"), TEXT("StationRing"), FVector(0.0, 0.0, 0.0), FVector(0.0, 0.0, 1.0), 4.f},
	};

	/** A leg of the landing gear: where its hinge is, how high up the middle is that the halves of the hull go round, how far that is from the skin, and how wide
	 *  each half is. The same numbers are in Tools/models/gear.py. */
	struct FLeg
	{
		FVector Hinge;
		float Round;
		float Skin;
		float Wide;
	};
	struct FGear
	{
		const TCHAR* Model;
		FLeg Legs[3];
	};
	const FGear Gears[] = {
		{TEXT("Ulysses"), {{FVector(3.60, 0.0, -0.52), 0.55f, 1.39f, 0.34f}, {FVector(-2.05, 1.68, -0.38), 0.f, 0.70f, 0.34f}, {FVector(-2.05, -1.68, -0.38), 0.f, 0.70f, 0.34f}}},
		{TEXT("Chiron"), {{FVector(4.20, 0.0, -0.68), 9.f, 10.02f, 0.36f}, {FVector(-1.60, 1.62, -0.34), -0.10f, 0.56f, 0.34f}, {FVector(-1.60, -1.62, -0.34), -0.10f, 0.56f, 0.34f}}},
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

void ASpaceWorld::Build(const fp::Tuning& Tune, const FString& Which)
{
	SkyName = Which;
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
	Drop(Tracers);
	for (TObjectPtr<UStaticMeshComponent>& One : Missiles)
	{
		Drop(One);
	}
	Missiles.Reset();
	bSprites = Style::HasMaterial(TEXT("Glow"));

	// Another place only has to say what is different about it
	const std::string End = Which.IsEmpty() ? std::string() : " " + std::string(TCHAR_TO_UTF8(*Which));
	const auto In = [&Tune, &End](const char* Section, const char* Key) { return Tune.Has("World", Section + End, Key) ? Section + End : std::string(Section); };
	const auto Light = [&](const char* Key) { return Tune.Number("World", In("Light", Key), Key); };
	const auto Sky = [&](const char* Key) { return Tune.Number("World", In("Sky", Key), Key); };
	const auto Three = [&](const char* Section, const char* Key) { return Style::Three(Tune, "World", In(Section, Key).c_str(), Key); };
	const auto Colour = [&](const char* Key) {
		const FVector C = Three("Light", Key);
		return FLinearColor(static_cast<float>(C.X), static_cast<float>(C.Y), static_cast<float>(C.Z));
	};
	const FVector ToSun = Three("Light", "SunWay").GetSafeNormal();
	const FVector ToGiant = Three("Sky", "GiantWay").GetSafeNormal();
	const FVector ToMoon = Three("Sky", "MoonWay").GetSafeNormal();
	Sun->SetWorldRotation((-ToSun).Rotation());
	Strengths[0] = Light("SunStrength");
	Strengths[1] = Light("NebulaStrength");
	Strengths[2] = Light("GiantStrength");
	Strengths[3] = Light("SkyStrength");
	Sun->SetIntensity(Strengths[0]);
	Sun->SetLightColor(Colour("SunColour"));
	FromNebula->SetWorldRotation((-Three("Light", "NebulaWay")).Rotation());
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
	Half = Style::HasMaterial(TEXT("Half")) ? Style::Material(this, TEXT("Half")) : nullptr;
	if (Half)
	{
		Half->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Hull_D")));
		Half->SetTextureParameterValue(TEXT("Bumps"), Style::Picture(TEXT("Hull_N")));
		Half->SetTextureParameterValue(TEXT("Grime"), Style::Picture(TEXT("Grime_D")));
		Half->SetScalarParameterValue(TEXT("Glow"), Light("Windows"));
	}
	Stone = Style::Material(this, TEXT("Hull"));
	Stone->SetTextureParameterValue(TEXT("Surface"), Style::Picture(TEXT("Rock_D")));
	Stone->SetTextureParameterValue(TEXT("Bumps"), Style::Picture(TEXT("Rock_N")));
	Stone->SetTextureParameterValue(TEXT("Grime"), Style::Picture(TEXT("Grime_D")));
	Stone->SetScalarParameterValue(TEXT("Glow"), 0.f);
	Stone->SetScalarParameterValue(TEXT("Bumpiness"), 1.5f);
	for (int32 I = 0; I < 24; ++I)
	{
		Missiles.Add(AddPart(Style::Model(TEXT("Missile")), Hull, false));
		Missiles.Last()->SetVisibility(false);
	}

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
		return Skin;
	};
	const auto Star = [&](const FVector& Way, float Wide, const FLinearColor& Glare) {
		Hang(TEXT("Shine"), TEXT("Flare"), Way, SunFar, Wide, 5.f, -4)->SetVectorParameterValue(TEXT("Color"), Glare);
		Hang(TEXT("Shine"), TEXT("Glow"), Way, SunFar, Wide * 0.24f, 40.f, -4)->SetVectorParameterValue(TEXT("Color"), Glare);
	};
	Star(ToSun, Sky("SunWide"), Colour("Glare"));
	if (Sky("SecondWide") > 0.f)
	{
		// The other sun, where there are two
		Star(ToGiant, Sky("SecondWide"), Colour("SecondGlare"));
	}
	if (Sky("GiantWide") > 0.f)
	{
		const FString Planet = Style::ToFString(Tune.Text("World", In("Sky", "Planet"), "Planet"));
		Hang(TEXT("Far"), *Planet, ToGiant, PlanetFar, Sky("GiantWide"), Sky("GiantStrength"), -3);
	}
	if (Sky("MoonWide") > 0.f)
	{
		Hang(TEXT("Far"), TEXT("Moon"), ToMoon, PlanetFar, Sky("MoonWide"), Sky("MoonStrength"), -3);
	}

	// ---- The real stars: everything that can be seen from the Sun without a telescope, which is where they are seen from here too
	Stars = AddSprites(TEXT("Glow"), -5);
	fp::Random Dice(77);
	const float Strength = Sky("StarStrength");
	const FVector Core = Three("Sky", "CoreWay").GetSafeNormal();
	const FVector Off = Three("Sky", "NorthWay");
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
	Tracers = AddSprites(TEXT("Glow"), 5);
	Embers = AddSprites(TEXT("Glow"), 6);
	Motes.Reset();
	for (int32 I = 0; I < FMath::RoundToInt32(Tune.Number("World", "Camera", "Dust")); ++I)
	{
		Motes.Add(FVector(Dice.Share(), Dice.Share(), Dice.Share()));
	}
	Looked = 0;
	Mirror = 0.3f;

	// ---- The crossing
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
	for (TObjectPtr<UStaticMeshComponent>& One : Turning)
	{
		Drop(One);
	}
	Turning.Reset();
	TurningOn.Reset();
	TurningHow.Reset();
	for (TObjectPtr<UStaticMeshComponent>& One : Legs)
	{
		Drop(One);
	}
	for (TObjectPtr<UStaticMeshComponent>& One : Badges)
	{
		Drop(One);
	}
	Badges.Reset();
	BadgesOn.Reset();
	Legs.Reset();
	Kept.Reset();
	LegsOn.Reset();
	LegsHow.Reset();
	Drop(Mine);
	Drop(Seat);
	for (const fp::Thing& T : M.Things)
	{
		const FString Model = Style::ToFString(T.Model);
		Ships.Add(AddPart(Style::Model(Model), Model.StartsWith(TEXT("Rock")) ? Stone : Hull, true));
		// The station in a mission has its ring as a thing of its own, because that one can be flown into
		if (Model != TEXT("Station"))
		{
			AddTurning(Model, Ships.Num() - 1);
		}
		if (T.Bay > 0)
		{
			AddLegs(Model, Ships.Num() - 1);
		}
		if (!T.Badge.empty())
		{
			Badges.Add(AddPart(Style::Model(Style::ToFString(T.Badge)), Hull, true));
			BadgesOn.Add(Ships.Num() - 1);
		}
	}
	for (TObjectPtr<UStaticMeshComponent>& One : Shards)
	{
		Drop(One);
	}
	Shards.Reset();
	for (int32 I = 0; I < 48; ++I)
	{
		UStaticMeshComponent* const One = AddPart(Style::Model(I % 3 == 0 ? TEXT("ShardA") : I % 3 == 1 ? TEXT("ShardB") : TEXT("ShardC")), Hull, false);
		One->SetVisibility(false);
		Shards.Add(One);
	}
	Flown = Style::ToFString(M.Flown);
	Mine = AddPart(Style::Model(Flown), Hull, true);
	AddLegs(Flown, -1);
	Seat = AddPart(Style::Model(Flown == TEXT("Ulysses") ? TEXT("CockpitUlysses") : TEXT("Cockpit")), Hull, true);
}

void ASpaceWorld::Display(const FString& Model)
{
	if (Shown)
	{
		Shown->DestroyComponent();
		Shown = nullptr;
	}
	for (int32 I = Turning.Num() - 1; I >= 0; --I)
	{
		if (TurningOn[I] < 0)
		{
			Turning[I]->DestroyComponent();
			Turning.RemoveAt(I);
			TurningOn.RemoveAt(I);
			TurningHow.RemoveAt(I);
		}
	}
	for (int32 I = Badges.Num() - 1; I >= 0; --I)
	{
		if (BadgesOn[I] < 0)
		{
			Badges[I]->DestroyComponent();
			Badges.RemoveAt(I);
			BadgesOn.RemoveAt(I);
		}
	}
	if (!Model.IsEmpty())
	{
		Shown = AddPart(Style::Model(Model), Hull, true);
		Shown->SetWorldLocation(DisplayAt());
		if (Model == TEXT("Bison") || Model == TEXT("Jackal") || Model == TEXT("Stoat"))
		{
			// The one that the class is shown by has its name on
			Badges.Add(AddPart(Style::Model(TEXT("Name") + Model), Hull, true));
			Badges.Last()->SetWorldLocation(DisplayAt());
			BadgesOn.Add(-1);
		}
		AddTurning(Model, -1);
	}
	ShownModel = Model;
}

void ASpaceWorld::AddTurning(const FString& Model, int32 On)
{
	for (int32 I = 0; I < UE_ARRAY_COUNT(Turns); ++I)
	{
		if (Model == Turns[I].Model)
		{
			Turning.Add(AddPart(Style::Model(Turns[I].Part), Hull, true));
			TurningOn.Add(On);
			TurningHow.Add(I);
		}
	}
}

void ASpaceWorld::AddLegs(const FString& Model, int32 On)
{
	for (int32 I = 0; I < UE_ARRAY_COUNT(Gears); ++I)
	{
		if (Model != Gears[I].Model)
		{
			continue;
		}
		for (int32 Which = 0; Which < 3; ++Which)
		{
			Legs.Add(AddPart(Style::Model(Model + FString::Printf(TEXT("Door%d"), 2 * Which)), Hull, true));
			Legs.Add(AddPart(Style::Model(Model + FString::Printf(TEXT("Door%d"), 2 * Which + 1)), Hull, true));
			Legs.Add(AddPart(Style::Model(Model + (Which == 0 ? TEXT("LegNose") : TEXT("LegMain"))), Hull, true));
		}
		LegsOn.Add(On);
		LegsHow.Add(I);
		Kept.AddUnique(Style::Model(Model));
		Kept.AddUnique(Style::Model(Model + TEXT("Open")));
	}
}

void ASpaceWorld::MoveLegs(const fp::Mission& M)
{
	for (int32 I = 0; I < LegsOn.Num(); ++I)
	{
		const int32 On = LegsOn[I];
		const FGear& Gear = Gears[LegsHow[I]];
		UStaticMeshComponent* const Body = On >= 0 ? Ships[On].Get() : Mine.Get();
		const float Down = On >= 0 ? M.Things[On].Gear : M.Gear;
		// With holes in it while they are down, and in one piece when they are not
		UStaticMesh* const Mesh = Style::Model(Down > 0.f ? FString(Gear.Model) + TEXT("Open") : FString(Gear.Model));
		if (Body->GetStaticMesh() != Mesh)
		{
			Body->SetStaticMesh(Mesh);
		}
		const bool bSeen = Down > 0.f && Body->IsVisible();
		const FTransform Ship = Body->GetComponentTransform();
		// The hull first: in a little, and round to the side under the skin. Then the leg
		const float Open = fp::Smooth(0.f, 0.36f, Down);
		const float In = 0.06f * fp::Smooth(0.f, 0.25f, Open);
		const float Out = fp::Smooth(0.30f, 1.f, Down);
		for (int32 Which = 0; Which < 3; ++Which)
		{
			const FLeg& Leg = Gear.Legs[Which];
			for (int32 Side = 0; Side < 2; ++Side)
			{
				UStaticMeshComponent* const Door = Legs[I * 9 + Which * 3 + Side];
				Door->SetVisibility(bSeen);
				if (bSeen)
				{
					const double Angle = (Side == 0 ? -1.0 : 1.0) * fp::Smooth(0.12f, 1.f, Open) * Leg.Wide / Leg.Skin;
					const double C = FMath::Cos(Angle), S = FMath::Sin(Angle);
					const FMatrix Turn = FRotationMatrix::MakeFromXZ(FVector(1.0, 0.0, 0.0), FVector(0.0, -S, C));
					const FVector Middle(0.0, Leg.Hinge.Y, Leg.Round);
					const FVector Moved = Middle - FVector(0.0, C * Middle.Y - S * Middle.Z, S * Middle.Y + C * Middle.Z) + FVector(0.0, 0.0, In);
					Door->SetWorldTransform(FTransform(FQuat(Turn), Moved * Style::Metre) * Ship);
				}
			}
			UStaticMeshComponent* const Strut = Legs[I * 9 + Which * 3 + 2];
			Strut->SetVisibility(bSeen && Open > 0.05f);
			if (bSeen)
			{
				// Folded, its foot is towards the tail
				const double Back = 0.5 * UE_DOUBLE_PI * (1.0 - Out);
				const FMatrix Turn = FRotationMatrix::MakeFromXZ(FVector(FMath::Cos(Back), 0.0, -FMath::Sin(Back)), FVector(FMath::Sin(Back), 0.0, FMath::Cos(Back)));
				Strut->SetWorldTransform(FTransform(FQuat(Turn), Leg.Hinge * Style::Metre) * Ship);
			}
		}
	}
}

void ASpaceWorld::Scope(int32 Which, const FString& Model, const FQuat& Turn, const FLinearColor& Tint)
{
	bScope[Which] = false;
	UStaticMesh* Mesh = Style::HasMaterial(TEXT("Holo")) ? Style::Model(Model) : nullptr;
	if (!Mesh)
	{
		return;
	}
	const FVector Base(-3000000.0, -2500000.0 - 200000.0 * Which, -300000.0);
	if (!Lenses[Which])
	{
		Screens[Which] = NewObject<UTextureRenderTarget2D>(this);
		Screens[Which]->RenderTargetFormat = RTF_RGBA16f;
		Screens[Which]->ClearColor = FLinearColor::Black;
		Screens[Which]->InitAutoFormat(512, 512);
		Screens[Which]->UpdateResourceImmediate(true);
		Ghosts[Which] = Style::Material(this, TEXT("Holo"));
		USceneCaptureComponent2D* Lens = NewObject<USceneCaptureComponent2D>(this);
		Lens->SetupAttachment(RootComponent);
		Lens->bCaptureEveryFrame = false;
		Lens->bCaptureOnMovement = false;
		Lens->ProjectionType = ECameraProjectionMode::Perspective;
		Lens->FOVAngle = 27.f;
		Lens->TextureTarget = Screens[Which];
		Lens->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
		Lens->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Lens->ShowFlags.SetAtmosphere(false);
		Lens->ShowFlags.SetFog(false);
		Lens->ShowFlags.SetBloom(false);
		Lens->ShowFlags.SetMotionBlur(false);
		Lens->ShowFlags.SetDynamicShadows(false);
		Lens->RegisterComponent();
		Lens->SetWorldLocationAndRotation(Base - FVector(260.0, 0.0, 0.0), FRotator::ZeroRotator);
		Lenses[Which] = Lens;
	}
	if (!Figures[Which] || FigureIs[Which] != Model)
	{
		if (Figures[Which])
		{
			Figures[Which]->DestroyComponent();
		}
		Figures[Which] = AddPart(Mesh, Ghosts[Which], false);
		Figures[Which]->SetVisibleInSceneCaptureOnly(true);
		FigureIs[Which] = Model;
		Lenses[Which]->ShowOnlyComponents.Reset();
		Lenses[Which]->ShowOnlyComponents.Add(TWeakObjectPtr<UPrimitiveComponent>(Figures[Which].Get()));
	}
	// However big it really is, a metre across in front of the lens
	const FBoxSphereBounds Size = Mesh->GetBounds();
	const double Scale = 55.0 / FMath::Max(1.0, Size.SphereRadius);
	Figures[Which]->SetWorldTransform(FTransform(Turn, Base - Turn.RotateVector(Size.Origin * Scale), FVector(Scale)));
	Ghosts[Which]->SetVectorParameterValue(TEXT("Tint"), Tint);
	Lenses[Which]->CaptureScene();
	bScope[Which] = true;
}

void ASpaceWorld::Glow(const FVector& At, float Metres, const FLinearColor& Colour)
{
	// Turned to face the camera, and brought a little towards it so that it does not cut into whatever it is on
	const FVector Way = Eyes - At;
	const double Away = Way.Size();
	const double Near = FMath::Min(Metres * Style::Metre * 0.35, Away * 0.5);
	Sprite(Glows, FTransform(Facing, At + Way * (Near / FMath::Max(Away, 1.0)), FVector(Metres)), Colour);
}

void ASpaceWorld::Fire(const FVector& At, const FVector& Way, float Long, float Wide, float Much, bool bBlue)
{
	if (Much < 0.01f)
	{
		return;
	}
	// Its top is at the nozzle and it lies along the ship, turned about that to face the camera
	const FVector Middle = At - Way * (Long * Style::Metre * 0.5);
	const FQuat Turn(FRotationMatrix::MakeFromZX(Way, Eyes - Middle));
	const FLinearColor Heat = bBlue ? FLinearColor(0.16f, 0.48f, 1.0f) : Ember;
	Sprite(Fires, FTransform(Turn, Middle, FVector(1.0, Wide, Long)), Heat * (7.f * Much));
	Glow(At, Wide * 3.6f, Heat * (1.6f * Much));
}

void ASpaceWorld::Puffs(const FString& Model, const FTransform& At, const fp::V3& Push, const fp::V3& Twist, float Seconds, bool bOnlyAhead)
{
	const fp::Jets& Jets = Style::JetsOf(Model);
	if (Jets.IsEmpty() || (Eyes - At.GetLocation()).Size() > 900.0 * Style::Metre * Jets.All[0].Size)
	{
		return;
	}
	Jets.Work(Push, Twist, Working);
	const FLinearColor Gas(0.62f, 0.80f, 1.0f);
	for (int32 I = 0; I < static_cast<int32>(Working.size()); ++I)
	{
		const fp::Jet& J = Jets.All[I];
		// They are either open or shut, many times a second, and not half open
		const float Beat = 0.72f + 0.28f * FMath::Sin(Seconds * 71.f + I * 2.4f);
		const float Much = FMath::Clamp(Working[I] * 1.7f, 0.f, 1.f) * Beat;
		if (Much < 0.07f || (bOnlyAhead && J.At.X < 3.4f))
		{
			continue;
		}
		const FVector Where = At.TransformPosition(Style::ToWorld(J.At));
		const FVector Way = -At.TransformVectorNoScale(Style::ToWay(J.Way));
		const float Long = J.Size * (1.1f + 3.4f * Much);
		const float Wide = J.Size * (0.30f + 0.34f * Much);
		const FVector Middle = Where - Way * (Long * Style::Metre * 0.5);
		const FQuat Turn(FRotationMatrix::MakeFromZX(Way, Eyes - Middle));
		const float Bright = bOnlyAhead ? 1.1f : 2.9f;
		Sprite(Fires, FTransform(Turn, Middle, FVector(1.0, Wide, Long)), Gas * (Bright * Much));
		Glow(Where, J.Size * 0.9f, Gas * (0.35f * Bright * Much));
	}
}

void ASpaceWorld::Hurt(const std::vector<fp::Ball>& Balls, const fp::Damage& State, const FTransform& At, float Seconds, int32 Seed)
{
	const float Bad = 1.f - State.Frame;
	if (Balls.empty() || Bad < 0.10f)
	{
		return;
	}
	const auto Where = [&](fp::Random& Dice) {
		const fp::Ball& B = Balls[static_cast<size_t>(Dice.Next() % static_cast<uint32_t>(Balls.size()))];
		return At.TransformPosition(Style::ToWorld(B.At + Dice.Way() * (B.Size * 0.9f)));
	};
	// Something shorts out, a few times a second when it is bad
	const float Tick = Seconds * 9.f;
	const int32 On = FMath::FloorToInt32(Tick);
	for (int32 K = 0; K < 2; ++K)
	{
		fp::Random Dice(static_cast<uint32_t>(On * 31 + K * 7 + Seed * 101 + 5));
		Dice.Next();
		if (Dice.Share() < 0.75f * Bad)
		{
			const float Left = 1.f - FMath::Frac(Tick);
			Glow(Where(Dice), Dice.In(0.8f, 2.2f), FLinearColor(1.f, 0.62f, 0.28f) * (5.f * Left * Left));
		}
	}
	// And something leaks, always from the same place
	fp::Random Same(static_cast<uint32_t>(Seed * 53 + 11));
	Same.Next();
	const FVector Hole = Where(Same);
	const FVector Way = (Hole - At.GetLocation()).GetSafeNormal();
	const float Gust = 0.7f + 0.3f * FMath::Sin(Seconds * 23.f) * FMath::Sin(Seconds * 7.1f);
	Fire(Hole, -Way, (3.f + 9.f * Bad) * Gust, 0.55f, 0.30f * Bad * Gust, State.Frame > 0.4f);
}

void ASpaceWorld::Shots(const fp::Mission& M, float Seconds)
{
	for (int32 I = 0; I < Shards.Num(); ++I)
	{
		const bool bIs = I < static_cast<int32>(M.Scraps.size());
		Shards[I]->SetVisibility(bIs);
		if (bIs)
		{
			const fp::Scrap& S = M.Scraps[I];
			FTransform At = Style::ToTransform(S.Now);
			At.SetScale3D(FVector(S.Size));
			Shards[I]->SetWorldTransform(At);
			// Still hot, for a while
			Glow(At.GetLocation(), S.Size * 2.6f, FLinearColor(1.f, 0.36f, 0.08f) * (1.5f * FMath::Exp(-S.Age * 0.7f)));
		}
	}
	Tracers->ClearInstances();
	const FLinearColor Mint(0.30f, 1.0f, 0.55f);
	const FLinearColor Red(1.0f, 0.045f, 0.03f);
	const FLinearColor White(0.85f, 1.0f, 0.92f);
	const FLinearColor Blue(0.25f, 0.62f, 1.0f);
	const auto Streak = [&](const FVector& At, const FVector& Way, float Wide, float Long, const FLinearColor& Colour) {
		Sprite(Tracers, FTransform(FQuat(FRotationMatrix::MakeFromZX(Way, Eyes - At)), At, FVector(1.0, Wide, Long)), Colour);
	};
	const auto Ball = [&](const FVector& At, float Wide, const FLinearColor& Colour) { Sprite(Tracers, FTransform(Facing, At, FVector(Wide)), Colour); };

	for (const fp::Bolt& B : M.Guns.Bolts)
	{
		const FVector At = Style::ToWorld(B.At);
		const FVector Way = Style::ToWay((B.Going - M.Me.Going).Unit());
		// Never thinner than a screen can show
		const float Away = static_cast<float>((At - Eyes).Size() / Style::Metre);
		const float Wide = 0.34f + 0.0022f * Away;
		if (B.bShell)
		{
			// Heavier, hotter, and seen from a long way off
			const float Thick = 0.7f + 0.0030f * Away;
			Streak(At, Way, Thick * 2.8f, 46.f, FLinearColor(1.f, 0.36f, 0.05f) * 2.2f);
			Streak(At, Way, Thick, 30.f, FLinearColor(1.f, 0.78f, 0.38f) * 7.f);
			if (B.Left > M.Guns.Lasts * 1.15f - 0.05f)
			{
				Ball(At, 15.f, FLinearColor(1.f, 0.62f, 0.22f) * 4.f);
			}
			continue;
		}
		Streak(At, Way, Wide * 2.6f, 21.f, Red * 2.6f);
		Streak(At, Way, Wide, 14.f, FLinearColor(1.f, 0.30f, 0.24f) * 6.f);
		if (B.Left > M.Guns.Lasts - 0.035f)
		{
			Ball(B.By >= 0 ? At : Style::ToWorld(M.Me.Now.Point({6.4f, fp::Dot(B.At - M.Me.Now.At, M.Me.Now.Y) > 0.f ? 1.2f : -1.2f, 0.f})), 1.5f, Red * 3.f);
		}
	}
	for (const fp::Puff& P : M.Guns.Smoke)
	{
		const float Life = P.Age / P.Lasts;
		if (P.bBlue)
		{
			// One length of the trail behind a torpedo, and the next begins where it ends
			const FVector At = Style::ToWorld(P.At);
			const float Away = static_cast<float>((At - Eyes).Size() / Style::Metre);
			const float Thick = FMath::Max(1.3f + 2.4f * Life, 0.0026f * Away);
			Streak(At, Style::ToWay(P.Way), Thick, 21.f, Blue * (2.4f * FMath::Square(1.f - Life)));
			continue;
		}
		Ball(Style::ToWorld(P.At), 0.9f + 3.2f * Life, FLinearColor(0.50f, 0.60f, 0.72f) * (0.34f * FMath::Square(1.f - Life)));
	}
	for (int32 I = 0; I < Missiles.Num(); ++I)
	{
		const bool bIs = I < static_cast<int32>(M.Guns.Missiles.size());
		Missiles[I]->SetVisibility(bIs);
		if (bIs)
		{
			const fp::Missile& One = M.Guns.Missiles[I];
			Missiles[I]->SetWorldTransform(Style::ToTransform(One.Now));
			const FVector Tail = Style::ToWorld(One.Now.Point({-1.8f, 0.f, 0.f}));
			Fire(Tail, Style::ToWay(One.Now.X), 7.f + 1.2f * FMath::Sin(Seconds * 60.f + I), 0.75f, 1.2f);
			Ball(Tail, 6.f, Ember * 1.6f);
		}
	}
	for (const fp::Burst& B : M.Guns.Bursts)
	{
		const FVector At = Style::ToWorld(B.At);
		// The same few sparks each time, from where it is
		fp::Random Dice(static_cast<uint32_t>(FMath::Abs(FMath::RoundToInt32(B.At.X * 7.f + B.At.Y * 13.f))) + 3u);
		if (B.Kind == fp::Burst::Kinds::Spark)
		{
			if (B.Age < 0.35f)
			{
				const float Left = 1.f - B.Age / 0.35f;
				Ball(At, 2.4f + 5.f * B.Age, Red * (6.f * Left * Left));
				for (int32 K = 0; K < 7; ++K)
				{
					const FVector Way = Style::ToWay(Dice.Way());
					Streak(At + Way * ((1.f + 26.f * B.Age) * Style::Metre), Way, 0.16f, 2.2f, White * (4.f * Left));
				}
			}
		}
		else if (B.Kind == fp::Burst::Kinds::Scrape)
		{
			if (B.Age < 0.8f)
			{
				const float Left = 1.f - B.Age / 0.8f;
				Ball(At, B.Size * (2.f + 7.f * B.Age), FLinearColor(1.f, 0.66f, 0.30f) * (7.f * FMath::Exp(-B.Age * 14.f)));
				for (int32 K = 0; K < 18; ++K)
				{
					const FVector Way = Style::ToWay(Dice.Way());
					Streak(At + Way * (Dice.In(6.f, 34.f) * B.Size * B.Age * Style::Metre), Way, 0.09f, 0.5f + 1.3f * Left, FLinearColor(1.f, 0.60f, 0.22f) * (5.f * Left * Left));
				}
			}
		}
		else if (B.Kind == fp::Burst::Kinds::Wreck)
		{
			// The reactor first, then whatever was in the tanks, one after another. There is no air, so none of it rises and none of it lasts
			const float Big = B.Size;
			const FLinearColor Fierce(1.f, 0.88f, 0.66f);
			const FLinearColor Flame(1.f, 0.40f, 0.09f);
			Ball(At, Big * (26.f + 70.f * FMath::Sqrt(B.Age)), Fierce * (9.f * FMath::Exp(-B.Age * 7.f)));
			Sprite(Rims, FTransform(Facing, At, FVector(Big * (10.f + 120.f * B.Age))), Fierce * (1.8f * FMath::Exp(-B.Age * 2.6f)));
			for (int32 K = 0; K < 9; ++K)
			{
				const float Begins = K == 0 ? 0.f : Dice.In(0.05f, 1.3f);
				const FVector Off = Style::ToWay(Dice.Way()) * (Dice.In(1.f, 9.f) * Big * Style::Metre);
				const float Since = B.Age - Begins;
				if (Since > 0.f)
				{
					const FVector There = At + Off * (1.0 + 1.5 * Since);
					Ball(There, Big * (7.f + 20.f * FMath::Sqrt(Since)), Flame * (3.4f * FMath::Exp(-Since * 2.3f)));
					Ball(There, Big * (3.f + 9.f * FMath::Sqrt(Since)), Fierce * (6.f * FMath::Exp(-Since * 5.f)));
				}
			}
			for (int32 K = 0; K < 44; ++K)
			{
				const FVector Way = Style::ToWay(Dice.Way());
				const float Fast = Dice.In(12.f, 75.f) * Big;
				const float Lives = Dice.In(0.9f, 4.2f);
				if (const float Left = 1.f - B.Age / Lives; Left > 0.f)
				{
					Streak(At + Way * (Fast * B.Age * Style::Metre), Way, 0.20f * Big, (1.2f + 0.05f * Fast) * Big, (K % 4 ? Flame : Fierce) * (4.f * Left * Left));
				}
			}
		}
		else if (B.Kind == fp::Burst::Kinds::Blast)
		{
			// Dye and light, and nothing else in it
			const float Left = FMath::Clamp(1.f - B.Age / 1.1f, 0.f, 1.f);
			const float Big = B.Size;
			Ball(At, Big * (10.f + 34.f * FMath::Sqrt(B.Age)), White * (6.f * FMath::Exp(-B.Age * 9.f)));
			Ball(At, Big * (14.f + 46.f * FMath::Sqrt(B.Age)), (Big > 1.5f ? Blue : Mint) * (0.9f * Left * Left));
			Sprite(Rims, FTransform(Facing, At, FVector(Big * (8.f + 95.f * B.Age))), (Big > 1.5f ? Blue : Mint) * (1.6f * Left * Left * Left));
			for (int32 K = 0; K < 26; ++K)
			{
				const FVector Way = Style::ToWay(Dice.Way());
				const float Fast = Dice.In(14.f, 46.f) * Big;
				Streak(At + Way * (Fast * (1.f - FMath::Exp(-B.Age * 2.6f)) * 0.6f * Style::Metre), Way, 0.26f * Big, 3.5f * Big, (K % 3 ? Mint : White) * (3.2f * Left * Left));
			}
		}
		else
		{
			const float Left = FMath::Exp(-B.Age * 5.f);
			const float Big = B.Size;
			Ball(At, Big * (40.f + 160.f * B.Age), Blue * (5.f * Left));
			Ball(At, Big * 16.f, White * (8.f * Left));
			Sprite(Rims, FTransform(Facing, At, FVector(Big * (30.f + 260.f * B.Age))), Blue * (2.2f * Left));
		}
	}
	Tracers->MarkRenderStateDirty();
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

void ASpaceWorld::Cross(float Clock, float Held, const fp::Place& Place_, float Size)
{
	const bool bNow = Clock < fp::Gate::Shut;
	if (!bNow && !bCrossing)
	{
		return;
	}
	bCrossing = bNow;
	Gate.Set(Clock, Held);
	Embers->ClearInstances();
	for (const fp::Spark& S : Gate.Sparks)
	{
		const FVector At = Style::ToWorld(Place_.Point(S.At * Size));
		const FLinearColor Colour(S.Colour.X, S.Colour.Y, S.Colour.Z);
		if (S.Long > 0.f)
		{
			Sprite(Embers, FTransform(FQuat(FRotationMatrix::MakeFromZX(Style::ToWay(Place_.Way(S.Way)), Eyes - At)), At, FVector(1.0, S.Wide * Size, S.Long * Size)), Colour);
		}
		else
		{
			Sprite(Embers, FTransform(Facing, At, FVector(S.Wide * Size)), Colour);
		}
	}
	Embers->MarkRenderStateDirty();

	// There is nothing in there to see by: no stars, no Saturn and no sun, until it is behind
	for (const TObjectPtr<UStaticMeshComponent>& One : Far)
	{
		One->SetVisibility(!Gate.bInside);
	}
	Stars->SetVisibility(!Gate.bInside);
	// Two ships that went in and never came out
	const fp::Place Lying[] = {fp::Place(), fp::Facing({1750.f, -72.f, 34.f}, {0.72f, 0.55f, -0.42f}, {0.3f, 0.5f, 0.8f}), fp::Facing({3050.f, 130.f, -84.f}, {-0.93f, 0.30f, 0.20f}, {0.1f, -0.8f, 0.5f})};
	for (int32 I = 0; I < Wrecks.Num(); ++I)
	{
		Wrecks[I]->SetVisibility(Gate.bInside);
		Wrecks[I]->SetWorldTransform(Style::ToTransform(Gate.Lane * Lying[I]));
	}
	for (int32 I = 0; I < Veils.Num(); ++I)
	{
		const fp::Veil& V = Gate.Layers[I];
		const bool bShow = Gate.bOpen && Gate.Open > 0.002f && Style::HasMaterial(TEXT("Veil"));
		Veils[I]->SetVisibility(bShow);
		if (bShow)
		{
			fp::Place P;
			P.At = {V.X * Size, 0.f, 0.f};
			P.Y = {0.f, FMath::Cos(V.Turn), FMath::Sin(V.Turn)};
			P.Z = {0.f, -FMath::Sin(V.Turn), FMath::Cos(V.Turn)};
			FTransform At = Style::ToTransform(Place_ * P);
			At.SetScale3D(FVector(V.Size.X, V.Size.Y, V.Size.Z) * Size);
			Veils[I]->SetWorldTransform(At);
			VeilSkins[I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(V.Colour.X, V.Colour.Y, V.Colour.Z));
			VeilSkins[I]->SetScalarParameterValue(TEXT("Slide"), FMath::Frac(V.Slide));
		}
	}
	Dark->SetVisibility(Gate.bOpen && Gate.Dark > 0.1f && Style::HasMaterial(TEXT("Far")));
	Dark->SetWorldTransform(FTransform(Style::ToTurn(Place_), Style::ToWorld(Place_.Point({-60.f * Size, 0.f, 0.f})), FVector(FMath::Max(0.1f, Gate.Dark * Size))));
	Storm->SetVisibility(bNow);
	Storm->SetWorldLocation(Style::ToWorld(Place_.Point(Gate.LampAt * Size)));
	Storm->SetLightColor(FLinearColor(Gate.LampColour.X, Gate.LampColour.Y, Gate.LampColour.Z));
	Storm->SetIntensity(7000.f * Gate.Lamp * Size * Size);
	const float Day = Gate.bInside ? 0.f : 1.f;
	Sun->SetIntensity(Strengths[0] * Day);
	FromNebula->SetIntensity(Strengths[1] * Day);
	FromGiant->SetIntensity(Strengths[2] * Day);
	SkyGlow->SetIntensity(Strengths[3] * (Gate.bInside ? 0.05f : 1.f));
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

	if (bFlying && !(M.Cross < fp::Gate::Shut) && M.Portal.bOpen())
	{
		Cross(M.Portal.Clock, M.Portal.Held, M.Portal.Now, M.Portal.Size);
	}
	else
	{
		Cross(bFlying ? M.Cross : 1000.f);
	}

	Glows->ClearInstances();
	Fires->ClearInstances();
	Rims->ClearInstances();

	// ---- Ships
	// Whoever is coming out of subspace has nothing on this side of it but what is through
	const bool bEmerging = bFlying && M.Portal.bOpen();
	const FVector Mouth = Style::ToWorld(M.Portal.Now.At);
	const FVector Outwards = Style::ToWay(M.Portal.Now.X);
	const auto Through = [&](const FVector& Where) { return !bEmerging || FVector::DotProduct(Where - Mouth, Outwards) > 0.0; };
	if (Half)
	{
		Half->SetVectorParameterValue(TEXT("CutAt"), FLinearColor(static_cast<float>(Mouth.X), static_cast<float>(Mouth.Y), static_cast<float>(Mouth.Z)));
		Half->SetVectorParameterValue(TEXT("CutWay"), FLinearColor(static_cast<float>(Outwards.X), static_cast<float>(Outwards.Y), static_cast<float>(Outwards.Z)));
	}
	const auto Light = [&](const FString& Model, const FTransform& At, float Plume, float Offset) {
		for (const FEngine& E : Engines)
		{
			if (Model == E.Model)
			{
				for (int32 Side = E.At.Y > 0.01 ? -1 : 1; Side <= 1; Side += 2)
				{
					if (!Through(At.TransformPosition(FVector(E.At.X, E.At.Y * Side, E.At.Z) * Style::Metre)))
					{
						continue;
					}
					const float Flicker = 1.f + 0.08f * FMath::Sin(Seconds * 47.f + Offset * 3.f + Side);
					Fire(At.TransformPosition(FVector(E.At.X, E.At.Y * Side, E.At.Z) * Style::Metre), At.GetUnitAxis(EAxis::X), E.Long * (0.35f + 0.65f * Plume) * Flicker, E.Wide, Plume, E.bBlue);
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
						if (const FVector Lamp = At.TransformPosition(FVector(W.At.X, W.At.Y * Side, W.At.Z) * Style::Metre); Through(Lamp))
						{
							Glow(Lamp, W.Size, W.Colour * (2.4f * On));
						}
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
		const bool bSeen = T.bHere && !Gate.bInside && (T.Does != fp::Thing::Ways::Parked || (M.Things[T.Parent].bHere && Through(At.GetLocation())));
		if (T.Does == fp::Thing::Ways::Emerge && Half)
		{
			UMaterialInterface* Skin = bEmerging ? Half : Hull;
			if (Ships[I]->GetMaterial(0) != Skin)
			{
				Ships[I]->SetMaterial(0, Skin);
			}
		}
		Ships[I]->SetVisibility(bSeen);
		if (bSeen && T.Does == fp::Thing::Ways::Torpedo)
		{
			// A star that should not be there, for anybody who is looking the right way
			const FVector Tail = At.TransformPosition(FVector(-6.5, 0.0, 0.0) * Style::Metre);
			const float Away = static_cast<float>((Tail - Eyes).Size() / Style::Metre);
			Glow(Tail, FMath::Max(9.f, Away * 0.013f) * (1.f + 0.12f * FMath::Sin(Seconds * 31.f + I)), FLinearColor(0.25f, 0.62f, 1.f) * 2.6f);
		}
		if (bSeen && T.Does != fp::Thing::Ways::Parked)
		{
			const FString Model = Style::ToFString(T.Model);
			Light(Model, At, T.Plume, static_cast<float>(I));
			if (bFlying)
			{
				Hurt(T.Balls, T.State, At, Seconds, I + 1);
				Puffs(Model, At, T.Push, T.Twist, Seconds + I * 1.7f, false);
			}
		}
		if (T.Id == "Warthog" && bSeen)
		{
			for (int32 L = 0; L < Lamps.Num(); ++L)
			{
				Lamps[L]->SetWorldLocation(At.TransformPosition(FVector(L % 2 ? 26.0 : -36.0, -8.0 + 42.0 * (L / 2), 11.0) * Style::Metre));
			}
			// Her engines are only ticking over, and the beam cannon is asleep but not switched off
			for (int32 Side = -1; Side <= 1 && Through(At.TransformPosition(FVector(-398.0, 0.0, 0.0) * Style::Metre)); Side += 2)
			{
				Glow(At.TransformPosition(FVector(-398.0, 27.0 * Side, -5.0) * Style::Metre), 84.f, Ember * 0.55f);
				Glow(At.TransformPosition(FVector(-389.0, 66.0 * Side, -3.0) * Style::Metre), 54.f, Ember * 0.45f);
			}
			Glow(At.TransformPosition(FVector(325.0, 0.0, -40.7) * Style::Metre), 34.f, Beam * (0.30f + 0.12f * FMath::Sin(Seconds * 1.1f)));
		}
	}

	for (int32 I = 0; I < Badges.Num(); ++I)
	{
		if (const int32 On = BadgesOn[I]; On >= 0)
		{
			Badges[I]->SetWorldTransform(Ships[On]->GetComponentTransform());
			Badges[I]->SetVisibility(Ships[On]->IsVisible());
		}
	}
	for (int32 I = 0; I < Turning.Num(); ++I)
	{
		const FTurns& How = Turns[TurningHow[I]];
		const int32 On = TurningOn[I];
		const FTransform Ship = On >= 0 ? Ships[On]->GetComponentTransform() : FTransform(FQuat::Identity, DisplayAt(), FVector(1.0));
		const FQuat Base(FRotationMatrix::MakeFromZX(How.Up, FMath::Abs(How.Up.X) > 0.5 ? FVector(0.0, 1.0, 0.0) : FVector(1.0, 0.0, 0.0)));
		const FQuat Spin(FVector(0.0, 0.0, 1.0), FMath::DegreesToRadians(FMath::Fmod(How.Rate * Seconds, 360.f)));
		Turning[I]->SetWorldTransform(FTransform(Base * Spin, How.At * Style::Metre) * Ship);
		Turning[I]->SetVisibility(On < 0 || Ships[On]->IsVisible());
	}

	if (Shown)
	{
		Light(ShownModel, FTransform(FQuat::Identity, DisplayAt(), FVector(1.0)), 0.4f, 0.f);
	}

	// ---- The player
	// Until it is through, it is still on its way up the throat
	const bool bArrived = M.Cross >= fp::Gate::Out - 0.6f && !M.Watching() && M.Dead < 0.f;
	fp::Place Seen = M.Me.Now;
	Seen.At = Seen.Point({M.Cross > fp::Gate::Mouth ? fp::Gate::Behind(M.Cross) : 0.f, 0.f, 0.f});
	const FTransform Me = Style::ToTransform(Seen);
	Mine->SetWorldTransform(Me);
	Mine->SetVisibility(!bInside && bArrived);
	Seat->SetWorldTransform(FTransform(Me.GetRotation(), Me.TransformPosition(Style::ToWorld(APilotCamera::Eyes))));
	Seat->SetVisibility(bInside);
	MoveLegs(M);
	if (!bInside && bArrived)
	{
		const float Work = !M.Works(fp::Device::Engines) ? 0.f : M.bAboard ? (M.Me.Speed() > 24.f ? 0.9f : M.Thrown > 1.4f ? 0.22f : 0.05f) : M.Dock > 0.f ? 0.25f * (1.f - M.Dock) : M.Me.bBurning ? 1.5f : 0.25f + 0.6f * M.Me.Throttle;
		Light(Flown, Me, Work, 0.f);
	}
	if (bFlying && bArrived && M.Dock <= 0.f && (!M.bAboard || M.Thrown > 0.f))
	{
		Puffs(Flown, Me, M.Me.Push, M.Me.Twist, Seconds, bInside);
	}
	if (bFlying && bArrived && !bInside)
	{
		Hurt(M.MyBalls, M.MyState, Me, Seconds, 0);
	}
	Shots(M, Seconds);

	// ---- The two small pictures on the display, one each frame in turn
	++Frame;
	if (bFlying && M.HasStick())
	{
		const float Mine_ = M.bStruck || !M.bFought ? 0.f : static_cast<float>(M.MyHits) / FMath::Max(1, M.MyNeed) + 1.f - M.MyState.Frame;
		if (Frame % 2 == 0)
		{
			// From behind and above, leaning the way it is being turned
			const FQuat Lean(FRotator(-5.0 * M.Me.Spin.Y / FMath::Max(0.1f, M.Mine.PitchRate) * -1.0, 8.0 * M.Me.Spin.X / FMath::Max(0.1f, M.Mine.TurnRate), 14.0 * M.Me.Spin.Z / FMath::Max(0.1f, M.Mine.RollRate)));
			Scope(0, Flown, FQuat(FRotator(-34.0, 0.0, 0.0)) * FQuat(FRotator(0.0, 32.0, 0.0)) * Lean, FMath::Lerp(FLinearColor(0.16f, 0.80f, 0.42f), FLinearColor(1.f, 0.14f, 0.05f), FMath::Clamp(Mine_ * 1.2f, 0.f, 1.f)));
		}
		else if (const int32 On = M.Guns.Target; On >= 0 && M.Shooting())
		{
			// The way it really is, as it would look from the seat with the nose on it
			const fp::Thing& T = M.Things[On];
			const fp::Place Line = fp::Facing(M.Me.Now.At, T.Now.At - M.Me.Now.At, M.Me.Now.Z);
			Scope(1, Style::ToFString(T.Model), Style::ToTurn(Line).Inverse() * Style::ToTurn(T.Now), T.Struck < 0.12f ? FLinearColor(1.f, 0.9f, 0.8f) : FMath::Lerp(FLinearColor(1.0f, 0.36f, 0.08f), FLinearColor(1.f, 0.05f, 0.03f), static_cast<float>(T.Hits) / FMath::Max(1, T.Need)));
		}
		else
		{
			bScope[1] = false;
		}
	}
	else
	{
		bScope[0] = bScope[1] = false;
	}

	Dust(M, Eye, bFlying && M.Cross >= fp::Gate::Out && M.Dock <= 0.24f && (!M.bAboard || M.Me.Speed() > 24.f));
	Glows->MarkRenderStateDirty();
	Fires->MarkRenderStateDirty();
	Rims->MarkRenderStateDirty();
}
