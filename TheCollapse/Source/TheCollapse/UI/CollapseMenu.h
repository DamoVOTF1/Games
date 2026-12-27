// The start screen, pause screen and options: which page is open, what is on it and what is picked out.
// The game mode moves through it, and the HUD draws it.
#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Simulation.h"
#include "Options/CollapseOptions.h"

enum class EMenuPage : uint8 { None, Main, Heroes, Scores, Help, Options, Controls, Paused, Credits };

/** What happens when a row is chosen. */
enum class EMenuDoes : uint8 { Nothing, Start, Heroes, Lesson, Scores, Help, Options, Controls, Setting, Rebind, ResetKeys, Resume, LeaveRun, QuitGame, Back, Credits };

struct FMenuRow
{
	EMenuDoes Does = EMenuDoes::Nothing;
	int32 Which = 0; // the setting, action or hero
	FString Label;
	FString Value;
	float Share = -1.f; // for a slider, how far along it is
};

class FCollapseMenu
{
public:
	EMenuPage Page = EMenuPage::Main;
	int32 Selected = 0;
	/** The row waiting for a new key, or -1. */
	int32 Waiting = -1;
	/** A line under the rows, such as why a key was refused. */
	FString Note;

	bool IsOpen() const { return Page != EMenuPage::None; }
	void Open(EMenuPage Next);
	/** To the page before this one. */
	void Back();
	/** Shuts everything, or starts again from one page. */
	void Reset(EMenuPage First);
	void Move(int32 Step, int32 RowCount);

	TArray<FMenuRow> Rows(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const FCollapseOptions& Options) const;
	FString Title() const;

private:
	TArray<TPair<EMenuPage, int32>> Trail;
};
