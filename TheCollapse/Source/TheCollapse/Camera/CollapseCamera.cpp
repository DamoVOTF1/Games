#include "Camera/CollapseCamera.h"

#include "Camera/CameraComponent.h"
#include "Models/CollapseStyle.h"

ACollapseCamera::ACollapseCamera()
{
	PrimaryActorTick.bCanEverTick = false;
	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	RootComponent = Lens;
}

void ACollapseCamera::Setup(const collapse::Tuning& Tune)
{
	SetActorRotation(FRotator(-Tune.Number("Camera", "View", "Tilt"), Tune.Number("Camera", "View", "Turn"), 0.f));
	Lens->SetFieldOfView(Tune.Number("Camera", "View", "FieldOfView"));
	Lens->PostProcessSettings.bOverride_VignetteIntensity = true;
	Lens->PostProcessSettings.VignetteIntensity = Tune.Number("Camera", "Lens", "Vignette");
	Lens->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	Lens->PostProcessSettings.FilmGrainIntensity = Tune.Number("Camera", "Lens", "Grain");
	// The player's own brightness setting ends up here too.
	const float Brightness = Tune.Number("Camera", "Lens", "Brightness");
	Lens->PostProcessSettings.bOverride_ColorGain = true;
	Lens->PostProcessSettings.ColorGain = FVector4(1.0, 1.0, 1.0, Brightness);
	Lens->PostProcessSettings.bOverride_BloomIntensity = true;
	Lens->PostProcessSettings.BloomIntensity = Tune.Number("Camera", "Lens", "Bloom");
}

void ACollapseCamera::Snap(const collapse::Tuning& Tune)
{
	Distance = Tune.Number("Camera", "View", "Distance") * CollapseStyle::Block;
	bSnap = true;
}

void ACollapseCamera::WatchStage(const collapse::Tuning& Tune, const collapse::Simulation& Stage, float DeltaSeconds)
{
	const auto Number = [&Tune](const char* Key) { return Tune.Number("Camera", "StartScreen", Key); };
	Clock += DeltaSeconds;
	const float Sway = Number("Sway");
	const FRotator Way(-Number("Tilt") + Sway * 0.4f * FMath::Sin(Clock * 0.31f), Tune.Number("Camera", "View", "Turn") + Sway * FMath::Sin(Clock * 0.23f), 0.f);
	SetActorRotation(Way);
	Lens->SetFieldOfView(Number("FieldOfView"));
	SetActorLocation(CollapseStyle::ToWorld(Stage.Map.Start, Number("Height")) - Way.Vector() * (Number("Distance") * CollapseStyle::Block));
}

void ACollapseCamera::WatchPortrait(const collapse::Tuning& Tune, const FVector& At)
{
	const auto Number = [&Tune](const char* Key) { return Tune.Number("Camera", "Portrait", Key); };
	const FRotator Way(-Number("Tilt"), Tune.Number("Camera", "View", "Turn"), 0.f);
	SetActorRotation(Way);
	SetActorLocation(At + FVector(0.f, 0.f, Number("Height") * CollapseStyle::Block) - Way.Vector() * (Number("Distance") * CollapseStyle::Block));
}

void ACollapseCamera::Zoom(const collapse::Tuning& Tune, float Steps)
{
	Distance = FMath::Clamp(Distance + Steps * Tune.Number("Camera", "View", "ZoomStep") * CollapseStyle::Block,
		Tune.Number("Camera", "View", "ClosestZoom") * CollapseStyle::Block,
		Tune.Number("Camera", "View", "FurthestZoom") * CollapseStyle::Block);
}

void ACollapseCamera::Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, collapse::Vec Aim,
	const std::vector<collapse::Event>& Events, float DeltaSeconds)
{
	const collapse::Vec Lean = Aim - Sim.Leader().Pos;
	const float Lead = FMath::Min(1.f, Lean.Length() / 8.f) * Tune.Number("Camera", "View", "LeadTowardsCursor");
	const FVector Goal = CollapseStyle::ToWorld(Sim.Leader().Pos + Lean.Unit() * Lead, 0.4f);
	// Goes down to meet a boss while its card is up, and back again after.
	const auto Card = [&Tune](const char* Key) { return Tune.Number("Camera", "BossCard", Key); };
	FVector Look = Goal;
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Sim.CardFor > 0.f && Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && Unit.Type == Sim.CardBoss)
		{
			Look = CollapseStyle::ToWorld(Unit.Pos, Card("Height"));
		}
	}
	const bool bGate = Sim.GateFor > 0.f && Sim.GateRoom >= 0 && Sim.GateRoom < static_cast<int>(Sim.Map.Arenas.size());
	const auto Gate = [&Tune](const char* Key) { return Tune.Number("Camera", "BossGate", Key); };
	if (bGate && !Sim.Map.Arenas[Sim.GateRoom].GateCells.empty())
	{
		// Over to the gate, to see it shut.
		collapse::Vec Middle;
		const std::vector<int>& Cells = Sim.Map.Arenas[Sim.GateRoom].GateCells;
		for (const int Cell : Cells)
		{
			Middle = Middle + Sim.Map.CenterOf(Cell) * (1.f / static_cast<float>(Cells.size()));
		}
		Look = CollapseStyle::ToWorld(Middle, Gate("Height"));
	}
	Watching = bSnap ? 0.f : FMath::FInterpTo(Watching, bGate ? 1.f : 0.f, DeltaSeconds, Gate("Speed"));
	Meeting = bSnap ? 0.f : FMath::FInterpTo(Meeting, Sim.CardFor > 0.f ? 1.f : 0.f, DeltaSeconds, Card("Speed"));
	SetActorRotation(FRotator(-FMath::Lerp(Tune.Number("Camera", "View", "Tilt"), Card("Tilt"), Meeting), Tune.Number("Camera", "View", "Turn"), 0.f));
	const float Reach = FMath::Lerp(FMath::Lerp(Distance, Gate("Distance") * CollapseStyle::Block, Watching), Card("Distance") * CollapseStyle::Block, Meeting);
	Focus = bSnap ? Goal : FMath::VInterpTo(Focus, Look, DeltaSeconds, bGate ? Gate("Speed") : Sim.CardFor > 0.f ? Card("Speed") : Tune.Number("Camera", "View", "FollowSpeed"));
	bSnap = false;

	Shake = FMath::FInterpTo(Shake, 0.f, DeltaSeconds, 7.f);
	for (const collapse::Event& Event : Events)
	{
		if (Event.Kind == collapse::EventKind::SlamLanded || Event.Kind == collapse::EventKind::GateSealed ||
			Event.Kind == collapse::EventKind::Exploded || Event.Kind == collapse::EventKind::Unleashed ||
			(Event.Kind == collapse::EventKind::Struck && Sim.Rules.Spells[Event.Amount].Radius > 2.f))
		{
			Shake = FMath::Max(Shake, Tune.Number("Camera", "Shake", "Slam"));
		}
		else if (Event.Kind == collapse::EventKind::HeroHurt || Event.Kind == collapse::EventKind::Struck)
		{
			Shake = FMath::Max(Shake, Tune.Number("Camera", "Shake", "Hurt"));
		}
	}
	const float Now = FMath::Max(Shake, Sim.Tremor() * Tune.Number("Camera", "Shake", "Collapse"));
	const FVector Jitter = FMath::VRand() * (Now * Tune.Number("Camera", "Shake", "Strength") * CollapseStyle::Block);
	SetActorLocation(Focus - GetActorForwardVector() * Reach + Jitter);
}
