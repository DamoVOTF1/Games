// Finding a friend on Steam, inviting them, and carrying messages between the two of you.
//
// Steam only lets a game with a number of its own do this. Full Circuit has none, so it borrows 480, which Valve hands out for trying things and which
// everybody's Steam calls Spacewar. That is what your friends see you playing. A number of its own would go in Race.ini.
#pragma once

#include "CoreMinimal.h"
#include "Net/Together.h"
#include "Templates/UniquePtr.h"

/** Somebody on your friends list who is on Steam now. */
struct FSteamFriend
{
	uint64 Id = 0;
	FString Name;
	bool bHere = false; // has this game open, so an invitation comes up in it
	bool bInvited = false;
};

class FSteamLine : public circuit::Wire
{
public:
	FSteamLine();
	virtual ~FSteamLine() override;

	/** Joins in with Steam. False if it can't, and Trouble says why. */
	bool Open(int32 Number);
	void Close();
	bool IsOpen() const;
	/** Call this every frame. */
	void Tick();

	FString Trouble;
	FString MyName() const;
	/** The ones who have the game open first. */
	const TArray<FSteamFriend>& GetFriends() const { return Known; }

	/** Asks somebody to come and race. Opens a room first if there isn't one. */
	void Invite(uint64 Friend);
	/** Somebody has asked you, and who. */
	bool IsInvited() const;
	FString InvitedBy() const;
	void Accept();
	void Refuse();

	/** In a room with somebody. */
	bool IsTogether() const;
	/** Made the room, and so picks what you race. */
	bool IsHost() const;
	/** On the way in to somebody's room, or making one. */
	bool IsBusy() const;
	void LeaveRoom();

	virtual void Send(const circuit::Bytes& What, bool bSure) override;
	virtual bool Next(circuit::Bytes& What) override;

private:
	void Look();
	struct FInside;
	TUniquePtr<FInside> Inside;
	TArray<FSteamFriend> Known;
	double ListedAt = -100.0;
};
