// Friends on Steam: who is hosting, asking somebody along, and sending packets to them wherever they are, without anybody needing an
// address. None of it is there if Steam is not running, and the game does without.
#pragma once

#include "CoreMinimal.h"
#include "Net/Wire.h"

#include <memory>

namespace collapse
{
	class Tuning;
}

class FCollapseSteam
{
public:
	static FCollapseSteam& Get();

	/** Says hello to Steam, the first time. The number of the game there is in Online.ini, and 0 is for leaving Steam out of it. */
	void Start(const collapse::Tuning& Tune);
	bool IsOn() const { return bOn; }
	/** What this player is called there. */
	FString Name() const;
	/** Once a frame. */
	void Poll();

	// ---- For whoever is hosting: a room for friends to come to.
	void OpenRoom(int32 Places, const FString& Version);
	/** Also for leaving somebody else's. */
	void LeaveRoom();
	bool HasRoom() const { return Room != 0; }
	/** The next LeaveRoom is about a party that has nothing to do with the room we are in by now. */
	void KeepRoom() { bKeeps = true; }

	struct FFriend
	{
		uint64 Id = 0;
		FString Name;
		bool bPlaying = false;  // has this game open
		bool bInvited = false;
		uint64 Hosts = 0;       // the room they have, if there is one to go to
	};
	/** Everybody who is online, those who have the game open first. */
	const TArray<FFriend>& Friends() const { return All; }
	/** Has another look at who is there. Fresh puts them in order again. */
	void LookRound(bool bFresh);
	void Invite(int32 Which);

	// ---- For whoever is going to somebody else's.
	struct FInvite
	{
		uint64 Room = 0;
		FString From;
		double Until = 0.0;
	};
	/** Somebody who wants us to come along, or null. */
	const FInvite* Asked() const;
	void Answer(bool bYes);
	void Enter(uint64 Which);
	bool IsEntering() const { return Entering != 0; }
	/** Who to talk to, once, when the door has opened. 0 until then. */
	uint64 TakeHost();
	/** Why it did not, once. */
	FString TakeWhy();

	/** Everybody who comes to our room, or only the one whose it is. */
	static std::unique_ptr<collapse::Wire> Wire(uint64 Host);

private:
	friend struct FCollapseEars;
	FCollapseSteam() = default;
	void Stop();

	bool bTried = false;
	bool bOn = false;
	bool bKeeps = false;
	uint32 Game = 0;
	uint64 Room = 0;
	uint64 Entering = 0;
	uint64 Host = 0;
	FString Mine; // the version of the game
	FString Why;
	FInvite Invited;
	TArray<FFriend> All;
	double Looked = 0.0;
};

/** Two ways of getting to people at once: over the network, and over Steam. */
class FCollapseBoth : public collapse::Wire
{
public:
	FCollapseBoth(std::unique_ptr<collapse::Wire> InFirst, std::unique_ptr<collapse::Wire> InSecond) : First(std::move(InFirst)), Second(std::move(InSecond)) {}
	virtual void Send(int To, const std::vector<uint8_t>& Bytes) override;
	virtual bool Receive(int& From, std::vector<uint8_t>& Bytes) override;

private:
	std::unique_ptr<collapse::Wire> First;
	std::unique_ptr<collapse::Wire> Second;
};
