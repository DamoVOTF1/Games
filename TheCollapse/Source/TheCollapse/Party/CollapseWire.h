// Packets over the network, straight from one PC to another. Whoever hosts listens on a port, and the rest have to know where that is.
#pragma once

#include "CoreMinimal.h"
#include "IPAddress.h"
#include "Net/Wire.h"
#include "Templates/SharedPointer.h"

#include <memory>

class FSocket;

class FCollapseWire : public collapse::Wire
{
public:
	/** Listens on a port. Null, and why, if that cannot be done. */
	static std::unique_ptr<collapse::Wire> Host(int32 Port, FString& Why);
	/** Address is numbers or a name, with a port of its own after a colon if it has one. */
	static std::unique_ptr<collapse::Wire> Join(const FString& Address, int32 Port, FString& Why);
	/** Where this PC is on its own network, for telling somebody. */
	static FString Here();

	virtual ~FCollapseWire() override;
	virtual void Send(int To, const std::vector<uint8_t>& Bytes) override;
	virtual bool Receive(int& From, std::vector<uint8_t>& Bytes) override;

private:
	bool Open(int32 Port, FString& Why);

	FSocket* Socket = nullptr;
	/** Everybody there has been word from, in order. For a guest there is only the host. */
	TArray<TSharedRef<FInternetAddr>> Known;
	bool bHosting = false;
};
