#include "Camera/MotoCamera.h"

#include "Camera/CameraComponent.h"
#include "World/MotoStyle.h"

AMotoCamera::AMotoCamera()
{
	PrimaryActorTick.bCanEverTick = false;
	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	RootComponent = Lens;
}

void AMotoCamera::Setup(const moto::Tuning& Tune)
{
	const auto Number = [&Tune](const char* Key) { return Tune.Number("World", "Light", Key); };
	FPostProcessSettings& Post = Lens->PostProcessSettings;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = Number("Bloom");
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = Number("MotionBlur");
	Post.bOverride_MotionBlurMax = true;
	Post.MotionBlurMax = 3.f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.32f;
	// Keeps up with the evening, but does not make night look like day.
	Post.bOverride_AutoExposureMinBrightness = true;
	Post.AutoExposureMinBrightness = -1.2f;
	Post.bOverride_AutoExposureMaxBrightness = true;
	Post.AutoExposureMaxBrightness = 5.f;
	Post.bOverride_AutoExposureSpeedUp = true;
	Post.AutoExposureSpeedUp = 2.5f;
	Post.bOverride_AutoExposureSpeedDown = true;
	Post.AutoExposureSpeedDown = 1.5f;
	// A little warmer and stronger than it comes.
	Post.bOverride_ColorSaturation = true;
	Post.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.10);
	Post.bOverride_ColorContrast = true;
	Post.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.06);
}

void AMotoCamera::Look(const FVector& From, const FVector& At, float Roll, float Wide)
{
	FRotator Turn = (At - From).Rotation();
	Turn.Roll = Roll;
	SetActorLocationAndRotation(From, Turn);
	Lens->SetFieldOfView(Wide);
}

void AMotoCamera::Follow(const moto::Tuning& Tune, const moto::Race& Race, int32 Who, const std::vector<moto::Event>& Events, float DeltaSeconds)
{
	static const char* const Views[3] = {"Behind", "Far", "Helmet"};
	const auto Number = [this, &Tune](const char* Key) { return Tune.Number("Camera", Views[View], Key); };
	const moto::Rider& R = Race.Riders[Who];
	const moto::Track& On = Race.On();
	Clock += DeltaSeconds;
	if (!bFollowing)
	{
		bSnap = true;
	}
	bFollowing = true;
	const moto::Place Middle = On.Middle(R.S);
	const float Going = std::atan2(Middle.X.Y, Middle.X.X) + R.Heading;
	// Looks a little round the corner that is coming.
	const float Coming = On.Bend(R.S + 6.f + R.Speed * 0.5f) * 5.5f;
	const float Want = Going + FMath::Clamp(Coming, -0.22f, 0.22f) + R.Yaw * 0.18f;
	const moto::V3 At = On.At(R.S, R.D, R.Z);
	const float Follows = Number("Follow");
	Way = bSnap ? Want : Way + moto::Wrap(Want - Way) * (1.f - FMath::Exp(-Follows * DeltaSeconds));
	Rise = bSnap ? At.Z : moto::Ease(Rise, At.Z, R.InAir ? 6.f : 11.f, DeltaSeconds);
	Sway = bSnap ? 0.f : moto::Ease(Sway, R.Lean, 5.f, DeltaSeconds);
	bSnap = false;

	Jolt = moto::Ease(Jolt, 0.f, 6.5f, DeltaSeconds);
	for (const moto::Event& Event : Events)
	{
		if (Event.Who == Who && (Event.What == moto::Happening::Landed || Event.What == moto::Happening::Crashed || Event.What == moto::Happening::Bumped))
		{
			Jolt = FMath::Max(Jolt, FMath::Min(1.6f, Event.Amount * 0.1f));
		}
	}
	const float Shake = Jolt * Tune.Number("Camera", "Shake", "Landing") + (R.Boosting ? Tune.Number("Camera", "Shake", "Boost") : 0.f);
	const float Fast = FMath::Clamp(R.Speed / 33.f, 0.f, 1.f);
	const moto::V3 Ahead{std::cos(Way), std::sin(Way), 0.f};
	if (View == 2)
	{
		const moto::Place Bike = Race.BikeAt(R);
		const moto::V3 Eye = Bike.Point({-Number("Back"), 0.f, Number("Up")});
		Look(MotoStyle::ToWorld(Eye) + FMath::VRand() * Shake * 60.f, MotoStyle::ToWorld(Eye + Ahead * Number("Ahead") + moto::V3{0.f, 0.f, Number("LookUp") - 1.6f + 6.f * R.Pitch * 0.4f}),
			-FMath::RadiansToDegrees(R.Lean) * -0.45f, Number("View") + Number("Fast") * Fast);
		return;
	}
	const float Back = Number("Back") * (1.f + 0.10f * Fast);
	moto::V3 From = moto::V3{At.X, At.Y, Rise} - Ahead * Back + moto::V3{0.f, 0.f, Number("Up")};
	// Never under the ground, nor inside the face of a jump.
	const float Behind = On.Ground(R.S - Back * FMath::Cos(R.Heading), FMath::Clamp(R.D, -On.Half(R.S), On.Half(R.S)));
	From.Z = FMath::Max(From.Z, Behind + 1.1f);
	const moto::V3 To = moto::V3{At.X, At.Y, FMath::Lerp(Rise, At.Z, 0.6f)} + Ahead * Number("Ahead") + moto::V3{0.f, 0.f, Number("LookUp")};
	Look(MotoStyle::ToWorld(From) + FMath::VRand() * Shake * 100.f, MotoStyle::ToWorld(To), FMath::RadiansToDegrees(Sway) * 0.10f, Number("View") + Number("Fast") * Fast * Fast + (R.Boosting ? 5.f : 0.f));
}

void AMotoCamera::Parade(const moto::Race& Race, float Share)
{
	bFollowing = false;
	const moto::Track& On = Race.On();
	const float Line = -On.Chute() + 4.f;
	const float Wide = On.Half(Line) - 2.f;
	const float T = moto::Smooth(0.f, 1.f, Share);
	const float D = FMath::Lerp(-Wide, Race.Riders[0].D, T);
	const moto::V3 From = On.At(Line + FMath::Lerp(5.5f, 3.6f, T), D + 2.2f, FMath::Lerp(2.6f, 1.2f, T));
	Look(MotoStyle::ToWorld(From), MotoStyle::ToWorld(On.At(Line, D, 0.95f)), 0.f, 58.f);
}

void AMotoCamera::Watch(const moto::Race& Race, int32 Who, float DeltaSeconds)
{
	bFollowing = false;
	Clock += DeltaSeconds;
	Shot -= DeltaSeconds;
	const moto::Rider& R = Race.Riders[Who];
	const moto::Track& On = Race.On();
	const moto::V3 At = On.At(R.S, R.D, R.Z);
	if (Shot <= 0.f || (Kind == 0 && (Stand - At).Length() > 95.f))
	{
		Kind = (Kind + 1) % 3;
		Shot = Kind == 0 ? 7.f : 5.5f;
		// Somewhere beside the track, a bit ahead of them.
		const float S = R.S + 34.f + R.Speed;
		const float Side = Dice.Pick(2) ? 1.f : -1.f;
		Stand = On.At(S, Side * (On.Half(S) + 3.0f), 0.f);
		Stand.Z = On.Ground(S, Side * On.Half(S)) + Dice.In(1.2f, 3.8f);
		Sway = Dice.In(0.f, 6.28f);
	}
	if (Kind == 0)
	{
		const float Away = (Stand - At).Length();
		Look(MotoStyle::ToWorld(Stand), MotoStyle::ToWorld(At + moto::V3{0.f, 0.f, 0.9f}), 0.f, FMath::Clamp(1500.f / FMath::Max(Away, 1.f), 24.f, 82.f));
		return;
	}
	// Alongside, going slowly round them, or from the helicopter.
	const moto::Place Middle = On.Middle(R.S);
	const float Going = std::atan2(Middle.X.Y, Middle.X.X);
	const float Round = Going + (Kind == 1 ? 2.3f + 0.12f * Clock : Sway + 0.08f * Clock);
	const float Out = Kind == 1 ? 5.2f : 17.f;
	moto::V3 From = At + moto::V3{std::cos(Round) * Out, std::sin(Round) * Out, Kind == 1 ? 1.7f : 9.f};
	From.Z = FMath::Max(From.Z, FMath::Max(On.Land(From.X, From.Y), On.Ground(R.S, R.D)) + 1.0f);
	Look(MotoStyle::ToWorld(From), MotoStyle::ToWorld(At + moto::V3{0.f, 0.f, 1.0f}), 0.f, Kind == 1 ? 68.f : 60.f);
}
