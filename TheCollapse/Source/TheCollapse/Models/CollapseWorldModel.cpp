#include "Models/CollapseWorldModel.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "MapDesign/Hex.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseCharacterModel.h"
#include "Models/CollapseMesh.h"
#include "Models/CollapseStyle.h"

namespace
{
	const char* Shared = "World.Shared";

	/** The arch is this much bigger than it was sculpted, so that there is room to walk through it. Its sides are in FloorMap.cpp. */
	constexpr float DoorScale = 1.25f;

	/** How tall the walls of a house are while its roof is on, how far it is from the middle of the roof to its edge as sculpted, and
		where the chimney is on it. The last two are in walls.py. */
	constexpr float HouseHigh = 1.6f;
	constexpr float RoofSculpted = 500.f;
	const FVector2f ChimneyAt(190.f, 150.f);

	/** The same number from 0 to 1 for a cell every time, so blocks do not change shape when redrawn. */
	float CellNoise(int32 Cell, int32 Salt)
	{
		uint32 H = static_cast<uint32>(Cell) * 374761393u + static_cast<uint32>(Salt) * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.f;
	}

	/** One of Count, the same for a cell every time. */
	int32 CellPick(int32 Cell, int32 Salt, int32 Count)
	{
		return FMath::Min(Count - 1, static_cast<int32>(CellNoise(Cell, Salt) * static_cast<float>(Count)));
	}

	FVector Scatter(float Wide, float Up)
	{
		return FVector(FMath::FRandRange(-Wide, Wide), FMath::FRandRange(-Wide, Wide), FMath::FRandRange(Up * 0.3f, Up));
	}
}

ACollapseWorldModel::ACollapseWorldModel()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-52.f, 100.f, 0.f));
	Sun->ForwardShadingPriority = 1;

	// A second light without shadows, so the sides facing away are not black.
	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-40.f, 20.f, 0.f));
	Fill->SetCastShadows(false);

	Torch = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(RootComponent);
	Torch->SetMobility(EComponentMobility::Movable);
	// Fades evenly to the edge of its reach. A true-to-life light would blind you close up and show nothing further off.
	Torch->SetIntensityUnits(ELightUnits::Unitless);
	Torch->SetUseInverseSquaredFalloff(false);
	Torch->SetCastShadows(true);

	Limelight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Limelight"));
	Limelight->SetupAttachment(RootComponent);
	Limelight->SetMobility(EComponentMobility::Movable);
	Limelight->SetIntensityUnits(ELightUnits::Unitless);
	Limelight->SetUseInverseSquaredFalloff(false);
	Limelight->SetCastShadows(false);
	Limelight->LightingChannels.bChannel0 = false;
	Limelight->LightingChannels.bChannel1 = true;

	Mist = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Mist"));
	Mist->SetupAttachment(RootComponent);
}

// ---- What everything is made of --------------------------------------------------------

void ACollapseWorldModel::AddLook(int32 Look, bool bShadow)
{
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow);
	if (Look >= FirstHaze)
	{
		Mesh->SetNumCustomDataFloats(3);
	}
	Mesh->RegisterComponent();
	Looks[Look] = Mesh;
}

void ACollapseWorldModel::Shape(int32 Look, const FString& Model)
{
	Looks[Look]->SetStaticMesh(CollapseMesh::Load(Model));
}

void ACollapseWorldModel::PaintLook(const collapse::Tuning& Tune, int32 Look, const FLinearColor& Colour, float Glow)
{
	Looks[Look]->SetMaterial(0, CollapseStyle::Paint(this, Tune, Colour, Glow));
}

void ACollapseWorldModel::SculptLook(const collapse::Tuning& Tune, int32 Look, float Glow, const FLinearColor& Tint)
{
	Looks[Look]->SetMaterial(0, CollapseStyle::Sculpted(this, Tune, Glow, Tint));
}

void ACollapseWorldModel::HazeLook(const collapse::Tuning& Tune, int32 Look, const TCHAR* Picture, float Spin)
{
	UMaterialInstanceDynamic* Material = CollapseStyle::Special(this, Tune, "Haze");
	// Without the material these would be solid squares, so leave them out.
	Looks[Look]->SetVisibility(Material != nullptr);
	if (Material)
	{
		Material->SetTextureParameterValue(TEXT("Surface"), CollapseStyle::Picture(Picture));
		Material->SetScalarParameterValue(TEXT("Spin"), Spin);
		Looks[Look]->SetMaterial(0, Material);
	}
}

void ACollapseWorldModel::TextureLook(const collapse::Tuning& Tune, int32 Look, const char* Where, const char* Shade, const char* TextureKey)
{
	const FLinearColor Tint = CollapseStyle::Colour(Tune, "Models", Where, Shade);
	UMaterialInstanceDynamic* Material = CollapseStyle::Special(this, Tune, "Tile");
	if (!Material)
	{
		// Playing from the editor before PackageWindows.bat has made the material: plain dark colours.
		PaintLook(Tune, Look, Tint * 0.05f);
		return;
	}
	Material->SetVectorParameterValue(TEXT("Color"), Tint);
	Material->SetScalarParameterValue(TEXT("TextureSize"), Tune.Number("Models", "Material", "TextureSize") * CollapseStyle::Block);
	Material->SetScalarParameterValue(TEXT("Brightness"), Tune.Number("Models", Where, "Brightness"));
	Material->SetScalarParameterValue(TEXT("Bumpiness"), Tune.Number("Models", Where, "Bumpiness"));
	Material->SetScalarParameterValue(TEXT("Roughness"), Tune.Number("Models", Where, "Roughness"));
	Material->SetScalarParameterValue(TEXT("Glow"), Tune.Number("Models", Where, "CrackGlow"));
	const FString Name = CollapseStyle::Text(Tune, "Models", Where, TextureKey);
	if (UTexture2D* Surface = CollapseStyle::Picture(Name))
	{
		Material->SetTextureParameterValue(TEXT("Surface"), Surface);
	}
	if (UTexture2D* Bumps = CollapseStyle::Picture(Name + TEXT("_N")))
	{
		Material->SetTextureParameterValue(TEXT("Bumps"), Bumps);
	}
	Looks[Look]->SetMaterial(0, Material);
}

void ACollapseWorldModel::MakeLooks(const collapse::Tuning& Tune)
{
	Looks.SetNum(LookCount);
	for (int32 Look = 0; Look < LookCount; ++Look)
	{
		const bool bFlat = (Look >= Floor && Look < Prop) || Look == Unseen || Look == Lava || Look == ExitArch || Look == SoilFloor || Look == SoilFloor + 1;
		const bool bShines = Look >= GlowProp && Look < GlowProp + Pairs;
		AddLook(Look, !bFlat && !bShines && (Look < Highlight || Look == Boulder));
	}
	Shape(Lava, TEXT("Plain"));
	Shape(Stakes, TEXT("Stakes"));
	Shape(ExitArch, TEXT("Exit"));
	Shape(Arrow, TEXT("Shot_Arrow"));
	Shape(Returning, TEXT("Weapon_BoomerangOfUnresolvedIssues"));
	Shape(Ticket, TEXT("Shot_Ticket"));
	Shape(Snowball, TEXT("Shot_Snowball"));
	Shape(ThrownBird, TEXT("Penguin_Body"));
	Shape(MoleHill, TEXT("Mole_Hill"));
	Shape(Orb, TEXT("Shot_Orb"));
	Shape(Fire, TEXT("Shot_Cinder"));
	for (int32 I = 0; I < Pairs; ++I)
	{
		Shape(Timber + I, FString::Printf(TEXT("Prop_Timber_%d"), I));
	}
	for (const int32 Look : {Chip, GoldChip, GemChip})
	{
		Shape(Look, TEXT("Chunk"));
	}
	Looks[Highlight]->SetStaticMesh(CollapseStyle::Shape(TEXT("Cube")));
	for (int32 Look = FirstHaze; Look < LookCount; ++Look)
	{
		Shape(Look, TEXT("Sheet"));
	}
	for (int32 I = 0; I < 32; ++I)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		LampLights.Add(Light);
	}
}

void ACollapseWorldModel::DressLooks(const collapse::Tuning& Tune, const collapse::Simulation& Sim)
{
	const std::string Section = std::string("World.") + collapse::BiomeName(Theme);
	const char* Where = Section.c_str();
	const FString Name(UTF8_TO_TCHAR(collapse::BiomeName(Theme)));
	const auto Pick = [&Tune](const char* From, const char* Key) { return CollapseStyle::Colour(Tune, "Models", From, Key); };
	const float ModelGlow = Tune.Number("Models", Shared, "ModelGlow");
	const float ShotGlow = Tune.Number("Models", Shared, "ShotGlow");

	const char* const Shades[Blocks] = {"Rock", "RockAlt", "RockThird", "RockAlt"};
	for (int32 I = 0; I < Blocks; ++I)
	{
		Shape(Block + I, FString::Printf(TEXT("Block_%s_%d"), *Name, I));
		Shape(Gold + I, FString::Printf(TEXT("Gold_%s_%d"), *Name, I));
		Shape(Gem + I, FString::Printf(TEXT("Gem_%s_%d"), *Name, I));
		TextureLook(Tune, Block + I, Where, Shades[I], "RockTexture");
		SculptLook(Tune, Gold + I, ModelGlow);
		SculptLook(Tune, Gem + I, Tune.Number("Models", Shared, "GemGlow"));
	}
	const char* const FloorShades[Pavings] = {"Floor", "FloorAlt", "Floor"};
	for (int32 I = 0; I < Pavings; ++I)
	{
		Shape(Floor + I, FString::Printf(TEXT("Floor_%s_%d"), *Name, I));
		TextureLook(Tune, Floor + I, Where, FloorShades[I], "FloorTexture");
	}
	for (int32 I = 0; I < PropKinds; ++I)
	{
		Shape(Prop + I, FString::Printf(TEXT("Prop_%s_%d"), *Name, I));
		SculptLook(Tune, Prop + I, ModelGlow);
	}
	for (int32 I = 0; I < Pairs; ++I)
	{
		Shape(GlowProp + I, FString::Printf(TEXT("Glow_%s_%d"), *Name, I));
		SculptLook(Tune, GlowProp + I, ModelGlow);
		SculptLook(Tune, Timber + I, ModelGlow);
	}
	for (int32 I = 0; I < Obsidians; ++I)
	{
		Shape(Bedrock + I, FString::Printf(TEXT("Block_Obsidian_%d"), I));
		TextureLook(Tune, Bedrock + I, "Obsidian", "Colour", "Texture");
	}
	for (int32 Kind = 0; Kind < 2; ++Kind)
	{
		// The same on every floor of the dungeon, so that nobody has to learn them again.
		const char* const Own = Kind == 0 ? "Dirt" : "Sand";
		for (int32 I = 0; I < Lumps; ++I)
		{
			Shape((Kind == 0 ? Dirt : Sand) + I, FString::Printf(TEXT("Block_%s_%d"), UTF8_TO_TCHAR(Own), I));
			TextureLook(Tune, (Kind == 0 ? Dirt : Sand) + I, Own, "Colour", "Texture");
		}
		Shape(SoilFloor + Kind, FString::Printf(TEXT("Floor_%s"), UTF8_TO_TCHAR(Own)));
		TextureLook(Tune, SoilFloor + Kind, Own, "FloorColour", "Texture");
	}
	const char* const Walls[] = {"Brick", "Rune", "Iron"}; // in the order of WayIn
	for (int32 I = 0; I < Bricks * 3; ++I)
	{
		Shape(Brick + I, FString::Printf(TEXT("Block_%s_%d"), UTF8_TO_TCHAR(Walls[I / Bricks]), I % Bricks));
		SculptLook(Tune, Brick + I, I / Bricks == 1 ? Tune.Number("Models", Shared, "GemGlow") : ModelGlow);
	}
	const TCHAR* const Fronts[] = {TEXT("Block_BrickFront"), TEXT("Block_RuneFront"), TEXT("Block_Door")};
	for (int32 I = 0; I < 3; ++I)
	{
		Shape(FrontDoor + I, Fronts[I]);
		SculptLook(Tune, FrontDoor + I, ModelGlow);
		Shape(Doorway + I, FString::Printf(TEXT("Doorway_%s"), UTF8_TO_TCHAR(Walls[I])));
		SculptLook(Tune, Doorway + I, ModelGlow);
		Shape(Porch + I, FString::Printf(TEXT("Porch_%s"), UTF8_TO_TCHAR(Walls[I])));
		SculptLook(Tune, Porch + I, ModelGlow);
	}
	TextureLook(Tune, Chip, Where, "Rock", "RockTexture");
	Shape(Boulder, FString::Printf(TEXT("Block_%s_0"), *Name));
	TextureLook(Tune, Boulder, Where, "Rock", "RockTexture");
	// Solid rock as far as anyone knows, only darker, whatever is really there.
	Shape(Unseen, FString::Printf(TEXT("Block_%s_1"), *Name));
	TextureLook(Tune, Unseen, Where, "Unseen", "RockTexture");
	SculptLook(Tune, Stakes, ModelGlow);
	SculptLook(Tune, ExitArch, ModelGlow);
	if (UMaterialInstanceDynamic* Flow = CollapseStyle::Special(this, Tune, "Flow"))
	{
		Flow->SetTextureParameterValue(TEXT("Surface"), CollapseStyle::Picture(TEXT("LavaPool")));
		Flow->SetScalarParameterValue(TEXT("Glow"), Tune.Number("Models", Shared, "LavaGlow"));
		Looks[Lava]->SetMaterial(0, Flow);
	}
	else
	{
		PaintLook(Tune, Lava, Pick(Shared, "Lava"), 2.f);
	}

	SculptLook(Tune, Arrow, ShotGlow);
	for (const int32 Look : {Returning, Ticket, Snowball, ThrownBird, MoleHill})
	{
		SculptLook(Tune, Look, Tune.Number("Models", Shared, "ModelGlow"));
	}
	SpinsAt = 360.f * Tune.Number("Models", "Returning", "Turns");
	SculptLook(Tune, Orb, ShotGlow, Pick(Shared, "Magic"));
	SculptLook(Tune, Fire, ShotGlow);
	Shape(EnemyShot, Theme == collapse::Biome::Stone ? TEXT("Shot_Pebble") : Theme == collapse::Biome::Ice ? TEXT("Shot_Icicle") : TEXT("Shot_Cinder"));
	SculptLook(Tune, EnemyShot, ShotGlow);
	PaintLook(Tune, Highlight, Pick(Shared, "Highlight"), 0.15f);
	PaintLook(Tune, GoldChip, Pick(Shared, "Gold"), 0.3f);
	PaintLook(Tune, GemChip, Pick(Shared, "Gem"), 1.f);
	HazeLook(Tune, Soft, TEXT("Soft"), 0.f);
	HazeLook(Tune, Smoke, TEXT("Smoke"), 0.2f);
	HazeLook(Tune, Portal, TEXT("Portal"), 0.7f);
	HazeLook(Tune, Ring, TEXT("Ring"), 0.4f);
	HazeLook(Tune, Cobweb, TEXT("Cobweb"), 0.f);

	SkillColours.Reset();
	for (const collapse::SkillDef& Skill : Sim.Rules.Skills.All)
	{
		SkillColours.Add(CollapseStyle::Colour(Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour"));
	}
	SpellColours.Reset();
	for (const collapse::SpellDef& Spell : Sim.Rules.Spells)
	{
		SpellColours.Add(CollapseStyle::Colour(Tune, "Models", ("Spell." + Spell.Id).c_str(), "Colour"));
	}
	LavaColour = Pick(Shared, "Lava");
	GemColour = Pick(Shared, "Gem");
	ExitColour = Pick(Shared, "Exit");
	MagicColour = Pick(Shared, "Magic");
	GlowColour = Pick(Where, "GlowLight");
	EnemyColour = Pick(Where, "EnemyShot");
	DustColour = Pick(Where, "Dust");
	MoteColour = Pick(Where, "Mote");
	MoteRise = Tune.Number("Models", Section, "MoteRise") * CollapseStyle::Block;
	MoteCount = Tune.Whole("Models", Section, "MoteCount");
	ClutterShare = Tune.Number("Models", Shared, "Clutter");
	LampPower = Tune.Number("Models", Shared, "LampStrength");
	TorchReach = Tune.Number("Models", Shared, "TorchReach") * CollapseStyle::Block;

	Sun->SetLightColor(Pick(Where, "Sun"));
	Sun->SetIntensity(Tune.Number("Models", Section, "SunStrength"));
	Fill->SetLightColor(Pick(Where, "Sun"));
	Fill->SetIntensity(Tune.Number("Models", Section, "FillStrength"));
	// Dust in the air that the torch lights up. It has no light of its own.
	Restyle(Tune);
	Mist->SetFogHeightFalloff(0.02f);
	Mist->SetFogInscatteringColor(FLinearColor::Black);
	Mist->SetVolumetricFog(true);
	Mist->SetVolumetricFogDistance(5000.f);
	Torch->SetLightFalloffExponent(Tune.Number("Models", Shared, "TorchFalloff"));
	Torch->SetVolumetricScatteringIntensity(Tune.Number("Models", Shared, "TorchHaze"));
	FacingCamera = FRotationMatrix::MakeFromZ(-FRotator(-Tune.Number("Camera", "View", "Tilt"), Tune.Number("Camera", "View", "Turn"), 0.f).Vector()).ToQuat();
}

void ACollapseWorldModel::Restyle(const collapse::Tuning& Tune)
{
	const float Density = Tune.Number("Models", Shared, "Mist");
	Mist->SetVisibility(Density > 0.f);
	Mist->SetFogDensity(Density);
	LampCount = Tune.Whole("Models", Shared, "Lamps");
}

void ACollapseWorldModel::Clear()
{
	TorchSpot.Reset();
	for (UInstancedStaticMeshComponent* Mesh : Looks)
	{
		if (Mesh)
		{
			Mesh->ClearInstances();
		}
	}
	for (const auto& Entry : Bodies)
	{
		if (Entry.Value)
		{
			Entry.Value->Destroy();
		}
	}
	Bodies.Empty();
	if (Portrait)
	{
		Portrait->Destroy();
		Portrait = nullptr;
	}
	bStudio = false;
	Roof.Reset();
	RoofClock = -1.f;
	for (ACollapseCharacterModel* Corpse : Corpses)
	{
		if (IsValid(Corpse))
		{
			Corpse->Destroy();
		}
	}
	Corpses.Empty();
	for (const auto& Entry : LootBodies)
	{
		if (Entry.Value)
		{
			Entry.Value->DestroyComponent();
		}
	}
	LootBodies.Empty();
	for (UStaticMeshComponent* Piece : Furnishings)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Furnishings.Empty();
	for (UStaticMeshComponent* Piece : Roofs)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Roofs.Empty();
	RoofGone.Empty();
	Pieces.Empty();
	bTorchPlaced = false;
	CellLamps.Empty();
	Rubble.Empty();
	Puffs.Empty();
	Flashes.Empty();
	Torch->SetVisibility(false);
	Limelight->SetVisibility(false);
	for (UPointLightComponent* Light : LampLights)
	{
		Light->SetVisibility(false);
	}
}

void ACollapseWorldModel::ShowFloor(const collapse::Tuning& Tune, const collapse::Simulation& Sim)
{
	if (Looks.Num() == 0)
	{
		MakeLooks(Tune);
	}
	Clear();
	Theme = Sim.Plan.Theme;
	DressLooks(Tune, Sim);
	Torch->SetVisibility(true);
	Limelight->SetVisibility(true);
	StartCell = Sim.Map.IndexAt(Sim.Map.Start);
	const int32 Cells = static_cast<int32>(Sim.Map.Cells.size());
	Pieces.SetNum(Cells);
	Lying.Reset();
	for (int32 Room = 0; Room < static_cast<int32>(Sim.Map.Arenas.size()); ++Room)
	{
		FurnishRoom(Tune, Sim, Room, false);
	}
	for (int32 Room = 0; Room < static_cast<int32>(Sim.Map.Chambers.size()); ++Room)
	{
		FurnishRoom(Tune, Sim, Room, true);
	}
	for (int32 Cell = 0; Cell < Cells; ++Cell)
	{
		DrawCell(Sim.Map, Cell);
	}
}

// ---- The map ------------------------------------------------------------------------------

void ACollapseWorldModel::AddPiece(int32 Cell, int32 Look, const FTransform& Where)
{
	Pieces[Cell].Add(FPiece{Look, Looks[Look]->AddInstance(Where)});
}

void ACollapseWorldModel::RemoveCell(int32 Cell)
{
	// Removing an instance renumbers the others, so shrink it out of sight instead.
	for (const FPiece& Piece : Pieces[Cell])
	{
		Looks[Piece.Look]->UpdateInstanceTransform(Piece.Instance,
			FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -500.f), FVector(0.001f)), false, true, true);
	}
	Pieces[Cell].Reset();
	CellLamps.Remove(Cell);
}

void ACollapseWorldModel::DrawCell(const collapse::FloorMap& Map, int32 Cell)
{
	using collapse::Tile;
	const collapse::Cell& C = Map.Cells[Cell];
	const FVector At = CollapseStyle::ToWorld(Map.CenterOf(Cell));
	// Turned one of six ways, which is all a hexagon allows.
	const FQuat Turn = FRotator(0.f, 60.f * static_cast<float>(CellPick(Cell, 3, 6)), 0.f).Quaternion();
	if (!C.Seen)
	{
		AddPiece(Cell, Unseen, FTransform(Turn, At, FVector(1.f, 1.f, 1.05f)));
		return;
	}
	const auto Boulder = [&](int32 Ore)
	{
		// One of four blocks, and not all the same height. Its ore was sculpted to fit it.
		const int32 Which = CellPick(Cell, 2, Blocks);
		const FTransform Where(Turn, At, FVector(1.f, 1.f, 0.96f + 0.22f * CellNoise(Cell, 1)));
		AddPiece(Cell, Block + Which, Where);
		if (Ore >= 0)
		{
			AddPiece(Cell, Ore + Which, Where);
		}
	};
	if (C.Chamber >= 0 && Cell == Map.Chambers[C.Chamber].Door)
	{
		// Somebody has left a light on. Two of them, and a path up to the door.
		const collapse::Chamber& Room = Map.Chambers[C.Chamber];
		const int32 Way = static_cast<int32>(Room.Way);
		const FVector Out(Room.Front.X, Room.Front.Y, 0.f);
		const FRotator Faces(0.f, FMath::RadiansToDegrees(FMath::Atan2(Room.Front.Y, Room.Front.X)), 0.f);
		AddPiece(Cell, Porch + Way, FTransform(Faces, At));
		CellLamps.Add(Cell, FLamp{At + Out * 100.f + FVector(0.f, 0.f, 105.f), Room.Way == collapse::WayIn::Magic ? FLinearColor(0.45f, 0.6f, 1.f) : FLinearColor(1.f, 0.62f, 0.25f), 2.6f, 640.f});
		if (C.Kind != Tile::Brick)
		{
			AddPiece(Cell, Doorway + Way, FTransform(Faces, At, FVector(1.f, 1.f, HouseHigh)));
		}
	}
	const auto Paving = [&]() { AddPiece(Cell, Floor + CellPick(Cell, 4, Pavings), FTransform(Turn, At)); };
	switch (C.Kind)
	{
	case Tile::Rock:
		if (C.Made != collapse::Soil::Firm)
		{
			// About one in nine has something in it. Any more and it stops being funny.
			const int32 Lump = CellPick(Cell, 92, 9) == 0 ? PlainLumps + CellPick(Cell, 2, Lumps - PlainLumps) : CellPick(Cell, 2, PlainLumps);
			AddPiece(Cell, (C.Made == collapse::Soil::Dirt ? Dirt : Sand) + Lump, FTransform(Turn, At, FVector(1.f, 1.f, 0.92f + 0.18f * CellNoise(Cell, 1))));
			break;
		}
		Boulder(-1);
		break;
	case Tile::Gold:
		Boulder(Gold);
		break;
	case Tile::Gem:
		Boulder(Gem);
		CellLamps.Add(Cell, FLamp{At + FVector(0.f, 0.f, 150.f), GemColour, 0.35f, 260.f});
		break;
	case Tile::Bedrock:
		// The same wherever it is, so that nobody can tell a boss room from outside.
		AddPiece(Cell, Bedrock + CellPick(Cell, 2, Obsidians), FTransform(Turn, At, FVector(1.f, 1.f, 1.15f)));
		break;
	case Tile::Brick:
	{
		// The wall of a house, as tall as a house until the roof is off, and then low enough to see over.
		const collapse::Chamber& Room = Map.Chambers[C.Chamber];
		const FVector Tall(1.f, 1.f, Room.Open ? 1.1f : HouseHigh);
		const int32 Way = static_cast<int32>(Room.Way);
		if (Cell == Room.Door)
		{
			// The front door.
			AddPiece(Cell, FrontDoor + Way, FTransform(FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Room.Front.Y, Room.Front.X)), 0.f), At, Tall));
			break;
		}
		AddPiece(Cell, Brick + Bricks * Way + CellPick(Cell, 2, Bricks), FTransform(Turn, At, Tall));
		if (Room.Way == collapse::WayIn::Magic && CellPick(Cell, 91, 3) == 0)
		{
			CellLamps.Add(Cell, FLamp{At + FVector(0.f, 0.f, 150.f), FLinearColor(0.45f, 0.35f, 1.f), 0.7f, 320.f});
		}
		break;
	}
	case Tile::Pool:
		AddPiece(Cell, Lava, FTransform(FQuat::Identity, At + FVector(0.f, 0.f, -18.f), FVector(1.f, 1.f, 0.1f)));
		CellLamps.Add(Cell, FLamp{At + FVector(0.f, 0.f, 45.f), LavaColour, 1.f, 420.f});
		break;
	case Tile::Gate:
		// Looks like any other floor until it shuts.
		Paving();
		if (Map.Arenas[C.Arena].State == collapse::ArenaState::Sealed)
		{
			// On its way up it comes out of the ground, one end before the other, and drops the last little bit into place.
			const float Turn_ = C.Arena == GateRoom ? FMath::Clamp(GateUp * 1.7f - 0.7f * CellNoise(Cell, 71), 0.f, 1.f) : 1.f;
			const float Up = Turn_ >= 1.f ? 1.f : 1.12f * FMath::InterpEaseOut(0.f, 1.f, Turn_, 3.f);
			AddPiece(Cell, Stakes, FTransform(At + FVector(0.f, 0.f, -175.f * (1.f - Up))));
			if (GateUp < 1.f && C.Arena == GateRoom)
			{
				CellLamps.Add(Cell, FLamp{At + FVector(0.f, 0.f, 60.f), LavaColour, 1.6f, 380.f});
			}
		}
		break;
	case Tile::Exit:
		// Turned towards the camera.
		Paving();
		AddPiece(Cell, ExitArch, FTransform(FRotator(0.f, -45.f, 0.f), At, FVector(DoorScale)));
		break;
	default:
		if (C.Dug && C.Made != collapse::Soil::Firm)
		{
			AddPiece(Cell, SoilFloor + (C.Made == collapse::Soil::Dirt ? 0 : 1), FTransform(Turn, At));
			break;
		}
		Paving();
		if (const FRelic* Mine = Lying.Find(Cell))
		{
			AddPiece(Cell, Mine->Look, Mine->Where);
			if (Mine->bLit)
			{
				CellLamps.Add(Cell, FLamp{Mine->Where.GetLocation() + FVector(0.f, 0.f, 95.f), Mine->Light, 1.f, 380.f});
			}
			break;
		}
		DrawClutter(Map, Cell, At);
		break;
	}
}

void ACollapseWorldModel::DrawClutter(const collapse::FloorMap& Map, int32 Cell, const FVector& At)
{
	for (const collapse::Chamber& Room : Map.Chambers)
	{
		if ((Map.CenterOf(Cell) - Map.CenterOf(Room.Door) - Room.Front).Length() < 1.4f)
		{
			return; // nobody leaves things in front of a door
		}
	}
	// Only against a wall, where it is out of the way: nothing here can be bumped into.
	const int32 First = CellPick(Cell, 50, 6);
	int32 Wall = -1;
	for (int32 I = 0; I < 6 && Wall < 0; ++I)
	{
		const int32 Side = (First + I) % 6;
		const int32 Next = Map.Neighbour(Cell, Side);
		Wall = Next >= 0 && Map.Solid(Next) ? Side : -1;
	}
	const bool bDug = Map.Cells[Cell].Dug;
	if (Cell == StartCell || CellNoise(Cell, 51) > ClutterShare * (bDug ? 0.7f : 1.f) || (Wall < 0 && !bDug))
	{
		return;
	}
	const collapse::Vec Out = Wall < 0 ? collapse::Vec{} : collapse::Hex::SideNormal(Wall) * 0.30f;
	const FVector Spot = At + CollapseStyle::ToWorld(Out);
	const FTransform Where(FRotator(0.f, 360.f * CellNoise(Cell, 52), 0.f), Spot, FVector(0.75f + 0.4f * CellNoise(Cell, 53)));
	const float Which = CellNoise(Cell, 54);
	if (bDug)
	{
		AddPiece(Cell, Prop + 2 + CellPick(Cell, 55, 2), Where); // rubble
	}
	else if (Which < 0.24f)
	{
		AddPiece(Cell, GlowProp + CellPick(Cell, 55, Pairs), Where);
		CellLamps.Add(Cell, FLamp{Spot + FVector(0.f, 0.f, 45.f), GlowColour, 0.5f, 300.f});
	}
	else if (Which < 0.32f)
	{
		AddPiece(Cell, Timber + CellPick(Cell, 55, Pairs), Where);
	}
	else
	{
		AddPiece(Cell, Prop + CellPick(Cell, 55, PropKinds), Where);
	}
}

void ACollapseWorldModel::ShowRoofs(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	const collapse::FloorMap& Map = Sim.Map;
	const TCHAR* const Models[] = {TEXT("Roof_Brick"), TEXT("Roof_Rune"), TEXT("Roof_Iron")}; // in the order of WayIn
	for (int32 I = 0; I < static_cast<int32>(Map.Chambers.size()); ++I)
	{
		const collapse::Chamber& Room = Map.Chambers[I];
		const float Wide = (Room.Radius + 0.95f) * CollapseStyle::Block / RoofSculpted;
		const FVector Foot = CollapseStyle::ToWorld(Room.Center) + FVector(0.f, 0.f, 100.f * (HouseHigh - 1.f));
		if (I >= Roofs.Num())
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
			Piece->SetupAttachment(RootComponent);
			Piece->SetMobility(EComponentMobility::Movable);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetStaticMesh(CollapseMesh::Load(Models[static_cast<int32>(Room.Way)]));
			Piece->SetMaterial(0, CollapseStyle::Sculpted(this, Tune, Tune.Number("Models", Shared, "ModelGlow")));
			Piece->SetRelativeTransform(FTransform(FRotator::ZeroRotator, Foot, FVector(Wide, Wide, 1.f)));
			Piece->SetVisibility(false);
			Piece->RegisterComponent();
			Roofs.Add(Piece);
			RoofGone.Add(0.f);
		}
		if (!Roofs[I])
		{
			continue;
		}
		if (Room.Open)
		{
			// Up it goes, turning over a little, and that is the last anybody sees of it.
			if (RoofGone[I] <= 0.f)
			{
				Dust(Room.Center, 26, 260.f);
			}
			RoofGone[I] += DeltaSeconds;
			const float Age = RoofGone[I];
			Roofs[I]->SetVisibility(Age < 0.9f && Roofs[I]->IsVisible());
			Roofs[I]->SetRelativeTransform(FTransform(FRotator(16.f * Age, 30.f * Age, 9.f * Age), Foot + FVector(0.f, 0.f, 300.f * Age + 1500.f * Age * Age), FVector(Wide, Wide, 1.f)));
			continue;
		}
		// There once any of the walls has been seen, unless you have gone round the back, where it would be in the way.
		const collapse::Vec Off = Sim.Leader().Pos - Room.Center;
		const float Far = Off.Length();
		const bool bBehind = Off.Dot(collapse::FloorMap::Inwards) > 0.35f * Far && Far < Room.Radius + 3.8f;
		bool bSeen = false;
		for (const int Cell : Map.Near(Room.Center, Far < 16.f ? Room.Radius + 1.3f : 0.f))
		{
			bSeen = bSeen || (Map.Cells[Cell].Seen && Map.Cells[Cell].Chamber == I);
		}
		Roofs[I]->SetVisibility(bSeen && !bBehind);
		if (bSeen && !bBehind && FMath::FRand() < DeltaSeconds * 5.f)
		{
			// Somebody is at home.
			const FVector Pot = Foot + FVector(ChimneyAt.X * Wide, ChimneyAt.Y * Wide, 352.f);
			Puff(Pot, FVector(FMath::FRandRange(4.f, 16.f), FMath::FRandRange(4.f, 16.f), FMath::FRandRange(40.f, 65.f)), FLinearColor(0.30f, 0.29f, 0.30f), 2.4f, 26.f, 34.f, 0.f, Smoke, true);
		}
	}
}

// ---- Rubble, sparks and smoke -----------------------------------------------------------------

void ACollapseWorldModel::Burst(collapse::Vec At, float Up, int32 Look, int32 Count, float Force)
{
	for (int32 I = 0; I < Count; ++I)
	{
		FRubble Bit;
		Bit.Pos = CollapseStyle::ToWorld(At, Up) + Scatter(30.f, 10.f);
		Bit.Vel = Scatter(170.f, 380.f) * Force;
		Bit.Turn = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f);
		Bit.Life = FMath::FRandRange(0.5f, 1.1f);
		Bit.Size = FMath::FRandRange(0.06f, 0.22f);
		Bit.Look = Look;
		Rubble.Add(Bit);
	}
}

void ACollapseWorldModel::Puff(const FVector& At, const FVector& Vel, const FLinearColor& Colour, float Span, float Size, float Grow, float Fall, int32 Look, bool bLit)
{
	Puffs.Add(FPuff{At, Vel, Colour, Span, Span, Size, Grow, Fall, Look, bLit});
}

void ACollapseWorldModel::Sparks(collapse::Vec At, float Up, const FLinearColor& Colour, int32 Count, float Force)
{
	for (int32 I = 0; I < Count; ++I)
	{
		Puff(CollapseStyle::ToWorld(At, Up), Scatter(190.f, 300.f) * Force, Colour * 3.f, FMath::FRandRange(0.25f, 0.7f), FMath::FRandRange(7.f, 16.f), -8.f, 700.f, Soft);
	}
}

void ACollapseWorldModel::Dust(collapse::Vec At, int32 Count, float Size)
{
	for (int32 I = 0; I < Count; ++I)
	{
		Puff(CollapseStyle::ToWorld(At, 0.3f) + Scatter(35.f, 40.f), Scatter(45.f, 60.f), DustColour, FMath::FRandRange(0.6f, 1.3f), Size * FMath::FRandRange(0.7f, 1.3f), 70.f, 0.f, Smoke, true);
	}
}

void ACollapseWorldModel::Flash(const FVector& At, const FLinearColor& Colour, float Strength, float Reach, float Span)
{
	Flashes.Add(FFlash{FLamp{At, Colour, Strength, Reach}, Span, Span});
}

void ACollapseWorldModel::Shockwave(const FVector& At, const FLinearColor& Colour, float Radius, float Span)
{
	const float Wide = Radius * 2.f * CollapseStyle::Block;
	Puff(At, FVector::ZeroVector, Colour, Span, Wide * 0.2f, Wide * 0.8f / Span, 0.f, Ring);
	Puffs.Last().bFlat = true;
}

void ACollapseWorldModel::Lightning(const FVector& From, const FVector& To, const FLinearColor& Colour)
{
	const int32 Bends = FMath::Max(3, FMath::RoundToInt32(FVector::Dist(From, To) / 45.f));
	FVector Last = From;
	for (int32 I = 1; I <= Bends; ++I)
	{
		const float Share = static_cast<float>(I) / static_cast<float>(Bends);
		const FVector Next = FMath::Lerp(From, To, Share) + (I < Bends ? FMath::VRand() * 17.f : FVector::ZeroVector);
		for (int32 Bit = 0; Bit < 6; ++Bit)
		{
			Puff(FMath::Lerp(Last, Next, static_cast<float>(Bit) / 6.f), FVector::ZeroVector, Colour * 2.4f, FMath::FRandRange(0.12f, 0.26f), 19.f, -20.f, 0.f, Soft);
		}
		Last = Next;
	}
	Flash(To, Colour, 4.f, 520.f, 0.2f);
}

void ACollapseWorldModel::ShowSwing(const collapse::Simulation& Sim)
{
	using collapse::SkillWhen;
	const collapse::Unit& Hero = Sim.Leader();
	const bool bKnown = Hero.SkillLook >= 0 && SkillColours.IsValidIndex(Hero.Skill);
	const int32 Look = bKnown ? Hero.SkillLook : 0;
	const SkillWhen When = Hero.Skill >= 0 ? Sim.Rules.Skills.All[Hero.Skill].When : SkillWhen::Run;
	const bool bOver = Hero.Skill >= 0 && (When == SkillWhen::Air || When == SkillWhen::Leap || When == SkillWhen::Held);
	const bool bThrust = Hero.Skill >= 0 && When == SkillWhen::Still;
	const float Grand = static_cast<float>(Look);
	const bool bPickaxe = Hero.SinceDig <= Hero.SinceSwing;
	const FLinearColor Tint = bKnown ? SkillColours[Hero.Skill] * (0.9f + 0.4f * Grand) : bPickaxe ? MagicColour * 0.35f : FLinearColor(0.16f, 0.16f, 0.18f);
	const float Reach = Sim.StatsOf(Hero).Range * CollapseStyle::Block * (0.72f + 0.14f * Grand);
	const FVector Middle = CollapseStyle::ToWorld(Hero.Pos, Hero.JumpFor > 0.f ? 0.95f : 0.6f);
	const FVector Ahead(Hero.Facing.X, Hero.Facing.Y, 0.f);
	const FVector Aside(-Hero.Facing.Y, Hero.Facing.X, 0.f);
	const int32 Count = bKnown ? 22 + 10 * Look : 14;
	for (int32 I = 0; I < Count; ++I)
	{
		// The end of the swing lasts longest, so it looks as if it was drawn from one side to the other.
		const float Share = static_cast<float>(I) / static_cast<float>(Count - 1);
		const float Angle = bOver ? FMath::Lerp(1.95f, -0.35f, Share) : FMath::Lerp(-1.25f, 1.25f, Share);
		const FVector Off = bThrust ? Ahead * (Reach * (0.3f + 1.1f * Share))
			: Ahead * (FMath::Cos(Angle) * Reach) + (bOver ? FVector::UpVector : Aside) * (FMath::Sin(Angle) * Reach);
		Puff(Middle + Off, Off.GetSafeNormal() * 35.f, Tint, 0.10f + 0.16f * Share + 0.04f * Grand, (bKnown ? 22.f : 13.f) + 10.f * Grand, 20.f, 0.f, Soft);
	}
	if (Look >= 1)
	{
		const collapse::Vec End = Hero.Pos + Hero.Facing * (Reach / CollapseStyle::Block);
		Sparks(End, 0.6f, SkillColours[Hero.Skill], 6 + 6 * Look, 0.6f + 0.25f * Grand);
		Flash(Middle + Ahead * Reach, SkillColours[Hero.Skill], 1.2f + 1.2f * Grand, 320.f + 80.f * Grand, 0.22f);
		if (Look >= 2)
		{
			Shockwave(CollapseStyle::ToWorld(End, 0.05f), SkillColours[Hero.Skill] * 1.3f, 0.9f + 0.2f * Grand, 0.3f);
			Dust(End, 5, 60.f);
		}
	}
}

void ACollapseWorldModel::ShowUltimate(const collapse::Simulation& Sim, int32 Skill)
{
	if (!SkillColours.IsValidIndex(Skill))
	{
		return;
	}
	const collapse::SkillDef& Move = Sim.Rules.Skills.All[Skill];
	const collapse::Unit& Hero = Sim.Leader();
	const FLinearColor Tint = SkillColours[Skill];
	const FVector At = CollapseStyle::ToWorld(Hero.Pos, 0.6f);
	Flash(At, Tint, 9.f, 1000.f, 0.55f);
	Puff(At, FVector::ZeroVector, Tint * 2.5f, 0.3f, 200.f, 500.f, 0.f, Soft);
	if (Move.Shape == collapse::SkillShape::Ring)
	{
		const collapse::Vec Middle = Hero.Pos + Hero.Facing * (Move.When == collapse::SkillWhen::Held ? 0.f : 1.2f);
		Shockwave(CollapseStyle::ToWorld(Middle, 0.05f), Tint * 2.4f, Move.Size, 0.45f);
		Shockwave(CollapseStyle::ToWorld(Middle, 0.07f), Tint * 1.3f, Move.Size * 0.65f, 0.6f);
		Burst(Middle, 0.1f, Chip, 34, 1.4f);
		Sparks(Middle, 0.3f, Tint, 40, 1.8f);
		Dust(Middle, 18, 120.f);
	}
	else if (Move.Shape == collapse::SkillShape::Line)
	{
		// The hero may have gone through with it already, so it runs both ways from there.
		const float From = Move.When == collapse::SkillWhen::Run ? -0.5f * Move.Size : 0.f;
		for (int32 I = 0; I < 26; ++I)
		{
			const float Share = static_cast<float>(I) / 25.f;
			const collapse::Vec Spot = Hero.Pos + Hero.Facing * (From + Move.Size * Share);
			Puff(CollapseStyle::ToWorld(Spot, 0.6f), Scatter(20.f, 20.f), Tint * 2.2f, 0.18f + 0.35f * Share, 90.f, -60.f, 0.f, Soft);
			if (I % 5 == 0)
			{
				Sparks(Spot, 0.5f, Tint, 6, 1.2f);
				Shockwave(CollapseStyle::ToWorld(Spot, 0.05f), Tint * 1.2f, 0.9f, 0.35f);
				Dust(Spot, 2, 80.f);
			}
		}
	}
	else
	{
		Sparks(Hero.Pos, 0.7f, Tint, 34, 1.6f);
	}
}

void ACollapseWorldModel::DrawHaze(int32 Look, const FVector& At, const FQuat& Turn, float Size, const FLinearColor& Colour)
{
	const int32 Instance = Looks[Look]->AddInstance(FTransform(Turn, At, FVector(Size / CollapseStyle::Block)));
	const float Data[3] = {Colour.R, Colour.G, Colour.B};
	Looks[Look]->SetCustomData(Instance, MakeArrayView(Data, 3), false);
}

void ACollapseWorldModel::ShowEvents(const collapse::Simulation& Sim, const std::vector<collapse::Event>& Events)
{
	using collapse::EventKind;
	const FLinearColor Gore(0.45f, 0.02f, 0.01f);
	const FLinearColor Healing(0.15f, 1.f, 0.35f);
	const FLinearColor Shine(1.f, 0.65f, 0.12f);
	for (const collapse::Event& Event : Events)
	{
		switch (Event.Kind)
		{
		case EventKind::BlockHit:
			Burst(Event.Pos, 0.9f, Chip, 4, 0.8f);
			Sparks(Event.Pos, 1.f, Shine * 0.6f, 3, 0.8f);
			Dust(Event.Pos, 1, 40.f);
			break;
		case EventKind::BlockBroken:
			Burst(Event.Pos, 0.6f, Chip, 16);
			Dust(Event.Pos, 7, 80.f);
			break;
		case EventKind::DoorOpened: Dust(Event.Pos, 6, 60.f); break;
		case EventKind::GoldFound:
			Burst(Event.Pos, 0.6f, GoldChip, 7);
			Sparks(Event.Pos, 0.6f, Shine, 6);
			break;
		case EventKind::GemFound:
			Burst(Event.Pos, 0.6f, GemChip, 6);
			Sparks(Event.Pos, 0.6f, GemColour, 8);
			break;
		case EventKind::Swung: ShowSwing(Sim); break;
		case EventKind::Shot:
			if (Sim.Leader().SkillLook >= 1 && SkillColours.IsValidIndex(Sim.Leader().Skill))
			{
				const collapse::Unit& Hero = Sim.Leader();
				Sparks(Hero.Pos + Hero.Facing * 0.5f, 0.6f, SkillColours[Hero.Skill], 5 + 6 * Hero.SkillLook, 0.7f);
				Flash(CollapseStyle::ToWorld(Hero.Pos + Hero.Facing * 0.5f, 0.6f), SkillColours[Hero.Skill], 1.5f + static_cast<float>(Hero.SkillLook), 350.f, 0.2f);
			}
			break;
		case EventKind::Unleashed: ShowUltimate(Sim, Event.Amount); break;
		case EventKind::SkillLearnt:
		case EventKind::SkillGrew:
			if (SkillColours.IsValidIndex(Event.Amount))
			{
				Shockwave(CollapseStyle::ToWorld(Event.Pos, 0.05f), SkillColours[Event.Amount] * 1.6f, 1.6f, 0.7f);
				for (int32 I = 0; I < 22; ++I)
				{
					Puff(CollapseStyle::ToWorld(Event.Pos, 0.1f) + Scatter(45.f, 40.f), FVector(0.f, 0.f, FMath::FRandRange(80.f, 240.f)), SkillColours[Event.Amount] * 1.6f, FMath::FRandRange(0.6f, 1.3f), 16.f, -6.f, 0.f, Soft);
				}
			}
			break;
		case EventKind::EnemyHurt: Sparks(Event.Pos, 0.6f, Gore, 7, 0.8f); break;
		case EventKind::HeroHurt: Sparks(Event.Pos, 0.7f, Gore, 5, 0.7f); break;
		case EventKind::ItemDropped: Sparks(Event.Pos, 0.5f, Shine, 18, 1.1f); break;
		case EventKind::Bought: Sparks(Event.Pos, 0.9f, Shine, 16, 0.8f); break;
		case EventKind::ItemFound:
		case EventKind::MapFound: Sparks(Event.Pos, 0.8f, Shine, 14, 0.7f); break;
		case EventKind::SpellCast:
			Sparks(Event.Pos, 0.7f, SpellColours[Event.Amount], 14, 0.8f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 0.7f), SpellColours[Event.Amount], 2.5f, 420.f, 0.25f);
			break;
		case EventKind::Zapped: Lightning(CollapseStyle::ToWorld(Event.From, 0.7f), CollapseStyle::ToWorld(Event.Pos, 0.5f), SpellColours.IsValidIndex(Event.Amount) ? SpellColours[Event.Amount] : MagicColour); break;
		case EventKind::Knocked:
			Shockwave(CollapseStyle::ToWorld(Event.Pos, 0.05f), Shine * 1.6f, static_cast<float>(Event.Amount), 0.4f);
			Dust(Event.Pos, 14, 110.f);
			break;
		case EventKind::Blinked:
			for (const collapse::Vec& End : {Event.From, Event.Pos})
			{
				Shockwave(CollapseStyle::ToWorld(End, 0.05f), MagicColour * 1.5f, 0.9f, 0.35f);
				Sparks(End, 0.6f, MagicColour, 16, 0.9f);
			}
			break;
		case EventKind::Hammered:
			Sparks(Event.Pos, 0.95f, Shine, 12, 0.9f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 1.f), FLinearColor(1.f, 0.55f, 0.2f), 2.4f, 320.f, 0.14f);
			break;
		case EventKind::Blocked:
			Sparks(Event.Pos, 0.7f, MagicColour, 8, 0.9f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 0.7f), MagicColour, 2.f, 300.f, 0.15f);
			break;
		case EventKind::Struck:
		{
			const collapse::SpellDef& Spell = Sim.Rules.Spells[Event.Amount];
			const FLinearColor Colour = SpellColours[Event.Amount];
			const FVector At = CollapseStyle::ToWorld(Event.Pos, 0.05f);
			if (Spell.Kind == collapse::SpellKind::Storm)
			{
				Lightning(At + FVector(FMath::FRandRange(-60.f, 60.f), 0.f, 620.f), At, Colour);
			}
			Shockwave(At, Colour * 1.4f, Spell.Radius, 0.35f);
			Sparks(Event.Pos, 0.2f, Colour, FMath::RoundToInt32(6.f + 9.f * Spell.Radius), 0.9f + 0.2f * Spell.Radius);
			Flash(At + FVector(0.f, 0.f, 50.f), Colour, 1.5f + 1.5f * Spell.Radius, 300.f + 170.f * Spell.Radius, 0.3f);
			if (Spell.Radius > 2.f)
			{
				Puff(At + FVector(0.f, 0.f, 50.f), FVector::ZeroVector, Colour * 3.f, 0.35f, 220.f, 900.f, 0.f, Soft);
				Burst(Event.Pos, 0.1f, Chip, 30, 1.4f);
				Dust(Event.Pos, 16, 120.f);
			}
			break;
		}
		case EventKind::Healed:
		case EventKind::Refilled:
			for (int32 I = 0; I < 16; ++I)
			{
				Puff(CollapseStyle::ToWorld(Event.Pos, 0.1f) + Scatter(38.f, 60.f), FVector(0.f, 0.f, FMath::FRandRange(60.f, 170.f)),
					(Event.Kind == EventKind::Healed ? Healing : MagicColour) * 1.5f, FMath::FRandRange(0.6f, 1.2f), 16.f, -6.f, 0.f, Soft);
			}
			break;
		case EventKind::LevelUp:
			// Hard to miss: a ring, a flash and a pillar of sparks.
			Shockwave(CollapseStyle::ToWorld(Event.Pos, 0.05f), Shine * 2.f, 3.4f, 0.8f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 1.1f), Shine, 9.f, 900.f, 0.9f);
			Sparks(Event.Pos, 0.5f, Shine, 30, 1.2f);
			for (int32 I = 0; I < 46; ++I)
			{
				Puff(CollapseStyle::ToWorld(Event.Pos, 0.1f) + Scatter(46.f, 90.f), FVector(0.f, 0.f, FMath::FRandRange(120.f, 420.f)),
					Shine * 1.8f, FMath::FRandRange(0.7f, 1.6f), FMath::FRandRange(12.f, 26.f), -8.f, 0.f, Soft);
			}
			break;
		case EventKind::Saved:
			Shockwave(CollapseStyle::ToWorld(Event.Pos, 0.05f), Shine * 2.f, 2.6f, 0.6f);
			Sparks(Event.Pos, 0.9f, Shine, 34, 1.3f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 0.9f), Shine, 6.f, 700.f, 0.6f);
			break;
		case EventKind::BossFell: Dust(Event.Pos, 10, 90.f); break;
		case EventKind::BossRose:
			Burst(Event.Pos, 0.1f, Chip, 8, 0.7f);
			Sparks(Event.Pos, 0.3f, FLinearColor(0.3f, 1.f, 0.25f), 18, 1.1f);
			break;
		case EventKind::ChildFreed: Sparks(Event.Pos, 0.4f, Shine, 14, 0.7f); break;
		case EventKind::SlamLanded:
			if (Event.From.X > 0.f)
			{
				// All the way round, not in the middle.
				const float Mid = 0.5f * (Event.From.X + Event.From.Y);
				const int32 Many = FMath::RoundToInt32(Mid * 4.f);
				for (int32 I = 0; I < Many; ++I)
				{
					const float Angle = UE_TWO_PI * static_cast<float>(I) / static_cast<float>(Many);
					const collapse::Vec Spot = Event.Pos + collapse::Vec{FMath::Cos(Angle), FMath::Sin(Angle)} * Mid;
					if (!Sim.Map.SolidAt(Spot))
					{
						Burst(Spot, 0.1f, Chip, 3, 1.f);
						Dust(Spot, 1, 60.f);
					}
				}
				break;
			}
			Burst(Event.Pos, 0.1f, Chip, 24, 1.2f);
			Dust(Event.Pos, 14, 110.f);
			break;
		case EventKind::Hatched: Sparks(Event.Pos, 0.4f, FLinearColor(1.f, 0.2f, 0.35f), 14, 0.8f); break;
		case EventKind::Robbed: Sparks(Event.Pos, 0.9f, Shine, 16, 1.1f); break;
		case EventKind::Shattered: Sparks(Event.Pos, 0.9f, FLinearColor(0.6f, 0.85f, 1.2f), 22, 1.2f); break;
		case EventKind::StoneLanded:
		{
			Burst(Event.Pos, 0.1f, Chip, 6, 0.6f);
			Dust(Event.Pos, 2, 60.f);
			// Leaves some rubble lying there, if there is nothing there yet.
			const int32 Cell = Sim.Map.IndexAt(Event.Pos);
			if (Sim.Map.Cells[Cell].Kind == collapse::Tile::Floor && Pieces[Cell].Num() == 1)
			{
				AddPiece(Cell, Prop + 2 + CellPick(Cell, 55, 2), FTransform(FRotator(0.f, 360.f * CellNoise(Cell, 52), 0.f), CollapseStyle::ToWorld(Event.Pos), FVector(0.45f + 0.35f * Event.Damage)));
			}
			break;
		}
		case EventKind::CavedIn: BringDown(Sim); break;
		case EventKind::Roused: Sparks(Event.Pos, 1.f, FLinearColor(1.f, 0.25f, 0.1f), 12, 0.8f); break;
		case EventKind::Shrugged: Sparks(Event.Pos, 0.7f, FLinearColor(0.8f, 0.85f, 1.f), 8, 0.6f); break;
		case EventKind::Cried:
			if (Sim.Cast.Enemies[Event.Amount].Does == collapse::Manner::Burrows)
			{
				Burst(Event.Pos, 0.1f, Chip, 14, 0.8f);
				Dust(Event.Pos, 5, 70.f);
			}
			break;
		case EventKind::Burrowed:
			Burst(Event.Pos, 0.1f, Chip, 10, 0.6f);
			Dust(Event.Pos, 6, 80.f);
			break;
		case EventKind::ChestOpened: Sparks(Event.Pos, 0.5f, Shine, 20, 1.f); break;
		case EventKind::Clanged:
			Sparks(Event.Pos, 0.8f, FLinearColor(1.4f, 1.3f, 1.1f), 10, 1.f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 0.8f), FLinearColor(1.f, 0.95f, 0.85f), 2.f, 260.f, 0.12f);
			break;
		case EventKind::BellySlide: Dust(Event.Pos, 4, 50.f); break;
		case EventKind::IcicleLanded: Sparks(Event.Pos, 0.2f, FLinearColor(0.6f, 0.9f, 1.4f), 20, 1.2f); break;
		case EventKind::SplitUp: Sparks(Event.Pos, 0.4f, LavaColour, 18, 1.1f); break;
		case EventKind::RivalDug: Burst(Event.Pos, 0.6f, Chip, 5, 0.7f); break;
		case EventKind::GoldBurnt: Sparks(Event.Pos, 0.7f, LavaColour, 6, 0.7f); break;
		case EventKind::KettleBlew:
			for (int32 I = 0; I < 14; ++I)
			{
				Puff(CollapseStyle::ToWorld(Event.Pos, 0.5f), Scatter(170.f, 150.f), FLinearColor(0.42f, 0.42f, 0.45f), FMath::FRandRange(0.7f, 1.4f), 60.f, 60.f, 0.f, Smoke, true);
			}
			[[fallthrough]];
		case EventKind::Exploded:
			Sparks(Event.Pos, 0.5f, LavaColour, 26, 1.5f);
			Flash(CollapseStyle::ToWorld(Event.Pos, 0.6f), LavaColour, 6.f, 800.f, 0.4f);
			Puff(CollapseStyle::ToWorld(Event.Pos, 0.6f), FVector::ZeroVector, LavaColour * 3.f, 0.28f, 170.f, 700.f, 0.f, Soft);
			Dust(Event.Pos, 8, 100.f);
			break;
		default: break;
		}
	}
}

void ACollapseWorldModel::FollowAir(const collapse::Simulation& Sim, float DeltaSeconds)
{
	for (int32 I = Rubble.Num() - 1; I >= 0; --I)
	{
		FRubble& Bit = Rubble[I];
		Bit.Life -= DeltaSeconds;
		if (Bit.Life <= 0.f)
		{
			Rubble.RemoveAtSwap(I);
			continue;
		}
		Bit.Vel.Z -= 900.f * DeltaSeconds;
		Bit.Pos += Bit.Vel * DeltaSeconds;
		if (Bit.Pos.Z < 6.0)
		{
			// Bounces once or twice, then lies still.
			Bit.Pos.Z = 6.0;
			Bit.Vel = FVector(Bit.Vel.X * 0.5, Bit.Vel.Y * 0.5, FMath::Abs(Bit.Vel.Z) * 0.3);
		}
		Bit.Turn += FRotator(Bit.Vel.X, Bit.Vel.Y, 0.0) * (3.f * DeltaSeconds);
		Looks[Bit.Look]->AddInstance(FTransform(Bit.Turn, Bit.Pos, FVector(Bit.Size * FMath::Min(1.f, Bit.Life * 4.f))));
	}

	for (int32 I = Flashes.Num() - 1; I >= 0; --I)
	{
		Flashes[I].Life -= DeltaSeconds;
		if (Flashes[I].Life <= 0.f)
		{
			Flashes.RemoveAtSwap(I);
			continue;
		}
		Lamps.Add(Flashes[I].Lamp);
		Lamps.Last().Strength *= FMath::Square(Flashes[I].Life / Flashes[I].Span);
	}

	// Holding an attack long enough shows at the hand.
	const bool bReady = Sim.State == collapse::Phase::Playing && Sim.Leader().Alive && Sim.Leader().HeldFor >= Sim.Rules.Skills.HoldTime;
	const FVector Hand = CollapseStyle::ToWorld(Sim.Leader().Pos + Sim.Leader().Facing * 0.35f, 0.75f);
	if (bReady && !bHeldReady)
	{
		Puff(Hand, FVector::ZeroVector, FLinearColor(1.f, 0.85f, 0.6f) * 1.6f, 0.2f, 70.f, 60.f, 0.f, Soft);
	}
	if (bReady && FMath::FRand() < DeltaSeconds * 30.f)
	{
		Puff(Hand + Scatter(12.f, 12.f), Scatter(20.f, 60.f), FLinearColor(1.f, 0.8f, 0.5f), 0.3f, 10.f, -14.f, 0.f, Soft);
	}
	bHeldReady = bReady;

	// A steady number of specks drifting round the player: dust, snow or embers.
	int32 Motes = 0;
	for (int32 I = Puffs.Num() - 1; I >= 0; --I)
	{
		FPuff& Bit = Puffs[I];
		Bit.Life -= DeltaSeconds;
		if (Bit.Life <= 0.f)
		{
			Puffs.RemoveAtSwap(I);
			continue;
		}
		Motes += Bit.Span > 2.f ? 1 : 0;
		Bit.Vel.Z -= Bit.Fall * DeltaSeconds;
		Bit.Pos += Bit.Vel * DeltaSeconds;
		Bit.Size = FMath::Max(1.f, Bit.Size + Bit.Grow * DeltaSeconds);
		if (Bit.Pos.Z < 4.0 && Bit.Fall > 0.f)
		{
			Bit.Pos.Z = 4.0;
			Bit.Vel *= 0.4;
		}
		// Fades in as well as out, and smoke only shows where there is light to see it by.
		const float Age = Bit.Life / Bit.Span;
		float Strength = FMath::Min(1.f, 4.f * (1.f - Age) + (Bit.Span > 2.f ? 0.f : 0.6f)) * FMath::Min(1.f, Age * 2.f);
		if (Bit.bLit)
		{
			Strength *= FMath::Square(FMath::Clamp(1.f - static_cast<float>(FVector::Dist(Bit.Pos, TorchAt)) / TorchReach, 0.f, 1.f));
		}
		DrawHaze(Bit.Look, Bit.Pos, Bit.bFlat ? FQuat::Identity : FacingCamera, Bit.Size, Bit.Colour * Strength);
	}
	for (int32 I = Motes; I < MoteCount; ++I)
	{
		const FVector At = CollapseStyle::ToWorld(Sim.Leader().Pos) + FVector(FMath::FRandRange(-650.f, 650.f), FMath::FRandRange(-650.f, 650.f), FMath::FRandRange(20.f, 260.f));
		Puff(At, FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-14.f, 14.f), MoteRise * FMath::FRandRange(0.5f, 1.4f)), MoteColour,
			FMath::FRandRange(2.5f, 6.f), FMath::FRandRange(3.f, 7.f), 0.f, 0.f, Soft, Theme != collapse::Biome::Lava);
	}
}

// ---- Things that move ----------------------------------------------------------------------------

void ACollapseWorldModel::FollowTorch(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	// The flame wanders between dim and bright instead of blinking.
	Flicker = FMath::FInterpTo(Flicker, FMath::FRandRange(-1.f, 1.f), DeltaSeconds, 12.f);
	const bool bFlare = Sim.FlareFor > 0.f;
	const float Steady = Tune.Number("Models", Shared, bFlare ? "FlareStrength" : "TorchStrength");
	Torch->SetLightColor(CollapseStyle::Colour(Tune, "Models", Shared, bFlare ? "FlareColour" : "TorchColour"));
	// The flame gutters while the ground shakes, and goes out under the roof.
	const float Gutter = Sim.State == collapse::Phase::Playing ? 1.f - 0.35f * Sim.Tremor() * FMath::Abs(Flicker) : 1.f;
	const float Smothered = RoofClock < 0.f ? 1.f : FMath::Clamp(4.f - 4.6f * RoofClock / RoofLasts, 0.f, 1.f);
	// Somebody has their hand over it.
	const bool bRobber = std::any_of(Sim.Units.begin(), Sim.Units.end(), [&Sim](const collapse::Unit& Unit) { return Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && Unit.Alive && Sim.StatsOf(Unit).Style == collapse::BossStyle::Shade; });
	Dimmed = FMath::FInterpTo(Dimmed, bRobber && Sim.CardFor <= 0.f ? Tune.Number("Bosses", "Boss.Shade", "Dark") : 1.f, DeltaSeconds, 2.f);
	Gloomy = FMath::FInterpTo(Gloomy, 1.f - 0.8f * Sim.Gloom(), DeltaSeconds, 5.f);
	Torch->SetIntensity(Steady * Gutter * Smothered * Dimmed * Gloomy * (1.f + Flicker * Tune.Number("Models", Shared, "TorchFlicker")));
	Torch->SetAttenuationRadius(Tune.Number("Models", Shared, "TorchReach") * CollapseStyle::Block * (bFlare ? 2.2f : 1.f));
	TorchAt = CollapseStyle::ToWorld(Sim.Leader().Pos, Tune.Number("Models", Shared, "TorchHeight") * (bFlare ? 1.8f : 1.f));
	collapse::Vec Around = Sim.Leader().Pos;
	if (TorchSpot)
	{
		TorchAt = bTorchPlaced ? FMath::VInterpTo(Torch->GetRelativeLocation(), *TorchSpot, DeltaSeconds, 5.f) : *TorchSpot;
		Around = Sim.Map.Start;
	}
	// A boss gets the light while its card is up.
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Sim.CardFor > 0.f && Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && Unit.Type == Sim.CardBoss)
		{
			MetAt = Unit.Pos;
		}
	}
	Meeting = bTorchPlaced ? FMath::FInterpTo(Meeting, Sim.CardFor > 0.f ? 1.f : 0.f, DeltaSeconds, 6.f) : 0.f;
	if (Meeting > 0.01f)
	{
		const FVector Beside = CollapseStyle::ToWorld(MetAt, 2.2f) + FVector(FacingCamera.GetAxisZ().X, FacingCamera.GetAxisZ().Y, 0.0) * 260.0;
		TorchAt = FMath::Lerp(TorchAt, Beside, static_cast<double>(Meeting));
		Around = Around + (MetAt - Around) * Meeting;
	}
	bTorchPlaced = true;
	Torch->SetRelativeLocation(TorchAt);
	Limelight->SetLightColor(CollapseStyle::Colour(Tune, "Models", Shared, "LimelightColour"));
	Limelight->SetIntensity(Tune.Number("Models", Shared, "LimelightStrength") * Smothered);
	Limelight->SetLightFalloffExponent(Tune.Number("Models", Shared, "TorchFalloff"));
	Limelight->SetAttenuationRadius(TorchReach * 1.15f);
	Limelight->SetRelativeLocation(CollapseStyle::ToWorld(Around) + FacingCamera.GetAxisZ() * 260.f);
}

void ACollapseWorldModel::FollowUnits(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	const float JumpTime = Tune.Number("Gameplay", "Jump", "Time");
	TSet<int32> Present;
	for (const collapse::Unit& Unit : Sim.Units)
	{
		Present.Add(Unit.Id);
		const collapse::Stats& Stats = Sim.StatsOf(Unit);
		const bool bHero = Unit.Kind == collapse::UnitKind::Hero;
		// Eyes can be seen beyond the torchlight, but nothing shows in caves not yet reached,
		// and a boss stays out of sight until its gate shuts.
		const bool bLurking = Unit.Kind == collapse::UnitKind::Boss && !Unit.Awake && Unit.Guest < 0;
		const bool bMine = bHero && Unit.Type == Sim.Controlled;
		const bool bAway = bHero && Unit.Away;
		const bool bShown = !bAway && (bMine || (Unit.MarkedFor > 0.f && !Unit.Hidden) || !(bLurking || !Sim.OnShow(Unit) || !Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen));
		TObjectPtr<ACollapseCharacterModel>* Known = Bodies.Find(Unit.Id);
		if (!Known && !bShown)
		{
			continue; // made when it is first seen
		}
		ACollapseCharacterModel* Body = Known ? Known->Get() : nullptr;
		if (Body && bHero && Unit.Alive && Body->IsDead())
		{
			// Back on their feet, in a body that has not been lying about.
			Body->Destroy();
			Body = nullptr;
		}
		if (!Body)
		{
			Body = GetWorld()->SpawnActor<ACollapseCharacterModel>();
			if (!Body)
			{
				continue;
			}
			Bodies.Add(Unit.Id, Body);
			Body->Build(Tune, Stats);
			if (!bHero)
			{
				const std::string Section = "Character." + Stats.Id;
				// Some of them only look like somebody else.
				Body->Wear(Tune, CollapseStyle::ToFString(Tune.Has("Models", Section, "Clothes") ? Tune.Text("Models", Section, "Clothes") : Stats.Id));
				Body->Hold(CollapseStyle::Text(Tune, "Models", Section.c_str(), "Weapon"), false);
			}
		}
		if (bHero)
		{
			DressHero(*Body, Tune, Sim, Unit);
		}
		const float Pace = bHero ? 1.f : Unit.FrozenFor > 0.f ? 0.f : Sim.WorldSpeed();
		Body->SetPace(Pace);
		Body->Follow(Unit, Stats, JumpTime, DeltaSeconds * Pace);
		Body->SetActorHiddenInGame(!bShown);
		// Bigger if it is that sort of elite, and flatter, up and down with its breath, if it is asleep.
		const float Size = Unit.Size * (Unit.Trait >= 0 ? Sim.Cast.Traits[Unit.Trait].Size : 1.f);
		Body->SetActorScale3D(FVector(Size, Size, Unit.Dozing ? Size * (0.68f + 0.035f * FMath::Sin(Clock * 1.6f + static_cast<float>(Unit.Id))) : Size));
	}
	for (auto Entry = Bodies.CreateIterator(); Entry; ++Entry)
	{
		if (!Present.Contains(Entry.Key()))
		{
			if (Entry.Value())
			{
				Entry.Value()->Die();
				Entry.Value()->SetLifeSpan(FMath::Max(0.1f, Tune.Number("Models", "Animations", "CorpseTime")));
				Corpses.Add(Entry.Value());
			}
			Entry.RemoveCurrent();
		}
	}
	Corpses.RemoveAll([](const TObjectPtr<ACollapseCharacterModel>& Corpse) { return !IsValid(Corpse); });
}

void ACollapseWorldModel::DressHero(ACollapseCharacterModel& Body, const collapse::Tuning& Tune, const collapse::Simulation& Sim, const collapse::Unit& Unit)
{
	const collapse::Stats& Stats = Sim.StatsOf(Unit);
	const collapse::HeroSheet& Sheet = Sim.Sheets[Unit.Type];
	// Everyone keeps the clothes they came in, unless Models.ini gives each class its own.
	const int32 Clothes = Tune.Number("Models", "Worn", "ClassClothes") > 0.f && !Sim.Rules.Classes[Sheet.Class].Secret ? Sheet.Class : 0;
	uint32 Clothing = GetTypeHash(Clothes);
	for (const int Item : Sheet.Worn)
	{
		Clothing = HashCombine(Clothing, GetTypeHash(Item));
	}
	Clothing = HashCombine(Clothing, GetTypeHash(Sim.Together ? Unit.Type + 1 : 0));
	if (Body.HasChanged(Clothing))
	{
		if (Sim.Together)
		{
			// Everybody's clothes have a little of their own colour in them.
			Body.SetDye(Tune, FMath::Lerp(FLinearColor::White, CollapseStyle::OfPlayer(Tune, Unit.Type) * 1.5f, Tune.Number("Models", "Worn", "PlayerColour")));
		}
		TArray<FString> Things;
		for (const int Item : Sheet.Worn)
		{
			if (Item >= 0 && Tune.Number("Models", "Worn", "Show") > 0.f)
			{
				Things.Add(CollapseStyle::ToFString(Sim.Rules.Gear.Items[Item].Look));
			}
		}
		Body.Wear(Tune, CollapseStyle::ToFString(Stats.Id + "_" + Sim.Rules.Classes[Clothes].Id), Things);
	}
	// The pickaxe is only there while it is being swung.
	const int32 InHand = Sheet.Weapons[Sheet.Held];
	if (Unit.SinceDig < 0.7f || InHand < 0)
	{
		Body.Hold(Unit.SinceDig < 0.7f ? TEXT("Pickaxe") : TEXT("None"), false);
	}
	else
	{
		const collapse::WeaponDef& Weapon = Sim.Rules.Gear.Weapons[InHand];
		Body.Hold(CollapseStyle::ToFString(Weapon.Id), Weapon.Kind == collapse::WeaponKind::Bow);
		Body.ShowHeld(!Sim.Thrown());
	}
}

FVector ACollapseWorldModel::ShowPortrait(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float Turned, float DeltaSeconds)
{
	// Well away from the floor, where there is nothing but the dark.
	const collapse::Vec Spot{-80.f, -80.f};
	const FVector At = CollapseStyle::ToWorld(Spot);
	Clock += DeltaSeconds;
	collapse::Unit Standing = Sim.Leader();
	const collapse::Stats& Stats = Sim.StatsOf(Standing);
	if (!Portrait)
	{
		Portrait = GetWorld()->SpawnActor<ACollapseCharacterModel>();
		if (!Portrait)
		{
			return At;
		}
		Portrait->Build(Tune, Stats);
	}
	if (!bStudio)
	{
		bStudio = true;
		for (int32 I = 0; I < 7; ++I)
		{
			const collapse::Vec Off = I == 0 ? collapse::Vec{} : collapse::Hex::SideNormal(I - 1) * collapse::Hex::Width;
			Looks[Floor + I % Pavings]->AddInstance(FTransform(CollapseStyle::ToWorld(Spot + Off)));
		}
	}
	// Turns a little from side to side, to be looked at, until the player takes over.
	const float Sway = Turned == 0.f ? 0.45f * FMath::Sin(Clock * 0.6f) : 0.f;
	const float Facing = FMath::DegreesToRadians(Tune.Number("Camera", "View", "Turn") + 180.f + Turned) + Sway;
	Standing.Pos = Spot;
	Standing.Vel = collapse::Vec{};
	Standing.Facing = collapse::Vec{FMath::Cos(Facing), FMath::Sin(Facing)};
	Standing.Alive = true;
	Standing.Pose = collapse::Posture::Up;
	Standing.JumpFor = 0.f;
	Standing.SinceSwing = Standing.SinceHurt = Standing.SinceDig = 9.f;
	DressHero(*Portrait, Tune, Sim, Standing);
	Portrait->Follow(Standing, Stats, 1.f, DeltaSeconds);

	// The torch and the light on people go along, and are fetched back as soon as the game carries on.
	const float Way = FMath::DegreesToRadians(Tune.Number("Camera", "View", "Turn"));
	const FVector Near(-FMath::Cos(Way), -FMath::Sin(Way), 0.f);
	const FVector Aside(FMath::Sin(Way), -FMath::Cos(Way), 0.f);
	Torch->SetRelativeLocation(At + Near * 190.f + Aside * 150.f + FVector(0.f, 0.f, 215.f));
	Torch->SetIntensity(Tune.Number("Models", Shared, "TorchStrength"));
	Limelight->SetRelativeLocation(At + Near * 260.f - Aside * 120.f + FVector(0.f, 0.f, 120.f));
	return At;
}

void ACollapseWorldModel::FurnishRoom(const collapse::Tuning& Tune, const collapse::Simulation& Sim, int32 Room, bool bWalled)
{
	int32 Whose = bWalled ? Sim.Map.Chambers[Room].Who : -1;
	for (const collapse::Unit& Unit : Sim.Units)
	{
		Whose = !bWalled && Unit.Kind == collapse::UnitKind::Boss && Unit.Arena == Room ? Unit.Type : Whose;
	}
	if (Whose < 0)
	{
		return;
	}
	const std::string& Themed = bWalled ? Sim.Cast.Rooms[Whose].Id : Sim.Cast.Bosses[Whose].Id;
	const std::string Section = "Relics." + Themed;
	const FLinearColor Light = CollapseStyle::Colour(Tune, "Models", Section.c_str(), "Light");
	const int32 First = Relic + Relics * (Room % Rooms + (bWalled ? Rooms : 0));
	for (int32 I = 0; I < Relics; ++I)
	{
		Shape(First + I, FString::Printf(TEXT("Relic_%s_%d"), *CollapseStyle::ToFString(Themed), I));
		SculptLook(Tune, First + I, Tune.Number("Models", Shared, "ModelGlow"));
	}
	const collapse::FloorMap& Map = Sim.Map;
	const collapse::Vec Middle = bWalled ? Map.Chambers[Room].Center : Map.Arenas[Room].Center;
	const float Many = Tune.Number("Models", "Relics", "AlongTheWall");
	const float Few = Tune.Number("Models", "Relics", "InTheOpen");
	int32 Next = 0;
	for (int32 Cell = 0; Cell < static_cast<int32>(Map.Cells.size()); ++Cell)
	{
		if ((bWalled ? Map.Cells[Cell].Chamber : Map.Cells[Cell].Arena) != Room || Map.Cells[Cell].Kind != collapse::Tile::Floor)
		{
			continue;
		}
		const collapse::Vec At = Map.CenterOf(Cell);
		// Out of the way of the gate, the way out, and any furniture of theirs.
		bool bClear = (At - Map.Exit).Length() > 2.6f;
		for (const int Gate : bWalled ? std::vector<int>{Map.Chambers[Room].Door} : Map.Arenas[Room].GateCells)
		{
			bClear = bClear && (Gate < 0 || (At - Map.CenterOf(Gate)).Length() > 1.5f);
		}
		for (const collapse::Post& Post : Map.Posts)
		{
			bClear = bClear && (At - Post.Pos).Length() > Post.Radius + 1.3f;
		}
		int32 Wall = -1;
		for (int32 Side = 0; Side < 6 && Wall < 0; ++Side)
		{
			const int32 Beside = Map.Neighbour(Cell, Side);
			Wall = Beside >= 0 && Map.Solid(Beside) ? Side : -1;
		}
		if (!bClear || CellNoise(Cell, 81) > (Wall >= 0 ? Many : Few))
		{
			continue;
		}
		// The big things stand with their backs to the wall, and what lies in the open is small.
		const collapse::Vec Out = Wall >= 0 ? collapse::Hex::SideNormal(Wall) : (At - Middle).Unit();
		const FVector Spot = CollapseStyle::ToWorld(At + (Wall >= 0 ? Out * 0.18f : collapse::Vec{}));
		// The front of a model is its +Y.
		const float Turned = FMath::RadiansToDegrees(FMath::Atan2(-Out.Y, -Out.X)) - 90.f + 50.f * (CellNoise(Cell, 82) - 0.5f);
		const int32 Which = Wall >= 0 ? Next++ % Relics : 1 + CellPick(Cell, 83, 2);
		FRelic& Mine = Lying.Add(Cell);
		Mine.Look = First + Which;
		Mine.Where = FTransform(FRotator(0.f, Turned, 0.f), Spot, FVector(Wall >= 0 ? 0.92f + 0.16f * CellNoise(Cell, 84) : 0.62f));
		Mine.Light = Light;
		Mine.bLit = Wall >= 0 && Which == 0;
	}
}

void ACollapseWorldModel::RaiseGate(const collapse::Tuning& Tune, const collapse::Simulation& Sim)
{
	const bool bRising = Sim.GateFor > 0.f && Sim.GateRoom >= 0;
	if (!bRising && GateRoom < 0)
	{
		return;
	}
	const int32 Room = bRising ? Sim.GateRoom : GateRoom;
	const float Before = bRising && GateRoom < 0 ? 0.f : GateUp;
	GateRoom = Room;
	// The camera gets there first. Then it takes half of the time that is left.
	GateUp = bRising ? FMath::Clamp((1.f - Sim.GateFor / FMath::Max(0.1f, Tune.Number("Gameplay", "Boss", "GateTime")) - 0.3f) / 0.35f, 0.f, 1.f) : 1.f;
	if (Room < static_cast<int32>(Sim.Map.Arenas.size()))
	{
		for (const int Cell : Sim.Map.Arenas[Room].GateCells)
		{
			RemoveCell(Cell);
			DrawCell(Sim.Map, Cell);
			const collapse::Vec At = Sim.Map.CenterOf(Cell);
			if (GateUp > 0.f && GateUp < 1.f)
			{
				Burst(At, 0.1f, Chip, 1, 0.6f);
				Sparks(At, 0.2f, LavaColour, 1, 0.8f);
			}
			else if (Before < 1.f && GateUp >= 1.f)
			{
				Burst(At, 0.1f, Chip, 14, 1.1f);
				Dust(At, 9, 110.f);
				Sparks(At, 0.9f, LavaColour, 10, 1.1f);
			}
		}
	}
	GateRoom = bRising ? Room : -1;
}

void ACollapseWorldModel::BringDown(const collapse::Simulation& Sim)
{
	Roof.Reset();
	RoofClock = 0.f;
	const collapse::Vec Here = Sim.Leader().Pos;
	constexpr float Far = 13.f;
	for (const int Cell : Sim.Map.Near(Here, Far))
	{
		if (!Sim.Map.Solid(Cell))
		{
			// From the edges inwards, and last of all on whoever is in the middle.
			const float Away = (Sim.Map.CenterOf(Cell) - Here).Length() / Far;
			const float When = 0.72f * (1.f - Away) + 0.10f * CellNoise(Cell, 91);
			Roof.Add(FFalling{Sim.Map.CenterOf(Cell), FMath::Min(0.74f, When + 0.06f), 1.25f + 0.35f * CellNoise(Cell, 92), 60.f * static_cast<float>(CellPick(Cell, 93, 6)), false});
		}
	}
}

void ACollapseWorldModel::FollowRoof(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	for (const collapse::Stone& Bit : Sim.Stones)
	{
		// Falls faster and faster, turning as it goes.
		const FVector At = CollapseStyle::ToWorld(Bit.Pos, 0.15f) + FVector(0.f, 0.f, 1500.f * Bit.LandsIn * (0.35f + Bit.LandsIn));
		const float Turn = static_cast<float>(At.Z) * 0.7f + Bit.Pos.X * 50.f;
		Looks[Boulder]->AddInstance(FTransform(FRotator(Turn, Turn * 0.6f, 0.f), At, FVector(0.24f * Bit.Size)));
		if (FMath::FRand() < DeltaSeconds * 30.f)
		{
			Puff(CollapseStyle::ToWorld(Bit.Pos, 2.2f) + Scatter(25.f, 40.f), FVector(0.f, 0.f, -90.f), DustColour, 0.7f, 40.f, 45.f, 0.f, Smoke, true);
		}
	}
	const float Tremor = Sim.State == collapse::Phase::Playing ? Sim.Tremor() : 0.f;
	if (Tremor > 0.f && FMath::FRand() < DeltaSeconds * 34.f * Tremor)
	{
		// Dust and grit shaken loose everywhere.
		const collapse::Vec Near{Sim.Leader().Pos.X + FMath::FRandRange(-8.f, 8.f), Sim.Leader().Pos.Y + FMath::FRandRange(-8.f, 8.f)};
		Burst(Near, 3.f, Chip, 2, 0.35f);
		Puff(CollapseStyle::ToWorld(Near, 2.4f), FVector(0.f, 0.f, -110.f), DustColour, 1.2f, 90.f, 80.f, 0.f, Smoke, true);
	}
	if (RoofClock < 0.f)
	{
		return;
	}
	RoofClock += DeltaSeconds;
	RoofLasts = FMath::Max(0.5f, Tune.Number("Models", "CaveIn", "Lasts"));
	int32 Loud = 0;
	for (FFalling& Slab : Roof)
	{
		const float Left = Slab.LandsAt * RoofLasts - RoofClock;
		if (Left > 0.75f)
		{
			continue;
		}
		const float Height = Left > 0.f ? 1500.f * Left * (0.3f + Left) : 0.f;
		// Each one is a whole tile of rock, so in the end there is nowhere left that is not.
		Looks[Boulder]->AddInstance(FTransform(FRotator(Left > 0.f ? 14.f * FMath::Sin(Left * 9.f) : 0.f, Slab.Turn, 0.f), CollapseStyle::ToWorld(Slab.At) + FVector(0.f, 0.f, Height), FVector(1.f, 1.f, Slab.Tall)));
		if (Left <= 0.f && !Slab.bLanded)
		{
			Slab.bLanded = true;
			if (++Loud <= 6)
			{
				Burst(Slab.At, 0.3f, Chip, 5, 1.1f);
				Dust(Slab.At, 2, 130.f);
			}
		}
	}
}

void ACollapseWorldModel::SeeOff(int32 Unit)
{
	TObjectPtr<ACollapseCharacterModel>* Body = Bodies.Find(Unit);
	if (!Body || !*Body)
	{
		return;
	}
	const FVector At = (*Body)->GetActorLocation();
	for (int32 I = 0; I < 34; ++I)
	{
		Puff(At + Scatter(40.f, 170.f), FVector(0.f, 0.f, FMath::FRandRange(50.f, 200.f)), FLinearColor(1.f, 0.72f, 0.3f) * 1.8f, FMath::FRandRange(0.8f, 1.8f), 18.f, -7.f, 0.f, Soft);
	}
	Puff(At + FVector(0.f, 0.f, 90.f), FVector::ZeroVector, FLinearColor(1.f, 0.72f, 0.3f) * 2.f, 0.7f, 200.f, 260.f, 0.f, Soft);
	(*Body)->Destroy();
	Bodies.Remove(Unit);
}

/** Whether a hero has anything in their hand or on them that came down from above. */
bool ACollapseWorldModel::IsBlessed(const collapse::Simulation& Sim, const collapse::Unit& Hero)
{
	const collapse::HeroSheet& Sheet = Sim.Sheets[Hero.Type];
	const auto Holy = [&Sim](int Item) { return Item >= 0 && Sim.Rules.Gear.Items[Item].Rank == collapse::Tier::God; };
	return Holy(Sheet.InHand(Sim.Rules).Item) || std::any_of(std::begin(Sheet.Worn), std::end(Sheet.Worn), Holy);
}

void ACollapseWorldModel::FollowFurniture(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	using collapse::Furniture;
	const int32 Count = static_cast<int32>(Sim.Map.Posts.size());
	for (int32 I = 0; I < Count; ++I)
	{
		const collapse::Post& Post = Sim.Map.Posts[I];
		if (I >= Furnishings.Num())
		{
			const TCHAR* Model = Post.Kind == Furniture::Sofa ? TEXT("Prop_Sofa") : Post.Kind == Furniture::Telly ? TEXT("Prop_Telly")
				: Post.Kind == Furniture::Fire ? TEXT("Prop_Fire") : Post.Kind == Furniture::Table ? TEXT("Prop_Table")
				: Post.Kind == Furniture::Anvil ? TEXT("Prop_Anvil") : Post.Kind == Furniture::Forge ? TEXT("Prop_Forge") : TEXT("Prop_Bedroll");
			UStaticMeshComponent* Piece = nullptr;
			if (Post.Kind != Furniture::Space)
			{
				Piece = NewObject<UStaticMeshComponent>(this);
				Piece->SetupAttachment(RootComponent);
				Piece->SetMobility(EComponentMobility::Movable);
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->SetStaticMesh(CollapseMesh::Load(Model));
				Piece->SetMaterial(0, CollapseStyle::Sculpted(this, Tune, Tune.Number("Models", Shared, "ModelGlow")));
				// Sculpted facing +Y, like the bodies.
				const float Turn = FMath::RadiansToDegrees(FMath::Atan2(Post.Facing.Y, Post.Facing.X)) - 90.f;
				Piece->SetRelativeTransform(FTransform(FRotator(0.f, Turn, 0.f), CollapseStyle::ToWorld(Post.Pos)));
				Piece->RegisterComponent();
			}
			Furnishings.Add(Piece);
		}
		const bool bSeen = Sim.Map.Cells[Sim.Map.IndexAt(Post.Pos)].Seen;
		if (Furnishings[I])
		{
			Furnishings[I]->SetVisibility(bSeen);
		}
		if (!bSeen)
		{
			continue;
		}
		if (Post.Kind == Furniture::Telly)
		{
			// Something is always on. The light jumps about as the picture changes.
			const float Scene = FMath::Frac(FMath::Sin(FMath::FloorToFloat(Clock * 2.3f) * 12.9898f) * 43758.547f);
			Lamps.Add(FLamp{CollapseStyle::ToWorld(Post.Pos + Post.Facing * 0.7f, 0.8f), FLinearColor(0.35f + 0.3f * Scene, 0.55f, 1.f), 2.f + 1.6f * Scene, 520.f});
		}
		else if (Post.Kind == Furniture::Fire)
		{
			const FLinearColor Flame(1.f, 0.36f, 0.07f);
			const FVector At = CollapseStyle::ToWorld(Post.Pos, 0.3f);
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 50.f), FLinearColor(1.f, 0.5f, 0.18f), 7.f + 1.2f * Flicker, 950.f});
			if (FMath::FRand() < DeltaSeconds * 60.f)
			{
				Puff(At + Scatter(15.f, 6.f), FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(70.f, 130.f)),
					Flame * FMath::FRandRange(0.8f, 1.5f), FMath::FRandRange(0.35f, 0.7f), FMath::FRandRange(34.f, 60.f), -55.f, 0.f, Soft);
			}
			if (FMath::FRand() < DeltaSeconds * 7.f)
			{
				Puff(At, Scatter(35.f, 190.f), Flame * 3.f, FMath::FRandRange(0.8f, 1.8f), 6.f, -2.f, -30.f, Soft);
				Puff(At + FVector(0.f, 0.f, 60.f), FVector(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-12.f, 12.f), 70.f), FLinearColor(0.10f, 0.09f, 0.08f), 1.9f, 50.f, 45.f, 0.f, Smoke);
			}
		}
		else if (Post.Kind == Furniture::Forge)
		{
			// The bellows go in and out by themselves. Nobody has asked.
			const float Breath = 0.5f + 0.5f * FMath::Sin(Clock * 1.7f);
			const FLinearColor Coal(1.f, 0.30f, 0.05f);
			const FVector Mouth = CollapseStyle::ToWorld(Post.Pos + Post.Facing * 0.35f, 0.62f);
			Lamps.Add(FLamp{Mouth + FVector(0.f, 0.f, 20.f), FLinearColor(1.f, 0.42f, 0.12f), 4.f + 3.f * Breath + Flicker, 700.f});
			DrawHaze(Soft, Mouth, FacingCamera, 90.f + 26.f * Breath, Coal * (0.5f + 0.6f * Breath));
			if (FMath::FRand() < DeltaSeconds * (6.f + 16.f * Breath))
			{
				Puff(Mouth, Scatter(30.f, 120.f), Coal * 3.f, FMath::FRandRange(0.6f, 1.4f), 5.f, -2.f, -30.f, Soft);
			}
			if (FMath::FRand() < DeltaSeconds * 5.f)
			{
				Puff(CollapseStyle::ToWorld(Post.Pos, 1.7f), FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-10.f, 10.f), 60.f), FLinearColor(0.10f, 0.09f, 0.08f), 2.2f, 40.f, 45.f, 0.f, Smoke);
			}
		}
		else if (Post.Kind == Furniture::Table)
		{
			const collapse::Vec Along(collapse::Vec{-Post.Facing.Y, Post.Facing.X});
			for (const float Side : {-0.8f, 0.8f})
			{
				Lamps.Add(FLamp{CollapseStyle::ToWorld(Post.Pos + Along * Side + Post.Facing * 0.3f, 1.45f), FLinearColor(1.f, 0.72f, 0.36f), 1.3f, 480.f});
			}
		}
	}
}

void ACollapseWorldModel::ShowItem(const collapse::Tuning& Tune, const collapse::Simulation& Sim, int32 Id, int32 Which, const FVector& At, float Up, float Light)
{
	const collapse::ItemDef* Item = Which >= 0 ? &Sim.Rules.Gear.Items[Which] : nullptr;
	const bool bWeapon = Item && Item->Weapon >= 0;
	TObjectPtr<UStaticMeshComponent>& Body = LootBodies.FindOrAdd(Id);
	if (!Body)
	{
		const FString Model = Which == collapse::Loot::Money ? FString(TEXT("Item_Purse")) : !Item ? FString(TEXT("Item_Map")) : (bWeapon ? TEXT("Weapon_") : TEXT("Item_")) + CollapseStyle::ToFString(Item->Look);
		Body = NewObject<UStaticMeshComponent>(this);
		Body->SetupAttachment(RootComponent);
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetStaticMesh(CollapseMesh::Load(Model));
		Body->SetMaterial(0, CollapseStyle::Sculpted(this, Tune, Tune.Number("Models", Shared, "ModelGlow")));
		Body->RegisterComponent();
	}
	// Hangs there turning, over a pool of light in the colour of its tier.
	Body->SetRelativeTransform(FTransform(FRotator(bWeapon ? 32.f : 0.f, Clock * 80.f, 0.f), At + FVector(0.f, 0.f, Up), FVector(bWeapon ? 0.75f : 1.25f)));
	const FLinearColor Tint = Item ? CollapseStyle::Colour(Tune, "UI", "Colours", collapse::TierName(Item->Rank)) : Which == collapse::Loot::Money ? CollapseStyle::Colour(Tune, "UI", "Colours", "Gold") : ExitColour;
	DrawHaze(Soft, At + FVector(0.f, 0.f, 5.f), FQuat::Identity, 170.f, Tint * 0.7f);
	DrawHaze(Soft, At + FVector(0.f, 0.f, Up), FacingCamera, 130.f + 14.f * FMath::Sin(Clock * 4.f), Tint * 0.45f);
	Lamps.Add(FLamp{At + FVector(0.f, 0.f, Up + 33.f), Tint, Light, 320.f});
}

void ACollapseWorldModel::FollowLoot(const collapse::Tuning& Tune, const collapse::Simulation& Sim)
{
	TSet<int32> Present;
	for (const collapse::Loot& Loot : Sim.Drops)
	{
		// Pops up as it lands.
		Present.Add(Loot.Id);
		const float Hop = Loot.Age < 0.5f ? FMath::Sin(Loot.Age * 2.f * UE_PI) * 60.f : 0.f;
		ShowItem(Tune, Sim, Loot.Id, Loot.Item, CollapseStyle::ToWorld(Loot.Pos), 52.f + 6.f * FMath::Sin(Clock * 2.6f) + Hop, 1.2f);
	}
	for (const collapse::Ware& Ware : Sim.Wares)
	{
		if (!Ware.Sold && Sim.Map.Cells[Sim.Map.IndexAt(Ware.Pos)].Seen)
		{
			// Over the table.
			Present.Add(Ware.Id);
			ShowItem(Tune, Sim, Ware.Id, Ware.Item, CollapseStyle::ToWorld(Ware.Pos, 0.6f), 42.f + 4.f * FMath::Sin(Clock * 2.6f + Ware.Pos.X * 3.f), 0.4f);
		}
	}
	for (auto Entry = LootBodies.CreateIterator(); Entry; ++Entry)
	{
		if (!Present.Contains(Entry.Key()))
		{
			if (Entry.Value())
			{
				Entry.Value()->DestroyComponent();
			}
			Entry.RemoveCurrent();
		}
	}
}

void ACollapseWorldModel::FollowShots(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	for (const collapse::Shot& Shot : Sim.Shots)
	{
		const bool bBig = Shot.Blast > 0.f;
		if (Shot.Look != collapse::ShotLook::Usual)
		{
			// Something that has been thrown, turning over as it goes.
			const float Way = FMath::RadiansToDegrees(FMath::Atan2(Shot.Vel.Y, Shot.Vel.X));
			const bool bBird = Shot.Look == collapse::ShotLook::Penguin;
			const FRotator Over = Shot.Look == collapse::ShotLook::Ticket ? FRotator(0.f, Way + Clock * 900.f, 12.f) : FRotator(Clock * -620.f, Way, 0.f);
			const FVector Middle(0.f, 0.f, bBird ? -28.f : 0.f);
			Looks[bBird ? ThrownBird : Shot.Look == collapse::ShotLook::Ticket ? Ticket : Snowball]->AddInstance(FTransform(Middle) * FTransform(Over, CollapseStyle::ToWorld(Shot.Pos, 0.65f)));
			if (Shot.Look == collapse::ShotLook::Snowball)
			{
				Puff(CollapseStyle::ToWorld(Shot.Pos, 0.6f), Scatter(8.f, 6.f), FLinearColor(0.35f, 0.42f, 0.5f), 0.3f, 14.f, -10.f, 60.f, Soft);
			}
			continue;
		}
		const int32 Look = !Shot.FromHero ? EnemyShot : Shot.Comes ? Returning : !Shot.Magic ? Arrow : bBig ? Fire : Orb;
		const FVector At = CollapseStyle::ToWorld(Shot.Pos, 0.5f);
		const FRotator Way(0.f, FMath::RadiansToDegrees(FMath::Atan2(Shot.Vel.Y, Shot.Vel.X)), 0.f);
		const float Size = Look == Fire ? 1.1f + 0.35f * Shot.Blast : 1.f;
		if (Look == Returning)
		{
			// Laid flat, leaning a little into the turn, and going round its middle.
			const FTransform Flat = FTransform(FVector(5.f, 0.f, -22.f)) * FTransform(FRotator(0.f, 0.f, 90.f));
			Looks[Look]->AddInstance(Flat * FTransform(FRotator(0.f, Clock * SpinsAt, 0.f)) * FTransform(FRotator(0.f, 0.f, 12.f), At + FVector(0.f, 0.f, 30.f)));
			Puff(At + FVector(0.f, 0.f, 30.f), Scatter(6.f, 4.f), FLinearColor(0.5f, 0.34f, 0.2f) * 0.35f, 0.22f, 34.f, -40.f, 0.f, Soft);
		}
		else
		{
			Looks[Look]->AddInstance(FTransform(Way, At, FVector(Size)));
		}
		const bool bSkill = Shot.SkillLook >= 0 && SkillColours.IsValidIndex(Shot.Skill);
		const bool bPlain = Look == Arrow || Look == Returning;
		if (SpellColours.IsValidIndex(Shot.Coated))
		{
			// On fire, or cold enough to smoke.
			const bool bHot = Sim.Rules.Spells[Shot.Coated].Burn > 0.f;
			const FLinearColor Coat = SpellColours[Shot.Coated];
			DrawHaze(Soft, At, FacingCamera, bHot ? 85.f : 70.f, Coat);
			for (float Due = DeltaSeconds * 70.f; Due > 0.f; Due -= 1.f)
			{
				if (FMath::FRand() < Due)
				{
					Puff(At + Scatter(6.f, 6.f), Scatter(14.f, 10.f) + FVector(0.f, 0.f, bHot ? 45.f : -20.f), Coat * FMath::FRandRange(0.9f, 1.6f), bHot ? 0.35f : 0.55f, bHot ? 26.f : 14.f, bHot ? -40.f : -8.f, 0.f, Soft);
				}
			}
			Lamps.Add(FLamp{At, Coat, bHot ? 1.6f : 0.9f, 320.f});
		}
		if (bPlain && !bBig && !bSkill)
		{
			continue;
		}
		if (bSkill)
		{
			// The streak behind it is as grand as the skill.
			const FLinearColor Streak = SkillColours[Shot.Skill];
			const float Grand = static_cast<float>(Shot.SkillLook);
			DrawHaze(Soft, At, FacingCamera, 60.f + 32.f * Grand, Streak * (0.8f + 0.4f * Grand));
			Puff(At, Scatter(10.f, 10.f), Streak * (0.8f + 0.3f * Grand), 0.16f + 0.10f * Grand, 24.f + 12.f * Grand, -30.f, 0.f, Soft);
			Lamps.Add(FLamp{At, Streak, 0.8f + 0.7f * Grand, 280.f + 60.f * Grand});
			if (bPlain && !bBig)
			{
				continue;
			}
		}
		const FLinearColor Tint = SpellColours.IsValidIndex(Shot.Spell) ? SpellColours[Shot.Spell] : Look == Orb ? MagicColour : Look == EnemyShot ? EnemyColour : LavaColour;
		DrawHaze(Soft, At, FacingCamera, 70.f * Size, Tint * 0.8f);
		if (FMath::FRand() < DeltaSeconds * 45.f)
		{
			Puff(At, Scatter(18.f, 20.f), Tint * 1.4f, 0.4f, 20.f * Size, -20.f, 0.f, Soft);
		}
		Lamps.Add(FLamp{At, Tint, 1.f + 0.6f * Shot.Blast, 300.f + 90.f * Shot.Blast});
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		const collapse::Manner Does = Unit.Kind == collapse::UnitKind::Enemy ? Sim.StatsOf(Unit).Does : collapse::Manner::Fights;
		if (Does == collapse::Manner::Burrows && Unit.Hidden && Unit.Awake && Unit.Alive && !Sim.Map.SolidAt(Unit.Pos) && Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen)
		{
			// Something is coming along under the floor.
			const float Shake = FMath::Sin(Clock * 31.f) * 2.f;
			Looks[MoleHill]->AddInstance(FTransform(FRotator(Shake, Clock * 40.f, Shake), CollapseStyle::ToWorld(Unit.Pos), FVector(1.f, 1.f, 0.9f + 0.12f * FMath::Sin(Clock * 13.f))));
			if (FMath::FRand() < DeltaSeconds * 9.f)
			{
				Burst(Unit.Pos, 0.05f, Chip, 1, 0.35f);
			}
		}
		if (Does == collapse::Manner::Boils && Unit.Alive && Unit.Stage == 1 && FMath::FRand() < DeltaSeconds * 40.f)
		{
			const FVector Spout = CollapseStyle::ToWorld(Unit.Pos + Unit.Facing * 0.42f, 0.55f);
			Puff(Spout, FVector(Unit.Facing.X * 90.f, Unit.Facing.Y * 90.f, 130.f), FLinearColor(0.5f, 0.5f, 0.54f), 0.6f, 16.f, 50.f, 0.f, Smoke, true);
		}
	}
	if (Sim.GoldFireFor > 0.f && FMath::FRand() < DeltaSeconds * 40.f)
	{
		// In your pocket.
		Puff(CollapseStyle::ToWorld(Sim.Leader().Pos, 0.5f) + Scatter(12.f, 8.f), FVector(0.f, 0.f, 90.f), FLinearColor(1.5f, 0.7f, 0.1f), 0.4f, 16.f, -20.f, 0.f, Soft);
	}
	for (const collapse::Chamber& Room : Sim.Map.Chambers)
	{
		// A light on every front door that is still shut, in the colour of what it takes to open it.
		const collapse::Cell& Door = Sim.Map.Cells[Room.Door];
		if (Door.Kind != collapse::Tile::Brick || !Door.Seen)
		{
			continue;
		}
		const bool bMagic = Room.Way == collapse::WayIn::Magic;
		const FLinearColor Shade = bMagic ? FLinearColor(0.16f, 0.42f, 1.3f) : Room.Way == collapse::WayIn::Lock ? FLinearColor(1.2f, 0.66f, 0.12f) : FLinearColor(0.25f, 1.05f, 0.4f);
		const FVector At = CollapseStyle::ToWorld(Sim.Map.CenterOf(Room.Door) + Room.Front * 0.62f, 0.95f);
		const float Beat = 1.f + 0.18f * FMath::Sin(Clock * (bMagic ? 3.2f : 2.f));
		DrawHaze(Soft, At, FacingCamera, 130.f * Beat, Shade * 0.5f);
		Lamps.Add(FLamp{At, Shade, 1.3f * Beat, 360.f});
		if (bMagic && FMath::FRand() < DeltaSeconds * 14.f)
		{
			Puff(At + Scatter(34.f, 50.f), FVector(0.f, 0.f, 40.f), Shade, 0.8f, 10.f, -6.f, 0.f, Soft);
		}
	}
	for (const collapse::Strike& Strike : Sim.Strikes)
	{
		const collapse::SpellDef& Spell = Sim.Rules.Spells[Strike.Spell];
		if (Spell.Kind == collapse::SpellKind::Storm || Strike.LandsIn > 0.8f)
		{
			continue;
		}
		// Comes down out of the dark, a little from one side.
		const FLinearColor Colour = SpellColours[Strike.Spell];
		const float Size = 0.55f + 0.55f * Spell.Radius;
		const FVector At = CollapseStyle::ToWorld(Strike.Pos, 0.2f) + FVector(-260.f, 120.f, 900.f) * Strike.LandsIn;
		Looks[Spell.Chill > 0.f ? Orb : Fire]->AddInstance(FTransform(FRotator(-70.f, -25.f, 0.f), At, FVector(Size)));
		DrawHaze(Soft, At, FacingCamera, 90.f * Size, Colour);
		Puff(At, Scatter(12.f, 10.f), Colour * 1.3f, 0.35f, 34.f * Size, -40.f, 0.f, Soft);
		DrawHaze(Ring, CollapseStyle::ToWorld(Strike.Pos, 0.04f), FQuat::Identity, Spell.Radius * 2.f * CollapseStyle::Block, Colour * 0.5f);
		Lamps.Add(FLamp{At, Colour, 1.f + Size, 300.f + 160.f * Size});
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		// What spells are doing to people.
		const FVector At = CollapseStyle::ToWorld(Unit.Pos, 0.05f);
		if (Unit.Alive && Unit.MarkedFor > 0.f && !Unit.Hidden)
		{
			// Hangs over the rock, so it can be seen from anywhere.
			DrawHaze(Ring, At + FVector(0.f, 0.f, 190.f), FacingCamera, 60.f, FLinearColor(1.8f, 0.35f, 0.1f));
			DrawHaze(Soft, At + FVector(0.f, 0.f, 190.f), FacingCamera, 90.f, FLinearColor(0.9f, 0.15f, 0.05f));
		}
		if (Unit.Alive && Unit.FrozenFor > 0.f && Unit.Kind != collapse::UnitKind::Hero)
		{
			DrawHaze(Soft, At + FVector(0.f, 0.f, 50.f), FacingCamera, 150.f, FLinearColor(0.35f, 0.85f, 1.3f));
		}
		if (Unit.Alive && Unit.ChillFor > 0.f && Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen)
		{
			DrawHaze(Soft, At + FVector(0.f, 0.f, 45.f), FacingCamera, 110.f, FLinearColor(0.16f, 0.45f, 0.7f));
		}
		if (Unit.Alive && Unit.BurnFor > 0.f && Unit.Kind == collapse::UnitKind::Hero)
		{
			// Flames off the legs and back, and smoke over the lot.
			const FLinearColor Flame(1.f, 0.36f, 0.07f);
			DrawHaze(Soft, At + FVector(0.f, 0.f, 60.f), FacingCamera, 150.f, Flame * 0.5f);
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 80.f), FLinearColor(1.f, 0.45f, 0.14f), 4.f + 1.5f * FMath::Sin(Clock * 23.f) * FMath::Sin(Clock * 9.f), 600.f});
			for (float Due = DeltaSeconds * 90.f; Due > 0.f; Due -= 1.f)
			{
				if (FMath::FRand() < Due)
				{
					Puff(At + FVector(FMath::FRandRange(-24.f, 24.f), FMath::FRandRange(-24.f, 24.f), FMath::FRandRange(5.f, 110.f)),
						FVector(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(90.f, 170.f)),
						Flame * FMath::FRandRange(0.9f, 1.7f), FMath::FRandRange(0.25f, 0.5f), FMath::FRandRange(24.f, 46.f), -60.f, 0.f, Soft);
				}
			}
			if (FMath::FRand() < DeltaSeconds * 12.f)
			{
				Puff(At + FVector(0.f, 0.f, 90.f), Scatter(45.f, 210.f), Flame * 3.f, FMath::FRandRange(0.6f, 1.3f), 6.f, -3.f, -30.f, Soft);
				Puff(At + FVector(0.f, 0.f, 140.f), FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-14.f, 14.f), 80.f), FLinearColor(0.10f, 0.09f, 0.08f), 1.4f, 40.f, 50.f, 0.f, Smoke);
			}
		}
		if (Unit.Alive && Unit.Dozing && Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen && FMath::FRand() < DeltaSeconds * 1.1f)
		{
			// Breath, on a cold night.
			Puff(At + FVector(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), 70.f), FVector(FMath::FRandRange(-6.f, 6.f), 14.f, 42.f), FLinearColor(0.35f, 0.38f, 0.45f), 1.8f, 16.f, 22.f, 0.f, Smoke, true);
		}
		if (Unit.Alive && Unit.Trait >= 0 && !Unit.Dozing && Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen)
		{
			// Something is the matter with the one in charge, and it shows.
			const collapse::TraitDef& Trait = Sim.Cast.Traits[Unit.Trait];
			const FLinearColor Odd = Trait.Burn > 0.f ? FLinearColor(1.f, 0.36f, 0.07f) : Trait.Chill > 0.f ? FLinearColor(0.3f, 0.75f, 1.2f) : Trait.Burst > 0.f ? FLinearColor(0.45f, 0.85f, 0.15f) : Trait.Drain > 0.f ? FLinearColor(0.9f, 0.1f, 0.3f) : FLinearColor(0.9f, 0.7f, 0.25f);
			DrawHaze(Ring, At, FQuat::Identity, 120.f * Trait.Size * (1.f + 0.06f * FMath::Sin(Clock * 4.f)), Odd * (0.55f + 0.12f * FMath::Min(Unit.Heat, 6.f)));
			if ((Trait.Burn > 0.f || Trait.Burst > 0.f || Trait.Chill > 0.f) && FMath::FRand() < DeltaSeconds * 22.f)
			{
				Puff(At + FVector(FMath::FRandRange(-26.f, 26.f), FMath::FRandRange(-26.f, 26.f), FMath::FRandRange(15.f, 90.f)), FVector(0.f, 0.f, FMath::FRandRange(40.f, 110.f)), Odd * 0.9f, 0.6f, 28.f, Trait.Burst > 0.f ? 20.f : -30.f, 0.f, Soft);
			}
		}
		if (Unit.Guest >= 0)
		{
			// They have all been given a halo. There was some discussion about it.
			const float Top = Tune.Number("Models", "Character." + Sim.StatsOf(Unit).Id, "Height") * Unit.Size;
			const FVector Over = CollapseStyle::ToWorld(Unit.Pos, Top + 0.12f + 0.03f * FMath::Sin(Clock * 1.9f + static_cast<float>(Unit.Id)));
			DrawHaze(Ring, Over, FQuat::Identity, 46.f + 22.f * Sim.StatsOf(Unit).Radius * Unit.Size, FLinearColor(1.f, 0.82f, 0.35f) * 1.5f);
			DrawHaze(Soft, At + FVector(0.f, 0.f, 6.f), FQuat::Identity, 150.f, FLinearColor(0.25f, 0.45f, 0.75f) * 0.45f);
			Lamps.Add(FLamp{Over + FVector(0.f, 0.f, 25.f), FLinearColor(0.65f, 0.80f, 1.f), 1.4f, 300.f});
			if (FMath::FRand() < DeltaSeconds * 4.f)
			{
				Puff(At + FVector(FMath::FRandRange(-28.f, 28.f), FMath::FRandRange(-28.f, 28.f), 10.f), FVector(0.f, 0.f, 45.f), FLinearColor(0.30f, 0.45f, 0.70f) * 0.7f, 1.6f, 22.f, 12.f, 0.f, Soft);
			}
		}
		if (Unit.Alive && Unit.Kind == collapse::UnitKind::Hero && Unit.Type != Sim.Controlled && Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen)
		{
			// Everybody has brought a torch.
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 150.f), CollapseStyle::Colour(Tune, "Models", Shared, "TorchColour"), 5.f, 700.f});
		}
		if (Sim.Together && Unit.Kind == collapse::UnitKind::Hero && !Unit.Away && (Unit.Type == Sim.Controlled || Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen))
		{
			// Whose feet these are.
			const FLinearColor Own = CollapseStyle::OfPlayer(Tune, Unit.Type);
			DrawHaze(Ring, At + FVector(0.f, 0.f, 3.f), FQuat::Identity, Unit.Alive ? 92.f : 120.f + 10.f * FMath::Sin(Clock * 3.f), Own * (Unit.Alive ? 0.35f : 0.7f));
			if (Unit.Helped > 0.f)
			{
				// It closes in on them until they are up.
				const float Share = FMath::Clamp(Unit.Helped / FMath::Max(0.1f, Tune.Number("Gameplay", "Together", "RescueTime")), 0.f, 1.f);
				DrawHaze(Ring, At + FVector(0.f, 0.f, 6.f), FQuat::Identity, FMath::Lerp(330.f, 110.f, Share), FLinearColor(0.35f, 1.2f, 0.55f) * (0.6f + 0.6f * Share));
				Lamps.Add(FLamp{At + FVector(0.f, 0.f, 60.f), FLinearColor(0.4f, 1.f, 0.55f), 1.f + 3.f * Share, 420.f});
				if (FMath::FRand() < DeltaSeconds * (8.f + 24.f * Share))
				{
					Puff(At + FVector(FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(-45.f, 45.f), 5.f), FVector(0.f, 0.f, 90.f), FLinearColor(0.35f, 1.2f, 0.55f) * 1.6f, 0.9f, 9.f, -3.f, 0.f, Soft);
				}
			}
		}
		if (Unit.Alive && Unit.Kind == collapse::UnitKind::Hero && IsBlessed(Sim, Unit))
		{
			// Whatever it is, it is not from here.
			const FLinearColor Holy = CollapseStyle::Colour(Tune, "UI", "Colours", collapse::TierName(collapse::Tier::God));
			const float Beat = 0.5f + 0.5f * FMath::Sin(Clock * 3.2f);
			DrawHaze(Ring, At + FVector(0.f, 0.f, 4.f), FQuat::Identity, 135.f + 22.f * Beat, Holy * (0.5f + 0.4f * Beat));
			DrawHaze(Soft, At + FVector(0.f, 0.f, 55.f), FacingCamera, 170.f, Holy * (0.14f + 0.10f * Beat));
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 70.f), Holy, 1.6f + 1.2f * Beat, 380.f});
			if (FMath::FRand() < DeltaSeconds * 16.f)
			{
				Puff(At + FVector(FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(5.f, 60.f)), FVector(0.f, 0.f, FMath::FRandRange(50.f, 120.f)), Holy * 2.4f, FMath::FRandRange(0.6f, 1.2f), 7.f, -3.f, 0.f, Soft);
			}
		}
		if (Unit.SafeFor > 0.f || Unit.ShieldLeft > 0.f)
		{
			const FLinearColor Colour = Unit.SafeFor > 0.f ? FLinearColor(1.1f, 0.75f, 0.2f) : FLinearColor(0.2f, 0.5f, 1.2f);
			const float Beat = 1.f + 0.05f * FMath::Sin(Clock * 6.f);
			DrawHaze(Ring, At, FQuat::Identity, 125.f * Beat, Colour);
			DrawHaze(Ring, At + FVector(0.f, 0.f, 75.f), FacingCamera, 185.f * Beat, Colour * 0.8f);
			DrawHaze(Soft, At + FVector(0.f, 0.f, 75.f), FacingCamera, 200.f, Colour * 0.22f);
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 80.f), Colour, 1.2f, 340.f});
		}
		if (Unit.Alive && Unit.BurnFor > 0.f && Unit.Kind != collapse::UnitKind::Hero && !Unit.Hidden)
		{
			DrawHaze(Soft, At + FVector(0.f, 0.f, 45.f), FacingCamera, 120.f, FLinearColor(0.6f, 0.2f, 0.04f));
			for (float Due = DeltaSeconds * 40.f; Due > 0.f; Due -= 1.f)
			{
				if (FMath::FRand() < Due)
				{
					Puff(At + FVector(FMath::FRandRange(-22.f, 22.f), FMath::FRandRange(-22.f, 22.f), FMath::FRandRange(10.f, 70.f)), FVector(0.f, 0.f, FMath::FRandRange(70.f, 140.f)),
						FLinearColor(1.f, 0.36f, 0.07f) * FMath::FRandRange(0.8f, 1.5f), FMath::FRandRange(0.25f, 0.45f), FMath::FRandRange(18.f, 34.f), -50.f, 0.f, Soft);
				}
			}
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 60.f), FLinearColor(1.f, 0.45f, 0.14f), 1.4f, 380.f});
		}
		if (Unit.Alive && Unit.ArrowsFor > 0.f && SpellColours.IsValidIndex(Unit.Arrows) && FMath::FRand() < DeltaSeconds * 25.f)
		{
			// At the bow, for as long as it lasts.
			Puff(CollapseStyle::ToWorld(Unit.Pos + Unit.Facing * 0.35f, 0.75f) + Scatter(10.f, 14.f), FVector(0.f, 0.f, 35.f), SpellColours[Unit.Arrows], 0.4f, 16.f, -20.f, 0.f, Soft);
		}
		if (Unit.HasteFor > 0.f && FMath::FRand() < DeltaSeconds * 30.f)
		{
			Puff(At + Scatter(20.f, 40.f), FVector(0.f, 0.f, 15.f), FLinearColor(0.4f, 0.9f, 0.2f), 0.5f, 22.f, -20.f, 0.f, Soft);
		}
	}
	for (const collapse::Patch& Patch : Sim.Patches)
	{
		const FVector At = CollapseStyle::ToWorld(Patch.Pos, 0.05f);
		const float Wide = Patch.Radius * 2.f * CollapseStyle::Block;
		const bool bThere = Patch.Wait <= 0.f;
		const float Strong = bThere ? FMath::Clamp(Patch.Life / 0.8f, 0.f, 1.f) : 0.f;
		if (Patch.Kind == collapse::PatchKind::Line)
		{
			// Double yellow lines.
			const collapse::Vec Side{-Patch.Way.Y, Patch.Way.X};
			for (const float Which : {-0.17f, 0.17f})
			{
				for (const float Along : {-0.28f, 0.f, 0.28f})
				{
					DrawHaze(Soft, CollapseStyle::ToWorld(Patch.Pos + Side * Which + Patch.Way * Along, 0.05f), FQuat::Identity, 34.f, FLinearColor(1.5f, 1.05f, 0.05f) * (bThere ? 0.35f + 0.65f * Strong : 0.25f));
				}
			}
			continue;
		}
		if (Patch.Kind == collapse::PatchKind::Web)
		{
			const FLinearColor Silk(0.55f, 0.56f, 0.62f);
			// On its way down it is only a ring. Each one lies its own way round.
			if (!bThere)
			{
				DrawHaze(Ring, At, FQuat::Identity, Wide, Silk * 0.35f);
				continue;
			}
			DrawHaze(Cobweb, At, FRotator(0.f, static_cast<float>(At.X) * 3.7f + static_cast<float>(At.Y) * 2.3f, 0.f).Quaternion(), Wide * 1.15f, Silk * (1.2f * Strong));
			DrawHaze(Soft, At, FQuat::Identity, Wide * 1.1f, Silk * (0.16f * Strong));
			continue;
		}
		const FLinearColor Coals(1.5f, 0.30f, 0.04f);
		if (!bThere)
		{
			// Coming down.
			DrawHaze(Ring, At, FQuat::Identity, Wide, Coals * 0.8f);
			const FVector Falling = At + FVector(0.f, 0.f, 900.f * Patch.Wait);
			Looks[Fire]->AddInstance(FTransform(FRotator(-90.f, 0.f, 0.f), Falling, FVector(0.6f)));
			DrawHaze(Soft, Falling, FacingCamera, 70.f, Coals);
			continue;
		}
		DrawHaze(Soft, At, FQuat::Identity, Wide * 1.35f, Coals * (0.7f + 0.12f * FMath::Sin(Clock * 9.f + static_cast<float>(At.X))) * Strong);
		Lamps.Add(FLamp{At + FVector(0.f, 0.f, 45.f), FLinearColor(1.f, 0.4f, 0.1f), 1.6f * Strong, 330.f});
		if (FMath::FRand() < DeltaSeconds * 26.f * Strong)
		{
			const FVector Spread = Scatter(Patch.Radius * 60.f, 0.f);
			Puff(At + FVector(Spread.X, Spread.Y, 8.f), FVector(0.f, 0.f, FMath::FRandRange(60.f, 130.f)), Coals * 0.8f, 0.45f, 38.f, -50.f, 0.f, Soft);
		}
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (!Unit.Alive || Unit.ArmsOut <= 0.05f)
		{
			continue;
		}
		const int32 Arms = FMath::Max(1, Unit.Arms);
		for (int32 I = 0; I < Arms; ++I)
		{
			const float Angle = Unit.Spin + UE_TWO_PI * static_cast<float>(I) / static_cast<float>(Arms);
			const collapse::Vec Along{FMath::Cos(Angle), FMath::Sin(Angle)};
			for (float Out = 0.7f; Out < Unit.ArmsOut; Out += 0.42f)
			{
				const collapse::Vec Spot = Unit.Pos + Along * Out;
				if (Sim.Map.SolidAt(Spot))
				{
					break;
				}
				const FVector At = CollapseStyle::ToWorld(Spot, 0.35f + 0.06f * FMath::Sin(Clock * 14.f + 2.f * Out));
				DrawHaze(Soft, At, FacingCamera, 78.f + 14.f * FMath::Sin(Clock * 17.f + 3.f * Out), FLinearColor(1.4f, 0.42f, 0.06f) * 0.8f);
				DrawHaze(Soft, CollapseStyle::ToWorld(Spot, 0.04f), FQuat::Identity, 62.f, FLinearColor(1.5f, 0.16f, 0.03f) * 0.7f);
				if (FMath::FRand() < DeltaSeconds * 9.f)
				{
					Puff(At, FVector(-Along.Y * 60.f, Along.X * 60.f, 90.f), FLinearColor(1.f, 0.36f, 0.07f), 0.4f, 34.f, -50.f, 0.f, Soft);
				}
			}
			Lamps.Add(FLamp{CollapseStyle::ToWorld(Unit.Pos + Along * (0.55f * Unit.ArmsOut), 0.7f), FLinearColor(1.f, 0.42f, 0.1f), 3.f, 620.f});
		}
	}
	for (const collapse::Slam& Slam : Sim.Slams)
	{
		if (Slam.LandsIn > Slam.Windup)
		{
			continue; // not its turn yet
		}
		const float Wide = Slam.Radius * 2.f * CollapseStyle::Block;
		const float Grown = FMath::Clamp(1.f - Slam.LandsIn / Slam.Windup, 0.f, 1.f);
		const FVector At = CollapseStyle::ToWorld(Slam.Pos, 0.04f);
		if (Slam.Inner > 0.f)
		{
			// A band of the floor, with nothing in the middle.
			DrawHaze(Ring, At, FQuat::Identity, Wide, FLinearColor(1.6f, 0.10f, 0.05f) * (0.45f + 0.75f * Grown));
			DrawHaze(Ring, At, FQuat::Identity, Slam.Inner * 2.f * CollapseStyle::Block, FLinearColor(1.6f, 0.10f, 0.05f) * (0.45f + 0.75f * Grown));
			const float Mid = 0.5f * (Slam.Inner + Slam.Radius);
			const float Across = (Slam.Radius - Slam.Inner) * CollapseStyle::Block * 1.5f;
			const int32 Many = FMath::CeilToInt32(UE_TWO_PI * Mid / (0.55f * (Slam.Radius - Slam.Inner)));
			for (int32 I = 0; I < Many; ++I)
			{
				const float Angle = UE_TWO_PI * static_cast<float>(I) / static_cast<float>(Many);
				const collapse::Vec Spot = Slam.Pos + collapse::Vec{FMath::Cos(Angle), FMath::Sin(Angle)} * Mid;
				if (!Sim.Map.SolidAt(Spot))
				{
					DrawHaze(Soft, CollapseStyle::ToWorld(Spot, 0.06f), FQuat::Identity, Across * (0.3f + 0.7f * Grown), FLinearColor(1.2f, 0.10f, 0.03f) * (0.15f + 0.6f * Grown));
				}
			}
			continue;
		}
		DrawHaze(Ring, At, FQuat::Identity, Wide, FLinearColor(1.6f, 0.10f, 0.05f) * (0.45f + 0.75f * Grown));
		DrawHaze(Soft, At + FVector(0.f, 0.f, 2.f), FQuat::Identity, Wide * 1.25f * Grown, FLinearColor(1.8f, 0.16f, 0.05f));
	}
	if (Sim.FightIn() > 0.f)
	{
		// A wall of blue light across the way out, until the real gate comes up.
		const FLinearColor Blue(0.10f, 0.42f, 1.5f);
		const collapse::Arena& Room = Sim.Map.Arenas[Sim.Map.ArenaAt(Sim.Leader().Pos)];
		for (const int Cell : Room.GateCells)
		{
			const FVector At = CollapseStyle::ToWorld(Sim.Map.CenterOf(Cell));
			const float Wave = 0.8f + 0.2f * FMath::Sin(Clock * 5.f + static_cast<float>(Cell) * 1.7f);
			DrawHaze(Soft, At + FVector(0.f, 0.f, 3.f), FQuat::Identity, 170.f, Blue * (0.9f * Wave));
			for (int32 Up = 0; Up < 4; ++Up)
			{
				DrawHaze(Soft, At + FVector(0.f, 0.f, 25.f + 45.f * static_cast<float>(Up)), FacingCamera, 165.f, Blue * (0.62f * Wave * (1.f - 0.16f * static_cast<float>(Up))));
			}
			DrawHaze(Ring, At + FVector(0.f, 0.f, 80.f), FacingCamera, 135.f * (0.95f + 0.1f * Wave), Blue * 0.55f);
			Lamps.Add(FLamp{At + FVector(0.f, 0.f, 70.f), Blue, 1.4f, 420.f});
			if (FMath::FRand() < DeltaSeconds * 10.f)
			{
				Puff(At + Scatter(45.f, 10.f), FVector(0.f, 0.f, FMath::FRandRange(70.f, 160.f)), Blue * 2.f, 1.f, 9.f, -4.f, 0.f, Soft);
			}
		}
	}
	if (Sim.ExitOpen() && Sim.Map.Cells[Sim.Map.IndexAt(Sim.Map.Exit)].Seen)
	{
		// The way out turns inside its arch.
		const FVector At = CollapseStyle::ToWorld(Sim.Map.Exit, 0.72f * DoorScale);
		const FQuat Facing = FRotationMatrix::MakeFromZ(FVector(-1.f, -1.f, 0.f)).ToQuat();
		DrawHaze(Portal, At, Facing, 132.f * DoorScale, ExitColour * (1.7f + 0.3f * FMath::Sin(Clock * 3.f)));
		DrawHaze(Soft, At, FacingCamera, 260.f, ExitColour * 0.35f);
		Lamps.Add(FLamp{At + FVector(-40.f, -40.f, 10.f), ExitColour, 3.f, 620.f});
		if (FMath::FRand() < DeltaSeconds * 14.f)
		{
			Puff(At + Scatter(45.f, 20.f) - FVector(0.f, 0.f, 60.f), FVector(0.f, 0.f, 70.f), ExitColour * 2.f, 1.2f, 9.f, -4.f, 0.f, Soft);
		}
	}
}

void ACollapseWorldModel::PlaceLamps(const collapse::Simulation& Sim)
{
	const FVector Here = CollapseStyle::ToWorld(Sim.Leader().Pos);
	constexpr double Far = 1500.0;
	for (const auto& Entry : CellLamps)
	{
		if (FVector::DistSquared(Entry.Value.Pos, Here) < Far * Far)
		{
			Lamps.Add(Entry.Value);
		}
	}
	Lamps.Sort([&Here](const FLamp& A, const FLamp& B)
	{
		return FVector::DistSquared(A.Pos, Here) / FMath::Max(A.Strength, 0.1f) < FVector::DistSquared(B.Pos, Here) / FMath::Max(B.Strength, 0.1f);
	});
	for (int32 I = 0; I < LampLights.Num(); ++I)
	{
		const bool bOn = I < FMath::Min(Lamps.Num(), LampCount);
		LampLights[I]->SetVisibility(bOn);
		if (bOn)
		{
			const FLamp& Lamp = Lamps[I];
			// Dimmer towards the edge, so none of them pops on or off.
			const float Fade = FMath::Clamp(2.f - 2.f * static_cast<float>(FVector::Dist(Lamp.Pos, Here) / Far), 0.f, 1.f);
			LampLights[I]->SetRelativeLocation(Lamp.Pos);
			LampLights[I]->SetLightColor(Lamp.Colour);
			LampLights[I]->SetIntensity(Lamp.Strength * LampPower * Fade * (1.f + 0.12f * FMath::Sin(Clock * 5.f + static_cast<float>(Lamp.Pos.X))));
			LampLights[I]->SetAttenuationRadius(Lamp.Reach);
		}
	}
}

void ACollapseWorldModel::Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const std::vector<int>& ChangedCells,
	const std::vector<collapse::Event>& Events, int32 HighlightCell, float DeltaSeconds)
{
	if (Pieces.Num() == 0)
	{
		return;
	}
	for (const int Cell : ChangedCells)
	{
		RemoveCell(Cell);
		DrawCell(Sim.Map, Cell);
	}
	for (int32 Look = FirstMoving; Look < LookCount; ++Look)
	{
		Looks[Look]->ClearInstances();
	}
	Clock += DeltaSeconds;
	Lamps.Reset();
	RaiseGate(Tune, Sim);
	for (const collapse::Event& Event : Events)
	{
		if (Event.Kind == collapse::EventKind::Shattered)
		{
			// Nothing left to lie there.
			TObjectPtr<ACollapseCharacterModel> Gone;
			if (Bodies.RemoveAndCopyValue(Event.Amount, Gone) && Gone)
			{
				Gone->Destroy();
			}
		}
		if (Event.Kind == collapse::EventKind::WentHome)
		{
			SeeOff(Event.Amount);
		}
	}
	ShowRoofs(Tune, Sim, DeltaSeconds);
	FollowFurniture(Tune, Sim, DeltaSeconds);
	FollowUnits(Tune, Sim, DeltaSeconds);
	FollowTorch(Tune, Sim, DeltaSeconds);
	FollowLoot(Tune, Sim);
	FollowShots(Tune, Sim, DeltaSeconds);
	ShowEvents(Sim, Events);
	FollowRoof(Tune, Sim, DeltaSeconds);
	FollowAir(Sim, DeltaSeconds);
	PlaceLamps(Sim);
	if (HighlightCell >= 0)
	{
		// A thin edge along each side of the block under the cursor.
		const FVector Top = CollapseStyle::ToWorld(Sim.Map.CenterOf(HighlightCell), 1.2f);
		for (int32 Side = 0; Side < 6; ++Side)
		{
			const collapse::Vec Out = collapse::Hex::SideNormal(Side) * (collapse::Hex::Width * 0.49f * CollapseStyle::Block);
			Looks[Highlight]->AddInstance(FTransform(FRotator(0.f, 60.f * static_cast<float>(Side), 0.f), Top + FVector(Out.X, Out.Y, 0.f),
				FVector(4.f, collapse::Hex::Side * CollapseStyle::Block, 4.f) / CollapseStyle::Block));
		}
	}
}
