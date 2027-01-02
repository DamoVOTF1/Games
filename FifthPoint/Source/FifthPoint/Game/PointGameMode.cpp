#include "Game/PointGameMode.h"

#include "Controls/PilotController.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Mission/Autopilot.h"
#include "Sound/Speaker.h"
#include "UI/PilotHUD.h"
#include "UnrealClient.h"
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
	GConfig->GetInt(Section, TEXT("Fleet"), Fleet, GGameUserSettingsIni);
	Fleet = FMath::Clamp(Fleet, 0, static_cast<int32>(fp::Tuning::Missions().size()) - 1);
	Volume = FMath::Clamp(Volume, 0, 10);
	if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Now = Settings->GetOverallScalabilityLevel();
		Graphics = Now >= 0 && Now < 5 ? Now : 3;
	}
	bTour = FParse::Param(FCommandLine::Get(), TEXT("Tour"));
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
		if (Name != "StationRing" && Tune->Has("Ships", Name, "Title"))
		{
			Gallery.Add(Style::ToFString(Name));
		}
	}
	if (!Chart.Read(Style::Text(TEXT("Stars/Systems.csv")), Style::Text(TEXT("Stars/Links.csv"))) || !Chart.Tell(Style::Text(TEXT("Stars/Story.csv"))))
	{
		UE_LOG(LogFifthPoint, Error, TEXT("The star map is missing or damaged. Run Tools/make_stars.py"));
	}
	Picked = FMath::Clamp(Picked, 0, FMath::Max(0, static_cast<int32>(Chart.All.size()) - 1));
	Space->Build(*Tune, Space->GetSky());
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
	Mission = MakeUnique<fp::Mission>(*Tune, fp::Tuning::Missions()[Number]);
	if (!bTour)
	{
		Mission->Shuffle(FPlatformTime::Cycles());
	}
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
	if (const FString Sky = Style::ToFString(Mission->Sky); Sky != Space->GetSky())
	{
		Space->Build(*Tune, Sky);
	}
	Space->Fill(*Mission);
	Camera->Snap();
	Speaker->Hush();
}

void APointGameMode::Home()
{
	// The title has the Warthog behind it, at Saturn, which is the first mission
	Number = 0;
	Begin();
	Show(EPointScreen::Title);
}

void APointGameMode::Show(EPointScreen What)
{
	Screen = What;
	Shown = 0.f;
	Selected = 0;
	Space->Display(What == EPointScreen::Ships ? GetShip() : FString());
	if (What != EPointScreen::Paused && What != EPointScreen::Debrief)
	{
		Camera->Snap();
	}
	if (What == EPointScreen::Briefing)
	{
		Turn(0);
	}
}

void APointGameMode::Turn(int32 To)
{
	const int32 Count = static_cast<int32>(Mission->Pages.size());
	if (Count == 0)
	{
		return;
	}
	Page = Round(To, Count);
	PageAge = 0.f;
	const fp::Page& P = Mission->Pages[Page];
	Speaker->Read(Style::ToFString(P.Said.Id));
	const FString Show = Style::ToFString(P.Show);
	Space->Display(Show.StartsWith(TEXT("Ship ")) ? Show.RightChop(5) : FString());
	Camera->Snap();
}

void APointGameMode::RunBoard(float DeltaSeconds)
{
	PageAge += DeltaSeconds;
	const int32 Count = static_cast<int32>(Mission->Pages.size());
	if (Page + 1 < Count)
	{
		int32 PerSecond = 24000;
		const fp::Line& Said = Mission->Pages[Page].Said;
		const std::vector<int16_t>* Voice = Style::Voice(Style::ToFString(Said.Id), PerSecond);
		const float Long = Voice ? static_cast<float>(Voice->size()) / static_cast<float>(PerSecond) : Said.Seconds;
		if (PageAge > Long + 0.45f)
		{
			Turn(Page + 1);
		}
	}
}

void APointGameMode::Save() const
{
	GConfig->SetBool(Section, TEXT("Invert"), bInvert, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Fleet"), Fleet, GGameUserSettingsIni);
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
		Rows.Add({EPointRow::Mission1, TEXT("Mission 1:  ") + Style::ToFString(Tune->Text("Mission01", "Mission", "Title")), FString()});
		Rows.Add({EPointRow::Mission2, TEXT("Mission 2:  ") + Style::ToFString(Tune->Text("Mission02", "Mission", "Title")), FString()});
		Rows.Add({EPointRow::Mission3, TEXT("Mission 3:  ") + Style::ToFString(Tune->Text("Mission03", "Mission", "Title")), FString()});
		Rows.Add({EPointRow::Mission4, TEXT("Mission 4:  ") + Style::ToFString(Tune->Text("Mission04", "Mission", "Title")), FString()});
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
		Rows.Add({EPointRow::Fleet, TEXT("The fleet"), FString::Printf(TEXT("Mission %d"), Fleet + 1)});
		Rows.Add({EPointRow::System, TEXT("System"), Style::ToFString(Chart.All[Picked].Name)});
		Rows.Add({EPointRow::Leave, TEXT("Back"), FString()});
		break;
	case EPointScreen::Briefing:
		Rows.Add({EPointRow::Launch, TEXT("Launch"), FString()});
		if (Mission && Mission->Pages.size() > 1)
		{
			Rows.Add({EPointRow::Page, TEXT("Page"), FString::Printf(TEXT("%d of %d"), Page + 1, static_cast<int32>(Mission->Pages.size()))});
		}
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
		if (Number + 1 < static_cast<int32>(fp::Tuning::Missions().size()))
		{
			Rows.Add({EPointRow::Next, TEXT("Next mission"), FString()});
		}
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
	case EPointRow::Mission1:
	case EPointRow::Mission2:
	case EPointRow::Mission3:
	case EPointRow::Mission4:
	case EPointRow::Next:
		Number = Row.Does == EPointRow::Mission1 ? 0 : Row.Does == EPointRow::Mission2 ? 1 : Row.Does == EPointRow::Mission3 ? 2 : Row.Does == EPointRow::Mission4 ? 3 : Number + 1;
		Fleet = Number;
		Speaker->Cut();
		Begin();
		if (Mission->Pages.empty())
		{
			// Nobody to talk to until the player gets there
			Speaker->Hush();
			Show(EPointScreen::Flying);
			Speaker->Play(fp::Noise::Cross);
			break;
		}
		Show(EPointScreen::Briefing);
		break;
	case EPointRow::Page: Turn(Page + Step); break;
	case EPointRow::Ships: Show(EPointScreen::Ships); break;
	case EPointRow::Map:
	{
		// Opens on wherever the fleet has got to
		int32 At = -1;
		int32 Bound = -1;
		GetFleetAt(At, Bound);
		Picked = At >= 0 ? At : Picked;
		Look(FString());
		Show(EPointScreen::Map);
		break;
	}
	case EPointRow::Fleet:
	{
		Fleet = Round(Fleet + Step, static_cast<int32>(fp::Tuning::Missions().size()));
		int32 At = -1;
		int32 Bound = -1;
		GetFleetAt(At, Bound);
		Pick(At);
		break;
	}
	case EPointRow::Launch:
	case EPointRow::Again:
		Speaker->Quiet(false);
		Speaker->Cut();
		Begin();
		Show(EPointScreen::Flying);
		if (Mission->Cross < 1.f)
		{
			Speaker->Play(fp::Noise::Cross);
		}
		break;
	case EPointRow::Resume:
		Speaker->Quiet(false);
		Screen = EPointScreen::Flying;
		break;
	case EPointRow::Leave:
		Speaker->Quiet(false);
		Speaker->Cut();
		Home();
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
	// On the star map every letter goes into the search
	const bool bTyping = Screen == EPointScreen::Map;
	if (bTyping && !Search.IsEmpty())
	{
		return;
	}
	const auto Key = [&Player, bTyping](const FKey& Which) {
		const bool bLetter = Which == EKeys::W || Which == EKeys::A || Which == EKeys::S || Which == EKeys::D || Which == EKeys::SpaceBar;
		return !(bTyping && bLetter) && Player.WasInputKeyJustPressed(Which);
	};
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

void APointGameMode::GetFleetAt(int32& At, int32& Bound) const
{
	const std::string& Area = fp::Tuning::Missions()[Fleet];
	At = Chart.Find(Tune->Text(Area, "Mission", "System"));
	Bound = Chart.Find(Tune->Text(Area, "Mission", "Bound"));
}

UTextureRenderTarget2D* APointGameMode::GetScope(int32 Which) const
{
	return Space ? Space->GetScope(Which) : nullptr;
}

void APointGameMode::Look(const FString& For)
{
	Search = For;
	Match = 0;
	Matches.Reset();
	for (const int One : Chart.Search(TCHAR_TO_UTF8(*Search), 9))
	{
		Matches.Add(One);
	}
}

void APointGameMode::RunSearch(const APilotController& Player, const APilotHUD& Display)
{
	const auto Key = [&Player](const FKey& Which) { return Player.WasInputKeyJustPressed(Which); };
	static const FKey Letters[] = {EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q,
		EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z, EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	static const TCHAR* const Written = TEXT("abcdefghijklmnopqrstuvwxyz0123456789");
	FString Now = Search;
	for (int32 I = 0; I < UE_ARRAY_COUNT(Letters); ++I)
	{
		if (Key(Letters[I]) && Now.Len() < 24)
		{
			Now.AppendChar(Written[I]);
		}
	}
	if (Key(EKeys::SpaceBar) && !Now.IsEmpty() && Now.Len() < 24)
	{
		Now.AppendChar(TEXT(' '));
	}
	if (Key(EKeys::Period) && !Now.IsEmpty())
	{
		Now.AppendChar(TEXT('.'));
	}
	if (Key(EKeys::BackSpace) && !Now.IsEmpty())
	{
		Now.LeftChopInline(1);
	}
	if (Now != Search)
	{
		Look(Now);
		Speaker->Play(fp::Noise::Tick);
	}
	if (Matches.IsEmpty())
	{
		return;
	}
	const int32 Under = Display.MatchAt(Player.Cursor());
	if (Key(EKeys::Down) || Key(EKeys::Up))
	{
		Match = Round(Match + (Key(EKeys::Down) ? 1 : -1), Matches.Num());
	}
	const bool bClicked = Key(EKeys::LeftMouseButton) && Matches.IsValidIndex(Under);
	if (bClicked || Key(EKeys::Enter))
	{
		const int32 To = Matches[bClicked ? Under : Match];
		Look(FString());
		Pick(To);
		// Close enough to see what is round it
		Watcher.Out = FMath::Min(Watcher.Out, 46.f);
		Untouched = 0.f;
		bDragging = false;
		Selected = 1;
		Shown = 0.f;
	}
}

void APointGameMode::RunMap(const APilotController& Player, const APilotHUD& Display, float DeltaSeconds)
{
	const FVector2D Cursor = Player.Cursor();
	const auto Down = [&Player](const FKey& Which) { return Player.IsInputKeyDown(Which); };
	Untouched += DeltaSeconds;
	if (Player.WasInputKeyJustPressed(EKeys::LeftMouseButton) && Display.RowAt(Cursor) < 0 && Display.MatchAt(Cursor) < 0)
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

// ---- The tour ------------------------------------------------------------------------------

void APointGameMode::Picture(const TCHAR* Name)
{
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour"));
	FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%03d-%s.png"), ++TourShots, Name), true, false);
}

void APointGameMode::RunTour(float DeltaSeconds)
{
	TourAge += DeltaSeconds;
	TourTime += DeltaSeconds;
	++TourFrames;
	const auto Go = [this]() {
		++TourStep;
		TourAge = 0.f;
		TourNext = 0.f;
	};
	const auto Fly = [&](int32 Which) {
		Number = Which;
		Begin();
		Show(EPointScreen::Flying);
		Go();
	};
	const auto Flown = [&](const TCHAR* Name) {
		// One every few seconds, from the seat and from behind in turn, and closer together while anything is going through a jump point
		const bool bBusy = Mission->Cross < fp::Gate::Shut || Mission->Portal.bOpen() || Mission->bAboard || Mission->Fighting();
		if (TourAge > TourNext)
		{
			TourNext = TourAge + (bBusy ? 2.3f : 7.f);
			TourTurn = TourAge + 0.4f;
			Picture(Name);
		}
		else if (TourTurn > 0.f && TourAge > TourTurn)
		{
			TourTurn = 0.f;
			if (TourShots % 3 == 0 && Mission->HasStick())
			{
				Camera->NextView();
			}
		}
		if (Screen == EPointScreen::Debrief && Shown > 2.f)
		{
			Picture(TEXT("debrief"));
			TourNotes += FString::Printf(TEXT("Mission %d took %d s, %d warnings, %d scrapes, %d lasers hit, %d missiles hit, %d destroyed\n"), Number + 1, FMath::RoundToInt32(Mission->Clock), Mission->Warnings, Mission->Scrapes, Mission->Guns.Struck, Mission->Guns.Landed, Mission->MyKills);
			Go();
		}
		else if (TourAge > 720.f)
		{
			TourNotes += FString::Printf(TEXT("Mission %d never ended\n"), Number + 1);
			Go();
		}
	};
	const auto Board = [&](int32 Which) {
		if (Tune->Sections(fp::Tuning::Missions()[Which], "Page ").empty())
		{
			Go(); // it is all on the radio
			return;
		}
		if (Screen != EPointScreen::Briefing || Number != Which)
		{
			Number = Which;
			Begin();
			Show(EPointScreen::Briefing);
			TourAge = 0.f;
			TourNext = 4.2f;
			TourTurn = 0.f;
		}
		if (TourTurn > 0.f && TourAge > TourTurn)
		{
			TourTurn = 0.f;
			if (Page + 1 >= static_cast<int32>(Mission->Pages.size()))
			{
				Go();
				return;
			}
			Turn(Page + 1);
			TourNext = TourAge + 4.2f;
		}
		else if (TourTurn <= 0.f && TourAge > TourNext)
		{
			Picture(TEXT("board"));
			TourTurn = TourAge + 0.3f;
		}
	};
	switch (TourStep)
	{
	case 0:
		if (TourAge > 6.f)
		{
			Picture(TEXT("title"));
			Go();
			Show(EPointScreen::Ships);
		}
		break;
	case 1:
		if (TourAge > TourNext + 2.6f)
		{
			Picture(TEXT("ship"));
			TourNext = TourAge;
			if (++Ship >= Gallery.Num())
			{
				Ship = 0;
				Go();
				Show(EPointScreen::Map);
				break;
			}
			TourTurn = TourAge + 0.3f;
		}
		else if (TourTurn > 0.f && TourAge > TourTurn)
		{
			TourTurn = 0.f;
			Space->Display(GetShip());
			Camera->Snap();
		}
		break;
	case 2:
		if (TourAge > 3.f)
		{
			Picture(TEXT("map"));
			Go();
		}
		break;
	case 3: Board(0); break;
	case 4: Fly(0); break;
	case 5: Flown(TEXT("mission1")); break;
	case 6: Board(1); break;
	case 7: Fly(1); break;
	case 8: Flown(TEXT("mission2")); break;
	case 9: Board(2); break;
	case 10: Fly(2); break;
	case 11: Flown(TEXT("mission3")); break;
	case 12: Board(3); break;
	case 13: Fly(3); break;
	case 14: Flown(TEXT("mission4")); break;
	default:
		if (TourAge > 3.f)
		{
			TourNotes += FString::Printf(TEXT("%d pictures, %d frames in %d s\n"), TourShots, TourFrames, FMath::RoundToInt32(TourTime));
			for (const std::string& Key : Tune->Missing())
			{
				TourNotes += TEXT("Missing: ") + Style::ToFString(Key) + TEXT("\n");
			}
			FFileHelper::SaveStringToFile(TourNotes, *(FPaths::ProjectSavedDir() / TEXT("Tour/Notes.txt")));
			UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		}
		break;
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
	// P is a letter on the star map, and not a way out of it
	const bool bEscape = Screen == EPointScreen::Map ? Player->WasInputKeyJustPressed(EKeys::Escape) || Player->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right) : Player->Pressed(*Tune, "Pause");
	if (bEscape && Screen == EPointScreen::Map && !Search.IsEmpty())
	{
		Look(FString());
		return;
	}
	if (bEscape)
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
			Speaker->Hush();
			Home();
			return;
		}
	}
	if (bTour)
	{
		RunTour(DeltaSeconds);
	}
	else
	{
		RunMenu(*Player, *Display);
	}
	if (Screen == EPointScreen::Map)
	{
		RunSearch(*Player, *Display);
		RunMap(*Player, *Display, DeltaSeconds);
	}
	if (Screen == EPointScreen::Briefing)
	{
		RunBoard(DeltaSeconds);
	}

	const int32 Her = Mission->Find("Warthog");
	const bool bPlaying = Screen == EPointScreen::Flying || Screen == EPointScreen::Debrief;
	const float Step = Screen == EPointScreen::Paused ? 0.f : DeltaSeconds;
	if (bPlaying)
	{
		const fp::Hands Do = Screen != EPointScreen::Flying ? fp::Hands() : bTour ? fp::Pilot(*Mission) : Player->Read(*Tune, bInvert, DeltaSeconds);
		Stick = Player->GetStick();
		if (Player->Pressed(*Tune, "View") && Mission->HasStick())
		{
			Camera->NextView();
		}
		if (Shown > 0.6f && ((Mission->Cross > 0.6f && Mission->Cross < fp::Mission::Crossing - 0.7f) || Mission->Watching()) && (Player->Pressed(*Tune, "Drift") || Player->WasInputKeyJustPressed(EKeys::Enter)))
		{
			Mission->Skip();
			Speaker->Cut();
			Camera->Snap();
		}
		Mission->Advance(DeltaSeconds, Do);
		for (const fp::Event& Event : Mission->Events)
		{
			if (Event.What == fp::Happening::Shot)
			{
				Camera->Jolt(0.10f);
			}
			if (Event.What == fp::Happening::Launched || Event.What == fp::Happening::Hurt)
			{
				Camera->Jolt(0.45f);
			}
			if (Event.What == fp::Happening::Thrown)
			{
				Camera->Jolt(0.3f);
			}
			if (Event.What == fp::Happening::Lost)
			{
				Camera->Jolt(1.2f);
			}
			if (Event.What == fp::Happening::Damaged)
			{
				Camera->Jolt(FMath::Clamp(0.6f + 2.4f * Event.Hard, 0.6f, 2.6f));
			}
			if (Event.What == fp::Happening::Scraped)
			{
				Camera->Jolt(FMath::Clamp(Event.Hard / 25.f, 0.3f, 1.6f));
			}
		}
		Display->AddEvents(*Mission);
		Speaker->Hear(*Mission);
		Camera->Fly(*Mission, Player->Held(*Tune, "Look"), Player->GetHead(), DeltaSeconds);
		if (Mission->bOver && Screen == EPointScreen::Flying)
		{
			Show(EPointScreen::Debrief);
		}
	}
	else if (Screen == EPointScreen::Paused)
	{
		Camera->Fly(*Mission, false, FVector2D::ZeroVector, 0.f);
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
		else if (const FString Up = Screen == EPointScreen::Briefing && !Mission->Pages.empty() ? Style::ToFString(Mission->Pages[Page].Show) : FString(); Up.StartsWith(TEXT("Ship ")))
		{
			// Whatever is up on the board, turning, and over to the right of whoever is talking
			const float Out = Tune->Number("Ships", TCHAR_TO_UTF8(*Up.RightChop(5)), "Out");
			Camera->Circle(ASpaceWorld::DisplayAt(), Out * (Out < 100.f ? 1.55f : 1.22f), 0.24f, 3.5f + 0.11f * Seconds, 0.20f, DeltaSeconds);
		}
		else if (Her >= 0)
		{
			Camera->Circle(Style::ToWorld(Mission->Things[Her].Now.At), 830.f, 0.16f, 3.55f + 0.24f * FMath::Sin(Seconds * 0.045f), 0.20f, DeltaSeconds);
		}
	}
	Space->Show(*Mission, Camera->GetActorLocation(), Camera->GetActorQuat(), Camera->IsInside(), bPlaying || Screen == EPointScreen::Paused, Seconds, Step);
}
