// Ties the areas together: loads the tuning files, runs the simulation, and passes
// what happened to the models, camera and UI.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Gameplay/Simulation.h"
#include "CollapseGameMode.generated.h"

class ACollapseCamera;
class ACollapsePlayerController;
class ACollapseWorldModel;

UCLASS()
class ACollapseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACollapseGameMode();

	virtual void Tick(float DeltaSeconds) override;

	/** Null until the game has started. */
	const collapse::Simulation* GetSimulation() const { return Sim.Get(); }
	const collapse::Tuning* GetTuning() const { return Tune.Get(); }
	bool IsGamePaused() const { return bPausedByPlayer; }
	/** The character screen, for spending points and choosing a class. */
	bool IsCharacterOpen() const { return bCharacterOpen; }
	bool IsMapOpen() const { return bMapOpen; }

protected:
	virtual void BeginPlay() override;
	/** There is no pawn: the player steers a unit in the simulation. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void LoadTuning();
	void HandleMenus(const ACollapsePlayerController& Player);
	void ShowNewFloor();

	// Order matters: the simulation keeps a reference to the tuning, so it must go first.
	TUniquePtr<collapse::Tuning> Tune;
	TUniquePtr<collapse::Simulation> Sim;

	UPROPERTY()
	TObjectPtr<ACollapseWorldModel> World3D;

	UPROPERTY()
	TObjectPtr<ACollapseCamera> Camera;

	float Unspent = 0.f; // real time not yet simulated
	bool bPausedByPlayer = false;
	bool bCharacterOpen = false;
	bool bMapOpen = false;
	bool bWaitingJump = false;
	bool bWaitingPotion = false;
	int32 WaitingSpell = -1;
	int32 WaitingWeapon = -1;
};
