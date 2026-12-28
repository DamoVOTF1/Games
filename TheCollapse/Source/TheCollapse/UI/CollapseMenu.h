// The start screen, pause screen and options: which page is open, what is on it and what is picked out.
// The game mode moves through it, and the HUD draws it.
#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Simulation.h"
#include "Options/CollapseOptions.h"

class FCollapseParty;

enum class EMenuPage : uint8 { None, Main, Heroes, Scores, Help, Options, Controls, Paused, Credits, Together, Lobby, Friends };

/** What happens when a row is chosen. */
enum class EMenuDoes : uint8 { Nothing, Start, Heroes, Lesson, Scores, Help, Options, Controls, Setting, Rebind, ResetKeys, Resume, LeaveRun, QuitGame, Back, Credits, Together, Host, Join, EditName, EditAddress, PickHero, Fighting, Ready, Begin, LeaveParty, Friends, AskAlong, Follow };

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
	/** The row that is being typed in, or -1, and what is in it so far. */
	int32 Typing = -1;
	FString Typed;
	/** A line under the rows, such as why a key was refused. */
	FString Note;

	bool IsOpen() const { return Page != EMenuPage::None; }
	void Open(EMenuPage Next);
	/** To the page before this one. */
	void Back();
	/** Shuts everything, or starts again from one page. */
	void Reset(EMenuPage First);
	void Move(int32 Step, int32 RowCount);
	/** How many friends there is room for on a page. */
	static constexpr int32 MostFriends = 14;

	TArray<FMenuRow> Rows(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const FCollapseOptions& Options, const FCollapseParty* Party = nullptr) const;
	FString Title() const;

private:
	TArray<TPair<EMenuPage, int32>> Trail;
};
