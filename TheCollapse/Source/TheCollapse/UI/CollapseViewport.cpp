#include "UI/CollapseViewport.h"

FString UCollapseViewport::Typed;

bool UCollapseViewport::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character)
{
	if (Typed.Len() < 200)
	{
		Typed.AppendChar(Character);
	}
	return Super::InputChar(InViewport, ControllerId, Character);
}

FString UCollapseViewport::TakeTyped()
{
	FString Out;
	Swap(Out, Typed);
	return Out;
}
