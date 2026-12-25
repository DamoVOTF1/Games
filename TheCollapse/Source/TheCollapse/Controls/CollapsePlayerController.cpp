#include "Controls/CollapsePlayerController.h"

#include "InputCoreTypes.h"
#include "Models/CollapseStyle.h"

ACollapsePlayerController::ACollapsePlayerController()
{
	bShowMouseCursor = true;
	// The game mode points the view at the isometric camera.
	bAutoManageActiveCameraTarget = false;
}

void ACollapsePlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

FKey ACollapsePlayerController::KeyFor(const collapse::Tuning& Tune, const char* Action)
{
	return FKey(FName(*CollapseStyle::Text(Tune, "Controls", "Keys", Action)));
}

bool ACollapsePlayerController::Pressed(const collapse::Tuning& Tune, const char* Action) const
{
	return WasInputKeyJustPressed(KeyFor(Tune, Action));
}

bool ACollapsePlayerController::Held(const collapse::Tuning& Tune, const char* Action) const
{
	return IsInputKeyDown(KeyFor(Tune, Action));
}

int32 ACollapsePlayerController::PressedNumber() const
{
	const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	for (int32 I = 0; I < 9; ++I)
	{
		if (WasInputKeyJustPressed(Numbers[I]))
		{
			return I;
		}
	}
	return -1;
}

collapse::PlayerInput ACollapsePlayerController::ReadInput(const collapse::Tuning& Tune, collapse::Vec PlayerPos) const
{
	collapse::PlayerInput Input;
	const float Turn = FMath::DegreesToRadians(Tune.Number("Camera", "View", "Turn"));
	const collapse::Vec Up{FMath::Cos(Turn), FMath::Sin(Turn)};
	const collapse::Vec Right{-FMath::Sin(Turn), FMath::Cos(Turn)};
	const float Along = (Held(Tune, "Up") ? 1.f : 0.f) - (Held(Tune, "Down") ? 1.f : 0.f);
	const float Across = (Held(Tune, "Right") ? 1.f : 0.f) - (Held(Tune, "Left") ? 1.f : 0.f);
	Input.Move = (Up * Along + Right * Across).Unit();

	Input.Aim = PlayerPos;
	FVector Origin;
	FVector Direction;
	if (DeprojectMousePositionToWorld(Origin, Direction) && Direction.Z < -0.01)
	{
		// Where the cursor meets a plane half way up the blocks.
		const double Reach = (0.5 * CollapseStyle::Block - Origin.Z) / Direction.Z;
		Input.Aim = CollapseStyle::ToMap(Origin + Direction * Reach);
	}
	Input.Attack = Held(Tune, "Attack");
	Input.Sprint = Held(Tune, "Sprint");
	Input.Jump = Pressed(Tune, "Jump");
	Input.Spell = PressedNumber();
	Input.Potion = Pressed(Tune, "Potion");
	return Input;
}
