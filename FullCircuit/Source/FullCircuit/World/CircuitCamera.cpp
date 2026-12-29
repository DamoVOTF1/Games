#include "World/CircuitCamera.h"

#include "Camera/CameraComponent.h"
#include "World/Bridge.h"

ACircuitCamera::ACircuitCamera()
{
	PrimaryActorTick.bCanEverTick = false;
	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	RootComponent = Lens;
	// Framing works out the view from side to side for whatever screen this is, and Unreal would otherwise change it.
	Lens->SetConstraintAspectRatio(false);
	Lens->bOverrideAspectRatioAxisConstraint = true;
	Lens->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
}

void ACircuitCamera::Setup(const circuit::Tuning& Tune)
{
	const auto Number = [&Tune](const char* Key) { return Tune.Number("Camera", "Picture", Key); };
	FPostProcessSettings& Post = Lens->PostProcessSettings;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = Number("Bloom");
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.2f;
	Post.bOverride_AutoExposureMinBrightness = true;
	Post.AutoExposureMinBrightness = -1.f;
	Post.bOverride_AutoExposureMaxBrightness = true;
	Post.AutoExposureMaxBrightness = 6.f;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = Number("Brightness");
	Post.bOverride_AutoExposureSpeedUp = true;
	Post.AutoExposureSpeedUp = 6.f;
	Post.bOverride_AutoExposureSpeedDown = true;
	Post.AutoExposureSpeedDown = 6.f;
	Post.bOverride_ColorSaturation = true;
	Post.ColorSaturation = FVector4(1.0, 1.0, 1.0, Number("Saturation"));
	Post.bOverride_ColorContrast = true;
	Post.ColorContrast = FVector4(1.0, 1.0, 1.0, Number("Contrast"));
}

void ACircuitCamera::Look(const circuit::Shot& From)
{
	const FVector Eye = Bridge::ToWorld(From.Eye);
	const FVector Ahead = (Bridge::ToWorld(From.At) - Eye).GetSafeNormal();
	SetActorLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Ahead, FVector(From.Up.X, From.Up.Y, From.Up.Z)).Rotator());
	Lens->SetFieldOfView(From.FieldOfView);
	// Close to the karts, whatever is nearer or further than what it looks at is out of focus.
	FPostProcessSettings& Post = Lens->PostProcessSettings;
	const bool bSoft = From.Stop > 0.f;
	Post.bOverride_DepthOfFieldFstop = true;
	Post.DepthOfFieldFstop = bSoft ? From.Stop : 32.f;
	Post.bOverride_DepthOfFieldSensorWidth = true;
	Post.DepthOfFieldSensorWidth = 24.576f;
	Post.bOverride_DepthOfFieldFocalDistance = true;
	Post.DepthOfFieldFocalDistance = bSoft ? static_cast<float>((Bridge::ToWorld(From.At) - Eye).Size()) : 0.f; // 0 turns it off
}
