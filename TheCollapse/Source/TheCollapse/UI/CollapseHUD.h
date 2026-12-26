// Everything drawn on the screen: clock, bars, spells, minimap, compass, numbers and menus.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Gameplay/Simulation.h"
#include "CollapseHUD.generated.h"

class UFont;

UCLASS()
class ACollapseHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Turns damage, healing and loot into floating numbers. */
	void AddEvents(const std::vector<collapse::Event>& Events);

private:
	struct FNumber
	{
		FVector At;
		FString Text;
		FLinearColor Colour;
		float Age = 0.f;
	};

	enum class EAlign { Left, Centre, Right };

	void DrawPlaying(const collapse::Simulation& Sim);
	void DrawHero(const collapse::Simulation& Sim);
	void DrawSlots(const collapse::Simulation& Sim);
	void DrawFind(const collapse::Simulation& Sim);
	/** The floor as far as the player knows it, in a square Size across. */
	void DrawMap(const collapse::Simulation& Sim, float Left, float Top, float Size);
	void DrawCompass(const collapse::Simulation& Sim);
	void DrawBoss(const collapse::Simulation& Sim);
	void DrawNumbers();
	void DrawTitle(const collapse::Simulation& Sim);
	void DrawCharacter(const collapse::Simulation& Sim);
	void DrawShop(const collapse::Simulation& Sim);
	void DrawEnd(const collapse::Simulation& Sim);

	// Positions and sizes below are for a 1080-high screen; U scales them to the real one.
	void Write(const FString& Text, float X, float Y, const char* Size, const FLinearColor& Tint, EAlign Align = EAlign::Left);
	void Box(float X, float Y, float W, float H, const FLinearColor& Tint);
	void Bar(float X, float Y, float W, float H, float Share, const FLinearColor& Tint);
	void Backdrop();
	/** A dark panel with a thin edge. */
	void Panel(float X, float Y, float W, float H, const FLinearColor& Edge);
	/** One of the Icon_ pictures in Content/Textures. */
	void Icon(const FString& Name, float X, float Y, float Size, const FLinearColor& Tint = FLinearColor::White);
	/** The colour of a weapon's tier. */
	FLinearColor TierColour(const collapse::Simulation& Sim, int32 Weapon) const;
	FLinearColor Colour(const char* Name) const;
	float Layout(const char* Name) const;
	/** What a control's key is called, for example "Left Mouse Button". */
	FString KeyName(const char* Action) const;

	UPROPERTY()
	TObjectPtr<UFont> Typeface;

	const collapse::Tuning* Tune = nullptr; // set at the start of each DrawHUD
	TArray<FNumber> Numbers;
	float U = 1.f;
	float Wide = 1920.f; // screen width in 1080p units
	static constexpr float High = 1080.f;
};
