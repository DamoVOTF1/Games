#include "Options/CollapseOptions.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Models/CollapseStyle.h"

namespace
{
	const TCHAR* const Section = TEXT("TheCollapse");
	const TCHAR* const KeySection = TEXT("TheCollapse.Keys");
	const int32 FrameLimits[] = {0, 30, 60, 90, 120, 144, 165, 240};

	EWindowMode::Type WindowMode(int32 Window)
	{
		return Window == 0 ? EWindowMode::Fullscreen : Window == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
	}

	TArray<FIntPoint> Resolutions()
	{
		TArray<FIntPoint> All;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(All);
		All.RemoveAll([](const FIntPoint& Size) { return Size.X < 1024 || Size.Y < 720; });
		if (All.IsEmpty())
		{
			All = {FIntPoint(1280, 720), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160)};
		}
		return All;
	}

	int32 Round(int32 Value, int32 Count)
	{
		return ((Value % Count) + Count) % Count;
	}
}

const TArray<FCollapseAction>& FCollapseOptions::Actions()
{
	static const TArray<FCollapseAction> All = {
		{"Up", TEXT("Move up")}, {"Down", TEXT("Move down")}, {"Left", TEXT("Move left")}, {"Right", TEXT("Move right")},
		{"Dig", TEXT("Pickaxe: dig and hit")}, {"Weapon", TEXT("Use weapon")},
		{"SlotFive", TEXT("Fifth slot")}, {"SlotSix", TEXT("Sixth slot")}, {"Use", TEXT("Buy and talk")}, {"Stand", TEXT("Stand still")},
		{"Sprint", TEXT("Sprint")}, {"Jump", TEXT("Jump")},
		{"Potion", TEXT("Drink health potion")}, {"ManaPotion", TEXT("Drink mana potion")},
		{"Character", TEXT("Character and bag")}, {"Map", TEXT("Map")}, {"Team", TEXT("Join up with somebody")}, {"Chat", TEXT("Say something")}, {"Pause", TEXT("Pause")}};
	return All;
}

FString FCollapseOptions::KeyNames(const collapse::Tuning& Tune, const char* Action)
{
	TArray<FString> Names;
	CollapseStyle::Text(Tune, "Controls", "Keys", Action).ParseIntoArray(Names, TEXT(","));
	for (FString& Name : Names)
	{
		Name = FKey(FName(*Name)).GetDisplayName().ToString();
	}
	return FString::Join(Names, TEXT(" or "));
}

const TCHAR* FCollapseOptions::Label(EOption Which)
{
	switch (Which)
	{
	case EOption::Quality: return TEXT("Graphics quality");
	case EOption::Window: return TEXT("Display");
	case EOption::Resolution: return TEXT("Resolution");
	case EOption::VSync: return TEXT("Vertical sync");
	case EOption::FrameLimit: return TEXT("Frame limit");
	case EOption::Brightness: return TEXT("Brightness");
	case EOption::Sounds: return TEXT("Sound volume");
	case EOption::Music: return TEXT("Music volume");
	case EOption::TextSize: return TEXT("Size of text and icons");
	case EOption::Shake: return TEXT("Screen shake");
	case EOption::Mist: return TEXT("Mist in the torchlight");
	case EOption::Lights: return TEXT("Small lights");
	case EOption::Share: return TEXT("Put my runs on the shared leaderboard");
	default: return TEXT("");
	}
}

void FCollapseOptions::Load()
{
	if (const UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const EWindowMode::Type Mode = Screen->GetFullscreenMode();
		Window = Mode == EWindowMode::Fullscreen ? 0 : Mode == EWindowMode::WindowedFullscreen ? 1 : 2;
		Resolution = Screen->GetScreenResolution();
		bVSync = Screen->IsVSyncEnabled();
		FrameLimit = FMath::RoundToInt32(Screen->GetFrameRateLimit());
		const int32 Level = Screen->GetOverallScalabilityLevel();
		Quality = Level < 0 ? 3 : FMath::Clamp(Level, 0, 3);
	}
	GConfig->GetFloat(Section, TEXT("Brightness"), Brightness, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Sounds"), Sounds, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Music"), Music, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("TextSize"), TextSize, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Shake"), Shake, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Mist"), bMist, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Lights"), Lights, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Shares"), bShares, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("Name"), CalledName, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("Address"), Address, GGameUserSettingsIni);
	Brightness = FMath::Clamp(Brightness, 0.5f, 2.5f);
	Sounds = FMath::Clamp(Sounds, 0.f, 1.f);
	Music = FMath::Clamp(Music, 0.f, 1.f);
	TextSize = FMath::Clamp(TextSize, 0.7f, 1.3f);
	Shake = FMath::Clamp(Shake, 0.f, 1.f);
	Lights = FMath::Clamp(Lights, 0, 2);
	Keys.Empty();
	for (const FCollapseAction& Action : Actions())
	{
		const FString Name(UTF8_TO_TCHAR(Action.Name));
		FString Key;
		if (GConfig->GetString(KeySection, *Name, Key, GGameUserSettingsIni) && !Key.IsEmpty())
		{
			Keys.Add(Name, Key);
		}
	}
}

std::vector<std::string> FCollapseOptions::BossesMet()
{
	TArray<FString> Names;
	GConfig->GetArray(TEXT("TheCollapse.Met"), TEXT("Boss"), Names, GGameUserSettingsIni);
	std::vector<std::string> Met;
	for (const FString& Name : Names)
	{
		Met.push_back(TCHAR_TO_UTF8(*Name));
	}
	return Met;
}

std::vector<collapse::RunScore> FCollapseOptions::BestRuns()
{
	TArray<FString> Lines;
	GConfig->GetArray(TEXT("TheCollapse.Best"), TEXT("Run"), Lines, GGameUserSettingsIni);
	std::vector<collapse::RunScore> Best;
	for (const FString& Line : Lines)
	{
		collapse::RunScore Run;
		if (collapse::RunScore::FromLine(TCHAR_TO_UTF8(*Line), Run))
		{
			collapse::AddScore(Best, Run, MostScores);
		}
	}
	return Best;
}

int32 FCollapseOptions::KeepRun(const collapse::RunScore& Run)
{
	std::vector<collapse::RunScore> Best = BestRuns();
	const int32 Place = collapse::AddScore(Best, Run, MostScores);
	TArray<FString> Lines;
	for (const collapse::RunScore& Kept : Best)
	{
		Lines.Add(CollapseStyle::ToFString(Kept.ToLine()));
	}
	GConfig->SetArray(TEXT("TheCollapse.Best"), TEXT("Run"), Lines, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return Place;
}

void FCollapseOptions::MeetBoss(const std::string& Id, int32 HowMany)
{
	TArray<FString> Names;
	GConfig->GetArray(TEXT("TheCollapse.Met"), TEXT("Boss"), Names, GGameUserSettingsIni);
	Names.AddUnique(CollapseStyle::ToFString(Id));
	if (Names.Num() >= HowMany)
	{
		// That is all of them, so it starts again.
		Names.Reset();
	}
	GConfig->SetArray(TEXT("TheCollapse.Met"), TEXT("Boss"), Names, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FCollapseOptions::Save() const
{
	GConfig->SetFloat(Section, TEXT("Brightness"), Brightness, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Sounds"), Sounds, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Music"), Music, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("TextSize"), TextSize, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Shake"), Shake, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Mist"), bMist, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Lights"), Lights, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Shares"), bShares, GGameUserSettingsIni);
	GConfig->SetString(Section, TEXT("Name"), *CalledName, GGameUserSettingsIni);
	GConfig->SetString(Section, TEXT("Address"), *Address, GGameUserSettingsIni);
	GConfig->EmptySection(KeySection, GGameUserSettingsIni);
	for (const TPair<FString, FString>& Entry : Keys)
	{
		GConfig->SetString(KeySection, *Entry.Key, *Entry.Value, GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
	if (UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Screen->SaveSettings();
	}
}

void FCollapseOptions::ApplyScreen() const
{
	UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Screen)
	{
		return;
	}
	Screen->SetFullscreenMode(WindowMode(Window));
	Screen->SetScreenResolution(Resolution);
	Screen->SetVSyncEnabled(bVSync);
	Screen->SetFrameRateLimit(static_cast<float>(FrameLimit));
	Screen->SetOverallScalabilityLevel(Quality);
	Screen->ApplySettings(false);
}

void FCollapseOptions::ApplyTo(collapse::Tuning& Tune) const
{
	const auto Scale = [&Tune](const char* Area, const char* Where, const char* Key, float Times)
	{
		const float Plain = Tune.Number(Area, Where, Key);
		Tune.Load(Area, std::string("[") + Where + "]\n" + Key + "=" + std::to_string(Plain * Times) + "\n");
	};
	Scale("Camera", "Lens", "Brightness", Brightness);
	Scale("Sounds", "Mix", "Sounds", Sounds);
	Scale("Sounds", "Mix", "Music", Music);
	Scale("Camera", "Shake", "Strength", Shake);
	Scale("UI", "Layout", "Scale", TextSize);
	Scale("Models", "World.Shared", "Mist", bMist ? 1.f : 0.f);
	Scale("Models", "World.Shared", "Lamps", Lights == 0 ? 0.35f : Lights == 1 ? 1.f : 2.f);
	for (const TPair<FString, FString>& Entry : Keys)
	{
		Tune.Load("Controls", std::string("[Keys]\n") + TCHAR_TO_UTF8(*Entry.Key) + "=" + TCHAR_TO_UTF8(*Entry.Value) + "\n");
	}
}

float* FCollapseOptions::Slider(EOption Which, float& Low, float& High)
{
	switch (Which)
	{
	case EOption::Brightness: Low = 0.5f; High = 2.5f; return &Brightness;
	case EOption::Sounds: Low = 0.f; High = 1.f; return &Sounds;
	case EOption::Music: Low = 0.f; High = 1.f; return &Music;
	case EOption::TextSize: Low = 0.7f; High = 1.3f; return &TextSize;
	case EOption::Shake: Low = 0.f; High = 1.f; return &Shake;
	default: return nullptr;
	}
}

float FCollapseOptions::Share(EOption Which) const
{
	float Low = 0.f;
	float High = 1.f;
	const float* Value = const_cast<FCollapseOptions*>(this)->Slider(Which, Low, High);
	return Value ? (*Value - Low) / (High - Low) : -1.f;
}

void FCollapseOptions::SetShare(EOption Which, float NewShare)
{
	float Low = 0.f;
	float High = 1.f;
	if (float* Value = Slider(Which, Low, High))
	{
		// In steps of 5%.
		*Value = FMath::Clamp(FMath::RoundToFloat((Low + (High - Low) * NewShare) * 20.f) / 20.f, Low, High);
	}
}

FString FCollapseOptions::Value(EOption Which) const
{
	static const TCHAR* const Qualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Very high")};
	static const TCHAR* const Windows[] = {TEXT("Full screen"), TEXT("Borderless"), TEXT("Window")};
	static const TCHAR* const Amounts[] = {TEXT("Few"), TEXT("Normal"), TEXT("Many")};
	const auto OnOff = [](bool bOn) { return FString(bOn ? TEXT("On") : TEXT("Off")); };
	const auto Percent = [](float Of) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Of * 100.f)); };
	switch (Which)
	{
	case EOption::Quality: return Qualities[Quality];
	case EOption::Window: return Windows[Window];
	case EOption::Resolution: return Window == 1 ? FString(TEXT("Same as the desktop")) : FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y);
	case EOption::VSync: return OnOff(bVSync);
	case EOption::FrameLimit: return FrameLimit <= 0 ? FString(TEXT("None")) : FString::FromInt(FrameLimit);
	case EOption::Brightness: return Percent(Brightness);
	case EOption::Sounds: return Percent(Sounds);
	case EOption::Music: return Percent(Music);
	case EOption::TextSize: return Percent(TextSize);
	case EOption::Shake: return Percent(Shake);
	case EOption::Mist: return OnOff(bMist);
	case EOption::Lights: return Amounts[Lights];
	case EOption::Share: return OnOff(bShares);
	default: return FString();
	}
}

void FCollapseOptions::Change(EOption Which, int32 Step)
{
	switch (Which)
	{
	case EOption::Quality: Quality = Round(Quality + Step, 4); break;
	case EOption::Window: Window = Round(Window + Step, 3); break;
	case EOption::Resolution:
	{
		if (Window == 1)
		{
			return; // borderless always fills the desktop
		}
		const TArray<FIntPoint> All = Resolutions();
		const int32 Now = All.IndexOfByKey(Resolution);
		Resolution = All[Now == INDEX_NONE ? All.Num() - 1 : Round(Now + Step, All.Num())];
		break;
	}
	case EOption::VSync: bVSync = !bVSync; break;
	case EOption::FrameLimit:
	{
		const int32 Count = static_cast<int32>(UE_ARRAY_COUNT(FrameLimits));
		int32 Now = 0;
		for (int32 I = 0; I < Count; ++I)
		{
			Now = FrameLimits[I] == FrameLimit ? I : Now;
		}
		FrameLimit = FrameLimits[Round(Now + Step, Count)];
		break;
	}
	case EOption::Mist: bMist = !bMist; return;
	case EOption::Lights: Lights = Round(Lights + Step, 3); return;
	case EOption::Share: bShares = !bShares; return;
	default: SetShare(Which, Share(Which) + 0.05f * static_cast<float>(Step)); return;
	}
	ApplyScreen();
}

bool FCollapseOptions::SetKey(const collapse::Tuning& Tune, int32 Action, const FKey& Key)
{
	// The number keys belong to weapons and spells, and Escape has to keep working.
	static const FKey Taken[] = {EKeys::Escape, EKeys::Enter, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six,
		EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::MouseScrollUp, EKeys::MouseScrollDown};
	for (const FKey& Used : Taken)
	{
		if (Key == Used)
		{
			return false;
		}
	}
	// Each action can have a key and a mouse button. The new one takes the place of the one of its own sort, and whatever
	// had it before gets the old one in exchange.
	const bool bMouse = Key.IsMouseButton();
	const auto Swap = [&](const char* Name, const FString& New)
	{
		TArray<FString> Both;
		CollapseStyle::Text(Tune, "Controls", "Keys", Name).ParseIntoArray(Both, TEXT(","));
		Both.RemoveAll([bMouse](const FString& Old) { return FKey(FName(*Old)).IsMouseButton() == bMouse; });
		if (!New.IsEmpty())
		{
			Both.Insert(New, bMouse ? Both.Num() : 0);
		}
		Keys.Add(FString(UTF8_TO_TCHAR(Name)), FString::Join(Both, TEXT(",")));
	};
	const FString Wanted = Key.GetFName().ToString();
	const char* Mine = Actions()[Action].Name;
	FString Before;
	TArray<FString> Had;
	CollapseStyle::Text(Tune, "Controls", "Keys", Mine).ParseIntoArray(Had, TEXT(","));
	for (const FString& Old : Had)
	{
		Before = FKey(FName(*Old)).IsMouseButton() == bMouse ? Old : Before;
	}
	for (const FCollapseAction& Other : Actions())
	{
		TArray<FString> Theirs;
		CollapseStyle::Text(Tune, "Controls", "Keys", Other.Name).ParseIntoArray(Theirs, TEXT(","));
		// Shopping can share a key with a slot.
		const auto Either = [Mine, &Other](const char* Name) { return FCStringAnsi::Strcmp(Mine, Name) == 0 || FCStringAnsi::Strcmp(Other.Name, Name) == 0; };
		const bool bTogether = Either("Use") && (Either("SlotFive") || Either("SlotSix"));
		if (Other.Name != Mine && !bTogether && Theirs.Contains(Wanted))
		{
			Swap(Other.Name, Before);
		}
	}
	Swap(Mine, Wanted);
	return true;
}
