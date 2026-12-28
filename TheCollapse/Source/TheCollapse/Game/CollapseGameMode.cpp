#include "Game/CollapseGameMode.h"

#include "Camera/CollapseCamera.h"
#include "Controls/CollapsePlayerController.h"
#include "Engine/World.h"
#include "Game/CollapsePlayerName.h"
#include "Gameplay/Stage.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"
#include "Models/CollapseWorldModel.h"
#include "Party/CollapseSteam.h"
#include "Sound/CollapseSpeaker.h"
#include "UI/CollapseHUD.h"
#include "UI/CollapseViewport.h"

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
	Speaker = GetWorld()->SpawnActor<ACollapseSpeaker>();
	Options.Load();
	LoadTuning();
}

void ACollapseGameMode::LoadTuning()
{
	Party.Reset();
	bPartyStarted = bTyping = false;
	Sim = nullptr;
	Alone.Reset();
	Stage.Reset();
	Files = MakeUnique<collapse::Tuning>();
	std::vector<std::string> Areas = collapse::Tuning::RuleAreas();
	Areas.insert(Areas.end(), {"UI", "Camera", "Controls", "Models", "Sounds", "Online"});
	for (const std::string& Area : Areas)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Tuning") / CollapseStyle::ToFString(Area) + TEXT(".ini");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogCollapse, Error, TEXT("Could not read tuning file %s"), *Path);
			continue;
		}
		Files->Load(Area, std::string(TCHAR_TO_UTF8(*Text)));
	}
	Tune = MakeUnique<collapse::Tuning>();
	ApplyOptions();
	Speaker->Setup(*Tune);
	Board.Setup(*Tune, Options.SharesRuns());
	Alone = MakeUnique<collapse::Simulation>(*Tune);
	Sim = Alone.Get();
	FCollapseSteam::Get().Start(*Tune);
	Sim->PlayerName = std::string(TCHAR_TO_UTF8(*CollapsePlayerName::OnSteam()));
	if (Options.CalledName.IsEmpty())
	{
		Options.CalledName = CollapseStyle::ToFString(Sim->PlayerName);
	}
	ShowStage();
}

void ACollapseGameMode::ApplyOptions()
{
	*Tune = *Files;
	Options.ApplyTo(*Tune);
	Camera->Setup(*Tune);
	World3D->Restyle(*Tune);
	Speaker->SetVolumes(*Tune);
}

void ACollapseGameMode::ShowStage()
{
	Sim = Alone.Get();
	Sim->State = collapse::Phase::Title;
	bPartyStarted = false;
	Stage = MakeUnique<collapse::Simulation>(*Tune);
	collapse::SetStage(*Stage, FMath::DegreesToRadians(Tune->Number("Camera", "View", "Turn")));
	World3D->ShowFloor(*Tune, *Stage);
	Menu.Reset(EMenuPage::Main);
	bCharacterOpen = bMapOpen = bTradeOpen = false;
	Shown = 0.f;
}

void ACollapseGameMode::ShowNewFloor()
{
	Stage.Reset();
	Menu.Reset(EMenuPage::None);
	World3D->ShowFloor(*Tune, *Sim);
	Camera->Setup(*Tune);
	Camera->Snap(*Tune);
	ShownMap = Sim->MapNumber;
	Unspent = 0.f;
	Shown = 0.f;
	Fallen = 0.f;
	bCharacterOpen = bMapOpen = bTradeOpen = false;
	for (const std::string& Key : Tune->Missing())
	{
		UE_LOG(LogCollapse, Warning, TEXT("Missing from the tuning files: %s"), *CollapseStyle::ToFString(Key));
	}
}

// ---- Menus ------------------------------------------------------------------------------

void ACollapseGameMode::Choose(const FMenuRow& Row, int32 Step)
{
	Speaker->Click(Row.Does == EMenuDoes::Setting ? "Tick" : "Pick");
	switch (Row.Does)
	{
	case EMenuDoes::Start:
		Sim->KnownBosses = FCollapseOptions::BossesMet();
		Sim->StartRun(static_cast<uint32>(FDateTime::Now().GetTicks()), Row.Which);
		ShowNewFloor();
		bKept = bRanked = false;
		Place = -1;
		break;
	case EMenuDoes::Lesson:
		Sim->StartLesson(static_cast<uint32>(FDateTime::Now().GetTicks()), 0);
		ShowNewFloor();
		bKept = true; // it does not count
		break;
	case EMenuDoes::Scores:
		Place = -1;
		bRanked = false;
		Board.Ask();
		Best = FCollapseOptions::BestRuns();
		Menu.Open(EMenuPage::Scores);
		break;
	case EMenuDoes::Heroes: Menu.Open(EMenuPage::Heroes); break;
	case EMenuDoes::Help: Menu.Open(EMenuPage::Help); break;
	case EMenuDoes::Credits: Menu.Open(EMenuPage::Credits); break;
	case EMenuDoes::Options: Menu.Open(EMenuPage::Options); break;
	case EMenuDoes::Controls: Menu.Open(EMenuPage::Controls); break;
	case EMenuDoes::Setting:
		Options.Change(static_cast<EOption>(Row.Which), Step);
		ApplyOptions();
		break;
	case EMenuDoes::Rebind:
		Menu.Waiting = Row.Which;
		Menu.Note.Reset();
		break;
	case EMenuDoes::ResetKeys:
		Options.ResetKeys();
		ApplyOptions();
		break;
	case EMenuDoes::Resume: Menu.Reset(EMenuPage::None); break;
	case EMenuDoes::LeaveRun:
		KeepScore("Gave up and went home");
		ShowStage();
		break;
	case EMenuDoes::Together:
		FCollapseSteam::Get().LookRound(true);
		Menu.Open(EMenuPage::Together);
		break;
	case EMenuDoes::Friends:
		FCollapseSteam::Get().LookRound(true);
		Menu.Open(EMenuPage::Friends);
		break;
	case EMenuDoes::AskAlong: FCollapseSteam::Get().Invite(Row.Which); break;
	case EMenuDoes::Follow:
		if (FCollapseSteam::Get().Friends().IsValidIndex(Row.Which))
		{
			Menu.Note = FString::Printf(TEXT("Knocking on %s's door"), *FCollapseSteam::Get().Friends()[Row.Which].Name);
			FCollapseSteam::Get().Enter(FCollapseSteam::Get().Friends()[Row.Which].Hosts);
		}
		break;
	case EMenuDoes::EditName:
	case EMenuDoes::EditAddress:
		Menu.Typing = Menu.Selected;
		Menu.Typed = Row.Value;
		Menu.Note.Reset();
		UCollapseViewport::TakeTyped();
		break;
	case EMenuDoes::Host: OpenParty(true); break;
	case EMenuDoes::Join: OpenParty(false); break;
	case EMenuDoes::PickHero:
		PickedHero = (PickedHero + 1) % FMath::Max(1, static_cast<int32>(Alone->Rules.Starts.size()));
		Party->Get().SetHero(PickedHero);
		break;
	case EMenuDoes::Fighting: Menu.Note = TEXT("Fighting each other is not in yet. Shouting at each other works."); break;
	case EMenuDoes::Ready: Party->Get().SetReady(!Party->Get().Guests()[Party->Get().Me()].Ready); break;
	case EMenuDoes::Begin:
		if (Party->Get().CanBegin())
		{
			Party->Get().Begin(static_cast<uint32>(FDateTime::Now().GetTicks()));
		}
		break;
	case EMenuDoes::LeaveParty: LeaveParty(FString()); break;
	case EMenuDoes::QuitGame:
		UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		break;
	case EMenuDoes::Back:
		if (Menu.Page == EMenuPage::Options || Menu.Page == EMenuPage::Controls)
		{
			Options.Save();
		}
		Menu.Back();
		break;
	default: break;
	}
}

void ACollapseGameMode::KeepScore(const std::string& Ending)
{
	if (bKept)
	{
		return;
	}
	bKept = true;
	const std::string Today(TCHAR_TO_UTF8(*FDateTime::Now().ToString(TEXT("%d.%m.%Y"))));
	const collapse::RunScore Run = collapse::RunScore::Of(*Sim, Ending, Today);
	Place = FCollapseOptions::KeepRun(Run);
	bRanked = Options.SharesRuns();
	Board.Send(Run, bRanked);
	Best = FCollapseOptions::BestRuns();
}

void ACollapseGameMode::RunMenu(const ACollapsePlayerController& Player, const ACollapseHUD& Display)
{
	if (Menu.Waiting >= 0)
	{
		const FKey Key = Player.PressedAny();
		if (Key.IsValid())
		{
			if (Key != EKeys::Escape)
			{
				Menu.Note = Options.SetKey(*Tune, Menu.Waiting, Key) ? FString() : FString(TEXT("The game needs that key for something else"));
				ApplyOptions();
			}
			Menu.Waiting = -1;
		}
		return;
	}
	if (Menu.Typing >= 0)
	{
		const bool bName = Menu.Typing == 0;
		const FString New = UCollapseViewport::TakeTyped();
		bool bDone = Player.WasInputKeyJustPressed(EKeys::LeftMouseButton);
		for (const TCHAR Letter : New)
		{
			if (Letter == 8)
			{
				Menu.Typed.LeftChopInline(1);
			}
			else if (Letter == 13)
			{
				bDone = true;
			}
			else if (Letter >= 32 && Letter != 127 && Menu.Typed.Len() < (bName ? 20 : 60))
			{
				Menu.Typed.AppendChar(Letter);
			}
		}
		if (bDone || Player.WasInputKeyJustPressed(EKeys::Escape))
		{
			if (bDone)
			{
				(bName ? Options.CalledName : Options.Address) = Menu.Typed.TrimStartAndEnd();
				Options.Save();
			}
			Menu.Typing = -1;
		}
		return;
	}
	const TArray<FMenuRow> Rows = Menu.Rows(*Tune, *Sim, Options, Party.Get());
	const int32 WasSelected = Menu.Selected;
	const EMenuPage WasPage = Menu.Page;
	const FVector2D Cursor = Player.Cursor();
	const int32 Under = Display.HotAt(Cursor);
	if (!Cursor.Equals(LastCursor, 0.5) && Rows.IsValidIndex(Under))
	{
		Menu.Selected = Under;
	}
	LastCursor = Cursor;
	const auto Key = [&Player](const FKey& Which) { return Player.WasInputKeyJustPressed(Which); };
	if (Key(EKeys::Up) || Key(EKeys::W))
	{
		Menu.Move(-1, Rows.Num());
	}
	if (Key(EKeys::Down) || Key(EKeys::S))
	{
		Menu.Move(1, Rows.Num());
	}
	if (Menu.Page == WasPage && Menu.Selected != WasSelected)
	{
		Speaker->Click("Tick");
	}
	if (Player.Pressed(*Tune, "Quit"))
	{
		if (Menu.Page == EMenuPage::Lobby)
		{
			Menu.Selected = Rows.Num() - 1;
		}
		else if (Menu.Page == EMenuPage::Main)
		{
			Menu.Selected = Rows.Num() - 1; // points at Quit rather than quitting
		}
		else
		{
			FMenuRow Way;
			Way.Does = Menu.Page == EMenuPage::Paused ? EMenuDoes::Resume : EMenuDoes::Back;
			Choose(Way, 0);
		}
		return;
	}
	if (!Rows.IsValidIndex(Menu.Selected))
	{
		return;
	}
	const FMenuRow& Row = Rows[Menu.Selected];
	const bool bClicked = Key(EKeys::LeftMouseButton) && Under == Menu.Selected;
	const int32 Sideways = Key(EKeys::Right) || Key(EKeys::D) ? 1 : Key(EKeys::Left) || Key(EKeys::A) ? -1 : 0;
	if (Menu.Page == EMenuPage::Heroes && Sideways != 0)
	{
		// The two heroes stand side by side.
		Menu.Move(Sideways, Rows.Num() - 1);
	}
	else if (Row.Does == EMenuDoes::Setting && Row.Share >= 0.f && Player.IsInputKeyDown(EKeys::LeftMouseButton) && Under == Menu.Selected)
	{
		Options.SetShare(static_cast<EOption>(Row.Which), Display.ShareAt(Under, Cursor));
		ApplyOptions();
	}
	else if (Row.Does == EMenuDoes::Setting && Sideways != 0)
	{
		Choose(Row, Sideways);
	}
	else if (bClicked || Key(EKeys::Enter) || Key(EKeys::SpaceBar))
	{
		Choose(Row, 1);
	}
}

void ACollapseGameMode::RunScreens(const ACollapsePlayerController& Player, int32 Hot)
{
	using collapse::Phase;
	const int32 Number = Player.PressedNumber();
	const bool bNext = Player.Pressed(*Tune, "Confirm") || Hot == ACollapseHUD::HotNext;
	const auto Picked = [Number, Hot](int32 First, int32 Count) { return Hot >= First && Hot < First + Count ? Hot - First : Number; };
	if (IsTogether())
	{
		const collapse::Session& Net = Party->Get();
		if (Net.Shown().IsOver())
		{
			if (bNext && Net.IsHost())
			{
				Party->Get().Again();
			}
			return;
		}
		if (Party->IsWatching())
		{
			// Nothing on the screen is ours.
			bCharacterOpen = bTradeOpen = false;
			if (Player.Pressed(*Tune, "Character") || (Hot == ACollapseHUD::HotNext && !Net.Shown().IsPlaying(Net.Me())))
			{
				Party->WatchNext();
			}
			bMapOpen = Player.Pressed(*Tune, "Map") ? !bMapOpen : bMapOpen;
			return;
		}
		if (Player.Pressed(*Tune, "Team"))
		{
			Do(collapse::Order::Team);
		}
		const bool bWaited = FPlatformTime::Seconds() - SwapFrom > 1.0;
		bTradeOpen = bTradeOpen && (bSwapping ? !bWaited || Sim->TradeWith >= 0 : Sim->AtKeeper() || Sim->AtForge());
		if (!IsSwapping() && Sim->TradeWith >= 0 && bWaited)
		{
			// They have put it away, one way or another.
			bSwapping = false;
			SwapFrom = FPlatformTime::Seconds();
			Do(collapse::Order::TradeStop);
		}
	}
	switch (Sim->State)
	{
	case Phase::Won:
	case Phase::Lost:
		if (bNext && IsFalling() <= 0.f)
		{
			ShowStage();
		}
		break;
	case Phase::Playing:
	case Phase::Rest:
		if (bTradeOpen)
		{
			if (bNext || Player.Pressed(*Tune, "Use") || Player.Pressed(*Tune, "Character"))
			{
				bTradeOpen = false;
				SwapFrom = 0.0;
			}
			else if (bSwapping)
			{
				if (!Sim->IsTrading())
				{
					break;
				}
				if (const int32 Mine = Hot - ACollapseHUD::HotPut; Mine >= 0 && Mine < static_cast<int32>(Sim->Puts.size()))
				{
					Do(collapse::Order::TradeBack, Mine);
					Speaker->Click("InBag");
				}
				else if (const int32 Pile = Hot - ACollapseHUD::HotMoney; Pile >= 0 && Pile < 6)
				{
					Do(Pile < 3 ? collapse::Order::TradeGold : collapse::Order::TradeGems, ACollapseHUD::Piles[Pile]);
					Speaker->Click("Tick");
				}
				else if (Hot == ACollapseHUD::HotAgree)
				{
					Do(collapse::Order::TradeAgree, Sim->Of(Sim->TradeWith).PutsChanged & 0x7FFF);
					Speaker->Click("Pick");
				}
			}
			else if (Sim->AtForge())
			{
				if (Hot == ACollapseHUD::HotWeld)
				{
					Do(collapse::Order::Weld);
				}
				else if (Hot == ACollapseHUD::HotHone && !Sim->Anvil.empty())
				{
					Do(collapse::Order::Hone, Sim->Anvil[0]);
				}
				else if (const int32 Off = Picked(ACollapseHUD::HotAnvil, 3); Off >= 0 && Off < static_cast<int32>(Sim->Anvil.size()))
				{
					Do(collapse::Order::Lay, Sim->Anvil[Off]);
					Speaker->Click("InBag");
				}
				HearNow();
			}
			else if (Hot >= ACollapseHUD::HotWare && Hot < ACollapseHUD::HotSold)
			{
				Do(collapse::Order::BuyWare, Hot - ACollapseHUD::HotWare);
				HearNow();
			}
			else if (Hot >= ACollapseHUD::HotSold && Hot < ACollapseHUD::HotNext)
			{
				Do(collapse::Order::BuyBack, Hot - ACollapseHUD::HotSold);
				HearNow();
			}
			else if (const int32 Item = Picked(ACollapseHUD::HotShop, 50); Item >= 0 && Item < static_cast<int32>(Sim->KeeperHas.size()))
			{
				Do(collapse::Order::BuyFromKeeper, Sim->KeeperHas[Item]);
				HearNow();
			}
			break;
		}
		if (const int32 Who = Sim->Trader(); Who >= 0 && !bCharacterOpen && Player.Pressed(*Tune, "Use") &&
			(Sim->Of(Who).TradeWith == Sim->Controlled || !(Sim->AtKeeper() || Sim->AtForge() || Sim->WareAt() >= 0)))
		{
			bTradeOpen = bSwapping = true;
			SwapFrom = FPlatformTime::Seconds();
			Do(collapse::Order::Trade, Who);
			bMapOpen = false;
			Speaker->Click("Pick");
			break;
		}
		if ((Sim->AtKeeper() || Sim->AtForge()) && !bCharacterOpen && Player.Pressed(*Tune, "Use"))
		{
			bTradeOpen = true;
			bSwapping = false;
			Do(collapse::Order::ClearAnvil);
			bMapOpen = false;
			Speaker->Click("Pick");
			break;
		}
		if (Player.Pressed(*Tune, "Character") || (bCharacterOpen && Hot == ACollapseHUD::HotNext))
		{
			bCharacterOpen = !bCharacterOpen;
			bMapOpen = bAsking = false;
			Speaker->Click("Pick");
		}
		else if (bCharacterOpen)
		{
			if (Hot == ACollapseHUD::HotBrawl && Sim->CanBrawl())
			{
				// It is for good, so it takes two.
				const bool bDone = bAsking && Do(collapse::Order::TurnBrawler);
				Speaker->Click(bDone ? "LevelUp" : "Pick");
				bAsking = !bDone;
				break;
			}
			bAsking = bAsking && Hot < 0;
			// Classes come first; after that the numbers are the four stats.
			const int32 Pick = Picked(ACollapseHUD::HotStat, 20);
			if (Pick >= 0 && Sim->CanChooseClass())
			{
				if (Do(collapse::Order::ChooseClass, Pick + 1))
				{
					Speaker->Click("LevelUp");
				}
			}
			else if (Pick >= 0 && Pick < collapse::AttributeCount)
			{
				Speaker->Click(Do(collapse::Order::SpendPoint, Pick) ? "Pick" : "TooDear");
			}
		}
		if (Player.Pressed(*Tune, "Map") && !bCharacterOpen)
		{
			bMapOpen = !bMapOpen;
		}
		break;
	default: break;
	}
}

/** What came of something done on a screen, while nothing else is going on. With others it goes on, and is heard along with the rest. */
void ACollapseGameMode::HearNow()
{
	if (!IsTogether())
	{
		Speaker->Hear(*Sim, Sim->TakeEvents());
	}
}

bool ACollapseGameMode::Do(collapse::Order What, int32 A, int32 B, int32 C, int32 D)
{
	const collapse::Wish Wish{What, static_cast<int16>(A), static_cast<int16>(B), static_cast<int16>(C), static_cast<int16>(D)};
	if (IsTogether())
	{
		Party->Ask(Wish);
		return true;
	}
	return Sim->Obey(Wish);
}

float ACollapseGameMode::IsFalling() const
{
	if (IsTogether())
	{
		return 0.f;
	}
	const float Lasts = Tune ? FMath::Max(0.1f, Tune->Number("Models", "CaveIn", "Lasts")) : 1.f;
	return Sim && !Stage && Sim->State == collapse::Phase::Lost && Sim->TimeLeft <= 0.f && Fallen < Lasts ? FMath::Max(0.001f, Fallen / Lasts) : 0.f;
}

void ACollapseGameMode::ClickThing(int32 Id)
{
	if (IsSwapping())
	{
		// Whatever it is, wherever it is, it goes on the table.
		const collapse::HeroSheet& Sheet = Sim->Sheet();
		const std::vector<collapse::ItemDef>& Items = Sim->Rules.Gear.Items;
		const auto Potion = [&](int32 Sort) -> int32
		{
			for (int32 I = 0; I < static_cast<int32>(Items.size()); ++I)
			{
				if (Items[I].Slot == (Sort == 0 ? collapse::ItemSlot::HealthPotion : collapse::ItemSlot::ManaPotion) && Sim->CanPut(I))
				{
					return I;
				}
			}
			return -1;
		};
		const auto Scroll = [&](int32 Spell) -> int32
		{
			for (int32 I = 0; I < static_cast<int32>(Items.size()); ++I)
			{
				if (Spell >= 0 && Items[I].Spell == Spell && Items[I].Scroll)
				{
					return I;
				}
			}
			return -1;
		};
		int32 Item = -1;
		if (Id >= ACollapseHUD::HotBag)
		{
			Item = Id - ACollapseHUD::HotBag < static_cast<int32>(Sheet.Bag.size()) ? Sheet.Bag[Id - ACollapseHUD::HotBag] : -1;
		}
		else if (Id >= ACollapseHUD::HotBook)
		{
			Item = Scroll(Id - ACollapseHUD::HotBook);
		}
		else if (Id >= ACollapseHUD::HotDrink)
		{
			Item = Potion(Id - ACollapseHUD::HotDrink);
		}
		else if (Id >= ACollapseHUD::HotSpell)
		{
			Item = Id - ACollapseHUD::HotSpell < collapse::SpellSlots ? Scroll(Sheet.Spells[Id - ACollapseHUD::HotSpell]) : -1;
		}
		else if (Id >= ACollapseHUD::HotWorn)
		{
			Item = Id - ACollapseHUD::HotWorn < collapse::WornPlaces ? Sheet.Worn[Id - ACollapseHUD::HotWorn] : -1;
		}
		else if (const int32 Slot = Id - ACollapseHUD::HotWeapon; Slot >= 0 && Slot < collapse::QuickSlots)
		{
			Item = Sheet.Weapons[Slot] >= 0 ? Sim->Rules.Gear.Weapons[Sheet.Weapons[Slot]].Item : Sheet.Drinks[Slot] >= 0 ? Potion(Sheet.Drinks[Slot]) : Scroll(Sheet.SpellAt(Slot));
		}
		Speaker->Click(Item >= 0 && Sim->CanPut(Item) && Do(collapse::Order::TradeItem, Item) ? "PutOn" : "TooDear");
		return;
	}
	if (bTradeOpen && Sim->AtForge())
	{
		const collapse::HeroSheet& Sheet = Sim->Sheet();
		const int32 Slot = Id - ACollapseHUD::HotWeapon;
		const int32 Worn = Id - ACollapseHUD::HotWorn;
		const int32 Which = Id - ACollapseHUD::HotBag;
		const int32 Item = Which >= 0 ? (Which < static_cast<int32>(Sheet.Bag.size()) ? Sheet.Bag[Which] : -1)
			: Worn >= 0 ? (Worn < collapse::WornPlaces ? Sheet.Worn[Worn] : -1)
			: Slot >= 0 && Slot < collapse::QuickSlots && Sheet.Weapons[Slot] >= 0 ? Sim->Rules.Gear.Weapons[Sheet.Weapons[Slot]].Item : -1;
		if (Item >= 0)
		{
			Speaker->Click(Do(collapse::Order::Lay, Item) ? "PutOn" : "TooDear");
		}
		return;
	}
	if (Id >= ACollapseHUD::HotBag)
	{
		const int32 Which = Id - ACollapseHUD::HotBag;
		if (Which >= static_cast<int32>(Sim->Sheet().Bag.size()))
		{
			return;
		}
		if (bTradeOpen)
		{
			Do(collapse::Order::SellFromBag, Which);
		}
		else if (Sim->Rules.Gear.Items[Sim->Sheet().Bag[Which]].Spell >= 0)
		{
			Speaker->Click(Do(collapse::Order::ReadBook, Which) ? "Book" : "TooDear");
		}
		else
		{
			Do(collapse::Order::EquipFromBag, Which);
			Speaker->Click("PutOn");
		}
	}
	else if (Id >= ACollapseHUD::HotWorn && Id < ACollapseHUD::HotSpell)
	{
		// Taken off by accident in a shop would be one click from sold.
		if (!bTradeOpen && Do(collapse::Order::MoveThing, static_cast<int32>(collapse::Simulation::Place::Worn), Id - ACollapseHUD::HotWorn, static_cast<int32>(collapse::Simulation::Place::Bag), -1))
		{
			Speaker->Click("InBag");
		}
	}
	else if (Id >= ACollapseHUD::HotWeapon && Id < ACollapseHUD::HotWorn)
	{
		if (bTradeOpen)
		{
			Do(collapse::Order::SellWeapon, Id - ACollapseHUD::HotWeapon);
		}
		else
		{
			Do(collapse::Order::HoldWeapon, Id - ACollapseHUD::HotWeapon);
			Speaker->Click("Pick");
		}
	}
}

void ACollapseGameMode::RunSheet(const ACollapsePlayerController& Player, const ACollapseHUD& Display)
{
	using collapse::Simulation;
	const FVector2D Cursor = Player.Cursor();
	if (Player.WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		const int32 Under = Display.HotAt(Cursor);
		bTurning = Under == ACollapseHUD::HotPortrait;
		Grabbed = Under >= ACollapseHUD::HotWeapon ? Under : -1;
		GrabbedAt = Cursor;
		bDragging = false;
		return;
	}
	if (bTurning)
	{
		// Pulled round by the front, so the hero goes the way the mouse does.
		bTurning = Player.IsInputKeyDown(EKeys::LeftMouseButton);
		int32 Across = 0;
		int32 Down = 0;
		Player.GetViewportSize(Across, Down);
		Turned -= static_cast<float>(Cursor.X - GrabbedAt.X) / static_cast<float>(FMath::Max(1, Down)) * Tune->Number("Camera", "Portrait", "TurnsBy");
		GrabbedAt = Cursor;
		return;
	}
	if (Grabbed < 0)
	{
		return;
	}
	// A click that wanders a little is still a click.
	bDragging = bDragging || FVector2D::Distance(Cursor, GrabbedAt) > 10.0;
	if (Player.IsInputKeyDown(EKeys::LeftMouseButton))
	{
		return;
	}
	const auto Spot = [](int32 Id) -> Simulation::ThingAt
	{
		return Id >= ACollapseHUD::HotBag ? Simulation::ThingAt{Simulation::Place::Bag, Id - ACollapseHUD::HotBag}
			: Id >= ACollapseHUD::HotBook ? Simulation::ThingAt{Simulation::Place::Book, Id - ACollapseHUD::HotBook}
			: Id >= ACollapseHUD::HotDrink ? Simulation::ThingAt{Simulation::Place::Drink, Id - ACollapseHUD::HotDrink}
			: Id >= ACollapseHUD::HotSpell ? Simulation::ThingAt{Simulation::Place::Spell, Id - ACollapseHUD::HotSpell}
			: Id >= ACollapseHUD::HotWorn ? Simulation::ThingAt{Simulation::Place::Worn, Id - ACollapseHUD::HotWorn}
			: Simulation::ThingAt{Simulation::Place::Quick, Id - ACollapseHUD::HotWeapon};
	};
	const int32 Onto = Display.HotAt(Cursor);
	const bool bOntoAnvil = (Onto >= ACollapseHUD::HotAnvil && Onto < ACollapseHUD::HotAnvil + 3) || (Onto >= ACollapseHUD::HotPut && Onto < ACollapseHUD::HotPut + collapse::Simulation::MostPuts);
	if (!bDragging || bOntoAnvil)
	{
		ClickThing(Grabbed);
	}
	else if (Onto >= ACollapseHUD::HotWeapon && Onto != Grabbed)
	{
		const Simulation::ThingAt From = Spot(Grabbed);
		const Simulation::ThingAt To = Spot(Onto);
		Speaker->Click(Do(collapse::Order::MoveThing, static_cast<int32>(From.Where), From.Index, static_cast<int32>(To.Where), To.Index) ? "PutOn" : "TooDear");
	}
	HearNow();
	Grabbed = -1;
	bDragging = false;
}

// ---- Every frame ----------------------------------------------------------------------------

void ACollapseGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ACollapsePlayerController* Player = Cast<ACollapsePlayerController>(GetWorld()->GetFirstPlayerController());
	ACollapseHUD* Display = Player ? Cast<ACollapseHUD>(Player->GetHUD()) : nullptr;
	if (!Player || !Display || !Sim)
	{
		return;
	}
	Settle();
	if (Player->GetViewTarget() != Camera.Get())
	{
		Player->SetViewTarget(Camera);
	}
	Shown += DeltaSeconds;
	RunSteam(*Player);
	if (Party && !RunParty(*Player))
	{
		return;
	}
	Speaker->Surround(Stage ? nullptr : Sim, DeltaSeconds);
	if (Menu.Waiting < 0 && !Party && !bTyping && Menu.Typing < 0 && Player->Pressed(*Tune, "ReloadTuning"))
	{
		LoadTuning();
		return;
	}
	const bool bWasPlaying = Sim->Walking();
	const bool bWasInMenu = Menu.IsOpen();
	const bool bWasTyping = bTyping;
	RunTyping(*Player);
	if (bWasTyping || bTyping)
	{
		// Every key is a letter for now.
	}
	else if (bWasInMenu)
	{
		RunMenu(*Player, *Display);
	}
	else if (Player->Pressed(*Tune, "Quit") || (bWasPlaying && Player->Pressed(*Tune, "Pause")))
	{
		// Whatever else is open makes way for the menu.
		const bool bSheet = IsSheetOpen();
		bCharacterOpen = bMapOpen = bTradeOpen = false;
		Menu.Reset(EMenuPage::Paused);
		Menu.Note = IsTogether() ? FString(TEXT("Nobody is waiting. It all goes on out there.")) : FString();
		Speaker->Click("Pick");
		if (bWasPlaying && bSheet)
		{
			// Back from the portrait to the cave.
			World3D->Follow(*Tune, *Sim, {}, {}, -1, DeltaSeconds);
			Camera->Follow(*Tune, *Sim, Sim->Leader().Pos, {}, DeltaSeconds);
		}
	}
	else
	{
		RunScreens(*Player, Player->WasInputKeyJustPressed(EKeys::LeftMouseButton) ? Display->HotAt(Player->Cursor()) : -1);
		if (IsSheetOpen())
		{
			RunSheet(*Player, *Display);
		}
		else
		{
			Grabbed = -1;
			bDragging = bTurning = false;
			Turned = 0.f;
		}
	}
	if (Stage)
	{
		// The light goes to whoever is being picked.
		const collapse::Vec Out = (Stage->Map.Start - Stage->Map.Exit).Unit();
		const bool bPicking = Menu.Page == EMenuPage::Heroes && Menu.Selected < static_cast<int32>(Stage->Units.size());
		World3D->MoveTorch(bPicking ? CollapseStyle::ToWorld(Stage->Units[Menu.Selected].Pos + Out * 1.5f, 2.1f) : CollapseStyle::ToWorld(Stage->Map.Start + Out * 2.4f, 2.3f));
		World3D->Follow(*Tune, *Stage, {}, {}, -1, DeltaSeconds);
		Camera->WatchStage(*Tune, *Stage, DeltaSeconds);
		return;
	}
	if (Sim->State == collapse::Phase::Lost)
	{
		// Let the fall play out behind the message.
		bCharacterOpen = false;
		World3D->Follow(*Tune, *Sim, {}, {}, -1, DeltaSeconds);
		Fallen += DeltaSeconds;
		if (IsFalling() > 0.f)
		{
			Camera->Follow(*Tune, *Sim, Sim->Leader().Pos, {}, DeltaSeconds);
		}
	}
	if (IsTogether())
	{
		// Nothing waits for anybody, whatever they are looking at.
		if (!Party->Get().Shown().IsOver())
		{
			Play(*Player, *Display, DeltaSeconds, !bWasInMenu && !Menu.IsOpen() && !IsSheetOpen() && !bTyping && !bWasTyping && !Party->IsWatching());
		}
		if (IsSheetOpen() && !Menu.IsOpen())
		{
			Camera->WatchPortrait(*Tune, World3D->ShowPortrait(*Tune, *Sim, Turned, DeltaSeconds));
		}
		return;
	}
	if (Sim->Walking() && IsSheetOpen() && !Menu.IsOpen())
	{
		// Everything waits while you look yourself over.
		Camera->WatchPortrait(*Tune, World3D->ShowPortrait(*Tune, *Sim, Turned, DeltaSeconds));
	}
	// A key that starts a floor or shuts a menu should not also do something in the game.
	if (Sim->Walking() && bWasPlaying && !bWasInMenu && !Menu.IsOpen() && !bCharacterOpen && !bTradeOpen)
	{
		Play(*Player, *Display, DeltaSeconds);
	}
}

void ACollapseGameMode::Remember()
{
	Before.Reset();
	for (const collapse::Unit& Unit : Sim->Units)
	{
		Before.Add(Unit.Id, FPlace{Unit.Pos, Unit.Facing, Unit.JumpFor});
	}
	ShotsBefore.Reset();
	for (const collapse::Shot& Shot : Sim->Shots)
	{
		ShotsBefore.Add(Shot.Id, Shot.Pos);
	}
}

void ACollapseGameMode::Between(float Share)
{
	const float Now = FMath::Clamp(Share, 0.f, 1.f);
	Really.Reset();
	for (collapse::Unit& Unit : Sim->Units)
	{
		const FPlace* const Was = Before.Find(Unit.Id);
		// Whoever has gone further than anybody can walk in a step went by magic, and is simply there.
		if (!Was || (Unit.Pos - Was->Pos).Length() > 0.8f)
		{
			continue;
		}
		Really.Add(Unit.Id, FPlace{Unit.Pos, Unit.Facing, Unit.JumpFor});
		Unit.Pos = Was->Pos + (Unit.Pos - Was->Pos) * Now;
		const collapse::Vec Facing = Was->Facing + (Unit.Facing - Was->Facing) * Now;
		Unit.Facing = Facing.Length() > 0.1f ? Facing.Unit() : Unit.Facing;
		Unit.JumpFor = Was->Jump > Unit.JumpFor ? FMath::Lerp(Was->Jump, Unit.JumpFor, Now) : Unit.JumpFor;
	}
	ShotsReally.Reset();
	for (collapse::Shot& Shot : Sim->Shots)
	{
		if (const collapse::Vec* const Was = ShotsBefore.Find(Shot.Id); Was && (Shot.Pos - *Was).Length() < 1.5f)
		{
			ShotsReally.Add(Shot.Id, Shot.Pos);
			Shot.Pos = *Was + (Shot.Pos - *Was) * Now;
		}
	}
}

void ACollapseGameMode::Settle()
{
	if (Really.IsEmpty() && ShotsReally.IsEmpty())
	{
		return;
	}
	for (collapse::Unit& Unit : Sim->Units)
	{
		if (const FPlace* const Spot = Really.Find(Unit.Id))
		{
			Unit.Pos = Spot->Pos;
			Unit.Facing = Spot->Facing;
			Unit.JumpFor = Spot->Jump;
		}
	}
	for (collapse::Shot& Shot : Sim->Shots)
	{
		if (const collapse::Vec* const Spot = ShotsReally.Find(Shot.Id))
		{
			Shot.Pos = *Spot;
		}
	}
	Really.Reset();
	ShotsReally.Reset();
}

void ACollapseGameMode::Play(const ACollapsePlayerController& Player, ACollapseHUD& Display, float DeltaSeconds, bool bHands)
{
	if (bHands && Player.Pressed(*Tune, "ZoomIn"))
	{
		Camera->Zoom(*Tune, -1.f);
	}
	if (bHands && Player.Pressed(*Tune, "ZoomOut"))
	{
		Camera->Zoom(*Tune, 1.f);
	}

	collapse::PlayerInput Input;
	Input.Aim = Sim->Leader().Pos + Sim->Leader().Facing;
	if (bHands)
	{
		Input = Player.ReadInput(*Tune, Sim->Leader().Pos);
	}
	// A tap can land on a frame with no simulation step, so remember it until there is one.
	bWaitingJump |= Input.Jump;
	bWaitingPotion |= Input.Potion;
	bWaitingMana |= Input.ManaPotion;
	bWaitingUse |= bHands && Player.Pressed(*Tune, "Use");
	// Not in the first moment, so that fighting on the way in does not put the card away unread.
	bWaitingSkip |= bHands && Sim->CardFor > 0.f && Sim->CardFor < Tune->Number("Gameplay", "Boss", "CardTime") - 0.7f &&
		(Player.Pressed(*Tune, "Confirm") || Input.Jump || Player.WasInputKeyJustPressed(EKeys::LeftMouseButton));
	bWaitingSkip |= Sim->InLesson() && Player.Pressed(*Tune, "Confirm");
	if (Player.Pressed(*Tune, "Use") && (Sim->WareAt() >= 0 || Sim->AtKeeper() || Sim->AtForge() || Sim->Trader() >= 0))
	{
		Input.Weapon = Input.Spell = -1; // the same key, but there is shopping to do
	}
	WaitingSpell = Input.Spell >= 0 ? Input.Spell : WaitingSpell;
	WaitingWeapon = Input.Weapon >= 0 ? Input.Weapon : WaitingWeapon;

	const float StepTime = 1.f / 60.f;
	const bool bTogether = IsTogether();
	if (bTogether)
	{
		Party->Hurry(DeltaSeconds);
	}
	else
	{
		Unspent = FMath::Min(Unspent + DeltaSeconds, 0.1f);
	}
	while (bTogether ? Party->IsDue() : Unspent >= StepTime)
	{
		Input.Jump = bWaitingJump;
		Input.Potion = bWaitingPotion;
		Input.ManaPotion = bWaitingMana;
		Input.Skip = bWaitingSkip;
		Input.Use = bWaitingUse;
		Input.Spell = WaitingSpell;
		Input.Weapon = WaitingWeapon;
		bWaitingJump = bWaitingPotion = bWaitingMana = bWaitingSkip = bWaitingUse = false;
		WaitingSpell = WaitingWeapon = -1;
		Remember();
		if (bTogether)
		{
			Party->Step(Input);
			Sim = Party->Look();
			if (Party->IsNewPlace())
			{
				ShowNewFloor();
				Before.Reset();
				ShotsBefore.Reset();
			}
			else if (Party->IsNewFace())
			{
				Camera->Snap(*Tune);
			}
			continue;
		}
		Sim->Step(StepTime, Input);
		Unspent -= StepTime;
		if (Sim->MapNumber != ShownMap)
		{
			ShowNewFloor(); // through a gate and somewhere else
			Before.Reset();
			ShotsBefore.Reset();
			break;
		}
	}
	Between(bTogether ? Party->Share() : Unspent / StepTime);
	if (Sim->LessonOver)
	{
		ShowStage();
		return;
	}
	if (!bTogether && !Sim->Walking())
	{
		KeepScore(Sim->State == collapse::Phase::Won ? std::string("Got out alive") : Sim->LostReason);
	}

	const std::vector<collapse::Event> Events = bTogether ? Party->TakeEvents() : Sim->TakeEvents();
	Speaker->Hear(*Sim, Events);
	const std::vector<int> ChangedCells = bTogether ? Party->TakeChanged() : Sim->TakeChangedCells();
	World3D->Follow(*Tune, *Sim, ChangedCells, Events, Sim->DigTarget(Sim->Leader(), Input.Aim), DeltaSeconds);
	Camera->Follow(*Tune, *Sim, Input.Aim, Events, DeltaSeconds);
	Display.AddEvents(Events);
	for (const collapse::Event& Event : Events)
	{
		if (!bTogether && Event.Kind == collapse::EventKind::GateSealed && Sim->CardBoss >= 0)
		{
			FCollapseOptions::MeetBoss(Sim->Cast.Bosses[Sim->CardBoss].Id, static_cast<int32>(Sim->Cast.Bosses.size()));
		}
	}
}

// ---- Other people ------------------------------------------------------------------------------

void ACollapseGameMode::RunSteam(const ACollapsePlayerController& Player)
{
	FCollapseSteam& Steam = FCollapseSteam::Get();
	Steam.Poll();
	if (Menu.Page == EMenuPage::Together || Menu.Page == EMenuPage::Friends)
	{
		Steam.LookRound(false);
	}
	if (Steam.Asked() && !bTyping && Menu.Typing < 0 && Menu.Waiting < 0)
	{
		if (Player.Pressed(*Tune, "ComeAlong"))
		{
			Steam.Answer(true);
			Speaker->Click("Pick");
		}
		else if (Player.Pressed(*Tune, "NotNow"))
		{
			Steam.Answer(false);
			Speaker->Click("Tick");
		}
	}
	if (const FString Why = Steam.TakeWhy(); !Why.IsEmpty())
	{
		Menu.Note = Why;
	}
	if (const uint64 Host = Steam.TakeHost(); Host != 0)
	{
		// Whatever we were doing, we are doing this now.
		if (!Party && !Stage && Sim->Walking())
		{
			KeepScore("Went off to play with friends");
		}
		OpenParty(false, Host);
	}
}

void ACollapseGameMode::OpenParty(bool bHost, uint64 SteamHost)
{
	const FString Name = Options.CalledName.IsEmpty() ? CollapseStyle::ToFString(Alone->Rules.Starts[PickedHero].Name) : Options.CalledName;
	FString Why;
	if (!bHost && SteamHost == 0 && Options.Address.IsEmpty())
	{
		Menu.Note = TEXT("Type in where they are first. They can see it on their screen.");
		return;
	}
	if (SteamHost != 0 && (Party || !Stage || Menu.Page != EMenuPage::Together))
	{
		Sim = Alone.Get();
		if (Party)
		{
			FCollapseSteam::Get().KeepRoom(); // the one we have just gone into, not the one we are leaving
			Party.Reset();
		}
		bTyping = false;
		ShowStage();
		Menu.Open(EMenuPage::Together);
	}
	Party = bHost ? FCollapseParty::Host(*Tune, Name, PickedHero, Why) : FCollapseParty::Join(*Tune, Options.Address, Name, PickedHero, Why, SteamHost);
	bPartyStarted = false;
	if (!Party)
	{
		Menu.Note = Why;
		return;
	}
	Menu.Open(EMenuPage::Lobby);
}

void ACollapseGameMode::LeaveParty(const FString& Why)
{
	Sim = Alone.Get(); // before what it was looking at goes
	Party.Reset();
	bTyping = false;
	ShowStage();
	Menu.Open(EMenuPage::Together);
	Menu.Note = Why;
}

bool ACollapseGameMode::RunParty(const ACollapsePlayerController& Player)
{
	Party->Poll();
	collapse::Session& Net = Party->Get();
	if (Net.Now() == collapse::Session::Stage::Lost)
	{
		LeaveParty(CollapseStyle::ToFString(Net.Why()));
		return false;
	}
	if (Party->HasNews())
	{
		Party->HeardNews();
		Speaker->Click("Tick");
	}
	if (Party->IsPlaying())
	{
		Sim = Party->Look();
		if (!bPartyStarted || Party->IsNewPlace())
		{
			bPartyStarted = true;
			ShowNewFloor();
		}
		else if (Party->IsNewFace())
		{
			Camera->Snap(*Tune);
		}
	}
	else if (bPartyStarted)
	{
		// Back to the lobby, to see who wants another go.
		ShowStage();
		Menu.Open(EMenuPage::Lobby);
	}
	return true;
}

void ACollapseGameMode::RunTyping(const ACollapsePlayerController& Player)
{
	if (!Party || Menu.Typing >= 0)
	{
		bTyping = false;
		if (Menu.Typing < 0)
		{
			UCollapseViewport::TakeTyped();
		}
		return;
	}
	const FString New = UCollapseViewport::TakeTyped();
	if (!bTyping)
	{
		if (Menu.Waiting < 0 && !IsSheetOpen() && Player.Pressed(*Tune, "Chat"))
		{
			bTyping = true;
			TypingFor = 0;
			Typed.Reset();
		}
		return;
	}
	if (++TypingFor < 3 && New.Len() == 1 && FString(New).Equals(CollapseStyle::Text(*Tune, "Controls", "Keys", "Chat"), ESearchCase::IgnoreCase))
	{
		return; // the letter that opened it is not part of it
	}
	for (const TCHAR Letter : New)
	{
		if (Letter == 8)
		{
			Typed.LeftChopInline(1);
		}
		else if (Letter == 13)
		{
			Party->Get().Say(std::string(TCHAR_TO_UTF8(*Typed.TrimStartAndEnd())));
			bTyping = false;
			break;
		}
		else if (Letter >= 32 && Letter != 127 && Typed.Len() < 120)
		{
			Typed.AppendChar(Letter);
		}
	}
	if (Player.WasInputKeyJustPressed(EKeys::Escape))
	{
		bTyping = false;
	}
}
