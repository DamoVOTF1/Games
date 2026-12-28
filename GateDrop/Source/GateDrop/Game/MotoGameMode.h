// Ties everything together: loads the tuning, runs the race, and passes what happens to what you see and hear.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Race/Race.h"
#include "MotoGameMode.generated.h"

class AMotoCamera;
class AMotoController;
class AMotoHUD;
class AMotoPack;
class AMotoSpeaker;
class AMotoWorld;

/** What is on the screen. */
enum class EMotoScreen : uint8
{
	Title,
	Parade, // along the start line, before the gate drops
	Racing,
	Results,
	Paused
};

/** What a line in a menu does. */
enum class EMotoRow : uint8
{
	Race,
	Level,
	Kit,
	Laps,
	Sound,
	Graphics,
	Quit,
	Resume,
	Again,
	Leave
};

struct FMotoRow
{
	EMotoRow Does;
	FString Text;
	FString Value; // for the ones that go left and right
};

UCLASS()
class AMotoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMotoGameMode();
	virtual void Tick(float DeltaSeconds) override;

	const moto::Race* GetRace() const { return Race.Get(); }
	const AMotoPack* GetPack() const { return Pack; }
	EMotoScreen GetScreen() const { return Screen; }
	TArray<FMotoRow> GetRows() const;
	int32 GetSelected() const { return Selected; }
	/** Since this screen came up. */
	float GetShown() const { return Shown; }
	/** The best time for this level and number of laps, in seconds, or 0. */
	float GetRecord() const { return Record; }
	bool IsRecord() const { return bRecord; }

protected:
	virtual void BeginPlay() override;
	/** There is no pawn: the player steers a rider in the race. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void Load();
	void ShowTitle();
	void Line();
	void Show(EMotoScreen What);
	void RunMenu(const AMotoController& Player, const AMotoHUD& Display);
	void Choose(const FMotoRow& Row, int32 Step);
	void Save() const;
	FString RecordKey() const;

	// Order matters: each of these keeps hold of the one before.
	TUniquePtr<moto::Tuning> Tune;
	TUniquePtr<moto::Track> Track;
	TUniquePtr<moto::Race> Race;

	UPROPERTY()
	TObjectPtr<AMotoWorld> World3D;
	UPROPERTY()
	TObjectPtr<AMotoPack> Pack;
	UPROPERTY()
	TObjectPtr<AMotoCamera> Camera;
	UPROPERTY()
	TObjectPtr<AMotoSpeaker> Speaker;

	EMotoScreen Screen = EMotoScreen::Title;
	EMotoScreen Before = EMotoScreen::Racing; // what was paused
	int32 Selected = 0;
	FVector2D LastCursor = FVector2D::ZeroVector;
	float Shown = 0.f;
	float Seconds = 0.f;
	float GateDown = 0.f;
	float Hold = 0.f; // how long the gate waits, which nobody is told
	float Record = 0.f;
	bool bRecord = false;

	// What the player has chosen
	int32 Level = 0;
	int32 Kit = 0;
	int32 Laps = 3;
	int32 Volume = 8;
	int32 Graphics = 3;
};
