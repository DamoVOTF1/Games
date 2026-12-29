#include "Net/SteamLine.h"

#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "World/Bridge.h"

#if PLATFORM_WINDOWS

THIRD_PARTY_INCLUDES_START
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"
#include "steam/isteamnetworkingutils.h"
#pragma pop_macro("ARRAY_COUNT")
THIRD_PARTY_INCLUDES_END

namespace
{
	constexpr int32 Channel = 0;
	const char* const GameKey = "FullCircuit";

	SteamNetworkingIdentity Of(const CSteamID& Who)
	{
		SteamNetworkingIdentity Out;
		Out.SetSteamID(Who);
		return Out;
	}
}

struct FSteamLine::FInside
{
	FInside()
		: OnInvited(this, &FInside::HearInvited), OnAskedToJoin(this, &FInside::HearAskedToJoin), OnCameOrWent(this, &FInside::HearCameOrWent), OnKnocked(this, &FInside::HearKnocked)
	{
	}

	/** Everybody else in the room, as Steam has it now. */
	void LookRound()
	{
		TArray<CSteamID> Now;
		const int32 Many = Room.IsValid() ? SteamMatchmaking()->GetNumLobbyMembers(Room) : 0;
		for (int32 I = 0; I < Many; ++I)
		{
			const CSteamID One = SteamMatchmaking()->GetLobbyMemberByIndex(Room, I);
			if (One != SteamUser()->GetSteamID())
			{
				Now.Add(One);
			}
		}
		for (const CSteamID& One : Others)
		{
			if (!Now.Contains(One))
			{
				SteamNetworkingMessages()->CloseSessionWithUser(Of(One));
				// Can be asked again
				Invited.Remove(One.ConvertToUint64());
			}
		}
		Others = Now;
	}

	void Join(const CSteamID& Which)
	{
		Leave();
		bBusy = true;
		Entered.Set(SteamMatchmaking()->JoinLobby(Which), this, &FInside::HearEntered);
	}

	void Leave()
	{
		for (const CSteamID& One : Others)
		{
			SteamNetworkingMessages()->CloseSessionWithUser(Of(One));
		}
		Others.Reset();
		if (Room.IsValid())
		{
			SteamMatchmaking()->LeaveLobby(Room);
		}
		Room = CSteamID();
		bBusy = false;
		Waiting.Reset();
	}

	// ---- What Steam says back
	void HearMade(LobbyCreated_t* What, bool bFailed)
	{
		bBusy = false;
		if (bFailed || What->m_eResult != k_EResultOK)
		{
			UE_LOG(LogFullCircuit, Warning, TEXT("Steam could not make a room"));
			Trouble = TEXT("Steam could not make a room. Try again in a moment.");
			Waiting.Reset();
			return;
		}
		Room = CSteamID(What->m_ulSteamIDLobby);
		SteamMatchmaking()->SetLobbyData(Room, "Game", GameKey);
		for (const uint64 Friend : Waiting)
		{
			SteamMatchmaking()->InviteUserToLobby(Room, CSteamID(Friend));
		}
		Waiting.Reset();
	}

	void HearEntered(LobbyEnter_t* What, bool bFailed)
	{
		bBusy = false;
		if (bFailed || What->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess)
		{
			Trouble = TEXT("That room has gone, or it is full.");
			return;
		}
		Room = CSteamID(What->m_ulSteamIDLobby);
		// Other people are trying things under the same number.
		const char* const Game = SteamMatchmaking()->GetLobbyData(Room, "Game");
		if (!Game || FCStringAnsi::Strcmp(Game, GameKey) != 0)
		{
			Trouble = TEXT("That is a room for a different game.");
			Leave();
			return;
		}
		LookRound();
	}

	/** Both have the game open, and one has asked the other. */
	void HearInvited(LobbyInvite_t* What)
	{
		Asked = CSteamID(What->m_ulSteamIDLobby);
		AskedBy = CSteamID(What->m_ulSteamIDUser);
	}

	/** Said yes in Steam itself. */
	void HearAskedToJoin(GameLobbyJoinRequested_t* What)
	{
		Asked = AskedBy = CSteamID();
		Join(What->m_steamIDLobby);
	}

	void HearCameOrWent(LobbyChatUpdate_t* What)
	{
		if (CSteamID(What->m_ulSteamIDLobby) != Room)
		{
			return;
		}
		LookRound();
	}

	/** The first message from somebody has to be let in. */
	void HearKnocked(SteamNetworkingMessagesSessionRequest_t* What)
	{
		// This can come before Steam has said that they are in the room.
		LookRound();
		if (Others.Contains(What->m_identityRemote.GetSteamID()))
		{
			SteamNetworkingMessages()->AcceptSessionWithUser(What->m_identityRemote);
		}
	}

	CSteamID Room;
	TArray<CSteamID> Others;
	CSteamID Asked;
	CSteamID AskedBy;
	TArray<uint64> Waiting; // to be invited once there is a room
	TArray<uint64> Invited;
	FString Trouble;
	bool bBusy = false;

	CCallResult<FInside, LobbyCreated_t> Made;
	CCallResult<FInside, LobbyEnter_t> Entered;
	CCallback<FInside, LobbyInvite_t> OnInvited;
	CCallback<FInside, GameLobbyJoinRequested_t> OnAskedToJoin;
	CCallback<FInside, LobbyChatUpdate_t> OnCameOrWent;
	CCallback<FInside, SteamNetworkingMessagesSessionRequest_t> OnKnocked;
};

FSteamLine::FSteamLine() = default;

FSteamLine::~FSteamLine()
{
	Close();
}

bool FSteamLine::Open(int32 Number)
{
	if (Inside)
	{
		return true;
	}
	Trouble.Reset();
	// The library is kept with the engine's, where Windows would not look for it.
	static void* Library = nullptr;
	if (!Library)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::EngineDir() / TEXT("Binaries/ThirdParty/Steamworks") / STEAM_SDK_VER_PATH / TEXT("Win64"));
		FPlatformProcess::PushDllDirectory(*Folder);
		Library = FPlatformProcess::GetDllHandle(*(Folder / TEXT("steam_api64.dll")));
		FPlatformProcess::PopDllDirectory(*Folder);
	}
	if (!Library)
	{
		Library = FPlatformProcess::GetDllHandle(TEXT("steam_api64.dll"));
	}
	if (!Library)
	{
		Trouble = TEXT("steam_api64.dll is missing. Copy the whole Full Circuit folder again.");
		return false;
	}
	const FString Known_ = FString::FromInt(Number);
	FPlatformMisc::SetEnvironmentVar(TEXT("SteamAppId"), *Known_);
	SteamErrMsg Said = {0};
	const ESteamAPIInitResult Result = SteamAPI_InitEx(&Said);
	if (Result != k_ESteamAPIInitResult_OK)
	{
		UE_LOG(LogFullCircuit, Warning, TEXT("Steam said no: %s"), UTF8_TO_TCHAR(Said));
		Trouble = Result == k_ESteamAPIInitResult_VersionMismatch ? FString(TEXT("Steam needs an update. Restart it and try again."))
			: FString(TEXT("Steam is not running, or you are not signed in to it. Start Steam and try again."));
		return false;
	}
	Inside = MakeUnique<FInside>();
	// Finds out about Valve's servers now, so that the first message does not have to wait for it.
	SteamNetworkingUtils()->InitRelayNetworkAccess();
	return true;
}

void FSteamLine::Close()
{
	if (!Inside)
	{
		return;
	}
	Inside->Leave();
	Inside.Reset();
	SteamAPI_Shutdown();
	Known.Reset();
	ListedAt = -100.0;
}

bool FSteamLine::IsOpen() const
{
	return Inside.IsValid();
}

void FSteamLine::Tick()
{
	if (!Inside)
	{
		return;
	}
	SteamAPI_RunCallbacks();
	if (!Inside->Trouble.IsEmpty())
	{
		Trouble = Inside->Trouble;
		Inside->Trouble.Reset();
	}
	Look();
}

FString FSteamLine::MyName() const
{
	return Inside ? FString(UTF8_TO_TCHAR(SteamFriends()->GetPersonaName())) : FString();
}

void FSteamLine::Look()
{
	const double Now = FPlatformTime::Seconds();
	if (!Inside || Now - ListedAt < 1.5)
	{
		return;
	}
	ListedAt = Now;
	Known.Reset();
	const AppId_t Mine = SteamUtils()->GetAppID();
	const int32 Many = SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
	for (int32 I = 0; I < Many; ++I)
	{
		const CSteamID Who = SteamFriends()->GetFriendByIndex(I, k_EFriendFlagImmediate);
		const EPersonaState State = SteamFriends()->GetFriendPersonaState(Who);
		if (State == k_EPersonaStateOffline || State == k_EPersonaStateInvisible)
		{
			continue;
		}
		FSteamFriend One;
		One.Id = Who.ConvertToUint64();
		One.Name = UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(Who));
		FriendGameInfo_t Playing;
		One.bHere = SteamFriends()->GetFriendGamePlayed(Who, &Playing) && Playing.m_gameID.AppID() == Mine;
		One.bInvited = Inside->Invited.Contains(One.Id);
		One.bIn = Inside->Others.Contains(Who);
		Known.Add(One);
	}
	Known.Sort([](const FSteamFriend& A, const FSteamFriend& B) { return A.bHere != B.bHere ? A.bHere : A.Name < B.Name; });
}

void FSteamLine::Invite(uint64 Friend)
{
	if (!Inside)
	{
		return;
	}
	Trouble.Reset();
	Inside->Invited.AddUnique(Friend);
	ListedAt = -100.0;
	if (Inside->Room.IsValid())
	{
		SteamMatchmaking()->InviteUserToLobby(Inside->Room, CSteamID(Friend));
		return;
	}
	Inside->Waiting.AddUnique(Friend);
	if (!Inside->bBusy)
	{
		Inside->bBusy = true;
		Inside->Made.Set(SteamMatchmaking()->CreateLobby(k_ELobbyTypeFriendsOnly, circuit::Together::Most), Inside.Get(), &FInside::HearMade);
	}
}

bool FSteamLine::IsInvited() const
{
	return Inside && Inside->Asked.IsValid();
}

FString FSteamLine::InvitedBy() const
{
	return IsInvited() ? FString(UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(Inside->AskedBy))) : FString();
}

void FSteamLine::Accept()
{
	if (IsInvited())
	{
		const CSteamID Which = Inside->Asked;
		Inside->Asked = Inside->AskedBy = CSteamID();
		Trouble.Reset();
		Inside->Join(Which);
	}
}

void FSteamLine::Refuse()
{
	if (Inside)
	{
		Inside->Asked = Inside->AskedBy = CSteamID();
	}
}

bool FSteamLine::IsTogether() const
{
	return Inside && Inside->Room.IsValid() && !Inside->Others.IsEmpty();
}

bool FSteamLine::IsInRoom() const
{
	return Inside && Inside->Room.IsValid();
}

bool FSteamLine::IsBusy() const
{
	return Inside && Inside->bBusy;
}

void FSteamLine::LeaveRoom()
{
	if (Inside)
	{
		Inside->Leave();
		Inside->Invited.Reset();
		ListedAt = -100.0;
	}
}

uint64_t FSteamLine::Me() const
{
	return Inside ? SteamUser()->GetSteamID().ConvertToUint64() : 0;
}

uint64_t FSteamLine::Maker() const
{
	return IsInRoom() ? SteamMatchmaking()->GetLobbyOwner(Inside->Room).ConvertToUint64() : 0;
}

std::vector<uint64_t> FSteamLine::Others() const
{
	std::vector<uint64_t> All;
	if (Inside)
	{
		for (const CSteamID& One : Inside->Others)
		{
			All.push_back(One.ConvertToUint64());
		}
	}
	return All;
}

void FSteamLine::Send(uint64_t To, const circuit::Bytes& What, bool bSure)
{
	if (Inside && !What.empty() && Inside->Others.Contains(CSteamID(static_cast<uint64>(To))))
	{
		const int32 How = (bSure ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_UnreliableNoNagle) | k_nSteamNetworkingSend_AutoRestartBrokenSession;
		SteamNetworkingMessages()->SendMessageToUser(Of(CSteamID(static_cast<uint64>(To))), What.data(), static_cast<uint32>(What.size()), How, Channel);
	}
}

bool FSteamLine::Next(uint64_t& From, circuit::Bytes& What)
{
	if (!Inside)
	{
		return false;
	}
	SteamNetworkingMessage_t* Come = nullptr;
	while (SteamNetworkingMessages()->ReceiveMessagesOnChannel(Channel, &Come, 1) == 1 && Come)
	{
		const CSteamID Who = Come->m_identityPeer.GetSteamID();
		const bool bTheirs = Inside->Others.Contains(Who);
		if (bTheirs)
		{
			From = Who.ConvertToUint64();
			const uint8* const Start = static_cast<const uint8*>(Come->m_pData);
			What.assign(Start, Start + Come->m_cbSize);
		}
		Come->Release();
		Come = nullptr;
		if (bTheirs)
		{
			return true;
		}
	}
	return false;
}

#else

// There is only a Windows build of the game.
struct FSteamLine::FInside
{
};
FSteamLine::FSteamLine() = default;
FSteamLine::~FSteamLine() = default;
bool FSteamLine::Open(int32) { Trouble = TEXT("Multiplayer needs Windows."); return false; }
void FSteamLine::Close() {}
bool FSteamLine::IsOpen() const { return false; }
void FSteamLine::Tick() {}
FString FSteamLine::MyName() const { return FString(); }
void FSteamLine::Look() {}
void FSteamLine::Invite(uint64) {}
bool FSteamLine::IsInvited() const { return false; }
FString FSteamLine::InvitedBy() const { return FString(); }
void FSteamLine::Accept() {}
void FSteamLine::Refuse() {}
bool FSteamLine::IsTogether() const { return false; }
bool FSteamLine::IsInRoom() const { return false; }
bool FSteamLine::IsBusy() const { return false; }
void FSteamLine::LeaveRoom() {}
uint64_t FSteamLine::Me() const { return 0; }
uint64_t FSteamLine::Maker() const { return 0; }
std::vector<uint64_t> FSteamLine::Others() const { return {}; }
void FSteamLine::Send(uint64_t, const circuit::Bytes&, bool) {}
bool FSteamLine::Next(uint64_t&, circuit::Bytes&) { return false; }

#endif
