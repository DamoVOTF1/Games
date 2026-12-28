#include "Controls/MotoController.h"

#include "InputCoreTypes.h"
#include "World/MotoStyle.h"

AMotoController::AMotoController()
{
	bShowMouseCursor = true;
	// The game mode points the view at its own camera.
	bAutoManageActiveCameraTarget = false;
}

void AMotoController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

TArray<FKey> AMotoController::KeysFor(const moto::Tuning& Tune, const char* Action)
{
	TArray<FKey> Keys;
	for (const std::string& Name : Tune.List("Controls", "Keys", Action))
	{
		Keys.Add(FKey(FName(*MotoStyle::ToFString(Name))));
	}
	return Keys;
}

bool AMotoController::Pressed(const moto::Tuning& Tune, const char* Action) const
{
	for (const FKey& Key : KeysFor(Tune, Action))
	{
		if (WasInputKeyJustPressed(Key))
		{
			return true;
		}
	}
	return false;
}

bool AMotoController::Held(const moto::Tuning& Tune, const char* Action) const
{
	for (const FKey& Key : KeysFor(Tune, Action))
	{
		if (IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

FVector2D AMotoController::Cursor() const
{
	float X = -1.f;
	float Y = -1.f;
	GetMousePosition(X, Y);
	return FVector2D(X, Y);
}

moto::Controls AMotoController::Read(const moto::Tuning& Tune, float DeltaSeconds)
{
	moto::Controls C;
	const float Stick = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Want = (Held(Tune, "Right") ? 1.f : 0.f) - (Held(Tune, "Left") ? 1.f : 0.f);
	Bars = FMath::FInterpConstantTo(Bars, Want, DeltaSeconds, Want == 0.f || Want * Bars < 0.f ? 11.f : 6.5f);
	C.Steer = FMath::Abs(Stick) > 0.15f ? FMath::Sign(Stick) * FMath::Pow((FMath::Abs(Stick) - 0.15f) / 0.85f, 1.3f) : Bars;
	C.Gas = FMath::Max(Held(Tune, "Gas") ? 1.f : 0.f, GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
	C.Brake = FMath::Max(Held(Tune, "Brake") ? 1.f : 0.f, GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	C.Crouch = Held(Tune, "Crouch");
	C.Boost = Held(Tune, "Boost");
	return C;
}
