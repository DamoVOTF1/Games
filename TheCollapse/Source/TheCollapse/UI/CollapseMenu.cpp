#include "UI/CollapseMenu.h"

#include "Models/CollapseStyle.h"
#include "Party/CollapseParty.h"
#include "Party/CollapseSteam.h"

void FCollapseMenu::Open(EMenuPage Next)
{
	Trail.Add(TPair<EMenuPage, int32>(Page, Selected));
	Page = Next;
	Selected = 0;
	Waiting = Typing = -1;
	Note.Reset();
}

void FCollapseMenu::Back()
{
	Waiting = Typing = -1;
	Note.Reset();
	if (Trail.IsEmpty())
	{
		return;
	}
	const TPair<EMenuPage, int32> Last = Trail.Pop();
	Page = Last.Key;
	Selected = Last.Value;
}

void FCollapseMenu::Reset(EMenuPage First)
{
	Trail.Empty();
	Page = First;
	Selected = 0;
	Waiting = Typing = -1;
	Note.Reset();
}

void FCollapseMenu::Move(int32 Step, int32 RowCount)
{
	if (RowCount > 0)
	{
		Selected = (((Selected + Step) % RowCount) + RowCount) % RowCount;
	}
}

FString FCollapseMenu::Title() const
{
	switch (Page)
	{
	case EMenuPage::Heroes: return TEXT("Who goes down?");
	case EMenuPage::Scores: return TEXT("Leaderboard");
	case EMenuPage::Help: return TEXT("How to play");
	case EMenuPage::Options: return TEXT("Options");
	case EMenuPage::Controls: return TEXT("Controls");
	case EMenuPage::Paused: return TEXT("Paused");
	case EMenuPage::Credits: return TEXT("Credits");
	case EMenuPage::Together: return TEXT("Play together");
	case EMenuPage::Lobby: return TEXT("Who is coming?");
	case EMenuPage::Friends: return TEXT("Who else is about?");
	default: return FString();
	}
}

TArray<FMenuRow> FCollapseMenu::Rows(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const FCollapseOptions& Options, const FCollapseParty* Party) const
{
	TArray<FMenuRow> Rows;
	const auto Add = [&Rows](EMenuDoes Does, const FString& Label, int32 Which = 0) -> FMenuRow&
	{
		FMenuRow& Row = Rows.AddDefaulted_GetRef();
		Row.Does = Does;
		Row.Which = Which;
		Row.Label = Label;
		return Row;
	};
	switch (Page)
	{
	case EMenuPage::Main:
		Add(EMenuDoes::Heroes, TEXT("Descend"));
		Add(EMenuDoes::Together, TEXT("Play together"));
		Add(EMenuDoes::Lesson, TEXT("Tutorial"));
		Add(EMenuDoes::Scores, TEXT("Leaderboard"));
		Add(EMenuDoes::Help, TEXT("How to play"));
		Add(EMenuDoes::Options, TEXT("Options"));
		Add(EMenuDoes::Credits, TEXT("Credits"));
		Add(EMenuDoes::QuitGame, TEXT("Quit"));
		break;
	case EMenuPage::Together:
		Add(EMenuDoes::EditName, TEXT("Your name")).Value = Typing == 0 ? Typed : Options.CalledName;
		Add(EMenuDoes::Host, TEXT("Host a dungeon"));
		Add(EMenuDoes::EditAddress, TEXT("Address of a friend who is hosting")).Value = Typing == 2 ? Typed : Options.Address;
		Add(EMenuDoes::Join, TEXT("Join them"));
		for (int32 I = 0, Shown = 0; I < FCollapseSteam::Get().Friends().Num() && Shown < 4; ++I)
		{
			if (const FCollapseSteam::FFriend& One = FCollapseSteam::Get().Friends()[I]; One.Hosts != 0)
			{
				Add(EMenuDoes::Follow, FString::Printf(TEXT("Join %s"), *One.Name), I);
				++Shown;
			}
		}
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	case EMenuPage::Friends:
		for (int32 I = 0; I < FMath::Min(MostFriends, FCollapseSteam::Get().Friends().Num()); ++I)
		{
			const FCollapseSteam::FFriend& One = FCollapseSteam::Get().Friends()[I];
			Add(EMenuDoes::AskAlong, One.Name, I).Value = One.bInvited ? TEXT("Invited") : One.bPlaying ? TEXT("Has the game open") : TEXT("Online");
		}
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	case EMenuPage::Lobby:
		if (Party)
		{
			if (FCollapseSteam::Get().HasRoom())
			{
				Add(EMenuDoes::Friends, TEXT("Invite friends on Steam"));
			}
			const collapse::Session& Net = Party->Get();
			const collapse::Session::Guest& Me = Net.Guests()[Net.Me()];
			Add(EMenuDoes::PickHero, TEXT("Your hero")).Value = CollapseStyle::ToFString(Sim.Rules.Starts[FMath::Clamp(Me.Start, 0, static_cast<int32>(Sim.Rules.Starts.size()) - 1)].Label);
			Add(EMenuDoes::Fighting, TEXT("Dungeon rules")).Value = TEXT("Everybody against the dungeon");
			if (Net.IsHost())
			{
				Add(EMenuDoes::Begin, Net.CanBegin() ? TEXT("Go down") : TEXT("Waiting for everybody to be ready"));
			}
			else
			{
				Add(EMenuDoes::Ready, Me.Ready ? TEXT("Not ready after all") : TEXT("Ready"));
			}
			Add(EMenuDoes::LeaveParty, Net.IsHost() ? TEXT("Call it off") : TEXT("Leave"));
		}
		break;
	case EMenuPage::Heroes:
		for (int32 I = 0; I < static_cast<int32>(Sim.Rules.Starts.size()); ++I)
		{
			Add(EMenuDoes::Start, CollapseStyle::ToFString(Sim.Rules.Starts[I].Label), I);
		}
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	case EMenuPage::Scores:
	case EMenuPage::Help:
	case EMenuPage::Credits:
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	case EMenuPage::Paused:
		Add(EMenuDoes::Resume, Party || Sim.Walking() ? TEXT("Carry on") : TEXT("Back"));
		Add(EMenuDoes::Help, TEXT("How to play"));
		Add(EMenuDoes::Options, TEXT("Options"));
		if (Party)
		{
			Add(EMenuDoes::LeaveParty, Party->Get().IsHost() ? TEXT("End it for everybody") : TEXT("Leave the others to it"));
			Add(EMenuDoes::QuitGame, TEXT("Quit the game"));
			break;
		}
		Add(EMenuDoes::LeaveRun, !Sim.Walking() ? TEXT("Back to the start screen") : Sim.InLesson() ? TEXT("Leave the tutorial") : TEXT("Give up this run"));
		Add(EMenuDoes::QuitGame, TEXT("Quit the game"));
		break;
	case EMenuPage::Options:
		for (int32 I = 0; I < static_cast<int32>(EOption::Count); ++I)
		{
			const EOption Which = static_cast<EOption>(I);
			FMenuRow& Row = Add(EMenuDoes::Setting, FCollapseOptions::Label(Which), I);
			Row.Value = Options.Value(Which);
			Row.Share = Options.Share(Which);
		}
		Add(EMenuDoes::Controls, TEXT("Controls"));
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	case EMenuPage::Controls:
		for (int32 I = 0; I < FCollapseOptions::Actions().Num(); ++I)
		{
			const FCollapseAction& Action = FCollapseOptions::Actions()[I];
			FMenuRow& Row = Add(EMenuDoes::Rebind, Action.Label, I);
			Row.Value = Waiting == I ? FString(TEXT("Press a key or a mouse button")) : FCollapseOptions::KeyNames(Tune, Action.Name);
		}
		Add(EMenuDoes::ResetKeys, TEXT("Put them all back"));
		Add(EMenuDoes::Back, TEXT("Back"));
		break;
	default:
		break;
	}
	return Rows;
}
