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
	Distance = Tune.Number("Camera", "View", "Distance") * CollapseStyle::Block;
	bSnap = true;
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
	Focus = bSnap ? Goal : FMath::VInterpTo(Focus, Goal, DeltaSeconds, Tune.Number("Camera", "View", "FollowSpeed"));
	bSnap = false;

	Shake = FMath::FInterpTo(Shake, 0.f, DeltaSeconds, 7.f);
	for (const collapse::Event& Event : Events)
	{
		if (Event.Kind == collapse::EventKind::SlamLanded || Event.Kind == collapse::EventKind::GateSealed ||
			Event.Kind == collapse::EventKind::Exploded)
		{
			Shake = FMath::Max(Shake, Tune.Number("Camera", "Shake", "Slam"));
		}
		else if (Event.Kind == collapse::EventKind::HeroHurt)
		{
			Shake = FMath::Max(Shake, Tune.Number("Camera", "Shake", "Hurt"));
		}
	}
	const float Now = Sim.Collapsing() ? FMath::Max(Shake, Tune.Number("Camera", "Shake", "Collapse")) : Shake;
	const FVector Jitter = FMath::VRand() * (Now * CollapseStyle::Block);
	SetActorLocation(Focus - GetActorForwardVector() * Distance + Jitter);
}
