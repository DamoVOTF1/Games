// Ties the areas together: loads the tuning files and the player's options, runs the simulation and the
// menus, and passes what happened to the models, camera and UI.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Gameplay/Simulation.h"
#include "Options/CollapseOptions.h"
#include "Online/CollapseBoard.h"
#include "Party/CollapseParty.h"
#include "UI/CollapseMenu.h"
#include "CollapseGameMode.generated.h"

class ACollapseCamera;
class ACollapseHUD;
class ACollapsePlayerController;
class ACollapseSpeaker;
class ACollapseWorldModel;

UCLASS()
class ACollapseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACollapseGameMode();

	virtual void Tick(float DeltaSeconds) override;

	/** Null until the game has started. */
	const collapse::Simulation* GetSimulation() const { return Sim; }
	/** The scene behind the start screen. Null while playing. */
	const collapse::Simulation* GetStage() const { return Stage.Get(); }
	/** Whoever we are playing with, or null. */
	const FCollapseParty* GetParty() const { return Party.Get(); }
	/** What is being typed to them, if anything is. */
	bool IsTyping() const { return bTyping; }
	const FString& GetTyped() const { return Typed; }
	/** Whether there is a dungeon going on with other people in it. */
	bool IsTogether() const { return Party && bPartyStarted; }
	const collapse::Tuning* GetTuning() const { return Tune.Get(); }
	const FCollapseMenu& GetMenu() const { return Menu; }
	const FCollapseOptions& GetOptions() const { return Options; }
	/** The screen for everything of yours, on its own or while buying and selling. */
	bool IsSheetOpen() const { return bCharacterOpen || bTradeOpen; }
	/** What the mouse has picked up on it, one of the numbers in ACollapseHUD, or -1. */
	int32 GetDragging() const { return bDragging ? Grabbed : -1; }
	bool IsMapOpen() const { return bMapOpen; }
	/** How far the roof has got on its way down, from just over 0 to 1. 0 when it is not coming down. */
	float IsFalling() const;
	/** Whether they have pressed the button for a new class once already, and are being asked if they mean it. */
	bool IsAsking() const { return bAsking; }
	/** Talking business with a shopkeeper. */
	bool IsTradeOpen() const { return bTradeOpen; }
	/** Swapping things with another player. */
	bool IsSwapping() const { return bTradeOpen && bSwapping; }
	/** The best runs so far, and where the last one came in, from 0, or -1. */
	/** Everybody's best runs if there is word of them, and otherwise the ones on this PC. */
	const std::vector<collapse::RunScore>& GetBest() const { return Board.How() == EBoard::Here ? Board.Best() : Best; }
	int32 GetPlace() const { return !IsShared() ? Place : bRanked ? Board.Place() : -1; }
	bool IsShared() const { return Board.How() == EBoard::Here; }
	/** Whether the run that has just ended was put where everybody can see it. */
	bool IsRanked() const { return bRanked; }
	FString GetBoardNote() const { return Board.Note(); }
	/** Seconds since the floor or the start screen came up. */
	float SinceShown() const { return Shown; }

protected:
	virtual void BeginPlay() override;
	/** There is no pawn: the player steers a unit in the simulation. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void LoadTuning();
	/** Lays the options over the tuning files and lets everything know. */
	void ApplyOptions();
	void ShowStage();
	void ShowNewFloor();
	/** Writes a run that is over on the leaderboard, once. */
	void KeepScore(const std::string& Ending);
	std::vector<collapse::RunScore> Best;
	int32 Place = -1;
	FCollapseBoard Board;
	bool bRanked = false; // the run that has just ended was sent
	bool bKept = true;

	/** Each of these is one kind of screen. Hot is what the mouse was clicked on, or -1. */
	void RunMenu(const ACollapsePlayerController& Player, const ACollapseHUD& Display);
	void Choose(const FMenuRow& Row, int32 Step);
	void RunScreens(const ACollapsePlayerController& Player, int32 Hot);
	/** Clicking on things and dragging them about, while the sheet is open. */
	bool bAsking = false;
	void RunSheet(const ACollapsePlayerController& Player, const ACollapseHUD& Display);
	void ClickThing(int32 Id);
	/** bHands is whether the keys are for the hero just now, or the mouse is busy with something else. */
	void Play(const ACollapsePlayerController& Player, ACollapseHUD& Display, float DeltaSeconds, bool bHands = true);
	/** Something done on a screen: now, or with everybody else's. Whether it worked, as far as anybody knows. */
	bool Do(collapse::Order What, int32 A = 0, int32 B = 0, int32 C = 0, int32 D = 0);
	/** Keeps up with the others. False if there is nothing more to do this frame. */
	void HearNow();
	bool RunParty(const ACollapsePlayerController& Player);
	void RunTyping(const ACollapsePlayerController& Player);
	void LeaveParty(const FString& Why);
	void OpenParty(bool bHost, uint64 SteamHost = 0);
	/** Whatever Steam has to say: somebody asking us along, and whether we got in. */
	void RunSteam(const ACollapsePlayerController& Player);
	bool bSwapping = false;
	double SwapFrom = 0.0; // when that was asked for: the answer takes a moment
	bool bPartyStarted = false;
	bool bTyping = false;
	int32 TypingFor = 0; // frames
	FString Typed;
	int32 PickedHero = 0;


	// Order matters: the simulations keep a reference to the tuning, so they must go first.
	TUniquePtr<collapse::Tuning> Files; // the tuning files as they are
	TUniquePtr<collapse::Tuning> Tune;  // the same with the player's options on top
	TUniquePtr<collapse::Simulation> Alone;
	TUniquePtr<FCollapseParty> Party;
	collapse::Simulation* Sim = nullptr; // the one on the screen: Alone, or one of the party's
	TUniquePtr<collapse::Simulation> Stage;

	UPROPERTY()
	TObjectPtr<ACollapseWorldModel> World3D;

	UPROPERTY()
	TObjectPtr<ACollapseCamera> Camera;

	UPROPERTY()
	TObjectPtr<ACollapseSpeaker> Speaker;

	FCollapseOptions Options;
	FCollapseMenu Menu;
	FVector2D LastCursor = FVector2D::ZeroVector;
	/** The rules go in steps of a 60th of a second, and the screen as fast as it can. So what is drawn is everybody on their way
	    from one step to the next. Between puts them there, and Settle puts them back before the rules look again. */
	void Remember();
	void Between(float Share);
	void Settle();
	struct FPlace
	{
		collapse::Vec Pos;
		collapse::Vec Facing;
		float Jump = 0.f;
	};
	TMap<int32, FPlace> Before;  // by Unit::Id, at the step before
	TMap<int32, collapse::Vec> ShotsBefore;
	TMap<int32, FPlace> Really;  // where they are, while they are drawn somewhere else
	TMap<int32, collapse::Vec> ShotsReally;
	float Unspent = 0.f; // real time not yet simulated
	float Shown = 0.f;
	bool bCharacterOpen = false;
	bool bMapOpen = false;
	bool bTradeOpen = false;
	int32 Grabbed = -1; // what the mouse went down on
	FVector2D GrabbedAt = FVector2D::ZeroVector;
	bool bDragging = false;
	bool bTurning = false; // the mouse has hold of the hero
	float Turned = 0.f;    // how far round they have been turned, in degrees
	float Fallen = 0.f; // seconds since the roof started to come down
	int32 ShownMap = 0; // which of the simulation's maps is on the screen
	bool bWaitingJump = false;
	bool bWaitingPotion = false;
	bool bWaitingMana = false;
	bool bWaitingSkip = false;
	bool bWaitingUse = false;
	int32 WaitingSpell = -1;
	int32 WaitingWeapon = -1;
};
