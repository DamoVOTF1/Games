#include "Models/CollapseWorldModel.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Models/CollapseCharacterModel.h"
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

void ACollapseWorldModel::AddLook(int32 Look, const TCHAR* ShapeName, bool bShadow)
{
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetStaticMesh(CollapseStyle::Shape(ShapeName));
	Mesh->SetCastShadow(bShadow);
	Mesh->RegisterComponent();
	Looks[Look] = Mesh;
}

void ACollapseWorldModel::PaintLook(const collapse::Tuning& Tune, int32 Look, const FLinearColor& Colour, float Glow)
{
	Looks[Look]->SetMaterial(0, CollapseStyle::Paint(this, Tune, Colour, Glow));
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
		for (const int32 Look : {Rock, RockAlt, Ground, Bedrock, Unseen, GoldBit, GateBar, Lava, ExitGate, Highlight, Chip, GoldChip, GemChip})
		{
			AddLook(Look, TEXT("Cube"), Look != Highlight && Look != Lava && Look != Unseen && Look != ExitGate);
		}
		AddLook(GemBit, TEXT("Cone"), true);
		AddLook(SlamMark, TEXT("Cylinder"), false);
		AddLook(SlamFill, TEXT("Cylinder"), false);
		AddLook(HeroShot, TEXT("Sphere"), false);
		AddLook(MagicShot, TEXT("Sphere"), false);
		AddLook(EnemyShot, TEXT("Sphere"), false);
	}
	Clear();

	const std::string Section = std::string("World.") + collapse::BiomeName(Sim.Plan.Theme);
	const char* Theme = Section.c_str();
	const char* Shared = "World.Shared";
	const auto Pick = [&Tune](const char* Where, const char* Key) { return CollapseStyle::Colour(Tune, "Models", Where, Key); };
	const float ShotGlow = Tune.Number("Models", Shared, "ShotGlow");
	const float SlamGlow = Tune.Number("Models", Shared, "SlamGlow");
	PaintLook(Tune, Rock, Pick(Theme, "Rock"));
	PaintLook(Tune, RockAlt, Pick(Theme, "RockAlt"));
	PaintLook(Tune, Chip, Pick(Theme, "RockAlt"));
	PaintLook(Tune, Ground, Pick(Theme, "Floor"));
	PaintLook(Tune, Bedrock, Pick(Theme, "Bedrock"));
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
	const auto Slab = [&](int32 Look, float Top, float Thick)
	{
		AddPiece(Cell, Look, At + FVector(0.f, 0.f, Top - Thick * 0.5f), FVector(Side, Side, Thick));
	};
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
		const float Tall = Side * (1.f + 0.14f * CellNoise(Cell, 1));
		Slab(CellNoise(Cell, 2) < 0.5f ? Rock : RockAlt, Tall, Tall);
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
		AddPiece(Cell, Look, At + FVector(-Side * 0.5f, 12.f, 45.f), FVector(12.f, 26.f, 22.f));
		AddPiece(Cell, Look, At + FVector(-14.f, -Side * 0.5f, 58.f), FVector(24.f, 12.f, 24.f));
		break;
	}
	case Tile::Bedrock:
		if (C.Arena >= 0)
		{
			// The wall of a boss room looks like any other rock.
			const float Tall = Side * (1.f + 0.14f * CellNoise(Cell, 1));
			Slab(CellNoise(Cell, 2) < 0.5f ? Rock : RockAlt, Tall, Tall);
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
		Slab(Ground, 0.f, 10.f);
		const bool bShut = Map.Arenas[C.Arena].State == collapse::ArenaState::Sealed;
		for (const float X : {-30.f, 0.f, 30.f})
		{
			for (const float Y : {-30.f, 0.f, 30.f})
			{
				if (bShut && (X != 0.f || Y != 0.f))
				{
					const float Tall = 130.f;
					AddPiece(Cell, GateBar, At + FVector(X, Y, Tall * 0.5f), FVector(10.f, 10.f, Tall));
				}
			}
		}
		break;
	}
	case Tile::Exit:
		Slab(Ground, 0.f, 10.f);
		AddPiece(Cell, ExitGate, At + FVector(38.f, -38.f, 75.f), FVector(16.f, 16.f, 150.f));
		AddPiece(Cell, ExitGate, At + FVector(-38.f, 38.f, 75.f), FVector(16.f, 16.f, 150.f));
		AddPiece(Cell, ExitGate, At + FVector(0.f, 0.f, 155.f), FVector(20.f, 135.f, 18.f), FRotator(0.f, 45.f, 0.f));
		AddPiece(Cell, ExitGate, At + FVector(0.f, 0.f, 2.f), FVector(60.f, 60.f, 4.f));
		ExitLight->SetVisibility(true);
		break;
	default:
		Slab(Ground, 0.f, 10.f);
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
	Torch->SetIntensity(Steady * (1.f + Flicker * Tune.Number("Models", Shared, "TorchFlicker")));
	Torch->SetAttenuationRadius(Tune.Number("Models", Shared, "TorchReach") * CollapseStyle::Block * (bFlare ? 2.2f : 1.f));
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
		const FString Weapon = bHero ? CollapseStyle::ToFString(Sim.Rules.Classes[Sim.Sheets[Unit.Type].Class].Weapon)
			: CollapseStyle::Text(Tune, "Models", ("Character." + Stats.Id).c_str(), "Weapon");
		TObjectPtr<ACollapseCharacterModel>& Body = Bodies.FindOrAdd(Unit.Id);
		if (Body && Body->GetWeapon() != Weapon)
		{
			// A new class means a new weapon.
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
			Body->Build(Tune, Unit, Stats, Weapon);
		}
		Body->Follow(Unit, Stats, JumpTime, DeltaSeconds);
		// Eyes can be seen beyond the torchlight, but nothing shows in caves not yet reached,
		// and a boss stays out of sight until its gate shuts.
		const bool bLurking = Unit.Kind == collapse::UnitKind::Boss && !Unit.Awake;
		Body->SetActorHiddenInGame(!bHero && (bLurking || !Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen));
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
	if (HighlightCell >= 0)
	{
		// Four thin edges around the top of the block under the cursor.
		const FVector Top = CollapseStyle::ToWorld(Sim.Map.CenterOf(HighlightCell), 1.16f);
		for (const float Edge : {-49.f, 49.f})
		{
			Draw(Highlight, Top + FVector(Edge, 0.f, 0.f), FVector(4.f, 102.f, 4.f));
			Draw(Highlight, Top + FVector(0.f, Edge, 0.f), FVector(102.f, 4.f, 4.f));
		}
	}
}
