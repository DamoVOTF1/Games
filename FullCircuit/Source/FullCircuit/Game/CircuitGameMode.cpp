#include "Game/CircuitGameMode.h"

#include "Controls/CircuitController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "World/CircuitCamera.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/Speaker.h"
#include "UI/CircuitHUD.h"
#include "World/Bridge.h"
#include "World/CarModels.h"
#include "World/CircuitWorld.h"
#include "World/Dirt.h"

namespace
{
	const TCHAR* const Section = TEXT("FullCircuit");
	const char* const Circuits[] = {"AlderPark", "SaltHarbour", "CopperCanyon", "FrostHollow"};
	const TCHAR* const CircuitNames[] = {TEXT("Alder Park"), TEXT("Salt Harbour"), TEXT("Copper Canyon"), TEXT("Frost Hollow")};
	constexpr int32 CircuitCount = 4;
	const char* const Levels[] = {"Rookie", "Pro", "Ace"};
	const TCHAR* const Qualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};
	constexpr int32 MostLaps = 20;

	/** Counts round and round. */
	int32 Turn(int32 Value, int32 Count)
	{
		return ((Value % Count) + Count) % Count;
	}
}

ACircuitGameMode::ACircuitGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = ACircuitController::StaticClass();
	HUDClass = ACircuitHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void ACircuitGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Group)
	{
		Group->Leave();
		Group.Reset();
	}
	Steam.Reset();
	Super::EndPlay(Reason);
}

void ACircuitGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
}

void ACircuitGameMode::BeginPlay()
{
	Super::BeginPlay();
	Place = GetWorld()->SpawnActor<ACircuitWorld>();
	Models = GetWorld()->SpawnActor<ACarModels>();
	Dirt = GetWorld()->SpawnActor<ADirt>();
	Camera = GetWorld()->SpawnActor<ACircuitCamera>();
	Speaker = GetWorld()->SpawnActor<ASpeaker>();
	GConfig->GetInt(Section, TEXT("League"), League, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Circuit"), Circuit, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Laps"), Laps, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Close"), bClose, GGameUserSettingsIni);
	Zoomed = bClose ? 0.f : 1.f;
	League = FMath::Clamp(League, 0, circuit::League::Many - 1);
	Circuit = FMath::Clamp(Circuit, 0, CircuitCount - 1);
	Level = FMath::Clamp(Level, 0, 2);
	Laps = FMath::Clamp(Laps, 1, MostLaps);
	Volume = FMath::Clamp(Volume, 0, 10);
	if (const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Now = Settings->GetOverallScalabilityLevel();
		Graphics = Now >= 0 && Now < 5 ? Now : 3;
	}
	Load();
}

void ACircuitGameMode::Load()
{
	// Whatever uses the numbers goes first.
	const std::string Kept = Career && Career->bStarted ? Career->Write() : std::string();
	Career.Reset();
	Around.Reset();
	Race.Reset();
	Track.Reset();
	Tune = MakeUnique<circuit::Tuning>();
	for (const std::string& Area : circuit::Tuning::Areas())
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Tuning") / Bridge::ToFString(Area) + TEXT(".ini");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogFullCircuit, Error, TEXT("Could not read %s"), *Path);
			continue;
		}
		Tune->Load(Area, std::string(TCHAR_TO_UTF8(*Text)));
	}
	Camera->Setup(*Tune);
	Chase = MakeUnique<circuit::Chase>(*Tune);
	Speaker->Setup(*Tune, static_cast<float>(Volume) * 0.1f);
	Career = MakeUnique<circuit::Career>(*Tune);
	FString Saved;
	if (!Kept.empty())
	{
		Career->Read(Kept);
	}
	else if (FFileHelper::LoadFileToString(Saved, *CareerFile()))
	{
		Career->Read(std::string(TCHAR_TO_UTF8(*Saved)));
	}
	LoadCircuit();
	ShowTitle();
	for (const std::string& Key : Tune->Missing())
	{
		UE_LOG(LogFullCircuit, Warning, TEXT("Missing from the tuning files: %s"), *Bridge::ToFString(Key));
	}
}

void ACircuitGameMode::LoadCircuit()
{
	Around.Reset();
	Race.Reset();
	Track.Reset();
	const std::string Area = Circuits[Circuit];
	Track = MakeUnique<circuit::Track>(*Tune, Area);
	Race = MakeUnique<circuit::Race>(*Tune, Area, *Track);
	Around = MakeUnique<circuit::Scenery>(*Tune, Area, *Track);
	const circuit::Framing View(16.f / 9.f, Tune->Number("Camera", "View", "Lens"), Tune->Number("Camera", "View", "Tilt"));
	Place->Build(*Tune, Area, *Around, *Track, View.Eye.Z);
}

FString ACircuitGameMode::RecordKey() const
{
	return FString::Printf(TEXT("BestLapClass%d"), (bCareer ? Career->League : League) + 1) + Bridge::ToFString(Circuits[Circuit]);
}

void ACircuitGameMode::Show(ECircuitScreen What)
{
	Screen = What;
	Shown = 0.f;
	Selected = 0;
	Held = -1;
}

void ACircuitGameMode::ShowTitle()
{
	bCareer = false;
	bStanding = false;
	// Everybody races round by themselves behind the title.
	Race->bWatching = true;
	Race->Line("Pro", 1000, static_cast<uint32>(FDateTime::Now().GetTicks()), circuit::Parts::All(circuit::League::Read(*Tune, League).High));
	Race->Now = circuit::Stage::Racing;
	for (int32 I = 0; I < 60 * 9; ++I)
	{
		Race->Advance(1.f / 60.f, circuit::Controls());
	}
	Race->Events.clear();
	Models->Dress(*Race);
	Dirt->Clear();
	Chase->Jump(Race->Cars[0].Machine, *Track);
	Show(ECircuitScreen::Title);
}

void ACircuitGameMode::LineUp()
{
	Race->bWatching = false;
	const uint32 Seed = static_cast<uint32>(FDateTime::Now().GetTicks());
	if (bCareer)
	{
		Race->Line(Levels[Level], Career->Laps(), Seed, Career->Grid(Level));
	}
	else
	{
		const circuit::League Racing = circuit::League::Read(*Tune, League);
		Race->Line(Levels[Level], Laps, Seed, circuit::Parts::All((Racing.Low + Racing.High) / 2));
	}
	Record = 0.f;
	GConfig->GetFloat(Section, *RecordKey(), Record, GGameUserSettingsIni);
	bStanding = false;
	bNewRecord = false;
	Models->Dress(*Race);
	Dirt->Clear();
	Chase->Jump(Race->Cars[0].Machine, *Track);
	Show(ECircuitScreen::Arrive);
}

// ---- The career ----------------------------------------------------------------------------

FString ACircuitGameMode::CareerFile()
{
	return FPaths::ProjectSavedDir() / TEXT("Career.txt");
}

void ACircuitGameMode::SaveCareer() const
{
	if (!FFileHelper::SaveStringToFile(Bridge::ToFString(Career->Write()), *CareerFile()))
	{
		UE_LOG(LogFullCircuit, Error, TEXT("Could not save the career to %s"), *CareerFile());
	}
}

FString ACircuitGameMode::NameOfCircuit(const std::string& Area)
{
	for (int32 I = 0; I < CircuitCount; ++I)
	{
		if (Area == Circuits[I])
		{
			return CircuitNames[I];
		}
	}
	return Bridge::ToFString(Area);
}

FString ACircuitGameMode::Pounds(int32 Many)
{
	return Many >= 1000 ? FString::Printf(TEXT("\u00A3%d,%03d"), Many / 1000, Many % 1000) : FString::Printf(TEXT("\u00A3%d"), Many);
}

void ACircuitGameMode::GoToPaddock()
{
	bCareer = true;
	for (int32 I = 0; I < CircuitCount; ++I)
	{
		if (Career->Where() == Circuits[I] && Circuit != I)
		{
			Circuit = I;
			LoadCircuit();
		}
	}
	Race->bWatching = false;
	Race->Line(Levels[Level], Career->Laps(), 1, Career->Grid(Level));
	Race->Events.clear();
	circuit::Car& Mine = Race->Cars[0].Machine;
	Mine.Place(*Track, Track->PitBox(0));
	Models->Dress(*Race);
	Dirt->Clear();
	Chase->Jump(Mine, *Track);
	bStanding = true;
	Show(Career->Story.empty() ? ECircuitScreen::Paddock : ECircuitScreen::Story);
}

void ACircuitGameMode::ShowAt(ECircuitScreen What, int32 Row)
{
	Show(What);
	Selected = Row;
}

bool ACircuitGameMode::GoBack()
{
	switch (Screen)
	{
	case ECircuitScreen::Single: ShowAt(ECircuitScreen::Title, 1); break;
	case ECircuitScreen::Friends:
		if (Group)
		{
			// Only looking for more
			ShowAt(ECircuitScreen::Garage, 1);
			break;
		}
		// Steam goes back to how it was, controller and all.
		Steam.Reset();
		ShowAt(ECircuitScreen::Title, 2);
		break;
	case ECircuitScreen::Garage: Selected = GetRows().Num() - 1; break; // to Leave, and no further by accident
	case ECircuitScreen::Settings: ShowAt(ECircuitScreen::Title, 3); break;
	case ECircuitScreen::StartAgain: ShowAt(ECircuitScreen::Settings, 4); break;
	case ECircuitScreen::Workshop: ShowAt(ECircuitScreen::Paddock, 1); break;
	case ECircuitScreen::Drivers: ShowAt(ECircuitScreen::Paddock, 2); break;
	case ECircuitScreen::Standings: ShowAt(ECircuitScreen::Paddock, 3); break;
	case ECircuitScreen::Story:
		// All of it can be skipped.
		Career->Story.clear();
		Show(ECircuitScreen::Paddock);
		break;
	default: return false;
	}
	Speaker->Play(circuit::Noise::Tick);
	return true;
}

void ACircuitGameMode::ShowKart()
{
	circuit::Car& Mine = Race->Cars[0].Machine;
	if (Group)
	{
		Mine.Made = circuit::Spec(*Tune, Group->Mine.Fitted);
		return;
	}
	Mine.Made = circuit::Spec(*Tune, Career->Fitted);
	Mine.Damage = Career->Damage;
	for (size_t I = 0; I < Career->Wear.size(); ++I)
	{
		Mine.Wheels[I].Wear = Career->Wear[I];
	}
}

void ACircuitGameMode::EndCareerRace(bool bGaveUp)
{
	// Everybody still out there gets to the flag, so that the places and the points are settled.
	for (int32 I = 0; !bGaveUp && I < 60 * 90 && !Race->HaveAllFinished(); ++I)
	{
		Race->Advance(1.f / 60.f, circuit::Controls());
	}
	Race->Events.clear();
	Career->Finish(*Race, bGaveUp);
	SaveCareer();
}

void ACircuitGameMode::Save() const
{
	GConfig->SetInt(Section, TEXT("League"), League, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Circuit"), Circuit, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Laps"), Laps, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Close"), bClose, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ---- With friends --------------------------------------------------------------------------

void ACircuitGameMode::Say(const FString& What)
{
	Notice = What;
	NoticeAge = 0.f;
}

void ACircuitGameMode::OpenFriends()
{
	// Only now, and not when the game starts, because Steam thinks another game is being played from here on.
	if (!Steam)
	{
		Steam = MakeUnique<FSteamLine>();
	}
	Steam->Open(FMath::RoundToInt32(Tune->Number("Race", "Online", "Number")));
	Picked = 0;
	Show(ECircuitScreen::Friends);
}

bool ACircuitGameMode::IsLinked() const
{
	return Group && RaceOn > 0 && !bStanding && !bAlone && Group->Number == RaceOn && Group->AmIRacing();
}

void ACircuitGameMode::KeepUp(float Seconds)
{
	NoticeAge += Seconds;
	if (!Steam)
	{
		return;
	}
	Steam->Tick();
	if (!Steam->Trouble.IsEmpty() && Steam->IsOpen())
	{
		Say(Steam->Trouble);
		Steam->Trouble.Reset();
	}
	if (!Group)
	{
		if (Steam->IsTogether() && Screen == ECircuitScreen::Friends)
		{
			Group = MakeUnique<circuit::Together>(*Tune, *Steam, std::string(TCHAR_TO_UTF8(*Steam->MyName())));
			RaceOn = 0;
			bWarned = false;
			circuit::RoomRules First;
			First.Class = League;
			First.Circuit = Circuit;
			First.Laps = Laps;
			First.Level = Level;
			Group->Pick(First);
			GoToGarage();
		}
		return;
	}
	const std::string Before_ = Group->HostName();
	const bool bWasHost = Group->IsHost();
	const bool bWasLinked = IsLinked();
	Group->Tick(Seconds);
	if (Group->bOtherVersion && !Group->bMet)
	{
		PartWays(TEXT("Everybody needs the same version of the game. Get the latest one from whoever made the room."));
		return;
	}
	if (Group->bGone || !Steam->IsTogether())
	{
		PartWays(TEXT("Everybody else has gone"));
		return;
	}
	if (Group->bOtherVersion && !bWarned)
	{
		bWarned = true;
		Say(TEXT("Somebody has a different version of the game, and cannot join in"));
	}
	if (Group->IsHost() && !bWasHost)
	{
		Say(Bridge::ToFString(Before_) + TEXT(" has gone. You choose the race now."));
	}
	Group->SayRacing(!bStanding);
	if (Group->Number > RaceOn)
	{
		RaceOn = Group->Number;
		bAlone = false;
		if (Group->AmIRacing())
		{
			LineUpTogether();
			return;
		}
	}
	RaceOn = Group->Number;
	if (bWasLinked && !IsLinked())
	{
		// The others are carrying on without you, so finish this by yourself.
		bAlone = true;
		Race->TakeOver();
		if (Race->Now == circuit::Stage::Grid && Screen == ECircuitScreen::Racing)
		{
			Race->Begin();
		}
		Say(TEXT("The connection dropped, so the computer has the other karts. You can join the next race."));
	}
	if (Screen == ECircuitScreen::Garage && (Circuit != Group->Rules().Circuit || Seat != Group->Seat()))
	{
		// Whatever the host picks is what you all stand in.
		const int32 Row = Selected;
		GoToGarage();
		Selected = Row;
	}
	else if (Screen == ECircuitScreen::Garage && League != Group->Rules().Class)
	{
		League = Group->Rules().Class;
		ShowKart();
	}
}

void ACircuitGameMode::GoToGarage()
{
	bCareer = false;
	League = Group->Rules().Class;
	Seat = Group->Seat();
	const int32 Wanted = FMath::Clamp(Group->Rules().Circuit, 0, CircuitCount - 1);
	if (Circuit != Wanted)
	{
		Circuit = Wanted;
		LoadCircuit();
	}
	Race->bWatching = false;
	Race->Line(Levels[Level], Group->Rules().Laps, 1, Group->NextGrid());
	Race->Events.clear();
	circuit::Car& Mine = Race->Cars[0].Machine;
	Mine.Place(*Track, Track->PitBox(Race->Cars[0].Brain.Box));
	Models->Dress(*Race);
	Dirt->Clear();
	Chase->Jump(Mine, *Track);
	bStanding = true;
	Show(ECircuitScreen::Garage);
}

void ACircuitGameMode::LineUpTogether()
{
	bCareer = false;
	League = Group->Rules().Class;
	const int32 Wanted = FMath::Clamp(Group->Rules().Circuit, 0, CircuitCount - 1);
	if (Circuit != Wanted)
	{
		Circuit = Wanted;
		LoadCircuit();
	}
	Race->bWatching = false;
	Race->Line(Levels[FMath::Clamp(Group->Rules().Level, 0, 2)], Group->Rules().Laps, Group->Seed(), Group->Grid());
	Record = 0.f;
	GConfig->GetFloat(Section, *RecordKey(), Record, GGameUserSettingsIni);
	bStanding = false;
	bNewRecord = false;
	Group->SayRacing(true);
	Speaker->Pause(false);
	Models->Dress(*Race);
	Dirt->Clear();
	Chase->Jump(Race->Cars[0].Machine, *Track);
	Show(ECircuitScreen::Arrive);
}

bool ACircuitGameMode::IsOver() const
{
	if (Race->HaveAllFinished())
	{
		return true;
	}
	// The computer's karts can finish without anybody watching, and somebody who has wandered off should not keep everybody else waiting.
	float First = 0.f;
	float Last = 0.f;
	bool bAll = true;
	for (int32 I = 0; I < static_cast<int32>(Race->Cars.size()); ++I)
	{
		const circuit::Entrant& One = Race->Cars[I];
		if (I == 0 || (IsLinked() && Group->IsSomebody(I)))
		{
			bAll = bAll && One.HasFinished();
			First = One.HasFinished() && (First <= 0.f || One.FinishTime < First) ? One.FinishTime : First;
			Last = FMath::Max(Last, One.FinishTime);
		}
	}
	return Race->Cars[0].HasFinished() && ((bAll && Race->Clock > Last + 15.f) || Race->Clock > First + 90.f);
}

void ACircuitGameMode::PartWays(const FString& Why)
{
	const bool bWasLinked = IsLinked();
	Group->Leave();
	Group.Reset();
	RaceOn = 0;
	Steam->LeaveRoom();
	if (!Why.IsEmpty())
	{
		Say(Why);
		// The computer brings the other karts home, and you can finish.
		if (!bStanding && (Screen == ECircuitScreen::Racing || Screen == ECircuitScreen::Results || Screen == ECircuitScreen::Paused || Screen == ECircuitScreen::Arrive))
		{
			if (bWasLinked || !bAlone)
			{
				Race->TakeOver();
			}
			if (Race->Now == circuit::Stage::Grid && Screen == ECircuitScreen::Racing)
			{
				Race->Begin();
			}
			return;
		}
	}
	ShowTitle();
	Show(ECircuitScreen::Friends);
}

// ---- Menus -------------------------------------------------------------------------------

TArray<FCircuitRow> ACircuitGameMode::GetRows() const
{
	TArray<FCircuitRow> Rows;
	switch (Screen)
	{
	case ECircuitScreen::Title:
		Rows.Add({ECircuitRow::Career, TEXT("Career"), FString(), Career->bStarted ? FString::Printf(TEXT("Year %d"), Career->Season) : FString()});
		Rows.Add({ECircuitRow::Single, TEXT("Single race")});
		Rows.Add({ECircuitRow::Friends, TEXT("Multiplayer")});
		Rows.Add({ECircuitRow::Settings, TEXT("Settings")});
		Rows.Add({ECircuitRow::Quit, TEXT("Quit")});
		break;
	case ECircuitScreen::Single:
		Rows.Add({ECircuitRow::Race, TEXT("Start")});
		Rows.Add({ECircuitRow::Class, TEXT("Class"), Bridge::ToFString(circuit::League::Read(*Tune, League).Name)});
		Rows.Add({ECircuitRow::Circuit, TEXT("Circuit"), CircuitNames[Circuit]});
		Rows.Add({ECircuitRow::Laps, TEXT("Laps"), FString::FromInt(Laps)});
		Rows.Add({ECircuitRow::Back, TEXT("Back")});
		break;
	case ECircuitScreen::Settings:
		Rows.Add({ECircuitRow::Level, TEXT("Difficulty"), Bridge::ToFString(Levels[Level])});
		Rows.Add({ECircuitRow::View, TEXT("View"), bClose ? FString(TEXT("Close")) : FString(TEXT("Whole circuit"))});
		Rows.Add({ECircuitRow::Sound, TEXT("Sound"), Volume == 0 ? FString(TEXT("Off")) : FString::FromInt(Volume)});
		Rows.Add({ECircuitRow::Graphics, TEXT("Graphics"), Qualities[Graphics]});
		Rows.Add({ECircuitRow::StartAgain, TEXT("New career"), FString(), FString(), 0, !Career->bStarted});
		Rows.Add({ECircuitRow::Back, TEXT("Back")});
		break;
	case ECircuitScreen::Paused:
		Rows.Add({ECircuitRow::Resume, TEXT("Continue"), FString()});
		if (Group)
		{
			Rows.Add({ECircuitRow::Leave, TEXT("Leave"), FString()});
			break;
		}
		if (bCareer)
		{
			// No second goes in a career.
			Rows.Add({ECircuitRow::Leave, TEXT("Retire"), FString()});
			break;
		}
		Rows.Add({ECircuitRow::Again, TEXT("Restart"), FString()});
		Rows.Add({ECircuitRow::Leave, TEXT("Main menu"), FString()});
		break;
	case ECircuitScreen::Results:
		if (bCareer)
		{
			Rows.Add({ECircuitRow::Next, TEXT("Continue"), FString()});
			break;
		}
		if (Group)
		{
			Rows.Add({ECircuitRow::Garage, TEXT("Garage"), FString(), IsOver() ? FString() : FString(TEXT("Race still on")), 0, !IsOver()});
			Rows.Add({ECircuitRow::Leave, TEXT("Leave"), FString()});
			break;
		}
		Rows.Add({ECircuitRow::Again, TEXT("Race again"), FString()});
		Rows.Add({ECircuitRow::Other, FString::Printf(TEXT("Next: %s"), CircuitNames[(Circuit + 1) % CircuitCount]), FString()});
		Rows.Add({ECircuitRow::Leave, TEXT("Main menu"), FString()});
		break;
	case ECircuitScreen::Prizes:
	case ECircuitScreen::Story:
		Rows.Add({ECircuitRow::Next, TEXT("Continue"), FString()});
		break;
	case ECircuitScreen::Paddock:
		Rows.Add({ECircuitRow::Race, TEXT("Race"), FString(), NameOfCircuit(Career->Where())});
		Rows.Add({ECircuitRow::Workshop, TEXT("Workshop"), FString(), Pounds(Career->Money)});
		Rows.Add({ECircuitRow::Drivers, TEXT("Drivers"), FString()});
		Rows.Add({ECircuitRow::Standings, TEXT("Championship"), FString()});
		Rows.Add({ECircuitRow::Leave, TEXT("Main menu"), FString()});
		break;
	case ECircuitScreen::Workshop:
	{
		const int32 Mending = Career->MendPrice();
		const int32 Tyres = Career->TyrePrice();
		Rows.Add({ECircuitRow::Mend, TEXT("Repairs"), FString(), Mending > 0 ? Pounds(Mending) : FString(TEXT("None needed")), 0, Mending <= 0 || Career->Money <= 0});
		Rows.Add({ECircuitRow::NewTyres, TEXT("Fresh tyres"), FString(), Tyres > 0 ? Pounds(Tyres) : FString(TEXT("As new")), 0, Tyres <= 0 || Career->Money < Tyres});
		for (int32 I = 0; I < circuit::Parts::Many; ++I)
		{
			const int32 Price = Career->PartPrice(I);
			Rows.Add({ECircuitRow::Part, Bridge::ToFString(circuit::Shop::NameOf(I)), FString(), Price > 0 ? Pounds(Price) : FString(TEXT("Class limit")), I, Price <= 0 || Career->Money < Price});
		}
		Rows.Add({ECircuitRow::Back, TEXT("Back"), FString()});
		break;
	}
	case ECircuitScreen::Drivers:
	{
		const std::vector<int> Who = Career->Field();
		for (int32 I = 0; I < static_cast<int32>(Who.size()); ++I)
		{
			Rows.Add({ECircuitRow::Person, Bridge::ToFString(Career->People[Who[I]].Key), FString(), FString(), I + 1});
		}
		Rows.Add({ECircuitRow::Back, TEXT("Back"), FString()});
		break;
	}
	case ECircuitScreen::Standings: Rows.Add({ECircuitRow::Back, TEXT("Back"), FString()}); break;
	case ECircuitScreen::Friends:
		if (Steam && Steam->IsOpen())
		{
			if (Steam->IsInvited() && !Group)
			{
				Rows.Add({ECircuitRow::Join, TEXT("Join ") + Steam->InvitedBy(), FString(), FString()});
			}
			const TArray<FSteamFriend>& Known = Steam->GetFriends();
			for (int32 I = 0; I < FMath::Min(Known.Num(), 10); ++I)
			{
				const FSteamFriend& One = Known[I];
				Rows.Add({ECircuitRow::Friend, One.Name.Left(18), FString(), One.bIn ? FString(TEXT("In the room")) : One.bInvited ? FString(TEXT("Invited")) : One.bHere ? FString(TEXT("Ready to play")) : FString(TEXT("Online")), I, One.bIn});
			}
		}
		else
		{
			Rows.Add({ECircuitRow::Friends, TEXT("Try again"), FString()});
		}
		Rows.Add({ECircuitRow::Back, TEXT("Back"), FString()});
		break;
	case ECircuitScreen::Garage:
	{
		if (!Group)
		{
			break;
		}
		const circuit::RoomRules& Now = Group->Rules();
		const bool bHost = Group->IsHost();
		// Only the host's go left and right.
		const auto Rule = [bHost, &Rows](ECircuitRow Does, const TCHAR* Name, const FString& Value) {
			Rows.Add({Does, Name, bHost ? Value : FString(), bHost ? FString() : Value, 0, !bHost});
		};
		const int32 Many = static_cast<int32>(Group->Everybody().size());
		const int32 Waiting = Group->NotReady();
		Rows.Add({ECircuitRow::Ready, Group->Mine.bReady ? TEXT("Not ready") : TEXT("Ready"), FString(), Group->bMet ? FString::Printf(TEXT("%d of %d ready"), Many - Waiting, Many) : FString(), 0, !Group->bMet});
		if (Many < circuit::Together::Most)
		{
			Rows.Add({ECircuitRow::Friends, TEXT("Invite")});
		}
		if (bHost && Group->Mine.bReady && Many > 1)
		{
			Rows.Add({ECircuitRow::StartNow, TEXT("Start without the rest")});
		}
		Rule(ECircuitRow::Class, TEXT("Class"), Bridge::ToFString(circuit::League::Read(*Tune, Now.Class).Name));
		Rule(ECircuitRow::Money, TEXT("Money"), Group->Money() > 0 ? Pounds(Group->Money()) : FString(TEXT("None")));
		Rule(ECircuitRow::Circuit, TEXT("Circuit"), CircuitNames[FMath::Clamp(Now.Circuit, 0, CircuitCount - 1)]);
		Rule(ECircuitRow::Laps, TEXT("Laps"), FString::FromInt(Now.Laps));
		Rule(ECircuitRow::Karts, TEXT("Computer karts"), Group->Rivals() > 0 ? FString::FromInt(Group->Rivals()) : FString(TEXT("None")));
		for (int32 I = 0; I < circuit::Parts::Many; ++I)
		{
			const int32 Tenths = Group->Mine.Fitted[I];
			Rows.Add({ECircuitRow::Fit, Bridge::ToFString(circuit::Shop::NameOf(I)), FString::Printf(TEXT("%d.%d"), Tenths / 10, Tenths % 10), FString(), I});
		}
		Rows.Add({ECircuitRow::Leave, TEXT("Leave"), FString()});
		break;
	}
	case ECircuitScreen::StartAgain:
		Rows.Add({ECircuitRow::Back, TEXT("Keep this career"), FString()});
		Rows.Add({ECircuitRow::ReallyStartAgain, TEXT("Start a new one"), FString()});
		break;
	default: break;
	}
	return Rows;
}

void ACircuitGameMode::Choose(const FCircuitRow& Row, int32 Step)
{
	Speaker->Play(Row.Value.IsEmpty() && !Row.bOff ? circuit::Noise::Pick : circuit::Noise::Tick);
	if (Row.bOff)
	{
		return;
	}
	if (Screen == ECircuitScreen::Garage && Group)
	{
		circuit::RoomRules New = Group->Rules();
		switch (Row.Does)
		{
		case ECircuitRow::Ready: Group->SayReady(!Group->Mine.bReady); return;
		case ECircuitRow::StartNow: Group->StartNow(); return;
		case ECircuitRow::Friends: Show(ECircuitScreen::Friends); return;
		case ECircuitRow::Class: New.Class = Turn(New.Class + Step, circuit::League::Many); break;
		case ECircuitRow::Money: New.Budget = Turn(New.Budget + Step, circuit::RoomRules::Budgets); break;
		case ECircuitRow::Circuit: New.Circuit = Turn(New.Circuit + Step, CircuitCount); break;
		case ECircuitRow::Laps: New.Laps = Turn(New.Laps - 1 + Step, MostLaps) + 1; break;
		case ECircuitRow::Karts: New.Rivals = Turn(Group->Rivals() + Step, circuit::Together::Most - static_cast<int32>(Group->Everybody().size()) + 1); break;
		case ECircuitRow::Fit:
			if (Group->Mine.bReady)
			{
				Say(TEXT("Say you are not ready to change your kart"));
			}
			else if (!Group->Fit(Row.Index, Step))
			{
				Say(Step > 0 && Group->Mine.Fitted[Row.Index] < circuit::League::Read(*Tune, New.Class).High ? TEXT("Not enough money left") : TEXT("As far as it goes in this class"));
			}
			ShowKart();
			return;
		case ECircuitRow::Leave:
			PartWays(FString());
			return;
		default: return;
		}
		Group->Pick(New);
		return;
	}
	switch (Row.Does)
	{
	case ECircuitRow::Friends: OpenFriends(); break;
	case ECircuitRow::Friend:
		if (Steam && Steam->GetFriends().IsValidIndex(Row.Index))
		{
			Steam->Invite(Steam->GetFriends()[Row.Index].Id);
		}
		break;
	case ECircuitRow::Join:
		if (Steam)
		{
			Steam->Accept();
		}
		break;
	case ECircuitRow::Garage: GoToGarage(); break;
	case ECircuitRow::Race:
	case ECircuitRow::Again:
		Speaker->Pause(false);
		LineUp();
		break;
	case ECircuitRow::Circuit:
		Circuit = Turn(Circuit + Step, CircuitCount);
		LoadCircuit();
		ShowTitle();
		ShowAt(ECircuitScreen::Single, 2); // stay on this line
		break;
	case ECircuitRow::Class:
		League = Turn(League + Step, circuit::League::Many);
		ShowTitle();
		ShowAt(ECircuitScreen::Single, 1);
		break;
	case ECircuitRow::Single: Show(ECircuitScreen::Single); break;
	case ECircuitRow::Settings: Show(ECircuitScreen::Settings); break;
	case ECircuitRow::Level: Level = Turn(Level + Step, 3); break;
	case ECircuitRow::Laps: Laps = Turn(Laps - 1 + Step, MostLaps) + 1; break;
	case ECircuitRow::View: bClose = !bClose; break;
	case ECircuitRow::Sound:
		Volume = FMath::Clamp(Volume + Step, 0, 10);
		Speaker->Setup(*Tune, static_cast<float>(Volume) * 0.1f);
		break;
	case ECircuitRow::Graphics:
		Graphics = Turn(Graphics + Step, 5);
		if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			Settings->SetOverallScalabilityLevel(Graphics);
			Settings->ApplySettings(false);
			Settings->SaveSettings();
		}
		break;
	case ECircuitRow::Quit: UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); break;
	case ECircuitRow::Resume:
		Speaker->Pause(false);
		Screen = Before;
		break;
	case ECircuitRow::Other:
		Circuit = (Circuit + 1) % CircuitCount;
		LoadCircuit();
		LineUp();
		break;
	case ECircuitRow::Leave:
		Speaker->Pause(false);
		if (Group)
		{
			PartWays(FString());
			break;
		}
		if (Screen == ECircuitScreen::Paused && bCareer)
		{
			EndCareerRace(true);
			Show(ECircuitScreen::Prizes);
			break;
		}
		Steam.Reset();
		ShowTitle();
		break;
	case ECircuitRow::Career:
		if (!Career->bStarted)
		{
			Career->Start(static_cast<uint32>(FDateTime::Now().GetTicks() / 1000) % 9000000u + 1u);
			SaveCareer();
		}
		GoToPaddock();
		break;
	case ECircuitRow::Next:
		if (Screen == ECircuitScreen::Results)
		{
			Show(ECircuitScreen::Prizes);
		}
		else if (Screen == ECircuitScreen::Story && Career->Story.size() > 1)
		{
			Career->Story.erase(Career->Story.begin());
			Shown = 0.f;
		}
		else if (Screen == ECircuitScreen::Story)
		{
			Career->Story.clear();
			Show(ECircuitScreen::Paddock);
		}
		else
		{
			GoToPaddock();
		}
		break;
	case ECircuitRow::Workshop: Show(ECircuitScreen::Workshop); break;
	case ECircuitRow::Drivers: Show(ECircuitScreen::Drivers); break;
	case ECircuitRow::Standings: Show(ECircuitScreen::Standings); break;
	case ECircuitRow::StartAgain: Show(ECircuitScreen::StartAgain); break;
	case ECircuitRow::Back: GoBack(); break;
	case ECircuitRow::ReallyStartAgain:
		Career->Start(static_cast<uint32>(FDateTime::Now().GetTicks() / 1000) % 9000000u + 1u);
		SaveCareer();
		GoToPaddock();
		break;
	case ECircuitRow::Mend:
	case ECircuitRow::NewTyres:
	case ECircuitRow::Part:
		if (Row.Does == ECircuitRow::Mend)
		{
			Career->Mend();
		}
		else if (Row.Does == ECircuitRow::NewTyres)
		{
			Career->ChangeTyres();
		}
		else
		{
			Career->Buy(Row.Index);
		}
		ShowKart();
		SaveCareer();
		break;
	case ECircuitRow::Person:
	{
		const int Who = Career->Field()[Row.Index - 1];
		if (Career->People[Who].Between == circuit::Rivalry::None)
		{
			Career->CallOut(Who);
		}
		else
		{
			Career->ShakeHands(Who);
		}
		SaveCareer();
		break;
	}
	default: break;
	}
	Save();
}

void ACircuitGameMode::RunMenu(const ACircuitController& Player, const ACircuitHUD& Display)
{
	const TArray<FCircuitRow> Rows = GetRows();
	// A is the gas as well, so the results wait a moment for a thumb to come off it.
	if (Rows.IsEmpty() || (Screen == ECircuitScreen::Results && Shown < 0.8f) || (Screen == ECircuitScreen::Story && Shown < 0.25f))
	{
		return;
	}
	const auto Any = [&Player](std::initializer_list<FKey> Keys) {
		for (const FKey& Key : Keys)
		{
			if (Player.WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return false;
	};
	if (Screen == ECircuitScreen::Friends)
	{
		// Friends come and go, so stay on the same one.
		const int32 Same = Rows.IndexOfByPredicate([this](const FCircuitRow& One) { return One.Does == ECircuitRow::Friend && Steam->GetFriends()[One.Index].Id == Picked; });
		Selected = Picked != 0 && Same >= 0 ? Same : Selected;
	}
	const auto Which = [](const FCircuitRow& One) { return static_cast<int32>(One.Does) * 100 + One.Index; };
	if (Screen == ECircuitScreen::Garage && Held >= 0)
	{
		const int32 Same = Rows.IndexOfByPredicate([this, &Which](const FCircuitRow& One) { return Which(One) == Held; });
		Selected = Same >= 0 ? Same : Selected;
	}
	const FVector2D Cursor = Player.Cursor();
	const int32 Under = Display.RowAt(Cursor);
	const int32 Was = Selected;
	if (!Cursor.Equals(LastCursor, 0.5) && Rows.IsValidIndex(Under))
	{
		Selected = Under;
	}
	LastCursor = Cursor;
	if (Any({EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}))
	{
		Selected = Turn(Selected - 1, Rows.Num());
	}
	if (Any({EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}))
	{
		Selected = Turn(Selected + 1, Rows.Num());
	}
	Selected = FMath::Clamp(Selected, 0, Rows.Num() - 1);
	if (Selected != Was)
	{
		Speaker->Play(circuit::Noise::Tick);
	}
	const FCircuitRow Row = Rows[Selected];
	Held = Which(Row);
	Picked = Row.Does == ECircuitRow::Friend ? Steam->GetFriends()[Row.Index].Id : 0;
	const int32 Sideways = Any({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}) ? 1
		: Any({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}) ? -1 : 0;
	const bool bClicked = Any({EKeys::LeftMouseButton}) && Under == Selected;
	if (!Row.Value.IsEmpty() && Sideways != 0)
	{
		Choose(Row, Sideways);
	}
	else if (bClicked || Any({EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}))
	{
		Choose(Row, 1);
	}
}

// ---- Every frame ---------------------------------------------------------------------------

void ACircuitGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACircuitController* Player = Cast<ACircuitController>(GetWorld()->GetFirstPlayerController());
	ACircuitHUD* Display = Player ? Cast<ACircuitHUD>(Player->GetHUD()) : nullptr;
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
	Player->bShowMouseCursor = Screen != ECircuitScreen::Racing && Screen != ECircuitScreen::Arrive;

	KeepUp(DeltaSeconds);
	if (Player->Pressed(*Tune, "Reload") && !Group)
	{
		Speaker->Pause(false);
		Load();
		return;
	}
	if (Player->Pressed(*Tune, "Pause"))
	{
		if (Screen == ECircuitScreen::Racing || Screen == ECircuitScreen::Arrive)
		{
			Before = Screen;
			Show(ECircuitScreen::Paused);
			Speaker->Pause(!Group);
			return;
		}
		if (Screen == ECircuitScreen::Paused)
		{
			Speaker->Pause(false);
			Screen = Before;
			return;
		}
	}
	if (Player->Pressed(*Tune, "View") && Screen != ECircuitScreen::Arrive && !bStanding)
	{
		bClose = !bClose;
		Save();
	}
	// B goes back, as it does everywhere else.
	if (Screen == ECircuitScreen::Paused && Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
	{
		Speaker->Pause(false);
		Screen = Before;
		return;
	}
	if ((Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right) || Player->Pressed(*Tune, "Pause")) && GoBack())
	{
		return;
	}
	RunMenu(*Player, *Display);
	// Nobody can stop a race that somebody else is in.
	if (Screen == ECircuitScreen::Paused && !Group)
	{
		return;
	}

	// ---- The race
	Race->Events.clear();
	const bool bLinked = IsLinked();
	if (bLinked)
	{
		Group->Hear(*Race);
	}
	const float ArriveFor = Tune->Number("Camera", "Arrival", "Seconds");
	float Share = 1.f;
	if (Screen == ECircuitScreen::Arrive)
	{
		Share = ArriveFor > 0.01f ? FMath::Clamp(Shown / ArriveFor, 0.f, 1.f) : 1.f;
		const bool bSkip = !Group && Shown > 0.3f && (Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Enter) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom));
		if (Share >= 1.f || bSkip)
		{
			Share = 1.f;
			if (bLinked)
			{
				Group->OnGrid();
			}
			else
			{
				Race->Begin();
			}
			Show(ECircuitScreen::Racing);
		}
	}
	if (bLinked && Group->IsHost() && Race->Now == circuit::Stage::Grid && Group->IsEverybodyOnGrid())
	{
		Race->Begin();
	}
	const circuit::Controls Hands = Player->Read(*Tune, DeltaSeconds);
	if (Screen == ECircuitScreen::Racing && Race->Now == circuit::Stage::Racing && Player->Pressed(*Tune, "PutBack") && !Race->Cars[0].HasFinished())
	{
		Race->PutBack(0);
	}
	const float Gone = DeltaSeconds * Tune->Number("Race", "Race", "Speed");
	Race->Advance(Gone, Screen == ECircuitScreen::Racing || Screen == ECircuitScreen::Arrive ? Hands : circuit::Controls());
	if (bLinked)
	{
		Group->Tell(*Race, DeltaSeconds);
	}

	if (Screen == ECircuitScreen::Racing)
	{
		for (const circuit::Event& Event : Race->Events)
		{
			if (Event.What == circuit::Happening::Lap && Event.Who == 0 && (Record <= 0.f || Event.Amount < Record))
			{
				Record = Event.Amount;
				bNewRecord = true;
				GConfig->SetFloat(Section, *RecordKey(), Record, GGameUserSettingsIni);
				GConfig->Flush(false, GGameUserSettingsIni);
			}
		}
		const circuit::Entrant& Me = Race->Cars[0];
		if (Me.HasFinished() && Race->Clock > Me.FinishTime + 3.f)
		{
			if (bCareer)
			{
				EndCareerRace(false);
			}
			Show(ECircuitScreen::Results);
			bCounted = false;
		}
	}

	// ---- What it looks and sounds like
	int32 Wide = 0;
	int32 High = 0;
	Player->GetViewportSize(Wide, High);
	const float Shape = High > 0 ? static_cast<float>(Wide) / static_cast<float>(High) : 16.f / 9.f;
	const circuit::Framing Above(Shape, Tune->Number("Camera", "View", "Lens"), Tune->Number("Camera", "View", "Tilt"));
	const circuit::Car& Mine = Race->Cars[0].Machine;
	Chase->Follow(Gone, Mine, *Track);
	Zoomed = circuit::Towards(Zoomed, bClose ? 0.f : 1.f, DeltaSeconds / 0.9f);
	const circuit::Shot End = circuit::Between(Chase->Look(Shape), circuit::Whole(Above), Zoomed);
	Shot = circuit::Arrive(Share, End, Shape, Mine.Where, Mine.Yaw, Race->Cars[Race->Order.front()].Machine.Where, Race->Cars[Race->Order.back()].Machine.Where);
	if (bStanding)
	{
		Clock += DeltaSeconds;
		Shot = circuit::Stand(Clock, Shape, Mine.Where, Mine.Yaw);
	}
	Camera->Look(Shot);
	Place->Sharpen(Shot.Climbed);
	Place->ShowWalls(*Around, Race->Walls);
	if (Group && Screen == ECircuitScreen::Results && !bCounted)
	{
		// Kept by each for themselves, and it comes to the same. Whoever was quicker finished before this page came up.
		bCounted = true;
		bool bFirst = bLinked;
		for (int32 I = 1; bLinked && I < static_cast<int32>(Race->Cars.size()); ++I)
		{
			const circuit::Entrant& One = Race->Cars[I];
			bFirst = bFirst && !(Group->IsSomebody(I) && One.HasFinished() && One.FinishTime < Race->Cars[0].FinishTime);
		}
		Group->Mine.Won += bFirst ? 1 : 0;
	}
	const bool bRacing = (Screen == ECircuitScreen::Paused && Group) || Screen == ECircuitScreen::Racing || Screen == ECircuitScreen::Prizes || Screen == ECircuitScreen::Arrive || Screen == ECircuitScreen::Results;
	Models->Show(*Tune, *Race, Gone, Screen == ECircuitScreen::Racing, bStanding);
	Dirt->Show(*Race, Gone);
	Speaker->Hear(*Race, bRacing, bStanding);
	Display->AddEvents(Race->Events);
}
