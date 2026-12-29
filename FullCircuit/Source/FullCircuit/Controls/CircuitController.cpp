#include "Controls/CircuitController.h"

#include "InputCoreTypes.h"
#include "World/Bridge.h"

ACircuitController::ACircuitController()
{
	bShowMouseCursor = true;
	// The game mode points the view at its own camera.
	bAutoManageActiveCameraTarget = false;
}

void ACircuitController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

TArray<FKey> ACircuitController::KeysFor(const circuit::Tuning& Tune, const char* Action)
{
	TArray<FKey> Keys;
	for (const std::string& Name : Tune.List("Controls", "Keys", Action))
	{
		Keys.Add(FKey(FName(*Bridge::ToFString(Name))));
	}
	return Keys;
}

bool ACircuitController::Pressed(const circuit::Tuning& Tune, const char* Action) const
{
	return KeysFor(Tune, Action).ContainsByPredicate([this](const FKey& Key) { return WasInputKeyJustPressed(Key); });
}

bool ACircuitController::Held(const circuit::Tuning& Tune, const char* Action) const
{
	return KeysFor(Tune, Action).ContainsByPredicate([this](const FKey& Key) { return IsInputKeyDown(Key); });
}

FVector2D ACircuitController::Cursor() const
{
	float X = -1.f;
	float Y = -1.f;
	GetMousePosition(X, Y);
	return FVector2D(X, Y);
}

circuit::Controls ACircuitController::Read(const circuit::Tuning& Tune, float DeltaSeconds)
{
	circuit::Controls Out;
	const float Want = (Held(Tune, "Right") ? 1.f : 0.f) - (Held(Tune, "Left") ? 1.f : 0.f);
	const bool bBack = Want == 0.f || Want * Turned < 0.f;
	Turned = circuit::Towards(Turned, Want, Tune.Number("Controls", "Wheel", bBack ? "Return" : "Turn") * DeltaSeconds);
	const float Stick = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Dead = Tune.Number("Controls", "Wheel", "DeadZone");
	const float Over = FMath::Clamp((FMath::Abs(Stick) - Dead) / FMath::Max(0.05f, 1.f - Dead), 0.f, 1.f);
	Out.Steer = Over > 0.f ? FMath::Sign(Stick) * FMath::Pow(Over, Tune.Number("Controls", "Wheel", "Curve")) : Turned;
	Out.Gas = FMath::Max(Held(Tune, "Gas") ? 1.f : 0.f, GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
	Out.Brake = FMath::Max(Held(Tune, "Brake") ? 1.f : 0.f, GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	return Out;
}
