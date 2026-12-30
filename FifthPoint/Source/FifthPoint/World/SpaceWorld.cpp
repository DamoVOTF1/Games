#include "World/SpaceWorld.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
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
		{TEXT("Fledgling"), FVector(-7.0, 0.0, -0.10), 1.5f, 7.f},
		{TEXT("Shrike"), FVector(-6.3, 0.0, 1.42), 1.4f, 10.f},
		{TEXT("Shrike"), FVector(-6.3, 0.0, -1.42), 1.4f, 10.f},
		{TEXT("Bittern"), FVector(-10.1, 1.05, 0.0), 1.6f, 10.f},
		{TEXT("Albatross"), FVector(-18.0, 1.45, 1.35), 2.3f, 15.f},
		{TEXT("Albatross"), FVector(-18.0, 1.45, -1.35), 2.3f, 15.f},
		{TEXT("Tender"), FVector(-10.2, 3.9, -0.9), 1.5f, 6.f},
		{TEXT("Drover"), FVector(-117.0, 8.0, 0.0), 10.f, 60.f},
		{TEXT("Stoat"), FVector(-228.0, 29.0, -2.0), 26.f, 110.f},
		{TEXT("Stoat"), FVector(-224.0, 0.0, -2.0), 23.f, 100.f},
		{TEXT("Wharthog"), FVector(-396.0, 27.0, -5.0), 40.f, 170.f},
		{TEXT("Wharthog"), FVector(-387.0, 66.0, -3.0), 25.f, 120.f},
		{TEXT("Bison"), FVector(-942.0, 78.0, 30.0), 70.f, 320.f},
		{TEXT("Bison"), FVector(-930.0, 78.0, -52.0), 59.f, 280.f},
		{TEXT("Bison"), FVector(-946.0, 178.0, -4.0), 80.f, 340.f},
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
		{TEXT("Wharthog"), FVector(-24.4, 0.0, 152.0), 26.f, FLinearColor(1.f, 0.10f, 0.05f), 2.4f, 0.0f},
		{TEXT("Wharthog"), FVector(396.5, 0.0, 26.8), 22.f, FLinearColor(0.8f, 0.9f, 1.f), 2.4f, 0.5f},
		{TEXT("Wharthog"), FVector(-300.0, 97.0, 11.0), 20.f, FLinearColor(0.10f, 1.f, 0.35f), 2.4f, 0.25f},
		{TEXT("Wharthog"), FVector(-300.0, -97.0, 11.0), 20.f, FLinearColor(1.f, 0.10f, 0.05f), 2.4f, 0.25f},
		{TEXT("Station"), FVector(0.0, 0.0, 136.8), 18.f, FLinearColor(1.f, 0.10f, 0.05f), 3.0f, 0.0f},
		{TEXT("Station"), FVector(0.0, 0.0, -94.0), 14.f, FLinearColor(1.f, 0.10f, 0.05f), 3.0f, 0.5f},
		{TEXT("Buoy"), FVector(0.0, 0.0, 4.5), 15.f, FLinearColor(1.f, 0.60f, 0.15f), 1.5f, 0.0f},
		{TEXT("Drover"), FVector(-96.0, 0.0, 11.4), 12.f, FLinearColor(1.f, 0.60f, 0.15f), 1.8f, 0.0f},
		{TEXT("Tender"), FVector(-6.4, 0.0, 2.9), 5.f, FLinearColor(1.f, 0.60f, 0.15f), 1.3f, 0.0f},
		{TEXT("Shrike"), FVector(-4.2, 0.95, 1.42), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Fledgling"), FVector(-3.2, 2.35, 0.3), 2.4f, FLinearColor(0.9f, 0.95f, 1.f), 1.6f, 0.0f, true},
		{TEXT("Bittern"), FVector(-7.3, 2.15, 0.0), 3.0f, FLinearColor(0.9f, 0.95f, 1.f), 1.7f, 0.0f, true},
		{TEXT("Albatross"), FVector(-9.2, 5.5, 0.0), 4.5f, FLinearColor(0.9f, 0.95f, 1.f), 1.9f, 0.0f, true},
		{TEXT("Stoat"), FVector(77.7, 0.0, 88.5), 16.f, FLinearColor(1.f, 0.10f, 0.05f), 2.2f, 0.0f},
		{TEXT("Stoat"), FVector(-150.0, 55.0, 12.0), 12.f, FLinearColor(0.9f, 0.95f, 1.f), 2.2f, 0.5f, true},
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
	Sun->SetIntensity(Light("SunStrength"));
	Sun->SetLightColor(Colour("SunColour"));
	FromNebula->SetWorldRotation((-Style::Three(Tune, "World", "Light", "NebulaWay")).Rotation());
	FromNebula->SetIntensity(Light("NebulaStrength"));
	FromNebula->SetLightColor(Colour("NebulaColour"));
	FromGiant->SetWorldRotation((-ToGiant).Rotation());
	FromGiant->SetIntensity(Light("GiantStrength"));
	FromGiant->SetLightColor(Colour("GiantColour"));
	SkyGlow->SetIntensity(Light("SkyStrength"));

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

	// ---- The stars that are near enough to be points of light
	Stars = AddSprites(TEXT("Glow"), -5);
	fp::Random Dice(77);
	const int32 Count = FMath::RoundToInt32(Sky("Stars"));
	const float Strength = Sky("StarStrength");
	const FVector Across = FVector(0.30, -0.42, 0.86).GetSafeNormal(); // the band of the nebula lies square to this
	TArray<FTransform> Where;
	TArray<FLinearColor> Shine;
	while (Where.Num() < Count)
	{
		const FVector Way = Style::ToWay(Dice.Way());
		const double Off = FVector::DotProduct(Way, Across);
		if (Dice.Share() > 0.35 + 0.65 * FMath::Exp(-FMath::Square(Off / 0.3)))
		{
			continue;
		}
		// Many faint ones and a few bright ones
		const float Bright = FMath::Min(1.f, 0.05f / FMath::Pow(Dice.Share() + 0.004f, 0.62f));
		const float Warm = Dice.Share();
		const FLinearColor Tint = Warm < 0.5f ? FMath::Lerp(FLinearColor(0.62f, 0.78f, 1.f), FLinearColor(1.f, 0.98f, 0.94f), Warm * 2.f) : FMath::Lerp(FLinearColor(1.f, 0.98f, 0.94f), FLinearColor(1.f, 0.68f, 0.40f), FMath::Square(Warm * 2.f - 1.f));
		const float Degrees = 0.17f + 0.42f * Bright;
		Where.Add(FTransform(FQuat(FRotationMatrix::MakeFromX(-Way)), Way * (StarsFar * Style::Metre), FVector(StarsFar * FMath::Tan(FMath::DegreesToRadians(Degrees)))));
		Shine.Add(Tint * ((0.5f + 5.f * Bright) * Strength));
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
	Motes.Reset();
	for (int32 I = 0; I < FMath::RoundToInt32(Tune.Number("World", "Camera", "Dust")); ++I)
	{
		Motes.Add(FVector(Dice.Share(), Dice.Share(), Dice.Share()));
	}
	Looked = 0;
	Mirror = 0.3f;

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
	Mine = AddPart(Style::Model(TEXT("Fledgling")), Hull, true);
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
		Ships[I]->SetVisibility(T.bHere);
		if (T.bHere && T.Does != fp::Thing::Ways::Parked)
		{
			Light(Style::ToFString(T.Model), At, T.Plume, static_cast<float>(I));
		}
		if (T.Id == "Wharthog")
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
	const FTransform Me = Style::ToTransform(M.Me.Now);
	const bool bArrived = M.Clock >= fp::Mission::Crossing - 1.6f;
	Mine->SetWorldTransform(Me);
	Mine->SetVisibility(!bInside && bArrived);
	Seat->SetWorldTransform(FTransform(Me.GetRotation(), Me.TransformPosition(Style::ToWorld(APilotCamera::Eyes))));
	Seat->SetVisibility(bInside);
	if (!bInside && bArrived)
	{
		const float Work = M.Dock > 0.f ? 0.25f * (1.f - M.Dock) : M.Me.bBurning ? 1.5f : 0.25f + 0.6f * M.Me.Throttle;
		Light(TEXT("Fledgling"), Me, Work, 0.f);
	}

	// ---- The crossing: space closes to a ring, and lets go
	const float T = M.Clock - (fp::Mission::Crossing - 1.6f);
	if (bFlying && T > -2.6f && T < 2.6f)
	{
		const float Grow = T < 0.f ? FMath::Pow(1.f + T / 2.6f, 2.2f) : 1.f + 5.f * (1.f - FMath::Exp(-T * 2.2f));
		const float Seen = T < 0.f ? FMath::Square(1.f + T / 2.6f) : FMath::Square(1.f - T / 2.6f);
		const FLinearColor Cold(0.45f, 0.85f, 1.f);
		for (int32 I = 0; I < 4; ++I)
		{
			const FQuat Tilt = Facing * FQuat(FVector::ForwardVector, Seconds * (0.7f - 0.45f * I) + I) * FQuat(FVector::UpVector, 0.14 * I);
			Sprite(Rims, FTransform(Tilt, FVector::ZeroVector, FVector(30.0 * Grow * (1.0 - 0.13 * I))), Cold * (3.2f * Seen / (1.f + I * 0.5f)));
		}
		const float Flash = T < 0.f ? 0.25f * Seen : FMath::Exp(-T * 5.f);
		Glow(FVector::ZeroVector, 14.f + 110.f * Flash, FLinearColor(0.8f, 0.95f, 1.f) * (9.f * Flash));
	}
	Dust(M, Eye, bFlying && bArrived && M.Dock <= 0.24f);
	Glows->MarkRenderStateDirty();
	Fires->MarkRenderStateDirty();
	Rims->MarkRenderStateDirty();
}
