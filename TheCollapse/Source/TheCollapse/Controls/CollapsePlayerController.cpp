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

TArray<FKey> ACollapsePlayerController::KeysFor(const collapse::Tuning& Tune, const char* Action)
{
	TArray<FString> Names;
	CollapseStyle::Text(Tune, "Controls", "Keys", Action).ParseIntoArray(Names, TEXT(","));
	TArray<FKey> Keys;
	for (const FString& Name : Names)
	{
		Keys.Add(FKey(FName(*Name.TrimStartAndEnd())));
	}
	return Keys;
}

bool ACollapsePlayerController::Pressed(const collapse::Tuning& Tune, const char* Action, bool bNotMouse) const
{
	for (const FKey& Key : KeysFor(Tune, Action))
	{
		if (WasInputKeyJustPressed(Key) && !(bNotMouse && Key.IsMouseButton()))
		{
			return true;
		}
	}
	return false;
}

bool ACollapsePlayerController::Held(const collapse::Tuning& Tune, const char* Action) const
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

int32 ACollapsePlayerController::PressedNumber() const
{
	const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero};
	for (int32 I = 0; I < 10; ++I)
	{
		if (WasInputKeyJustPressed(Numbers[I]))
		{
			return I;
		}
	}
	return -1;
}

FKey ACollapsePlayerController::PressedAny() const
{
	TArray<FKey> All;
	EKeys::GetAllKeys(All);
	for (const FKey& Key : All)
	{
		if (!Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsGamepadKey() && !Key.IsTouch() && !Key.IsGesture() && Key != EKeys::AnyKey && WasInputKeyJustPressed(Key))
		{
			return Key;
		}
	}
	return EKeys::Invalid;
}

FVector2D ACollapsePlayerController::Cursor() const
{
	float X = -1.f;
	float Y = -1.f;
	GetMousePosition(X, Y);
	return FVector2D(X, Y);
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
	Input.Stand = Held(Tune, "Stand");
	Input.Dig = Held(Tune, "Dig");
	Input.Attack = Held(Tune, "Weapon");
	Input.Sprint = Held(Tune, "Sprint");
	Input.Jump = Pressed(Tune, "Jump");
	// 1 to 4 are weapons, or whatever is there instead. The first two spells have keys of their own, and 5 to 0 are all six.
	const int32 Number = PressedNumber();
	Input.Weapon = Number >= 0 && Number < collapse::WeaponSlots ? Number : -1;
	Input.Spell = Pressed(Tune, "SpellOne") ? 0 : Pressed(Tune, "SpellTwo") ? 1 : Number >= collapse::WeaponSlots ? Number - collapse::WeaponSlots : -1;
	Input.Potion = Pressed(Tune, "Potion");
	Input.ManaPotion = Pressed(Tune, "ManaPotion");
	return Input;
}
