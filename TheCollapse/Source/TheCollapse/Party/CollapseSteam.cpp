#include "Party/CollapseSteam.h"

#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"

void FCollapseBoth::Send(int To, const std::vector<uint8_t>& Bytes)
{
	// The evens are the first one's.
	(To % 2 == 0 ? First : Second)->Send(To % 2 == 0 ? To / 2 : (To - 1) / 2, Bytes);
}

bool FCollapseBoth::Receive(int& From, std::vector<uint8_t>& Bytes)
{
	if (First->Receive(From, Bytes))
	{
		From = From * 2;
		return true;
	}
	if (Second->Receive(From, Bytes))
	{
		From = From * 2 + 1;
		return true;
	}
	return false;
}

FCollapseSteam& FCollapseSteam::Get()
{
	static FCollapseSteam One;
	return One;
}

const FCollapseSteam::FInvite* FCollapseSteam::Asked() const
{
	return Invited.Room != 0 && FPlatformTime::Seconds() < Invited.Until ? &Invited : nullptr;
}

void FCollapseSteam::Answer(bool bYes)
{
	const uint64 Which = Invited.Room;
	Invited = FInvite();
	if (bYes && Which != 0)
	{
		Enter(Which);
	}
}

uint64 FCollapseSteam::TakeHost()
{
	const uint64 Out = Host;
	Host = 0;
	return Out;
}

FString FCollapseSteam::TakeWhy()
{
	FString Out = MoveTemp(Why);
	Why.Reset();
	return Out;
}

#if COLLAPSE_STEAM

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END

namespace CollapseSteamNames
{
	// How a room of ours is told from anybody else's.
	const char* const Game = "game";
	const char* const Ours = "TheCollapse";
	const char* const Version = "version";
	const char* const Host = "host";
	constexpr int32 Channel = 7;
}

/** What Steam tells us. Only made once Steam has answered, because making it is asking to be told. */
struct FCollapseEars
{
	CCallResult<FCollapseEars, LobbyCreated_t> Made;
	CCallResult<FCollapseEars, LobbyEnter_t> Entered;
	int32 Places = 4;
	/** Whoever has knocked before we knew who they were. */
	TArray<TPair<uint64, double>> Knocking;

	void OnMade(LobbyCreated_t* What, bool bFailed)
	{
		FCollapseSteam& Us = FCollapseSteam::Get();
		if (bFailed || What->m_eResult != k_EResultOK)
		{
			UE_LOG(LogCollapse, Warning, TEXT("Steam would not make a room (%d)"), bFailed ? -1 : static_cast<int32>(What->m_eResult));
			return;
		}
		const CSteamID Lobby(What->m_ulSteamIDLobby);
		if (Us.Mine.IsEmpty())
		{
			SteamMatchmaking()->LeaveLobby(Lobby); // changed their mind while Steam was thinking
			return;
		}
		Us.Room = What->m_ulSteamIDLobby;
		const FString Me = FString::Printf(TEXT("%llu"), SteamUser()->GetSteamID().ConvertToUint64());
		SteamMatchmaking()->SetLobbyData(Lobby, CollapseSteamNames::Game, CollapseSteamNames::Ours);
		SteamMatchmaking()->SetLobbyData(Lobby, CollapseSteamNames::Version, TCHAR_TO_UTF8(*Us.Mine));
		SteamMatchmaking()->SetLobbyData(Lobby, CollapseSteamNames::Host, TCHAR_TO_UTF8(*Me));
	}

	void OnEntered(LobbyEnter_t* What, bool bFailed)
	{
		FCollapseSteam& Us = FCollapseSteam::Get();
		if (Us.Entering == 0)
		{
			return;
		}
		Us.Entering = 0;
		if (bFailed || What->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess)
		{
			Us.Why = TEXT("Steam could not get you in there. It may be full, or over.");
			return;
		}
		const CSteamID Lobby(What->m_ulSteamIDLobby);
		const FString Whose = UTF8_TO_TCHAR(SteamMatchmaking()->GetLobbyData(Lobby, CollapseSteamNames::Host));
		if (FCStringAnsi::Strcmp(SteamMatchmaking()->GetLobbyData(Lobby, CollapseSteamNames::Game), CollapseSteamNames::Ours) != 0 || Whose.IsEmpty())
		{
			SteamMatchmaking()->LeaveLobby(Lobby);
			Us.Why = TEXT("That is some other game");
			return;
		}
		if (Us.Room != 0 && Us.Room != What->m_ulSteamIDLobby)
		{
			SteamMatchmaking()->LeaveLobby(CSteamID(Us.Room)); // nobody can be in two places
		}
		Us.Mine.Reset();
		Us.Room = What->m_ulSteamIDLobby;
		Us.Host = FCString::Strtoui64(*Whose, nullptr, 10);
	}

	STEAM_CALLBACK(FCollapseEars, OnInvite, LobbyInvite_t)
	{
		FCollapseSteam& Us = FCollapseSteam::Get();
		if (CGameID(pParam->m_ulGameID).AppID() != Us.Game || pParam->m_ulSteamIDLobby == Us.Room)
		{
			return;
		}
		Us.Invited.Room = pParam->m_ulSteamIDLobby;
		Us.Invited.From = UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(CSteamID(pParam->m_ulSteamIDUser)));
		Us.Invited.Until = FPlatformTime::Seconds() + 40.0;
	}

	/** They have said yes in Steam itself. */
	STEAM_CALLBACK(FCollapseEars, OnJoin, GameLobbyJoinRequested_t)
	{
		FCollapseSteam& Us = FCollapseSteam::Get();
		Us.Invited = FCollapseSteam::FInvite();
		if (pParam->m_steamIDLobby.ConvertToUint64() != Us.Room)
		{
			Us.Enter(pParam->m_steamIDLobby.ConvertToUint64());
		}
	}

	STEAM_CALLBACK(FCollapseEars, OnKnock, SteamNetworkingMessagesSessionRequest_t)
	{
		Knocking.Add(TPair<uint64, double>(pParam->m_identityRemote.GetSteamID64(), FPlatformTime::Seconds()));
		LetIn();
	}

	/** Only for people who are in the same room. Nobody else has any business sending us things. */
	void LetIn()
	{
		const CSteamID Lobby(FCollapseSteam::Get().Room);
		for (int32 I = Knocking.Num() - 1; I >= 0; --I)
		{
			bool bKnown = false;
			for (int32 M = 0; M < (FCollapseSteam::Get().Room != 0 ? SteamMatchmaking()->GetNumLobbyMembers(Lobby) : 0); ++M)
			{
				bKnown = bKnown || SteamMatchmaking()->GetLobbyMemberByIndex(Lobby, M).ConvertToUint64() == Knocking[I].Key;
			}
			if (bKnown)
			{
				SteamNetworkingIdentity Who;
				Who.SetSteamID64(Knocking[I].Key);
				SteamNetworkingMessages()->AcceptSessionWithUser(Who);
			}
			if (bKnown || FPlatformTime::Seconds() - Knocking[I].Value > 10.0)
			{
				Knocking.RemoveAt(I);
			}
		}
	}
};

static TUniquePtr<FCollapseEars> GCollapseEars;

void FCollapseSteam::Start(const collapse::Tuning& Tune)
{
	if (bTried)
	{
		return;
	}
	bTried = true;
	Game = static_cast<uint32>(FMath::Max(0, Tune.Whole("Online", "Steam", "Game")));
	if (Game == 0 || GIsEditor)
	{
		return;
	}
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / TEXT("Binaries/ThirdParty/Steamworks") / STEAM_SDK_VER_PATH / TEXT("Win64"));
	FPlatformProcess::PushDllDirectory(*Folder);
	void* const Library = FPlatformProcess::GetDllHandle(*(Folder / TEXT("steam_api64.dll")));
	FPlatformProcess::PopDllDirectory(*Folder);
	if (!Library)
	{
		UE_LOG(LogCollapse, Warning, TEXT("No steam_api64.dll in %s"), *Folder);
		return;
	}
	// Which game this is. Steam says so itself when it starts one of its own, but not for one that was added to it by hand.
	FPlatformMisc::SetEnvironmentVar(TEXT("SteamAppId"), *FString::FromInt(static_cast<int32>(Game)));
	if (FPlatformMisc::GetEnvironmentVariable(TEXT("SteamGameId")).IsEmpty())
	{
		FPlatformMisc::SetEnvironmentVar(TEXT("SteamGameId"), *FString::FromInt(static_cast<int32>(Game)));
	}
	SteamErrMsg Trouble = {};
	if (SteamAPI_InitEx(&Trouble) != k_ESteamAPIInitResult_OK)
	{
		UE_LOG(LogCollapse, Log, TEXT("Playing without Steam: %s"), UTF8_TO_TCHAR(Trouble));
		return;
	}
	bOn = true;
	GCollapseEars = MakeUnique<FCollapseEars>();
	SteamNetworkingUtils()->InitRelayNetworkAccess();
	FCoreDelegates::OnEnginePreExit.AddLambda([]() { FCollapseSteam::Get().Stop(); });
	// Started by saying yes to somebody.
	uint64 Wanted = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("+connect_lobby "), Wanted) && Wanted != 0)
	{
		Enter(Wanted);
	}
}

void FCollapseSteam::Stop()
{
	if (bOn)
	{
		LeaveRoom();
		GCollapseEars.Reset();
		bOn = false;
		SteamAPI_Shutdown();
	}
}

FString FCollapseSteam::Name() const
{
	return bOn ? FString(UTF8_TO_TCHAR(SteamFriends()->GetPersonaName())) : FString();
}

void FCollapseSteam::Poll()
{
	if (bOn)
	{
		SteamAPI_RunCallbacks();
		GCollapseEars->LetIn();
	}
}

void FCollapseSteam::OpenRoom(int32 Places, const FString& Version)
{
	if (!bOn)
	{
		return;
	}
	LeaveRoom();
	Mine = Version;
	GCollapseEars->Made.Set(SteamMatchmaking()->CreateLobby(k_ELobbyTypeFriendsOnly, Places), GCollapseEars.Get(), &FCollapseEars::OnMade);
}

void FCollapseSteam::LeaveRoom()
{
	if (bKeeps)
	{
		bKeeps = false;
		return;
	}
	Mine.Reset();
	Host = Entering = 0;
	for (FFriend& One : All)
	{
		One.bInvited = false;
	}
	if (bOn && Room != 0)
	{
		SteamMatchmaking()->LeaveLobby(CSteamID(Room));
	}
	Room = 0;
}

void FCollapseSteam::Enter(uint64 Which)
{
	if (!bOn || Which == 0)
	{
		return;
	}
	Host = 0;
	Entering = Which;
	GCollapseEars->Entered.Set(SteamMatchmaking()->JoinLobby(CSteamID(Which)), GCollapseEars.Get(), &FCollapseEars::OnEntered);
}

void FCollapseSteam::LookRound(bool bFresh)
{
	const double Now = FPlatformTime::Seconds();
	if (!bOn || (!bFresh && Now - Looked < 2.0))
	{
		return;
	}
	Looked = Now;
	TArray<FFriend> Found;
	const int32 Count = SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
	for (int32 I = 0; I < Count; ++I)
	{
		const CSteamID Who = SteamFriends()->GetFriendByIndex(I, k_EFriendFlagImmediate);
		if (SteamFriends()->GetFriendPersonaState(Who) == k_EPersonaStateOffline)
		{
			continue;
		}
		FFriend& One = Found.AddDefaulted_GetRef();
		One.Id = Who.ConvertToUint64();
		One.Name = FString(UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(Who))).Left(24);
		const FFriend* const Was = All.FindByPredicate([&One](const FFriend& Other) { return Other.Id == One.Id; });
		One.bInvited = Was && Was->bInvited;
		FriendGameInfo_t Playing;
		if (!SteamFriends()->GetFriendGamePlayed(Who, &Playing) || Playing.m_gameID.AppID() != Game)
		{
			continue;
		}
		One.bPlaying = true;
		if (Playing.m_steamIDLobby.IsValid() && Playing.m_steamIDLobby.IsLobby())
		{
			// What it says on the door comes a moment after asking.
			SteamMatchmaking()->RequestLobbyData(Playing.m_steamIDLobby);
			const bool bOurs = FCStringAnsi::Strcmp(SteamMatchmaking()->GetLobbyData(Playing.m_steamIDLobby, CollapseSteamNames::Game), CollapseSteamNames::Ours) == 0;
			const FString Whose = UTF8_TO_TCHAR(SteamMatchmaking()->GetLobbyData(Playing.m_steamIDLobby, CollapseSteamNames::Host));
			One.Hosts = bOurs && FCString::Strtoui64(*Whose, nullptr, 10) == One.Id ? Playing.m_steamIDLobby.ConvertToUint64() : 0;
		}
	}
	const auto Before = [this](const FFriend& One)
	{
		const int32 At = All.IndexOfByPredicate([&One](const FFriend& Other) { return Other.Id == One.Id; });
		return At == INDEX_NONE ? MAX_int32 : At;
	};
	Found.Sort([bFresh, &Before](const FFriend& A, const FFriend& B)
	{
		// While somebody is choosing, everybody stays where they are.
		const int32 First = bFresh ? 0 : Before(A);
		const int32 Second = bFresh ? 0 : Before(B);
		return First != Second ? First < Second : A.bPlaying != B.bPlaying ? A.bPlaying : A.Name < B.Name;
	});
	All = MoveTemp(Found);
}

void FCollapseSteam::Invite(int32 Which)
{
	if (bOn && Room != 0 && All.IsValidIndex(Which))
	{
		All[Which].bInvited = SteamMatchmaking()->InviteUserToLobby(CSteamID(Room), CSteamID(All[Which].Id));
	}
}

/** Packets by way of Steam, which finds the way through everybody's router and shows nobody anybody's address. */
class FCollapseSteamWire : public collapse::Wire
{
public:
	explicit FCollapseSteamWire(uint64 Host) : bHosting(Host == 0)
	{
		if (Host != 0)
		{
			Known.Add(Host);
		}
	}

	virtual ~FCollapseSteamWire() override
	{
		for (const uint64 One : Known)
		{
			if (FCollapseSteam::Get().IsOn())
			{
				// Not at once: goodbye has only just been said.
				SteamNetworkingIdentity Who;
				Who.SetSteamID64(One);
				SteamNetworkingMessages()->CloseChannelWithUser(Who, CollapseSteamNames::Channel);
			}
		}
	}

	virtual void Send(int To, const std::vector<uint8_t>& Bytes) override
	{
		const int32 Which = bHosting ? To - 1 : 0;
		if (FCollapseSteam::Get().IsOn() && Known.IsValidIndex(Which))
		{
			SteamNetworkingIdentity Who;
			Who.SetSteamID64(Known[Which]);
			SteamNetworkingMessages()->SendMessageToUser(Who, Bytes.data(), static_cast<uint32>(Bytes.size()), k_nSteamNetworkingSend_UnreliableNoNagle | k_nSteamNetworkingSend_AutoRestartBrokenSession, CollapseSteamNames::Channel);
		}
	}

	virtual bool Receive(int& From, std::vector<uint8_t>& Bytes) override
	{
		SteamNetworkingMessage_t* Message = nullptr;
		while (FCollapseSteam::Get().IsOn() && SteamNetworkingMessages()->ReceiveMessagesOnChannel(CollapseSteamNames::Channel, &Message, 1) == 1)
		{
			const uint64 Who = Message->m_identityPeer.GetSteamID64();
			const uint8* const Data = static_cast<const uint8*>(Message->GetData());
			const uint32 Count = Message->GetSize();
			int32 Which = Known.IndexOfByKey(Who);
			if (Which == INDEX_NONE && bHosting && Known.Num() < 64)
			{
				Which = Known.Add(Who);
			}
			const bool bGood = Which != INDEX_NONE && Count > 0 && Count <= 2048;
			if (bGood)
			{
				From = bHosting ? Which + 1 : 0;
				Bytes.assign(Data, Data + Count);
			}
			Message->Release();
			if (bGood)
			{
				return true;
			}
		}
		return false;
	}

private:
	TArray<uint64> Known;
	bool bHosting = false;
};

std::unique_ptr<collapse::Wire> FCollapseSteam::Wire(uint64 Host)
{
	return Get().IsOn() ? std::make_unique<FCollapseSteamWire>(Host) : nullptr;
}

#else

// Built without Steam's own files, which come with Unreal on Windows.
void FCollapseSteam::Start(const collapse::Tuning&) { bTried = true; }
void FCollapseSteam::Stop() {}
FString FCollapseSteam::Name() const { return FString(); }
void FCollapseSteam::Poll() {}
void FCollapseSteam::OpenRoom(int32, const FString&) {}
void FCollapseSteam::LeaveRoom() {}
void FCollapseSteam::Enter(uint64) {}
void FCollapseSteam::LookRound(bool) {}
void FCollapseSteam::Invite(int32) {}
std::unique_ptr<collapse::Wire> FCollapseSteam::Wire(uint64) { return nullptr; }

#endif
