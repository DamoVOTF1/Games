#include "World/PilotCamera.h"

#include "Camera/CameraComponent.h"
#include "World/Style.h"

APilotCamera::APilotCamera()
{
	PrimaryActorTick.bCanEverTick = false;
	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	RootComponent = Lens;
}

void APilotCamera::Setup(const fp::Tuning& Tune)
{
	const auto Light = [&Tune](const char* Key) { return Tune.Number("World", "Light", Key); };
	const auto Number = [&Tune](const char* Key) { return Tune.Number("World", "Camera", Key); };
	View = Number("View");
	Back = Number("ChaseBack");
	Rise = Number("ChaseUp");
	ShakeBy = Number("Shake");
	FPostProcessSettings& Post = Lens->PostProcessSettings;
	// Space is dark, and has to stay dark, so the brightness never changes by itself.
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = Light("Exposure");
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = Light("Bloom");
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = Light("MotionBlur");
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.30f;
	Post.bOverride_ColorContrast = true;
	Post.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.05);
}

FQuat APilotCamera::Towards(const FVector& Way, const FVector& Up)
{
	return FQuat(FRotationMatrix::MakeFromXZ(Way, Up));
}

void APilotCamera::Look(const FVector& From, const FQuat& Turn, float Wide)
{
	SetActorLocationAndRotation(From, Turn);
	Lens->SetFieldOfView(Wide);
}

void APilotCamera::Fly(const fp::Mission& M, bool bGlance, float DeltaSeconds)
{
	Clock += DeltaSeconds;
	Shaking = fp::Ease(Shaking, 0.f, 4.5f, DeltaSeconds);
	const fp::Place& Ship = M.Me.Now;
	const FVector At = Style::ToWorld(Ship.At);
	const FQuat Turn = Style::ToTurn(Ship);

	if (M.Clock < fp::Mission::Crossing)
	{
		// The arrival, seen from beside where it happens. The ship starts at nothing and comes straight past.
		bInside = false;
		const FVector Stand = Style::ToWorld({96.f, -13.f, 3.5f});
		const FVector Way = (Ship.At.X > 0.5f ? At : FVector::ZeroVector) - Stand;
		Trail = bSnap ? Towards(Way, FVector::UpVector) : FQuat::Slerp(Trail, Towards(Way, FVector::UpVector), 1.f - FMath::Exp(-11.f * DeltaSeconds));
		Look(Stand, Trail, 58.f);
		bSnap = false;
		return;
	}
	if (M.Dock > 0.24f)
	{
		// The landing, from the back of the deck
		bInside = false;
		const fp::Place Pad = M.Pad();
		const float Round = 0.55f + 0.035f * M.InStep + 0.9f * M.Dock;
		const FVector Stand = Style::ToWorld(Pad.Point({FMath::Cos(Round) * 25.f, FMath::Sin(Round) * 25.f, 6.5f}));
		Look(Stand, Towards(At + FVector(0.0, 0.0, 80.0) - Stand, FVector::UpVector), 62.f);
		bSnap = true;
		return;
	}

	Glance = fp::Ease(Glance, bGlance ? 1.f : 0.f, 7.f, DeltaSeconds);
	FQuat Head = FQuat::Identity;
	fp::V3 Target;
	if (Glance > 0.01f && M.Target(Target))
	{
		const FVector Way = Turn.UnrotateVector(Style::ToWorld(Target) - At).GetSafeNormal();
		FRotator To = Way.Rotation();
		To.Yaw = FMath::Clamp(To.Yaw, -125.0, 125.0);
		To.Pitch = FMath::Clamp(To.Pitch, -35.0, 80.0);
		Head = FQuat::Slerp(FQuat::Identity, To.Quaternion(), Glance);
	}
	const float Fast = FMath::Clamp(M.Me.Speed() / M.Mine.Burn, 0.f, 1.f);
	const float Trouble = ShakeBy * (Shaking + (M.Me.bBurning ? 0.10f : 0.f));
	const auto Wave = [this](float A, float B) { return FMath::Sin(Clock * A) * 0.6f + FMath::Sin(Clock * B + 1.3f) * 0.4f; };
	const FVector Jitter(0.0, Wave(61.f, 97.f), Wave(71.f, 113.f));
	if (!bChase)
	{
		bInside = true;
		// Turning pushes the pilot about in the seat a little.
		const FVector Push(-2.2 * Fast, -2.4 * M.Me.Spin.X, -2.0 * M.Me.Spin.Y);
		Lag = bSnap ? Push : FMath::Lerp(Push, Lag, FMath::Exp(-7.f * DeltaSeconds));
		Look(At + Turn.RotateVector(Style::ToWorld(Eyes) + Lag + Jitter * (Trouble * 2.2f)), Turn * Head, View + 9.f * Fast * Fast);
	}
	else
	{
		bInside = false;
		Trail = bSnap ? Turn : FQuat::Slerp(Trail, Turn, 1.f - FMath::Exp(-5.5f * DeltaSeconds));
		const FQuat Way = Trail * Head;
		Look(At + Way.RotateVector(Style::ToWorld({-Back * (1.f + 0.22f * Fast), 0.f, Rise}) + Jitter * (Trouble * 14.f)), Way, View - 8.f + 10.f * Fast * Fast);
	}
	bSnap = false;
}

void APilotCamera::Circle(const FVector& Middle, float Out, float Up, float Seconds, float Shift, float DeltaSeconds)
{
	bInside = false;
	bSnap = true;
	const float Round = Seconds;
	const FVector Way(FMath::Cos(Round), FMath::Sin(Round), Up);
	const FVector From = Middle + Way.GetSafeNormal() * (Out * Style::Metre);
	const FQuat Turn = Towards(Middle - From, FVector::UpVector);
	// Shift moves it off to one side, to leave room for words.
	Look(From - Turn.GetRightVector() * (Out * Style::Metre * Shift), Turn, 50.f);
}
