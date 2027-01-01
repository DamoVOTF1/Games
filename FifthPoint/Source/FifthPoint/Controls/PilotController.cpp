#include "Controls/PilotController.h"

#include "InputCoreTypes.h"
#include "World/Style.h"

APilotController::APilotController()
{
	bShowMouseCursor = true;
	// The game mode points the view at its own camera.
	bAutoManageActiveCameraTarget = false;
}

void APilotController::BeginPlay()
{
	Super::BeginPlay();
	SetFlying(false);
}

void APilotController::SetFlying(bool bNow)
{
	if (bSet && bNow == bFlying)
	{
		return;
	}
	bSet = true;
	bFlying = bNow;
	bShowMouseCursor = !bNow;
	Stick = FVector2D::ZeroVector;
	if (bNow)
	{
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
}

TArray<FKey> APilotController::KeysFor(const fp::Tuning& Tune, const char* Action)
{
	TArray<FKey> Keys;
	for (const std::string& Name : Tune.List("Controls", "Keys", Action))
	{
		Keys.Add(FKey(FName(*Style::ToFString(Name))));
	}
	return Keys;
}

bool APilotController::Pressed(const fp::Tuning& Tune, const char* Action) const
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

bool APilotController::Held(const fp::Tuning& Tune, const char* Action) const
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

FVector2D APilotController::Cursor() const
{
	float X = -1.f;
	float Y = -1.f;
	GetMousePosition(X, Y);
	return FVector2D(X, Y);
}

float APilotController::Bend(float Raw)
{
	// Nothing near the middle, and gentle just outside it
	const float Out = FMath::Clamp((FMath::Abs(Raw) - 0.12f) / 0.88f, 0.f, 1.f);
	return FMath::Sign(Raw) * FMath::Pow(Out, 1.6f);
}

fp::Hands APilotController::Read(const fp::Tuning& Tune, bool bInvert, float DeltaSeconds)
{
	fp::Hands Do;
	float X = 0.f;
	float Y = 0.f;
	GetInputMouseDelta(X, Y);
	const float Speed = Tune.Number("Controls", "Mouse", "Speed");
	if (Held(Tune, "Head"))
	{
		// The mouse has the pilot's head now, and the ship goes on the way it was going
		const float Quick = Tune.Number("Controls", "Mouse", "Head");
		Head += FVector2D(X * Quick, Y * Quick * (bInvert ? -1.f : 1.f));
		Head.X = FMath::Clamp(Head.X, -150.0, 150.0);
		Head.Y = FMath::Clamp(Head.Y, -50.0, 80.0);
		X = Y = 0.f;
		Stick = FVector2D::ZeroVector;
	}
	else
	{
		Head = FVector2D::ZeroVector;
	}
	Stick += FVector2D(X * Speed, Y * Speed);
	if (Stick.SizeSquared() > 1.0)
	{
		Stick.Normalize();
	}
	Stick *= FMath::Exp(-Tune.Number("Controls", "Mouse", "Centre") * DeltaSeconds);
	const auto Shape = [](double A) { return static_cast<float>(FMath::Sign(A) * FMath::Pow(FMath::Abs(A), 1.35)); };
	const float Over = bInvert ? -1.f : 1.f;
	Do.Right = FMath::Clamp(Shape(Stick.X) + Bend(GetInputAnalogKeyState(EKeys::Gamepad_LeftX)), -1.f, 1.f);
	Do.Up = FMath::Clamp(Over * (Shape(Stick.Y) + Bend(GetInputAnalogKeyState(EKeys::Gamepad_LeftY))), -1.f, 1.f);
	Do.Lean = FMath::Clamp((Held(Tune, "RollRight") ? 1.f : 0.f) - (Held(Tune, "RollLeft") ? 1.f : 0.f), -1.f, 1.f);
	Do.Side = FMath::Clamp((Held(Tune, "SideRight") ? 1.f : 0.f) - (Held(Tune, "SideLeft") ? 1.f : 0.f) + Bend(GetInputAnalogKeyState(EKeys::Gamepad_RightX)), -1.f, 1.f);
	Do.Power = (Held(Tune, "Faster") ? 1.f : 0.f) - (Held(Tune, "Slower") ? 1.f : 0.f);
	Do.Set = Pressed(Tune, "Stop") ? 0 : Pressed(Tune, "Full") ? 10 : -1;
	Do.bBurn = Held(Tune, "Burner");
	Do.bDrift = Held(Tune, "Drift");
	Do.bMatch = Pressed(Tune, "Match");
	Do.bForm = Pressed(Tune, "Form");
	Do.bGun = Held(Tune, "Guns");
	Do.bMissile = Held(Tune, "Missile");
	Do.bNext = Pressed(Tune, "Next");
	Do.bNear = Pressed(Tune, "Nearest");
	Do.bWho = Pressed(Tune, "Attacker");
	return Do;
}
