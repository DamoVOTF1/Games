// Ties everything together: loads the tuning, plays the mission, and passes what happens to what you see and hear.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Mission/Mission.h"
#include "PointGameMode.generated.h"

class APilotCamera;
class APilotController;
class APilotHUD;
class ASpaceWorld;
class ASpeaker;

/** What is on the screen. */
enum class EPointScreen : uint8
{
	Title,
	Ships,    // a look round each of them
	Briefing,
	Flying,
	Paused,
	Debrief
};

/** What a line in a menu does. */
enum class EPointRow : uint8
{
	Start,
	Ships,
	Invert,
	Sound,
	Graphics,
	Quit,
	Launch,
	Resume,
	Again,
	Leave,
	Ship
};

struct FPointRow
{
	EPointRow Does;
	FString Text;
	FString Value; // for the ones that go left and right
};

UCLASS()
class APointGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APointGameMode();
	virtual void Tick(float DeltaSeconds) override;

	const fp::Mission* GetMission() const { return Mission.Get(); }
	const fp::Tuning* GetTuning() const { return Tune.Get(); }
	const APilotCamera* GetCamera() const { return Camera; }
	EPointScreen GetScreen() const { return Screen; }
	TArray<FPointRow> GetRows() const;
	int32 GetSelected() const { return Selected; }
	/** Since this screen came up. */
	float GetShown() const { return Shown; }
	/** Which ship is being looked at, by its section in Ships.ini. */
	FString GetShip() const { return Gallery.IsValidIndex(Ship) ? Gallery[Ship] : FString(); }
	FVector2D GetStick() const { return Stick; }

protected:
	virtual void BeginPlay() override;
	/** There is no pawn: the player flies a ship in the mission. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void Load();
	void Begin();
	void Show(EPointScreen What);
	void RunMenu(const APilotController& Player, const APilotHUD& Display);
	void Choose(const FPointRow& Row, int32 Step);
	void SetVolume();
	void Save() const;

	// The mission keeps hold of nothing in here, so the order does not matter.
	TUniquePtr<fp::Tuning> Tune;
	TUniquePtr<fp::Mission> Mission;

	UPROPERTY()
	TObjectPtr<ASpaceWorld> Space;
	UPROPERTY()
	TObjectPtr<APilotCamera> Camera;
	UPROPERTY()
	TObjectPtr<ASpeaker> Speaker;

	EPointScreen Screen = EPointScreen::Title;
	int32 Selected = 0;
	FVector2D LastCursor = FVector2D::ZeroVector;
	FVector2D Stick = FVector2D::ZeroVector;
	float Shown = 0.f;
	float Seconds = 0.f;
	TArray<FString> Gallery;
	int32 Ship = 0;

	// What the player has chosen
	bool bInvert = false;
	int32 Volume = 8;
	int32 Graphics = 3;
};
