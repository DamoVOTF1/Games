#include "Game/CollapsePlayerName.h"

#include "Characters/SteamName.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

FString CollapsePlayerName::OnSteam()
{
	FString Name;
#if PLATFORM_WINDOWS
	// A game added to Steam by hand cannot ask Steam itself, so this reads what Steam writes down on the computer.
	// The number is HKEY_CURRENT_USER, spelt out so that none of Windows' own headers are needed.
	const Windows::HKEY User = reinterpret_cast<Windows::HKEY>(static_cast<PTRINT>(static_cast<int32>(0x80000001)));
	FString Folder;
	if (!FWindowsPlatformMisc::QueryRegKey(User, TEXT("Software\\Valve\\Steam"), TEXT("SteamPath"), Folder))
	{
		return Name;
	}
	FString Account;
	std::string Id;
	if (FWindowsPlatformMisc::QueryRegKey(User, TEXT("Software\\Valve\\Steam\\ActiveProcess"), TEXT("ActiveUser"), Account) && FCString::Atoi64(*Account) > 0)
	{
		// Steam numbers its players from here.
		Id = std::to_string(76561197960265728ull + static_cast<uint64>(FCString::Atoi64(*Account)));
	}
	TArray<uint8> Bytes;
	const FString Path = Folder / TEXT("config") / TEXT("loginusers.vdf");
	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path))
	{
		return Name;
	}
	const std::string Text(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
	for (const TCHAR Letter : FString(UTF8_TO_TCHAR(collapse::SteamNameIn(Text, Id).c_str())))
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
