// Ties everything together: loads the tuning, runs the race, and passes what happens to what you see and hear.
#pragma once

#include "CoreMinimal.h"
#include "Career/Career.h"
#include "GameFramework/GameModeBase.h"
#include "Look/Chase.h"
#include "Look/Scenery.h"
#include "Net/SteamLine.h"
#include "Net/Together.h"
#include "Race/Race.h"
#include "CircuitGameMode.generated.h"

class ACarModels;
class ACircuitCamera;
class ACircuitController;
class ACircuitHUD;
class ACircuitWorld;
class ADirt;
class ASpeaker;

enum class ECircuitScreen : uint8
{
	Title,
	Single, // setting up one race
	Settings,
	Arrive, // along the grid and up into the sky, before the lights
	Racing,
	Results,
	Paused,
	// Between the races of a career
	Story,
	Paddock,
	Workshop,
	Drivers,
	Standings,
	Prizes, // what came of the last race
	StartAgain,
	// With a friend
	Friends, // who to ask
	Garage // what to race, and the karts to do it in
};

/** What a line in a menu does. */
enum class ECircuitRow : uint8
{
	Race,
	Single,
	Settings,
	Class,
	Circuit,
	Level,
	Laps,
	View, // close, or the whole circuit
	Sound,
	Graphics,
	Quit,
	Resume,
	Again,
	Other, // the same again somewhere else
	Leave,
	Career,
	Next, // on to whatever comes after this
	Workshop,
	Drivers,
	Standings,
	Back,
	Mend,
	NewTyres,
	Part, // Index is which of circuit::Parts
	Person, // Index is which kart they drive
	StartAgain,
	ReallyStartAgain,
	Friends,
	Friend, // Index is which
	Join,
	Ready,
	Money,
	Karts, // driven by the computer
	Fit, // Index is which of circuit::Parts
	Garage
};

struct FCircuitRow
{
	ECircuitRow Does;
	FString Text;
	FString Value = FString(); // for the ones that go left and right
	FString Note = FString(); // at the right, and does not
	int32 Index = 0;
	bool bOff = false; // nothing would happen
};

UCLASS()
class ACircuitGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACircuitGameMode();
	virtual void Tick(float DeltaSeconds) override;

	const circuit::Race* GetRace() const { return Race.Get(); }
	const circuit::Tuning* GetTuning() const { return Tune.Get(); }
	const circuit::Career* GetCareer() const { return Career.Get(); }
	/** In a race that is part of the career, or between two of them. */
	bool IsCareer() const { return bCareer; }
	/** Racing somebody on another computer, or null. */
	const circuit::Together* GetPair() const { return Pair.Get(); }
	const FSteamLine* GetSteam() const { return Steam.Get(); }
	/** Something to tell the player about being online. */
	const FString& GetNotice() const { return Notice; }
	float GetNoticeAge() const { return NoticeAge; }
	/** Parts of the class both are racing in. */
	const circuit::Shop& Prices() const { return Career->Prices(); }
	static FString NameOfCircuit(const std::string& Area);
	static FString Pounds(int32 Many);
	ECircuitScreen GetScreen() const { return Screen; }
	TArray<FCircuitRow> GetRows() const;
	int32 GetSelected() const { return Selected; }
	/** Seconds since this screen came up. */
	float GetShown() const { return Shown; }
	/** The best lap ever done on this circuit, or 0. */
	float GetRecord() const { return Record; }
	bool IsNewRecord() const { return bNewRecord; }
	/** What the camera is seeing now. */
	const circuit::Shot& GetShot() const { return Shot; }
	/** Following your kart, and not looking at the whole circuit. */
	bool IsClose() const { return bClose; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** There is no pawn: you drive a car in the race. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void Load();
	void LoadCircuit();
	void ShowTitle();
	void LineUp();
	void Show(ECircuitScreen What);
	void RunMenu(const ACircuitController& Player, const ACircuitHUD& Display);
	void Choose(const FCircuitRow& Row, int32 Step);
	void Save() const;
	/** To the pits at the next circuit, or to the story if there is some to tell. */
	void GoToPaddock();
	void ShowAt(ECircuitScreen What, int32 Row);
	/** Where B and Escape go, or nowhere. */
	bool GoBack();
	void EndCareerRace(bool bGaveUp);
	void SaveCareer() const;
	static FString CareerFile();
	/** Everything about it that can be seen from outside. */
	void ShowKart();
	FString RecordKey() const;

	// ---- With a friend
	void OpenFriends();
	void KeepUp(float Seconds);
	void GoToGarage();
	void LineUpTogether();
	void PartWays(const FString& Why);
	/** Whether everything that matters about the last race has happened. */
	bool IsOver() const;
	void Say(const FString& What);

	// Order matters: each of these holds on to the ones before it.
	TUniquePtr<circuit::Tuning> Tune;
	TUniquePtr<circuit::Track> Track;
	TUniquePtr<circuit::Race> Race;
	TUniquePtr<circuit::Career> Career;
	TUniquePtr<circuit::Scenery> Around;
	TUniquePtr<circuit::Chase> Chase;
	TUniquePtr<FSteamLine> Steam;
	TUniquePtr<circuit::Together> Pair;
	circuit::Shot Shot;
	float Zoomed = 0.f; // 0 close and 1 the whole circuit

	UPROPERTY()
	TObjectPtr<ACircuitWorld> Place;
	UPROPERTY()
	TObjectPtr<ACarModels> Models;
	UPROPERTY()
	TObjectPtr<ADirt> Dirt;
	UPROPERTY()
	TObjectPtr<ACircuitCamera> Camera;
	UPROPERTY()
	TObjectPtr<ASpeaker> Speaker;

	ECircuitScreen Screen = ECircuitScreen::Title;
	ECircuitScreen Before = ECircuitScreen::Racing; // what was paused
	int32 Selected = 0;
	FVector2D LastCursor = FVector2D::ZeroVector;
	float Shown = 0.f;
	float Record = 0.f;
	bool bNewRecord = false;
	bool bCounted = true; // who won the last race against a friend
	bool bCareer = false;
	bool bStanding = false; // beside the kart, in the pits
	float Clock = 0.f; // seconds spent doing that
	int32 RaceOn = 0; // which of the races with a friend this is
	uint64 Picked = 0; // friend, so that the list can change its order without changing who it is
	FString Notice;
	float NoticeAge = 100.f;

	// What the player has chosen
	int32 League = 0;
	int32 Circuit = 0;
	int32 Level = 0;
	int32 Laps = 5;
	bool bClose = true;
	int32 Volume = 7;
	int32 Graphics = 3;
};
