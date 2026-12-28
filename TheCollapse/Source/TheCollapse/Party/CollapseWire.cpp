#include "Party/CollapseWire.h"

#include "Misc/OutputDeviceNull.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

FCollapseWire::~FCollapseWire()
{
	if (Socket)
	{
		Socket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
	}
}

bool FCollapseWire::Open(int32 Port, FString& Why)
{
	ISocketSubsystem* const Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	Socket = Net ? Net->CreateSocket(NAME_DGram, TEXT("The Collapse"), FNetworkProtocolTypes::IPv4) : nullptr;
	if (!Socket)
	{
		Why = TEXT("There is no network to play over");
		return false;
	}
	int32 Size = 0;
	Socket->SetNonBlocking(true);
	Socket->SetRecvErr(false);
	Socket->SetSendBufferSize(512 * 1024, Size);
	Socket->SetReceiveBufferSize(512 * 1024, Size);
	const TSharedRef<FInternetAddr> Any = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	Any->SetAnyAddress();
	Any->SetPort(Port);
	if (!Socket->Bind(*Any))
	{
		Why = FString::Printf(TEXT("Something else on this PC is using port %d"), Port);
		return false;
	}
	return true;
}

std::unique_ptr<collapse::Wire> FCollapseWire::Host(int32 Port, FString& Why)
{
	std::unique_ptr<FCollapseWire> Out = std::make_unique<FCollapseWire>();
	Out->bHosting = true;
	return Out->Open(Port, Why) ? std::move(Out) : nullptr;
}

std::unique_ptr<collapse::Wire> FCollapseWire::Join(const FString& Address, int32 Port, FString& Why)
{
	std::unique_ptr<FCollapseWire> Out = std::make_unique<FCollapseWire>();
	if (!Out->Open(0, Why))
	{
		return nullptr;
	}
	FString Name = Address.TrimStartAndEnd();
	FString After;
	if (Name.Split(TEXT(":"), &Name, &After) && After.IsNumeric())
	{
		Port = FCString::Atoi(*After);
	}
	ISocketSubsystem* const Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TSharedPtr<FInternetAddr> There = Net->GetAddressFromString(Name);
	if (!There || !There->IsValid())
	{
		const FAddressInfoResult Found = Net->GetAddressInfo(*Name, nullptr, EAddressInfoFlags::Default, FNetworkProtocolTypes::IPv4, ESocketType::SOCKTYPE_Datagram);
		There = Found.Results.Num() > 0 ? Found.Results[0].Address.ToSharedPtr() : nullptr;
	}
	if (!There || !There->IsValid())
	{
		Why = FString::Printf(TEXT("Nobody knows where \"%s\" is"), *Name);
		return nullptr;
	}
	There->SetPort(Port);
	Out->Known.Add(There.ToSharedRef());
	return Out;
}

FString FCollapseWire::Here()
{
	ISocketSubsystem* const Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!Net)
	{
		return FString();
	}
	bool bAll = false;
	FOutputDeviceNull Quiet;
	const FString Out = Net->GetLocalHostAddr(Quiet, bAll)->ToString(false);
	return Out == TEXT("0.0.0.0") ? FString() : Out;
}

void FCollapseWire::Send(int To, const std::vector<uint8_t>& Bytes)
{
	const int32 Which = bHosting ? To - 1 : 0;
	int32 Sent = 0;
	if (Socket && Known.IsValidIndex(Which))
	{
		Socket->SendTo(Bytes.data(), static_cast<int32>(Bytes.size()), Sent, *Known[Which]);
	}
}

bool FCollapseWire::Receive(int& From, std::vector<uint8_t>& Bytes)
{
	uint8 Raw[2048];
	for (int32 Try = 0; Try < 64; ++Try)
	{
		uint32 Waiting = 0;
		if (!Socket || !Socket->HasPendingData(Waiting))
		{
			return false;
		}
		const TSharedRef<FInternetAddr> Source = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		int32 Count = 0;
		if (!Socket->RecvFrom(Raw, sizeof(Raw), Count, *Source) || Count <= 0)
		{
			continue; // Windows reports here that an earlier packet did not get there
		}
		int32 Which = Known.IndexOfByPredicate([&Source](const TSharedRef<FInternetAddr>& One) { return *One == *Source; });
		if (Which == INDEX_NONE)
		{
			if (!bHosting || Known.Num() >= 64)
			{
				continue; // nobody we asked
			}
			Which = Known.Add(Source);
		}
		From = bHosting ? Which + 1 : 0;
		Bytes.assign(Raw, Raw + Count);
		return true;
	}
	return false;
}
