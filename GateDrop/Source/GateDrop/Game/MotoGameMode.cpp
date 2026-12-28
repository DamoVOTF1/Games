#include "Game/MotoGameMode.h"

#include "Camera/MotoCamera.h"
#include "Controls/MotoController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Riders/MotoPack.h"
#include "Sound/MotoSpeaker.h"
#include "UI/MotoHUD.h"
#include "World/MotoStyle.h"
#include "World/MotoWorld.h"

namespace
{
	const TCHAR* const Section = TEXT("GateDrop");
	const char* const Levels[] = {"Rookie", "Pro", "Factory"};
	const TCHAR* const Qualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};
	constexpr float ParadeFor = 4.2f;

	int32 Round(int32 Value, int32 Count)
	{
		return ((Value % Count) + Count) % Count;
	}
}

AMotoGameMode::AMotoGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = AMotoController::StaticClass();
	HUDClass = AMotoHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void AMotoGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
}

void AMotoGameMode::BeginPlay()
{
	Super::BeginPlay();
	World3D = GetWorld()->SpawnActor<AMotoWorld>();
	Pack = GetWorld()->SpawnActor<AMotoPack>();
	Camera = GetWorld()->SpawnActor<AMotoCamera>();
	Speaker = GetWorld()->SpawnActor<AMotoSpeaker>();
	GConfig->GetInt(Section, TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Kit"), Kit, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Laps"), Laps, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	Level = FMath::Clamp(Level, 0, 2);
	Laps = FMath::Clamp(Laps, 1, 9);
	Volume = FMath::Clamp(Volume, 0, 10);
	if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Now = Settings->GetOverallScalabilityLevel();
		Graphics = Now >= 0 && Now < 5 ? Now : 3;
	}
	Load();
}

void AMotoGameMode::Load()
{
	Race.Reset();
	Track.Reset();
	Tune = MakeUnique<moto::Tuning>();
	for (const std::string& Area : moto::Tuning::Areas())
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Tuning") / MotoStyle::ToFString(Area) + TEXT(".ini");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogGateDrop, Error, TEXT("Could not read %s"), *Path);
			continue;
		}
		Tune->Load(Area, std::string(TCHAR_TO_UTF8(*Text)));
	}
	Tune->Load("Sounds", "[Mix]\nEverything=" + std::to_string(static_cast<float>(Volume) * 0.1f) + "\n");
	Track = MakeUnique<moto::Track>(*Tune);
	Race = MakeUnique<moto::Race>(*Tune, *Track);
	World3D->Build(*Tune, *Track);
	Camera->Setup(*Tune);
	Speaker->Setup(*Tune);
	ShowTitle();
	for (const std::string& Key : Tune->Missing())
	{
		UE_LOG(LogGateDrop, Warning, TEXT("Missing from the tuning files: %s"), *MotoStyle::ToFString(Key));
	}
}

void AMotoGameMode::Show(EMotoScreen What)
{
	Screen = What;
	Shown = 0.f;
	Selected = 0;
}

void AMotoGameMode::ShowTitle()
{
	// Everybody rides round by themselves behind the title.
	Race->Line(static_cast<uint32>(FDateTime::Now().GetTicks()), "Pro");
	Race->Laps = 1000;
	Race->Watching = true;
	Race->Now = moto::Stage::Racing;
	for (int32 I = 0; I < 60 * 26; ++I)
	{
		Race->Advance(1.f / 60.f, moto::Controls());
	}
	Race->Events.clear();
	Pack->Dress(*Tune, *Race, Kit);
	GateDown = 1.f;
	Show(EMotoScreen::Title);
}

FString AMotoGameMode::RecordKey() const
{
	return FString::Printf(TEXT("Best%s%d"), UTF8_TO_TCHAR(Levels[Level]), Laps);
}

void AMotoGameMode::Line()
{
	Race->Watching = false;
	Race->Line(static_cast<uint32>(FDateTime::Now().GetTicks()), Levels[Level]);
	Race->Laps = Laps;
	Hold = FMath::FRandRange(2.4f, 4.6f);
	GateDown = 0.f;
	Record = 0.f;
	bRecord = false;
	GConfig->GetFloat(Section, *RecordKey(), Record, GGameUserSettingsIni);
	Pack->Dress(*Tune, *Race, Kit);
	Show(EMotoScreen::Parade);
}

void AMotoGameMode::Save() const
{
	GConfig->SetInt(Section, TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Kit"), Kit, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Laps"), Laps, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ---- Menus -------------------------------------------------------------------------------

TArray<FMotoRow> AMotoGameMode::GetRows() const
{
	TArray<FMotoRow> Rows;
	if (Screen == EMotoScreen::Title && Tune)
	{
		const TArray<FString> Kits = AMotoPack::KitNames(*Tune);
		Rows.Add({EMotoRow::Race, TEXT("Race"), FString()});
		Rows.Add({EMotoRow::Level, TEXT("Rivals"), FString(UTF8_TO_TCHAR(Levels[Level]))});
		Rows.Add({EMotoRow::Kit, TEXT("Your kit"), Kits.IsEmpty() ? FString() : Kits[Round(Kit, Kits.Num())]});
		Rows.Add({EMotoRow::Laps, TEXT("Laps"), FString::FromInt(Laps)});
		Rows.Add({EMotoRow::Sound, TEXT("Sound"), Volume == 0 ? FString(TEXT("Off")) : FString::FromInt(Volume)});
		Rows.Add({EMotoRow::Graphics, TEXT("Graphics"), Qualities[Graphics]});
		Rows.Add({EMotoRow::Quit, TEXT("Quit"), FString()});
	}
	else if (Screen == EMotoScreen::Paused)
	{
		Rows.Add({EMotoRow::Resume, TEXT("Carry on"), FString()});
		Rows.Add({EMotoRow::Again, TEXT("Start again"), FString()});
		Rows.Add({EMotoRow::Leave, TEXT("Leave the race"), FString()});
	}
	else if (Screen == EMotoScreen::Results)
	{
		Rows.Add({EMotoRow::Again, TEXT("Race again"), FString()});
		Rows.Add({EMotoRow::Leave, TEXT("Back to the start"), FString()});
	}
	return Rows;
}

void AMotoGameMode::Choose(const FMotoRow& Row, int32 Step)
{
	Speaker->Play(Row.Value.IsEmpty() ? moto::Noise_::Pick : moto::Noise_::Tick);
	switch (Row.Does)
	{
	case EMotoRow::Race:
	case EMotoRow::Again:
		Speaker->Quiet(false);
		Line();
		break;
	case EMotoRow::Level: Level = Round(Level + Step, 3); break;
	case EMotoRow::Kit:
		Kit = Round(Kit + Step, FMath::Max(1, AMotoPack::KitNames(*Tune).Num()));
		Pack->Dress(*Tune, *Race, Kit);
		break;
	case EMotoRow::Laps: Laps = Round(Laps - 1 + Step, 9) + 1; break;
	case EMotoRow::Sound:
		Volume = FMath::Clamp(Volume + Step, 0, 10);
		Tune->Load("Sounds", "[Mix]\nEverything=" + std::to_string(static_cast<float>(Volume) * 0.1f) + "\n");
		Speaker->Setup(*Tune);
		break;
	case EMotoRow::Graphics:
		Graphics = Round(Graphics + Step, 5);
		if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			Settings->SetOverallScalabilityLevel(Graphics);
			Settings->ApplySettings(false);
			Settings->SaveSettings();
		}
		break;
	case EMotoRow::Quit: UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); break;
	case EMotoRow::Resume:
		Speaker->Quiet(false);
		Screen = Before;
		break;
	case EMotoRow::Leave:
		Speaker->Quiet(false);
		ShowTitle();
		break;
	default: break;
	}
	Save();
}

void AMotoGameMode::RunMenu(const AMotoController& Player, const AMotoHUD& Display)
{
	const TArray<FMotoRow> Rows = GetRows();
	if (Rows.IsEmpty())
	{
		return;
	}
	const auto Key = [&Player](const FKey& Which) { return Player.WasInputKeyJustPressed(Which); };
	const FVector2D Cursor = Player.Cursor();
	const int32 Under = Display.RowAt(Cursor);
	const int32 Was = Selected;
	if (!Cursor.Equals(LastCursor, 0.5) && Rows.IsValidIndex(Under))
	{
		Selected = Under;
	}
	LastCursor = Cursor;
	if (Key(EKeys::Up) || Key(EKeys::W) || Key(EKeys::Gamepad_DPad_Up) || Key(EKeys::Gamepad_LeftStick_Up))
	{
		Selected = Round(Selected - 1, Rows.Num());
	}
	if (Key(EKeys::Down) || Key(EKeys::S) || Key(EKeys::Gamepad_DPad_Down) || Key(EKeys::Gamepad_LeftStick_Down))
	{
		Selected = Round(Selected + 1, Rows.Num());
	}
	Selected = FMath::Clamp(Selected, 0, Rows.Num() - 1);
	if (Selected != Was)
	{
		Speaker->Play(moto::Noise_::Tick);
	}
	const FMotoRow& Row = Rows[Selected];
	const int32 Sideways = Key(EKeys::Right) || Key(EKeys::D) || Key(EKeys::Gamepad_DPad_Right) || Key(EKeys::Gamepad_LeftStick_Right) ? 1
		: Key(EKeys::Left) || Key(EKeys::A) || Key(EKeys::Gamepad_DPad_Left) || Key(EKeys::Gamepad_LeftStick_Left) ? -1 : 0;
	const bool bClicked = Key(EKeys::LeftMouseButton) && Under == Selected;
	if (!Row.Value.IsEmpty() && Sideways != 0)
	{
		Choose(Row, Sideways);
	}
	else if (bClicked || Key(EKeys::Enter) || Key(EKeys::SpaceBar) || Key(EKeys::Gamepad_FaceButton_Bottom))
	{
		Choose(Row, 1);
	}
}

// ---- Every frame ---------------------------------------------------------------------------

void AMotoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AMotoController* Player = Cast<AMotoController>(GetWorld()->GetFirstPlayerController());
	AMotoHUD* Display = Player ? Cast<AMotoHUD>(Player->GetHUD()) : nullptr;
	if (!Player || !Display || !Race)
	{
		return;
	}
	if (Player->GetViewTarget() != Camera)
	{
		Player->SetViewTarget(Camera);
	}
	// A long wait, such as while everything loads, does not count.
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.1f);
	Shown += DeltaSeconds;
	Player->bShowMouseCursor = Screen != EMotoScreen::Racing && Screen != EMotoScreen::Parade;

	if (Player->Pressed(*Tune, "Reload"))
	{
		Speaker->Quiet(false);
		Load();
		return;
	}
	if (Player->Pressed(*Tune, "Pause"))
	{
		if (Screen == EMotoScreen::Racing || Screen == EMotoScreen::Parade)
		{
			Before = Screen;
			Show(EMotoScreen::Paused);
			Speaker->Quiet(true);
			return;
		}
		if (Screen == EMotoScreen::Paused)
		{
			Speaker->Quiet(false);
			Screen = Before;
			return;
		}
	}
	RunMenu(*Player, *Display);
	if (Screen == EMotoScreen::Paused)
	{
		return;
	}

	// ---- The race
	Seconds += DeltaSeconds;
	Race->Events.clear();
	const moto::Controls Hands = Player->Read(*Tune, DeltaSeconds);
	if (Screen == EMotoScreen::Parade)
	{
		const bool bSkip = Shown > 0.4f && (Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Enter) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom));
		if (Shown > ParadeFor || bSkip)
		{
			Race->Now = moto::Stage::Racing;
			Race->Clock = -Hold;
			Camera->Snap();
			Show(EMotoScreen::Racing);
			Speaker->Play(moto::Noise_::Beep);
		}
	}
	Race->Advance(DeltaSeconds, Hands);
	if (Screen == EMotoScreen::Racing)
	{
		if (Player->Pressed(*Tune, "View"))
		{
			Camera->NextView();
		}
		const moto::Rider& Me = Race->Riders[0];
		if (Me.HasFinished() && Race->Clock > Me.FinishTime + 2.6f)
		{
			bRecord = Record <= 0.f || Me.FinishTime < Record;
			if (bRecord)
			{
				Record = Me.FinishTime;
				GConfig->SetFloat(Section, *RecordKey(), Record, GGameUserSettingsIni);
				GConfig->Flush(false, GGameUserSettingsIni);
			}
			Show(EMotoScreen::Results);
		}
	}
	GateDown = Race->Clock >= 0.f ? FMath::Min(1.f, GateDown + DeltaSeconds * 7.f) : 0.f;

	// ---- What it looks and sounds like
	const std::vector<moto::Event>& Events = Race->Events;
	int32 Star = 0;
	if (Screen == EMotoScreen::Title)
	{
		// Changes who it is watching now and then.
		Star = Race->Order[static_cast<size_t>(Seconds / 19.f) % 12];
		Camera->Watch(*Race, Star, DeltaSeconds);
	}
	else if (Screen == EMotoScreen::Parade)
	{
		Camera->Parade(*Race, Shown / ParadeFor);
	}
	else if (Screen == EMotoScreen::Results || (Race->Riders[0].HasFinished() && Race->Clock > Race->Riders[0].FinishTime + 1.1f))
	{
		Camera->Watch(*Race, 0, DeltaSeconds);
	}
	else
	{
		Camera->Follow(*Tune, *Race, 0, Events, DeltaSeconds);
	}
	const FVector Eye = Camera->GetActorLocation();
	const FQuat Turn = Camera->GetActorQuat();
	const float Gone = Screen == EMotoScreen::Title ? Tune->Number("World", "Light", "StartScreen") : FMath::Clamp((Race->Riders[0].S + Track->Chute()) / (Race->Distance() + Track->Chute()), 0.f, 1.f);
	World3D->Light(*Tune, Gone);
	const bool bShow = Screen == EMotoScreen::Results || Race->Riders[0].HasFinished();
	World3D->Animate(Seconds, DeltaSeconds, *Race, Events, GateDown * GateDown, Eye, Turn, bShow);
	Pack->Show(*Race, Seconds, Eye, Camera->IsInHelmet());
	Speaker->Hear(*Race, Star, Events, Eye, Turn.GetRightVector(), DeltaSeconds);
	if (World3D->HasBang())
	{
		Speaker->Play(moto::Noise_::Bang, 0.35f);
	}
	Display->AddEvents(Events);
}
