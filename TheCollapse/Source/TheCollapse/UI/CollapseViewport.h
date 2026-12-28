// The window the game is in. It is here to catch what is typed, letter by letter, whatever sort of keyboard it comes from.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "CollapseViewport.generated.h"

UCLASS()
class UCollapseViewport : public UGameViewportClient
{
	GENERATED_BODY()

public:
	virtual bool InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character) override;

	/** What has been typed since the last time this was asked. A backspace is in there as one. */
	static FString TakeTyped();

private:
	static FString Typed;
};
