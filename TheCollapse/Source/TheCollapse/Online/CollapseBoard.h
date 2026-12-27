// The leaderboard that everybody shares. It lives on a server of ours (see Online/worker.js), and this asks it for the best runs and
// sends it new ones. Its address is in Online.ini, or in a file on GitHub that Online.ini points to, so that it can move without anybody
// needing a new version. Without an address, or without an answer, the game carries on with the runs on this PC.
#pragma once

#include "CoreMinimal.h"
#include "Gameplay/Scores.h"

namespace collapse
{
	class Tuning;
}

enum class EBoard : uint8
{
	Off,    // there is no address
	Asking,
	Here,
	Silent, // no answer, or not one that makes sense
};

class FCollapseBoard
{
public:
	FCollapseBoard();
	/** Finds out where the board is. Sends whatever did not get through last time, if they still want to share. */
	void Setup(const collapse::Tuning& Tune, bool bShares);
	/** Asks for the best runs. The answer comes a little later. */
	void Ask();
	/** Sends a run, if they share theirs. It is kept until it gets through. */
	void Send(const collapse::RunScore& Run, bool bShares);
	EBoard How() const { return News->How; }
	const std::vector<collapse::RunScore>& Best() const { return News->Best; }
	/** Where this player stands among everybody, from 0, or -1 if nothing has been sent since the game started. */
	int32 Place() const { return News->Place; }
	/** What to say about it, over the list. */
	FString Note() const;

private:
	/** What is known so far. An answer that comes after the game has gone finds nobody holding this, and is dropped. */
	struct FNews
	{
		EBoard How = EBoard::Off;
		std::vector<collapse::RunScore> Best;
		int32 Place = -1;
		int32 Asked = 0; // only the answer to the latest question counts
		FString Address;
		float Patience = 8.f;
	};
	/** Posts Body, or only asks if there is none. */
	static void Request(const TSharedRef<FNews>& News, const FString& Body);
	static void SendWaiting(const TSharedRef<FNews>& News);
	static bool Read(const FString& Answer, FNews& Into);

	TSharedRef<FNews> News;
};
