#include "Game/CollapseGameMode.h"

#include "Camera/CollapseCamera.h"
#include "Controls/CollapsePlayerController.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"
#include "Models/CollapseWorldModel.h"
#include "UI/CollapseHUD.h"

ACollapseGameMode::ACollapseGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = ACollapsePlayerController::StaticClass();
	HUDClass = ACollapseHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void ACollapseGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
}

void ACollapseGameMode::BeginPlay()
{
	Super::BeginPlay();
	World3D = GetWorld()->SpawnActor<ACollapseWorldModel>();
	Camera = GetWorld()->SpawnActor<ACollapseCamera>();
	LoadTuning();
}

void ACollapseGameMode::LoadTuning()
{
	Sim.Reset();
	Tune = MakeUnique<collapse::Tuning>();
	std::vector<std::string> Areas = collapse::Tuning::RuleAreas();
	Areas.insert(Areas.end(), {"UI", "Camera", "Controls", "Models"});
	for (const std::string& Area : Areas)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Tuning") / CollapseStyle::ToFString(Area) + TEXT(".ini");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogCollapse, Error, TEXT("Could not read tuning file %s"), *Path);
			continue;
		}
		Tune->Load(Area, std::string(TCHAR_TO_UTF8(*Text)));
	}
	Sim = MakeUnique<collapse::Simulation>(*Tune);
	Camera->Setup(*Tune);
	World3D->Clear();
	bPausedByPlayer = false;
}

void ACollapseGameMode::ShowNewFloor()
{
	World3D->ShowFloor(*Tune, *Sim);
	Camera->Snap();
	Unspent = 0.f;
	for (const std::string& Key : Tune->Missing())
	{
		UE_LOG(LogCollapse, Warning, TEXT("Missing from the tuning files: %s"), *CollapseStyle::ToFString(Key));
	}
}

void ACollapseGameMode::HandleMenus(const ACollapsePlayerController& Player)
{
	using collapse::Phase;
	const int32 Number = Player.PressedNumber();
	const bool bConfirm = Player.Pressed(*Tune, "Confirm");
	switch (Sim->State)
	{
	case Phase::Title:
		if (Number >= 0 && Number < static_cast<int32>(Sim->Cast.Heroes.size()))
		{
			Sim->StartRun(static_cast<uint32>(FDateTime::Now().GetTicks()), Number);
			ShowNewFloor();
		}
		break;
	case Phase::Shop:
		if (Number >= 0)
		{
			Sim->Purse.Buy(Number);
		}
		else if (bConfirm)
		{
			Sim->NextFloor();
			ShowNewFloor();
		}
		break;
	case Phase::Won:
	case Phase::Lost:
		if (bConfirm)
		{
			Sim->State = Phase::Title;
			World3D->Clear();
		}
		break;
	case Phase::Playing:
		if (Player.Pressed(*Tune, "Pause"))
		{
			bPausedByPlayer = !bPausedByPlayer;
		}
		break;
	}
}

void ACollapseGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACollapsePlayerController* Player = Cast<ACollapsePlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Player || !Sim)
	{
		return;
	}
	if (Player->GetViewTarget() != Camera.Get())
	{
		Player->SetViewTarget(Camera);
	}
	if (Player->Pressed(*Tune, "ReloadTuning"))
	{
		LoadTuning();
		return;
	}
	if (Player->Pressed(*Tune, "Quit"))
	{
		if (Sim->State == collapse::Phase::Playing && !bPausedByPlayer)
		{
			bPausedByPlayer = true;
		}
		else if (Sim->State == collapse::Phase::Title || bPausedByPlayer)
		{
			UKismetSystemLibrary::QuitGame(this, Player, EQuitPreference::Quit, false);
		}
		return;
	}
	HandleMenus(*Player);
	if (Sim->State != collapse::Phase::Playing || bPausedByPlayer)
	{
		return;
	}
	if (Player->Pressed(*Tune, "ZoomIn"))
	{
		Camera->Zoom(*Tune, -1.f);
	}
	if (Player->Pressed(*Tune, "ZoomOut"))
	{
		Camera->Zoom(*Tune, 1.f);
	}

	collapse::PlayerInput Input = Player->ReadInput(*Tune, Sim->Leader().Pos);
	// A tap can land on a frame with no simulation step, so remember it until there is one.
	bWaitingDodge |= Input.Dodge;
	bWaitingPotion |= Input.Potion;

	const float StepTime = 1.f / 60.f;
	Unspent = FMath::Min(Unspent + DeltaSeconds, 0.1f);
	while (Unspent >= StepTime)
	{
		Input.Dodge = bWaitingDodge;
		Input.Potion = bWaitingPotion;
		bWaitingDodge = bWaitingPotion = false;
		Sim->Step(StepTime, Input);
		Unspent -= StepTime;
	}

	const std::vector<collapse::Event> Events = Sim->TakeEvents();
	const std::vector<int> ChangedCells = Sim->TakeChangedCells();
	World3D->Follow(*Tune, *Sim, ChangedCells, Events, Sim->DigTarget(Sim->Leader(), Input.Aim), DeltaSeconds);
	Camera->Follow(*Tune, *Sim, Input.Aim, Events, DeltaSeconds);
	if (ACollapseHUD* Display = Cast<ACollapseHUD>(Player->GetHUD()))
	{
		Display->AddEvents(Events);
	}
}
