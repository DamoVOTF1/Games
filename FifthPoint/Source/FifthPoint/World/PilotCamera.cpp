#include "World/PilotCamera.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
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
	// Somewhere else all of a sudden is not the same as moving there, and must not be smeared as if it were
	const double Went = FVector::Dist(From, GetActorLocation());
	if (bCut || Went > 60000.0)
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		if (Player && Player->PlayerCameraManager)
		{
			Player->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		bCut = false;
	}
	SetActorLocationAndRotation(From, Turn);
	Lens->SetFieldOfView(Wide);
}

void APilotCamera::Fly(const fp::Mission& M, bool bGlance, const FVector2D& Head, float DeltaSeconds)
{
	Clock += DeltaSeconds;
	Shaking = fp::Ease(Shaking, 0.f, 4.5f, DeltaSeconds);
	const fp::Place& Ship = M.Me.Now;
	const FVector At = Style::ToWorld(Ship.At);
	const FQuat Turn = Style::ToTurn(Ship);

	const auto Wave = [this](float A, float B) { return FMath::Sin(Clock * A) * 0.6f + FMath::Sin(Clock * B + 1.3f) * 0.4f; };
	if (M.Cross < fp::Gate::Mouth)
	{
		// In the dark, with nothing to hold on to
		bInside = true;
		const float Left = fp::Gate::Mouth - M.Cross;
		const float Dawn = FMath::Square(FMath::Clamp(1.f - Left / 3.5f, 0.f, 1.f));
		const float Hard = ShakeBy * (0.10f + 0.9f * fp::Gate::Thunder(M.Cross) + 0.9f * Dawn);
		const FVector Shudder(0.0, Wave(61.f, 97.f) * Hard * 2.0f, Wave(71.f, 113.f) * Hard * 2.0f);
		// Dead ahead, with only enough of a roll to feel like flying
		const FRotator Sway(0.0, 0.0, 1.5 * FMath::Sin(M.Cross * 0.5f) * FMath::Min(1.f, Left / 2.f));
		Look(At + Style::ToWorld(Eyes) + Shudder, Sway.Quaternion(), View + 26.f * Dawn);
		bSnap = true;
		return;
	}
	if (M.Cross < fp::Mission::Crossing)
	{
		// The arrival, seen from beside where it happens. It opens, and the ship comes straight past.
		bInside = false;
		const FVector Stand = Style::ToWorld({330.f, -44.f, 16.f}) + FVector(0.0, Wave(33.f, 51.f), Wave(41.f, 63.f)) * (30.f * ShakeBy * FMath::Exp(-3.f * FMath::Max(0.f, M.Cross - fp::Gate::Mouth - 0.34f)));
		const FVector Way = (Ship.At.X > 0.5f ? At : FVector::ZeroVector) - Stand;
		Trail = bSnap ? Towards(Way, FVector::UpVector) : FQuat::Slerp(Trail, Towards(Way, FVector::UpVector), 1.f - FMath::Exp(-11.f * DeltaSeconds));
		Look(Stand, Trail, 66.f);
		bSnap = false;
		return;
	}
	if (M.Dead >= 0.f)
	{
		// From outside, going round whatever is left
		bInside = false;
		if (!bLost)
		{
			bLost = bCut = true;
			Side = static_cast<float>(FMath::Atan2(Turn.GetForwardVector().Y, Turn.GetForwardVector().X)) + UE_PI + 0.7f;
		}
		const float Out = 62.f + 9.f * M.Dead;
		const float On = Side + 0.10f * M.Dead;
		const FVector Stand = At + FVector(FMath::Cos(On) * Out, FMath::Sin(On) * Out, 17.0 + 2.0 * M.Dead) * Style::Metre + FVector(0.0, Wave(61.f, 97.f), Wave(71.f, 113.f)) * (ShakeBy * 60.f * FMath::Exp(-2.2f * M.Dead));
		Look(Stand, Towards(At - Stand, FVector::UpVector), 62.f);
		bSnap = true;
		return;
	}
	if (bLost)
	{
		bLost = false;
		bCut = true;
	}
	if (M.Watching())
	{
		// The ship they are all in, coming through. Close enough at first to see how long it takes her to go past, and then far enough to see all of her
		bInside = false;
		const fp::Place& Out = M.Portal.Now;
		const int32 Her = M.Find("Warthog");
		const fp::Thing& Ship_ = M.Things[Her];
		const float Bow = Ship_.bHere ? Out.Inside(Ship_.Now.At).X + Ship_.Long * 0.5f : 0.f;
		const float Since = Ship_.bHere ? Ship_.Age : 0.f;
		const bool bFar = Since > 8.3f;
		const fp::V3 Stand_ = bFar ? fp::V3{1240.f + 5.f * Since, 640.f, 190.f + 3.f * Since} : fp::V3{470.f + 7.f * Since, 330.f, -46.f};
		const FVector Stand = Style::ToWorld(Out.Point(Stand_)) + FVector(0.0, Wave(33.f, 51.f), Wave(41.f, 63.f)) * (ShakeBy * (bFar ? 6.f : 26.f * FMath::Exp(-0.5f * Since)));
		const fp::V3 At_ = bFar ? fp::V3{FMath::Max(160.f, Bow - 380.f), 0.f, 10.f} : fp::V3{FMath::Clamp(Bow * 0.72f, 0.f, 420.f), 0.f, 6.f};
		if (bFar != bWasFar)
		{
			bCut = bSnap = true;
			bWasFar = bFar;
		}
		const FQuat To = Towards(Style::ToWorld(Out.Point(At_)) - Stand, FVector::UpVector);
		Trail = bSnap ? To : FQuat::Slerp(Trail, To, 1.f - FMath::Exp(-3.f * DeltaSeconds));
		Look(Stand, Trail, bFar ? 48.f : 74.f);
		bSnap = false;
		bWatched = true;
		return;
	}
	if (bWatched)
	{
		bWatched = bWasFar = false;
		bSnap = bCut = true;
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
	// Straight to where they look, and straight back again when they let go
	const float Quick = 1.f - FMath::Exp(-(Head.IsNearlyZero() ? 16.f : 24.f) * DeltaSeconds);
	Turned += (Head - Turned) * static_cast<double>(Quick);
	FQuat Neck = FRotator(Turned.Y, Turned.X, 0.0).Quaternion();
	fp::V3 Target;
	if (Glance > 0.01f && M.Target(Target))
	{
		const FVector Way = Turn.UnrotateVector(Style::ToWorld(Target) - At).GetSafeNormal();
		FRotator To = Way.Rotation();
		To.Yaw = FMath::Clamp(To.Yaw, -125.0, 125.0);
		To.Pitch = FMath::Clamp(To.Pitch, -35.0, 80.0);
		Neck = FQuat::Slerp(Neck, To.Quaternion(), Glance);
	}
	const float Fast = FMath::Clamp(M.Me.Speed() / M.Mine.Burn, 0.f, 1.f);
	const float Trouble = ShakeBy * (Shaking + (M.Me.bBurning ? 0.10f : 0.f));
	const FVector Jitter(0.0, Wave(61.f, 97.f), Wave(71.f, 113.f));
	if (!bChase || M.bAboard)
	{
		bInside = true;
		// Turning pushes the pilot about in the seat a little, and looking round moves the head as well as turning it
		const FVector Push(-2.2 * Fast - 5.0 * (1.0 - FMath::Cos(FMath::DegreesToRadians(Turned.X))), -2.4 * M.Me.Spin.X + 11.0 * FMath::Sin(FMath::DegreesToRadians(Turned.X)), -2.0 * M.Me.Spin.Y);
		Lag = bSnap ? Push : FMath::Lerp(Push, Lag, FMath::Exp(-7.f * DeltaSeconds));
		Look(At + Turn.RotateVector(Style::ToWorld(Eyes) + Lag + Jitter * (Trouble * 2.2f)), Turn * Neck, View + 9.f * Fast * Fast);
	}
	else
	{
		bInside = false;
		Trail = bSnap ? Turn : FQuat::Slerp(Trail, Turn, 1.f - FMath::Exp(-5.5f * DeltaSeconds));
		const FQuat Way = Trail * Neck;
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
