#include "Game/PointGameMode.h"

#include "Controls/PilotController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/Speaker.h"
#include "UI/PilotHUD.h"
#include "World/PilotCamera.h"
#include "World/SpaceWorld.h"
#include "World/Style.h"

namespace
{
	const TCHAR* const Section = TEXT("FifthPoint");
	const TCHAR* const Qualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};

	int32 Round(int32 Value, int32 Count)
	{
		return ((Value % Count) + Count) % Count;
	}
}

APointGameMode::APointGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = APilotController::StaticClass();
	HUDClass = APilotHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void APointGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
}

void APointGameMode::BeginPlay()
{
	Super::BeginPlay();
	Space = GetWorld()->SpawnActor<ASpaceWorld>();
	Camera = GetWorld()->SpawnActor<APilotCamera>();
	Speaker = GetWorld()->SpawnActor<ASpeaker>();
	GConfig->GetBool(Section, TEXT("Invert"), bInvert, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	Volume = FMath::Clamp(Volume, 0, 10);
	if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Now = Settings->GetOverallScalabilityLevel();
		Graphics = Now >= 0 && Now < 5 ? Now : 3;
	}
	Load();
}

void APointGameMode::SetVolume()
{
	Tune->Load("Sounds", "[Mix]\nEverything=" + std::to_string(static_cast<float>(Volume) * 0.1f) + "\n");
	Speaker->Setup(*Tune);
}

void APointGameMode::Load()
{
	Mission.Reset();
	Tune = MakeUnique<fp::Tuning>();
	for (const std::string& Area : fp::Tuning::Areas())
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Tuning") / Style::ToFString(Area) + TEXT(".ini");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogFifthPoint, Error, TEXT("Could not read %s"), *Path);
			continue;
		}
		Tune->Load(Area, std::string(TCHAR_TO_UTF8(*Text)));
	}
	Gallery.Reset();
	for (const std::string& Name : Tune->Sections("Ships", ""))
	{
		// The ring of the station is not a ship
		if (Name != "StationRing")
		{
			Gallery.Add(Style::ToFString(Name));
		}
	}
	if (!Chart.Read(Style::Text(TEXT("Stars/Systems.csv")), Style::Text(TEXT("Stars/Links.csv"))))
	{
		UE_LOG(LogFifthPoint, Error, TEXT("The star map is missing or damaged. Run Tools/make_stars.py"));
	}
	Picked = FMath::Clamp(Picked, 0, FMath::Max(0, static_cast<int32>(Chart.All.size()) - 1));
	Space->Build(*Tune);
	Camera->Setup(*Tune);
	SetVolume();
	Begin();
	Show(EPointScreen::Title);
	for (const std::string& Key : Tune->Missing())
	{
		UE_LOG(LogFifthPoint, Warning, TEXT("Missing from the tuning files: %s"), *Style::ToFString(Key));
	}
}

void APointGameMode::Begin()
{
	Mission = MakeUnique<fp::Mission>(*Tune, "Mission01");
	for (const fp::Thing& Thing : Mission->Things)
	{
		if (!Thing.Solid)
		{
			if (const std::shared_ptr<fp::Walls> Walls = Style::Solid(Style::ToFString(Thing.Model)))
			{
				Mission->Harden(Thing.Model, Walls);
			}
		}
	}
	for (int32 I = 0; I < static_cast<int32>(Mission->Lines.size()); ++I)
	{
		int32 PerSecond = 24000;
		if (const std::vector<int16_t>* Said = Style::Voice(Style::ToFString(Mission->Lines[I].Id), PerSecond))
		{
			Mission->Time(I, static_cast<float>(Said->size()) / static_cast<float>(PerSecond) + 0.15f);
		}
	}
	Space->Fill(*Mission);
	Camera->Snap();
	Speaker->Hush();
}

void APointGameMode::Show(EPointScreen What)
{
	Screen = What;
	Shown = 0.f;
	Selected = 0;
	Space->Display(What == EPointScreen::Ships ? GetShip() : FString());
}

void APointGameMode::Save() const
{
	GConfig->SetBool(Section, TEXT("Invert"), bInvert, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ---- Menus -------------------------------------------------------------------------------

TArray<FPointRow> APointGameMode::GetRows() const
{
	TArray<FPointRow> Rows;
	const FString Inverted = bInvert ? TEXT("On") : TEXT("Off");
	const FString Loud = Volume == 0 ? FString(TEXT("Off")) : FString::FromInt(Volume);
	switch (Screen)
	{
	case EPointScreen::Title:
		Rows.Add({EPointRow::Start, TEXT("Report for duty"), FString()});
		Rows.Add({EPointRow::Ships, TEXT("Ships"), FString()});
		Rows.Add({EPointRow::Map, TEXT("Star map"), FString()});
		Rows.Add({EPointRow::Invert, TEXT("Invert pitch"), Inverted});
		Rows.Add({EPointRow::Sound, TEXT("Sound"), Loud});
		Rows.Add({EPointRow::Graphics, TEXT("Graphics"), Qualities[Graphics]});
		Rows.Add({EPointRow::Quit, TEXT("Quit"), FString()});
		break;
	case EPointScreen::Ships:
		Rows.Add({EPointRow::Ship, TEXT("Ship"), FString::Printf(TEXT("%d of %d"), Ship + 1, Gallery.Num())});
		Rows.Add({EPointRow::Leave, TEXT("Back"), FString()});
		break;
	case EPointScreen::Map:
		if (Chart.All.empty())
		{
			Rows.Add({EPointRow::Leave, TEXT("Back"), FString()});
			break;
		}
		Rows.Add({EPointRow::System, TEXT("System"), Style::ToFString(Chart.All[Picked].Name)});
		Rows.Add({EPointRow::Leave, TEXT("Back"), FString()});
		break;
	case EPointScreen::Briefing:
		Rows.Add({EPointRow::Launch, TEXT("Begin the crossing"), FString()});
		Rows.Add({EPointRow::Leave, TEXT("Back"), FString()});
		break;
	case EPointScreen::Paused:
		Rows.Add({EPointRow::Resume, TEXT("Carry on"), FString()});
		Rows.Add({EPointRow::Invert, TEXT("Invert pitch"), Inverted});
		Rows.Add({EPointRow::Sound, TEXT("Sound"), Loud});
		Rows.Add({EPointRow::Again, TEXT("Start the mission again"), FString()});
		Rows.Add({EPointRow::Leave, TEXT("Leave"), FString()});
		break;
	case EPointScreen::Debrief:
		Rows.Add({EPointRow::Leave, TEXT("Done"), FString()});
		Rows.Add({EPointRow::Again, TEXT("Fly it again"), FString()});
		break;
	default: break;
	}
	return Rows;
}

void APointGameMode::Choose(const FPointRow& Row, int32 Step)
{
	Speaker->Play(Row.Value.IsEmpty() ? fp::Noise::Pick : fp::Noise::Tick);
	switch (Row.Does)
	{
	case EPointRow::Start: Show(EPointScreen::Briefing); break;
	case EPointRow::Ships: Show(EPointScreen::Ships); break;
	case EPointRow::Map: Show(EPointScreen::Map); break;
	case EPointRow::Launch:
	case EPointRow::Again:
		Speaker->Quiet(false);
		Speaker->Cut();
		Begin();
		Show(EPointScreen::Flying);
		Speaker->Play(fp::Noise::Cross);
		break;
	case EPointRow::Resume:
		Speaker->Quiet(false);
		Screen = EPointScreen::Flying;
		break;
	case EPointRow::Leave:
		Speaker->Quiet(false);
		Speaker->Cut();
		Begin();
		Show(EPointScreen::Title);
		break;
	case EPointRow::Invert: bInvert = !bInvert; break;
	case EPointRow::Sound:
		Volume = FMath::Clamp(Volume + Step, 0, 10);
		SetVolume();
		break;
	case EPointRow::Graphics:
		Graphics = Round(Graphics + Step, 5);
		if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			Settings->SetOverallScalabilityLevel(Graphics);
			Settings->ApplySettings(false);
			Settings->SaveSettings();
		}
		break;
	case EPointRow::Ship:
		Ship = Round(Ship + Step, FMath::Max(1, Gallery.Num()));
		Space->Display(GetShip());
		break;
	case EPointRow::System:
	{
		// The ones that can be crossed to, nearest first
		const int32 Count = static_cast<int32>(Chart.All.size());
		int32 To = Picked;
		for (int32 I = 0; I < Count; ++I)
		{
			To = Round(To + Step, Count);
			if (Chart.All[To].Jumps >= 0)
			{
				break;
			}
		}
		Pick(To);
		break;
	}
	case EPointRow::Quit: UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); break;
	default: break;
	}
	Save();
}

void APointGameMode::RunMenu(const APilotController& Player, const APilotHUD& Display)
{
	const TArray<FPointRow> Rows = GetRows();
	if (Rows.IsEmpty() || Shown < 0.15f)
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
		Speaker->Play(fp::Noise::Tick);
	}
	const FPointRow Row = Rows[Selected];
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

void APointGameMode::Pick(int32 Which)
{
	if (Which >= 0 && Which < static_cast<int32>(Chart.All.size()) && Which != Picked)
	{
		Picked = Which;
		Speaker->Play(fp::Noise::Tick);
	}
}

void APointGameMode::RunMap(const APilotController& Player, const APilotHUD& Display, float DeltaSeconds)
{
	const FVector2D Cursor = Player.Cursor();
	const auto Down = [&Player](const FKey& Which) { return Player.IsInputKeyDown(Which); };
	Untouched += DeltaSeconds;
	if (Player.WasInputKeyJustPressed(EKeys::LeftMouseButton) && Display.RowAt(Cursor) < 0)
	{
		bDragging = true;
		bDragged = false;
		DragFrom = Cursor;
	}
	if (bDragging)
	{
		const FVector2D By = Cursor - DragFrom;
		if (bDragged || By.Size() > 6.0)
		{
			bDragged = true;
			DragFrom = Cursor;
			Watcher.Turn(static_cast<float>(-By.X) * 0.0045f, static_cast<float>(By.Y) * 0.0045f);
			Untouched = 0.f;
		}
		if (!Down(EKeys::LeftMouseButton))
		{
			bDragging = false;
			if (!bDragged)
			{
				Pick(Display.StarUnder());
			}
		}
	}
	// A controller turns it with the right stick, and the triggers go nearer and further
	const float Across = Player.GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const float Over = Player.GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	if (FMath::Abs(Across) > 0.2f || FMath::Abs(Over) > 0.2f)
	{
		Watcher.Turn(Across * 1.6f * DeltaSeconds, Over * 1.1f * DeltaSeconds);
		Untouched = 0.f;
	}
	float Closer = (Player.WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (Player.WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	Closer += ((Down(EKeys::Gamepad_RightTrigger) ? 1.f : 0.f) - (Down(EKeys::Gamepad_LeftTrigger) ? 1.f : 0.f)) * 6.f * DeltaSeconds;
	if (Closer != 0.f)
	{
		Watcher.Closer(Closer);
	}
	if (Untouched > 4.f)
	{
		Watcher.Turn(0.05f * DeltaSeconds, 0.f);
	}
	if (!Chart.All.empty())
	{
		Watcher.Middle = fp::Ease(Watcher.Middle, Chart.All[Picked].At, 3.f, DeltaSeconds);
	}
}

// ---- Every frame ---------------------------------------------------------------------------

void APointGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APilotController* Player = Cast<APilotController>(GetWorld()->GetFirstPlayerController());
	APilotHUD* Display = Player ? Cast<APilotHUD>(Player->GetHUD()) : nullptr;
	if (!Player || !Display || !Mission)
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
	Seconds += DeltaSeconds;
	Player->SetFlying(Screen == EPointScreen::Flying);

	if (Player->Pressed(*Tune, "Reload"))
	{
		Speaker->Quiet(false);
		Load();
		return;
	}
	if (Player->Pressed(*Tune, "Pause"))
	{
		if (Screen == EPointScreen::Flying)
		{
			Show(EPointScreen::Paused);
			Speaker->Quiet(true);
			return;
		}
		if (Screen == EPointScreen::Paused)
		{
			Speaker->Quiet(false);
			Screen = EPointScreen::Flying;
			return;
		}
		if (Screen == EPointScreen::Ships || Screen == EPointScreen::Map || Screen == EPointScreen::Briefing)
		{
			Show(EPointScreen::Title);
			return;
		}
	}
	RunMenu(*Player, *Display);
	if (Screen == EPointScreen::Map)
	{
		RunMap(*Player, *Display, DeltaSeconds);
	}

	const int32 Home = Mission->Find("Warthog");
	const bool bPlaying = Screen == EPointScreen::Flying || Screen == EPointScreen::Debrief;
	const float Step = Screen == EPointScreen::Paused ? 0.f : DeltaSeconds;
	if (bPlaying)
	{
		const fp::Hands Do = Screen == EPointScreen::Flying ? Player->Read(*Tune, bInvert, DeltaSeconds) : fp::Hands();
		Stick = Player->GetStick();
		if (Player->Pressed(*Tune, "View") && Mission->HasStick())
		{
			Camera->NextView();
		}
		if (Mission->Clock < fp::Mission::Crossing - 0.7f && Shown > 0.6f && (Player->Pressed(*Tune, "Drift") || Player->WasInputKeyJustPressed(EKeys::Enter)))
		{
			Mission->Skip();
			Speaker->Cut();
			Camera->Snap();
		}
		Mission->Advance(DeltaSeconds, Do);
		for (const fp::Event& Event : Mission->Events)
		{
			if (Event.What == fp::Happening::Scraped)
			{
				Camera->Jolt(FMath::Clamp(Event.Hard / 25.f, 0.3f, 1.6f));
			}
		}
		Display->AddEvents(*Mission);
		Speaker->Hear(*Mission);
		Camera->Fly(*Mission, Player->Held(*Tune, "Look"), DeltaSeconds);
		if (Mission->bOver && Screen == EPointScreen::Flying)
		{
			Show(EPointScreen::Debrief);
		}
	}
	else if (Screen == EPointScreen::Paused)
	{
		Camera->Fly(*Mission, false, 0.f);
	}
	else
	{
		// Nothing moves in the menus but the traffic, a long way from the player
		Speaker->Rest();
		if (Screen == EPointScreen::Ships)
		{
			const float Out = Tune->Number("Ships", TCHAR_TO_UTF8(*GetShip()), "Out");
			Camera->Circle(ASpaceWorld::DisplayAt(), Out, 0.30f, 3.6f + 0.16f * Seconds, 0.16f, DeltaSeconds);
		}
		else if (Home >= 0)
		{
			Camera->Circle(Style::ToWorld(Mission->Things[Home].Now.At), 830.f, 0.16f, 3.55f + 0.24f * FMath::Sin(Seconds * 0.045f), 0.20f, DeltaSeconds);
		}
	}
	Space->Show(*Mission, Camera->GetActorLocation(), Camera->GetActorQuat(), Camera->IsInside(), bPlaying || Screen == EPointScreen::Paused, Seconds, Step);
}
