// Ties everything together: loads the tuning, plays the mission, and passes what happens to what you see and hear.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Map/Chart.h"
#include "Mission/Mission.h"
#include "PointGameMode.generated.h"

class APilotCamera;
class APilotController;
class APilotHUD;
class ASpaceWorld;
class ASpeaker;
class UTextureRenderTarget2D;

/** What is on the screen. */
enum class EPointScreen : uint8
{
	Title,
	Ships,    // a look round each of them
	Map,      // the stars, and the ways between them
	Briefing,
	Flying,
	Paused,
	Debrief
};

/** What a line in a menu does. */
enum class EPointRow : uint8
{
	Mission1,
	Mission2,
	Mission3,
	Mission4,
	Page,
	Next,
	Ships,
	Invert,
	Sound,
	Graphics,
	Quit,
	Launch,
	Resume,
	Again,
	Leave,
	Ship,
	Map,
	System,
	Fleet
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
	const fp::Chart& GetChart() const { return Chart; }
	const fp::Watcher& GetWatcher() const { return Watcher; }
	/** Which page of the mission board is up, and for how long. */
	int32 GetPage() const { return Page; }
	float GetPageAge() const { return PageAge; }
	/** Counting from 0. */
	int32 GetNumber() const { return Number; }
	/** The system that has been picked on the star map. */
	int32 GetPicked() const { return Picked; }
	/** What has been typed into the search on the star map, what it finds, and which of those is next. */
	const FString& GetSearch() const { return Search; }
	const TArray<int32>& GetMatches() const { return Matches; }
	int32 GetMatch() const { return Match; }
	/** Which mission the star map shows the fleet in, counting from 0, where it is by then, and where it is going. Either may be -1. */
	int32 GetFleet() const { return Fleet; }
	void GetFleetAt(int32& At, int32& Bound) const;
	/** A small picture of a ship for the display: 0 is the player's, and 1 the target. */
	UTextureRenderTarget2D* GetScope(int32 Which) const;

protected:
	virtual void BeginPlay() override;
	/** There is no pawn: the player flies a ship in the mission. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void Load();
	void Begin();
	void Show(EPointScreen What);
	/** Back to the title. */
	void Home();
	void RunMenu(const APilotController& Player, const APilotHUD& Display);
	void RunMap(const APilotController& Player, const APilotHUD& Display, float DeltaSeconds);
	void RunSearch(const APilotController& Player, const APilotHUD& Display);
	void Look(const FString& For);
	void Pick(int32 Which);
	void Choose(const FPointRow& Row, int32 Step);
	void SetVolume();
	void Turn(int32 To);
	void RunBoard(float DeltaSeconds);
	/** Shows itself round, taking pictures into Saved/Tour, and then closes. Only when started with -Tour. */
	void RunTour(float DeltaSeconds);
	void Picture(const TCHAR* Name);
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
	bool bTour = false;
	int32 TourStep = 0;
	int32 TourShots = 0;
	int32 TourFrames = 0;
	float TourAge = 0.f;
	float TourNext = 0.f;
	float TourTurn = 0.f;
	float TourTime = 0.f;
	FString TourNotes;
	int32 Number = 0;           // which mission
	int32 Page = 0;
	float PageAge = 0.f;
	TArray<FString> Gallery;
	int32 Ship = 0;

	fp::Chart Chart;
	fp::Watcher Watcher;
	int32 Picked = 0;
	int32 Fleet = 0;            // the last mission that was started
	FString Search;
	TArray<int32> Matches;
	int32 Match = 0;
	bool bDragging = false;
	bool bDragged = false;
	float Untouched = 9.f; // seconds since anybody turned the map
	FVector2D DragFrom = FVector2D::ZeroVector;

	// What the player has chosen
	bool bInvert = false;
	int32 Volume = 8;
	int32 Graphics = 3;
};
