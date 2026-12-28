#include "Game/CollapsePlayerName.h"

#include "HAL/PlatformMisc.h"
#include "Party/CollapseSteam.h"

FString CollapsePlayerName::OnSteam()
{
	FString Name;
#if PLATFORM_WINDOWS
	FString Shown = FCollapseSteam::Get().Name();
	// A game added to Steam by hand cannot ask Steam itself. Steam writes down the name it last gave to a game, and that is all this
	// looks at when Steam does not answer: nothing about the account behind it.
	// The number is HKEY_CURRENT_USER, spelt out so that none of Windows' own headers are needed.
	const Windows::HKEY User = reinterpret_cast<Windows::HKEY>(static_cast<PTRINT>(static_cast<int32>(0x80000001)));
	if (Shown.IsEmpty() && !FWindowsPlatformMisc::QueryRegKey(User, TEXT("Software\\Valve\\Steam"), TEXT("LastGameNameUsed"), Shown))
	{
		return Name;
	}
	for (const TCHAR Letter : Shown)
	{
		// Leaves out pictures and anything else no lettering here can draw.
		const uint32 Code = static_cast<uint32>(Letter);
		if (Code >= 0x20 && Code != 0x7F && !(Code >= 0x2000 && Code < 0x3000) && !(Code >= 0xD800 && Code < 0xF900) && Code < 0xFE00)
		{
			Name.AppendChar(Letter);
		}
	}
	Name.TrimStartAndEndInline();
	Name = Name.Left(24);
#endif
	return Name;
}
