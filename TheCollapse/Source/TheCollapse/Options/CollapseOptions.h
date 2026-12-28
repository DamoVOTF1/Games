// The player's own settings: screen, graphics, comfort and keys. Kept in the game's settings file on their PC.
// Most of them work by overriding numbers from the tuning files, so everything else just reads the tuning.
#pragma once

#include "Gameplay/Scores.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Rules/Tuning.h"

enum class EOption : uint8 { Quality, Window, Resolution, VSync, FrameLimit, Brightness, Sounds, Music, TextSize, Shake, Mist, Lights, Share, Count };

/** Something a key can do: its name in Controls.ini and what to call it. */
struct FCollapseAction
{
	const char* Name;
	const TCHAR* Label;
};

class FCollapseOptions
{
public:
	static const TArray<FCollapseAction>& Actions();
	/** Every key for an action, in words. */
	static FString KeyNames(const collapse::Tuning& Tune, const char* Action);
	static const TCHAR* Label(EOption Which);

	void Load();
	void Save() const;
	/** The bosses this player has met, by Id, on every run so far. */
	static std::vector<std::string> BossesMet();
	/** Adds one, and starts again once there are HowMany. */
	static void MeetBoss(const std::string& Id, int32 HowMany);
	/** The best runs on this PC, best first, and how many of them are kept. */
	static constexpr int32 MostScores = 10;
	static std::vector<collapse::RunScore> BestRuns();
	/** Puts a run among them. Returns its place, from 0, or -1 if it is not one of the best. */
	static int32 KeepRun(const collapse::RunScore& Run);
	/** Lays the settings over the tuning files. */
	void ApplyTo(collapse::Tuning& Tune) const;

	/** What it is set to, in words. */
	FString Value(EOption Which) const;
	/** 0 to 1 for something set with a slider, -1 for the rest. */
	float Share(EOption Which) const;
	/** One step up or down, going round at the ends unless it is a slider. */
	void Change(EOption Which, int32 Step);
	void SetShare(EOption Which, float Share);

	/** Gives an action a new key. Whatever had that key before gets this action's old one. False if the key cannot be used. */
	bool SetKey(const collapse::Tuning& Tune, int32 Action, const FKey& Key);
	void ResetKeys() { Keys.Empty(); }
	/** Whether their runs go on the leaderboard that everybody sees, with their name. */
	bool SharesRuns() const { return bShares; }
	/** What to be called when playing with others, if Steam does not say, and where they were last time. */
	FString CalledName;
	FString Address;

private:
	void ApplyScreen() const;
	float* Slider(EOption Which, float& Low, float& High);

	int32 Quality = 3;
	int32 Window = 1; // full screen, borderless, window
	FIntPoint Resolution = FIntPoint(1920, 1080);
	bool bVSync = true;
	int32 FrameLimit = 0; // 0 = none
	float Brightness = 1.f;
	float Sounds = 1.f;
	float Music = 1.f;
	float TextSize = 1.f;
	float Shake = 1.f;
	bool bMist = true;
	int32 Lights = 1;
	bool bShares = true;
	TMap<FString, FString> Keys; // only the ones that were changed
};
