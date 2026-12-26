#include "Models/CollapseWorldModel.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MapDesign/Hex.h"
#include "Models/CollapseCharacterModel.h"
#include "Models/CollapseHexMesh.h"
#include "Models/CollapseStyle.h"

namespace
{
	/** The same number from 0 to 1 for a cell every time, so blocks do not change shape when redrawn. */
	float CellNoise(int32 Cell, int32 Salt)
	{
		uint32 H = static_cast<uint32>(Cell) * 374761393u + static_cast<uint32>(Salt) * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 65535.f;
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
	Torch->SetIntensityUnits(ELightUnits::Candelas);
	Torch->SetCastShadows(true);

	ExitLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ExitLight"));
	ExitLight->SetupAttachment(RootComponent);
	ExitLight->SetMobility(EComponentMobility::Movable);
	ExitLight->SetIntensityUnits(ELightUnits::Candelas);
	ExitLight->SetCastShadows(false);
}

void ACollapseWorldModel::AddLook(int32 Look, UStaticMesh* Shape, bool bShadow)
{
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetStaticMesh(Shape);
	Mesh->SetCastShadow(bShadow);
	Mesh->RegisterComponent();
	Looks[Look] = Mesh;
}

void ACollapseWorldModel::PaintLook(const collapse::Tuning& Tune, int32 Look, const FLinearColor& Colour, float Glow)
{
	Looks[Look]->SetMaterial(0, CollapseStyle::Paint(this, Tune, Colour, Glow));
}

void ACollapseWorldModel::TextureLook(const collapse::Tuning& Tune, int32 Look, const char* Theme, const char* Shade, const char* TextureKey)
{
	const FLinearColor Tint = CollapseStyle::Colour(Tune, "Models", Theme, Shade);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *CollapseStyle::Text(Tune, "Models", "Material", "Rock"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		// Playing from the editor before PackageWindows.bat has made the material: plain dark colours.
		PaintLook(Tune, Look, Tint * 0.05f);
		return;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
	Material->SetVectorParameterValue(TEXT("Color"), Tint);
	Material->SetScalarParameterValue(TEXT("TextureSize"), Tune.Number("Models", "Material", "TextureSize") * CollapseStyle::Block);
	Material->SetScalarParameterValue(TEXT("Bumpiness"), Tune.Number("Models", Theme, "Bumpiness"));
	Material->SetScalarParameterValue(TEXT("Roughness"), Tune.Number("Models", Theme, "Roughness"));
	const FString Name = CollapseStyle::Text(Tune, "Models", Theme, TextureKey);
	const FString Files[2] = {Name, Name + TEXT("_N")};
	const FName Slots[2] = {TEXT("Surface"), TEXT("Bumps")};
	for (int32 I = 0; I < 2; ++I)
	{
		TObjectPtr<UTexture2D>& Picture = Pictures.FindOrAdd(Files[I]);
		if (!Picture)
		{
			Picture = CollapseStyle::LoadPicture(Files[I]);
		}
		if (Picture)
		{
			Material->SetTextureParameterValue(Slots[I], Picture);
		}
	}
	Looks[Look]->SetMaterial(0, Material);
}

void ACollapseWorldModel::Clear()
{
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
	for (ACollapseCharacterModel* Corpse : Corpses)
	{
		if (IsValid(Corpse))
		{
			Corpse->Destroy();
		}
	}
	Corpses.Empty();
	Pieces.Empty();
	Rubble.Empty();
	Torch->SetVisibility(false);
	ExitLight->SetVisibility(false);
}

void ACollapseWorldModel::ShowFloor(const collapse::Tuning& Tune, const collapse::Simulation& Sim)
{
	if (Looks.Num() == 0)
	{
		Looks.SetNum(LookCount);
		using CollapseStyle::Shape;
		// Three differently broken blocks, turned six ways, and two shades of floor tile.
		AddLook(Rock, CollapseHexMesh::Make(this, 11, 0.03f, 1.f), true);
		AddLook(RockAlt, CollapseHexMesh::Make(this, 22, 0.03f, 1.f), true);
		AddLook(RockThird, CollapseHexMesh::Make(this, 33, 0.03f, 1.f), true);
		UStaticMesh* Tile = CollapseHexMesh::Make(this, 1, 0.04f, 0.f);
		AddLook(Ground, Tile, false);
		AddLook(GroundAlt, Tile, false);
		AddLook(Bedrock, CollapseHexMesh::Make(this, 44, 0.02f, 0.6f), true);
		UStaticMesh* Plain = CollapseHexMesh::Make(this, 1, 0.f, 0.f);
		AddLook(Unseen, Plain, false);
		AddLook(Lava, Plain, false);
		for (const int32 Look : {GoldBit, GateBar, ExitGate, Highlight, Chip, GoldChip, GemChip})
		{
			AddLook(Look, Shape(TEXT("Cube")), Look != Highlight && Look != ExitGate);
		}
		AddLook(GemBit, Shape(TEXT("Cone")), true);
		AddLook(SlamMark, Shape(TEXT("Cylinder")), false);
		AddLook(SlamFill, Shape(TEXT("Cylinder")), false);
		AddLook(HeroShot, Shape(TEXT("Sphere")), false);
		AddLook(MagicShot, Shape(TEXT("Sphere")), false);
		AddLook(EnemyShot, Shape(TEXT("Sphere")), false);
		for (int32 Look = LootCommon; Look <= LootMap; ++Look)
		{
			AddLook(Look, Shape(TEXT("Cube")), false);
		}
	}
	Clear();

	const std::string Section = std::string("World.") + collapse::BiomeName(Sim.Plan.Theme);
	const char* Theme = Section.c_str();
	const char* Shared = "World.Shared";
	const auto Pick = [&Tune](const char* Where, const char* Key) { return CollapseStyle::Colour(Tune, "Models", Where, Key); };
	const float ShotGlow = Tune.Number("Models", Shared, "ShotGlow");
	const float SlamGlow = Tune.Number("Models", Shared, "SlamGlow");
	TextureLook(Tune, Rock, Theme, "Rock", "RockTexture");
	TextureLook(Tune, RockAlt, Theme, "RockAlt", "RockTexture");
	TextureLook(Tune, RockThird, Theme, "RockThird", "RockTexture");
	TextureLook(Tune, Chip, Theme, "Rock", "RockTexture");
	TextureLook(Tune, Bedrock, Theme, "Bedrock", "RockTexture");
	TextureLook(Tune, Ground, Theme, "Floor", "FloorTexture");
	TextureLook(Tune, GroundAlt, Theme, "FloorAlt", "FloorTexture");
	PaintLook(Tune, Unseen, Pick(Theme, "Unseen"));
	PaintLook(Tune, Lava, Pick(Theme, "Pool"), Tune.Number("Models", Shared, "LavaGlow"));
	PaintLook(Tune, GoldBit, Pick(Shared, "Gold"), Tune.Number("Models", Shared, "GoldGlow"));
	PaintLook(Tune, GoldChip, Pick(Shared, "Gold"));
	PaintLook(Tune, GemBit, Pick(Shared, "Gem"), Tune.Number("Models", Shared, "GemGlow"));
	PaintLook(Tune, GemChip, Pick(Shared, "Gem"));
	PaintLook(Tune, GateBar, Pick(Shared, "Gate"));
	PaintLook(Tune, ExitGate, Pick(Shared, "Exit"), Tune.Number("Models", Shared, "ExitGlow"));
	PaintLook(Tune, SlamMark, Pick(Shared, "SlamMark"), SlamGlow * 0.4f);
	PaintLook(Tune, SlamFill, Pick(Shared, "SlamFill"), SlamGlow);
	PaintLook(Tune, HeroShot, Pick(Shared, "HeroShot"), ShotGlow * 0.3f);
	PaintLook(Tune, MagicShot, Pick(Shared, "Magic"), ShotGlow);
	PaintLook(Tune, EnemyShot, Pick(Shared, "EnemyShot"), ShotGlow);
	PaintLook(Tune, Highlight, Pick(Shared, "Highlight"));
	const float LootGlow = Tune.Number("Models", Shared, "LootGlow");
	for (int32 Rank = 0; Rank < collapse::TierCount; ++Rank)
	{
		PaintLook(Tune, LootCommon + Rank, CollapseStyle::Colour(Tune, "UI", "Colours", collapse::TierName(static_cast<collapse::Tier>(Rank))), LootGlow);
	}
	PaintLook(Tune, LootMap, Pick(Shared, "Exit"), LootGlow);

	Sun->SetLightColor(Pick(Theme, "Sun"));
	Sun->SetIntensity(Tune.Number("Models", Section, "SunStrength"));
	Fill->SetLightColor(Pick(Theme, "Sun"));
	Fill->SetIntensity(Tune.Number("Models", Section, "FillStrength"));
	const float Reach = Tune.Number("Models", Shared, "TorchReach") * CollapseStyle::Block;
	Torch->SetVisibility(true);
	ExitLight->SetLightColor(Pick(Shared, "Exit"));
	ExitLight->SetIntensity(Tune.Number("Models", Shared, "TorchStrength") * 1.5f);
	ExitLight->SetAttenuationRadius(Reach);
	ExitLight->SetRelativeLocation(CollapseStyle::ToWorld(Sim.Map.Exit, 1.2f));

	const int32 Cells = static_cast<int32>(Sim.Map.Cells.size());
	Pieces.SetNum(Cells);
	for (int32 Cell = 0; Cell < Cells; ++Cell)
	{
		DrawCell(Sim.Map, Cell);
	}
}

void ACollapseWorldModel::AddPiece(int32 Cell, int32 Look, const FVector& Center, const FVector& Size, const FRotator& Turn)
{
	const int32 Instance = Looks[Look]->AddInstance(FTransform(Turn, Center, Size / CollapseStyle::Block));
	Pieces[Cell].Add(FPiece{Look, Instance});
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
}

void ACollapseWorldModel::DrawCell(const collapse::FloorMap& Map, int32 Cell)
{
	using collapse::Tile;
	const collapse::Cell& C = Map.Cells[Cell];
	const FVector At = CollapseStyle::ToWorld(Map.CenterOf(Cell));
	const float Side = CollapseStyle::Block;
	const float Across = collapse::Hex::Width * CollapseStyle::Block;
	const auto Slab = [&](int32 Look, float Top, float Thick, float Turn = 0.f)
	{
		AddPiece(Cell, Look, At + FVector(0.f, 0.f, Top - Thick * 0.5f), FVector(Across, Across, Thick), FRotator(0.f, Turn, 0.f));
	};
	const auto Boulder = [&]()
	{
		// One of three blocks, one of six ways round, and not all the same height.
		const float Tall = Side * (0.96f + 0.22f * CellNoise(Cell, 1));
		const int32 Which = FMath::Min(2, static_cast<int32>(CellNoise(Cell, 2) * 3.f));
		Slab(Which == 0 ? Rock : Which == 1 ? RockAlt : RockThird, Tall, Tall, 60.f * static_cast<float>(static_cast<int32>(CellNoise(Cell, 3) * 6.f)));
		return Tall;
	};
	const auto Paving = [&]() { Slab(CellNoise(Cell, 4) < 0.6f ? Ground : GroundAlt, 0.f, 10.f); };
	if (!C.Seen)
	{
		Slab(Unseen, Side, Side);
		return;
	}
	switch (C.Kind)
	{
	case Tile::Rock:
	case Tile::Gold:
	case Tile::Gem:
	{
		const float Tall = Boulder();
		if (C.Kind == Tile::Rock)
		{
			break;
		}
		const int32 Look = C.Kind == Tile::Gold ? GoldBit : GemBit;
		for (int32 Bit = 0; Bit < 5; ++Bit)
		{
			const float Size = 16.f + 14.f * CellNoise(Cell, 10 + Bit);
			const FVector Offset((CellNoise(Cell, 20 + Bit) - 0.5f) * 66.f, (CellNoise(Cell, 30 + Bit) - 0.5f) * 66.f, Tall + Size * 0.2f);
			AddPiece(Cell, Look, At + Offset, FVector(Size, Size, Size * (C.Kind == Tile::Gem ? 1.7f : 0.9f)),
				FRotator(0.f, 360.f * CellNoise(Cell, 40 + Bit), 0.f));
		}
		// And two on the sides the camera sees.
		AddPiece(Cell, Look, At + FVector(-Across * 0.48f, 12.f, 45.f), FVector(12.f, 26.f, 22.f));
		AddPiece(Cell, Look, At + FVector(-Across * 0.24f, -Across * 0.42f, 58.f), FVector(24.f, 14.f, 24.f), FRotator(0.f, 60.f, 0.f));
		break;
	}
	case Tile::Bedrock:
		if (C.Arena >= 0)
		{
			// The wall of a boss room looks like any other rock.
			Boulder();
		}
		else
		{
			Slab(Bedrock, Side * 1.25f, Side * 1.25f);
		}
		break;
	case Tile::Pool:
		Slab(Lava, -8.f, 10.f);
		break;
	case Tile::Gate:
	{
		// Looks like any other floor until it shuts.
		Paving();
		const bool bShut = Map.Arenas[C.Arena].State == collapse::ArenaState::Sealed;
		for (int32 Bar = 0; bShut && Bar < 7; ++Bar)
		{
			const collapse::Vec Out = Bar == 6 ? collapse::Vec{} : collapse::Hex::SideNormal(Bar);
			AddPiece(Cell, GateBar, At + FVector(Out.X * 40.f, Out.Y * 40.f, 65.f), FVector(11.f, 11.f, 130.f), FRotator(0.f, 60.f * static_cast<float>(Bar), 0.f));
		}
		break;
	}
	case Tile::Exit:
		Paving();
		AddPiece(Cell, ExitGate, At + FVector(38.f, -38.f, 75.f), FVector(16.f, 16.f, 150.f));
		AddPiece(Cell, ExitGate, At + FVector(-38.f, 38.f, 75.f), FVector(16.f, 16.f, 150.f));
		AddPiece(Cell, ExitGate, At + FVector(0.f, 0.f, 155.f), FVector(20.f, 135.f, 18.f), FRotator(0.f, 45.f, 0.f));
		AddPiece(Cell, ExitGate, At + FVector(0.f, 0.f, 2.f), FVector(60.f, 60.f, 4.f));
		ExitLight->SetVisibility(true);
		break;
	default:
		Paving();
		break;
	}
}

void ACollapseWorldModel::Burst(collapse::Vec At, float Height, int32 Look, int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		FRubble Bit;
		Bit.Pos = CollapseStyle::ToWorld(At, Height) + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 0.f);
		Bit.Vel = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(120.f, 360.f));
		Bit.Life = FMath::FRandRange(0.35f, 0.8f);
		Bit.Look = Look;
		Rubble.Add(Bit);
	}
}

void ACollapseWorldModel::FollowTorch(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds)
{
	const char* Shared = "World.Shared";
	// The flame wanders between dim and bright instead of blinking.
	Flicker = FMath::FInterpTo(Flicker, FMath::FRandRange(-1.f, 1.f), DeltaSeconds, 12.f);
	const bool bFlare = Sim.FlareFor > 0.f;
	const float Steady = Tune.Number("Models", Shared, bFlare ? "FlareStrength" : "TorchStrength");
	Torch->SetLightColor(CollapseStyle::Colour(Tune, "Models", Shared, bFlare ? "FlareColour" : "TorchColour"));
	Torch->SetIntensity(Steady * (1.f + 0.35f * Sim.ExtraLight()) * (1.f + Flicker * Tune.Number("Models", Shared, "TorchFlicker")));
	Torch->SetAttenuationRadius((Tune.Number("Models", Shared, "TorchReach") + Sim.ExtraLight()) * CollapseStyle::Block * (bFlare ? 2.2f : 1.f));
	Torch->SetRelativeLocation(CollapseStyle::ToWorld(Sim.Leader().Pos, Tune.Number("Models", Shared, "TorchHeight") * (bFlare ? 1.8f : 1.f)));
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
		TObjectPtr<ACollapseCharacterModel>& Body = Bodies.FindOrAdd(Unit.Id);
		if (!Body)
		{
			Body = GetWorld()->SpawnActor<ACollapseCharacterModel>();
			if (!Body)
			{
				continue;
			}
			Body->Build(Tune, Unit, Stats);
			if (!bHero)
			{
				const std::string Section = "Character." + Stats.Id;
				Body->Hold(Tune, CollapseStyle::Text(Tune, "Models", Section.c_str(), "Weapon"), CollapseStyle::Colour(Tune, "Models", Section.c_str(), "Eyes"));
			}
		}
		if (bHero)
		{
			// The pickaxe comes out to dig and goes away again soon after.
			const collapse::HeroSheet& Sheet = Sim.Sheets[Unit.Type];
			const int32 InHand = Sheet.Weapons[Sheet.Held];
			if (Unit.SinceDig < 0.7f || InHand < 0)
			{
				Body->Hold(Tune, TEXT("Pickaxe"), FLinearColor::White);
			}
			else
			{
				const collapse::WeaponDef& Weapon = Sim.Rules.Gear.Weapons[InHand];
				Body->Hold(Tune, CollapseStyle::ToFString(Weapon.Look), FLinearColor(FColor::FromHex(CollapseStyle::ToFString(Weapon.Tint))));
			}
		}
		Body->Follow(Unit, Stats, JumpTime, DeltaSeconds);
		// Eyes can be seen beyond the torchlight, but nothing shows in caves not yet reached,
		// and a boss stays out of sight until its gate shuts.
		const bool bLurking = Unit.Kind == collapse::UnitKind::Boss && !Unit.Awake;
		Body->SetActorHiddenInGame(!bHero && (bLurking || Unit.Hidden || !Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen));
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
	FollowUnits(Tune, Sim, DeltaSeconds);
	FollowTorch(Tune, Sim, DeltaSeconds);

	using collapse::EventKind;
	for (const collapse::Event& Event : Events)
	{
		switch (Event.Kind)
		{
		case EventKind::BlockHit: Burst(Event.Pos, 0.9f, Chip, 3); break;
		case EventKind::BlockBroken: Burst(Event.Pos, 0.6f, Chip, 12); break;
		case EventKind::GoldFound: Burst(Event.Pos, 0.6f, GoldChip, 8); break;
		case EventKind::ItemDropped: Burst(Event.Pos, 0.5f, GoldChip, 14); break;
		case EventKind::GemFound: Burst(Event.Pos, 0.6f, GemChip, 8); break;
		case EventKind::SlamLanded: Burst(Event.Pos, 0.1f, Chip, 24); break;
		case EventKind::Exploded: Burst(Event.Pos, 0.5f, GemChip, 20); break;
		default: break;
		}
	}
	if (Sim.Collapsing() && FMath::FRand() < DeltaSeconds * 25.f)
	{
		// Bits of the roof come down around the player.
		const collapse::Vec Near{Sim.Leader().Pos.X + FMath::FRandRange(-6.f, 6.f), Sim.Leader().Pos.Y + FMath::FRandRange(-6.f, 6.f)};
		Burst(Near, 4.f, Chip, 2);
	}

	for (int32 Look = FirstMoving; Look < LookCount; ++Look)
	{
		Looks[Look]->ClearInstances();
	}
	const auto Draw = [this](int32 Look, const FVector& Center, const FVector& Size)
	{
		Looks[Look]->AddInstance(FTransform(FRotator::ZeroRotator, Center, Size / CollapseStyle::Block));
	};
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
		Bit.Pos.Z = FMath::Max(Bit.Pos.Z, 5.0);
		Draw(Bit.Look, Bit.Pos, FVector(6.f + 12.f * Bit.Life));
	}
	for (const collapse::Shot& Shot : Sim.Shots)
	{
		Draw(Shot.Magic ? MagicShot : Shot.FromHero ? HeroShot : EnemyShot, CollapseStyle::ToWorld(Shot.Pos, 0.5f), FVector(Shot.Blast > 0.f ? 38.f : 18.f));
	}
	for (const collapse::Slam& Slam : Sim.Slams)
	{
		const float Wide = Slam.Radius * 2.f * CollapseStyle::Block;
		const float Grown = Wide * FMath::Clamp(1.f - Slam.LandsIn / Slam.Windup, 0.f, 1.f);
		Draw(SlamMark, CollapseStyle::ToWorld(Slam.Pos, 0.01f), FVector(Wide, Wide, 3.f));
		Draw(SlamFill, CollapseStyle::ToWorld(Slam.Pos, 0.03f), FVector(Grown, Grown, 4.f));
	}
	Clock += DeltaSeconds;
	for (const collapse::Loot& Loot : Sim.Drops)
	{
		// A turning block over a thin beam of light, in the colour of its tier.
		const int32 Look = Loot.Item < 0 ? static_cast<int32>(LootMap) : LootCommon + static_cast<int32>(Sim.Rules.Gear.Items[Loot.Item].Rank);
		const FVector At = CollapseStyle::ToWorld(Loot.Pos);
		Looks[Look]->AddInstance(FTransform(FRotator(35.f, Clock * 120.f, 45.f), At + FVector(0.f, 0.f, 42.f + 6.f * FMath::Sin(Clock * 3.f)), FVector(0.2f)));
		Draw(Look, At + FVector(0.f, 0.f, 110.f), FVector(2.f, 2.f, 220.f));
	}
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
