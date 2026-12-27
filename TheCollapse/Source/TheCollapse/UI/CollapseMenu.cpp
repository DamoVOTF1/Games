#include "UI/CollapseMenu.h"

#include "Models/CollapseStyle.h"

void FCollapseMenu::Open(EMenuPage Next)
{
	Trail.Add(TPair<EMenuPage, int32>(Page, Selected));
	Page = Next;
	Selected = 0;
	Waiting = -1;
	Note.Reset();
}

void FCollapseMenu::Back()
{
	Waiting = -1;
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
	Waiting = -1;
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
	default: return FString();
	}
}

TArray<FMenuRow> FCollapseMenu::Rows(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const FCollapseOptions& Options) const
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
		Add(EMenuDoes::Lesson, TEXT("Tutorial"));
		Add(EMenuDoes::Scores, TEXT("Leaderboard"));
		Add(EMenuDoes::Help, TEXT("How to play"));
		Add(EMenuDoes::Options, TEXT("Options"));
		Add(EMenuDoes::Credits, TEXT("Credits"));
		Add(EMenuDoes::QuitGame, TEXT("Quit"));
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
		Add(EMenuDoes::Resume, Sim.Walking() ? TEXT("Carry on") : TEXT("Back"));
		Add(EMenuDoes::Help, TEXT("How to play"));
		Add(EMenuDoes::Options, TEXT("Options"));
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
