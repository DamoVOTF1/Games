// Playing with other people, as the game mode sees it: the session, who this screen is looking at, and what everybody is saying.
#pragma once

#include "CoreMinimal.h"
#include "Net/Session.h"

#include <memory>

class FCollapseParty
{
public:
	/** Null, and why, if it cannot be done. */
	static TUniquePtr<FCollapseParty> Host(const collapse::Tuning& Tune, const FString& Name, int32 Start, FString& Why);
	static TUniquePtr<FCollapseParty> Join(const collapse::Tuning& Tune, const FString& Address, const FString& Name, int32 Start, FString& Why, uint64 SteamHost = 0);
	~FCollapseParty();

	/** Once a frame, before anything else. */
	void Poll();
	/** Whether it is time for another step of the rules, and one with these keys. */
	void Hurry(float DeltaSeconds);
	bool IsDue() const { return Owed >= collapse::Session::TickTime; }
	/** How far it is from the last step to the next, from 0 to 1. */
	float Share() const { return FMath::Clamp(Owed / collapse::Session::TickTime, 0.f, 1.f); }
	void Step(collapse::PlayerInput Input);
	/** Something done with the mouse on a screen. It goes with the next step. */
	void Ask(const collapse::Wish& What) { Wishes.Add(What); }

	bool IsPlaying() const { return Net->Now() == collapse::Session::Stage::Playing; }
	/** Picks what to look at. The place is one of the session's, with the one to watch as its leader. */
	collapse::Simulation* Look();
	/** Whether that is another place than the last time, or only somebody else in the same one. */
	bool IsNewPlace() const { return bNewPlace; }
	bool IsNewFace() const { return bNewFace; }
	/** Who this screen is looking at, and whether that is because there is nothing else to do. */
	int32 Watched() const { return Watching; }
	bool IsWatching() const { return Watching != Net->Me(); }
	void WatchNext();
	/** What to call whoever it is. */
	FString NameOf(int32 Player) const;
	/** What has happened where we are looking, leaving out what is only between somebody else and the game. */
	std::vector<collapse::Event> TakeEvents();
	/** Tiles that do not look as they did the last time this was asked. */
	std::vector<int> TakeChanged();

	struct FLine
	{
		int32 From = -1;
		FString Text;
		double At = 0.0;
	};
	const TArray<FLine>& GetLines() const { return Lines; }
	bool HasNews() const { return bNews; }
	void HeardNews() { bNews = false; }

	collapse::Session& Get() { return *Net; }
	const collapse::Session& Get() const { return *Net; }
	/** For the lobby: where friends can find this PC. */
	FString Address;

private:
	explicit FCollapseParty(std::unique_ptr<collapse::Session> InNet) : Net(std::move(InNet)) {}
	static std::string Version();

	std::unique_ptr<collapse::Session> Net;
	TArray<collapse::Wish> Wishes;
	TArray<FLine> Lines;
	bool bNews = false;
	float Owed = 0.f;
	int32 Watching = 0;
	int32 Wanted = -1; // who we have chosen to watch
	bool bNewPlace = true;
	bool bNewFace = false;
	uint32 Place = 0;
	/** The map as it was last drawn. */
	struct FDrawn
	{
		collapse::Tile Kind;
		float Health;
		bool bSeen;
		bool bGateShut;
	};
	TArray<FDrawn> Drawn;
};
