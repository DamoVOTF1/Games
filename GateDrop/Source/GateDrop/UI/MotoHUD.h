// Everything drawn on the screen: menus, place, laps, standings, map, speed and what just happened.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Race/Race.h"
#include "MotoHUD.generated.h"

class AMotoGameMode;
class UFont;

UCLASS()
class AMotoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	void AddEvents(const std::vector<moto::Event>& Events);
	/** Which line of a menu is there, or -1. */
	int32 RowAt(const FVector2D& Cursor) const;

private:
	enum class EAlign { Left, Centre, Right };

	void DrawTitle(const AMotoGameMode& Game);
	void DrawRace(const AMotoGameMode& Game);
	void DrawStart(const moto::Race& Race);
	void DrawStandings(const AMotoGameMode& Game, float X, float Y);
	void DrawMap(const AMotoGameMode& Game, float X, float Y, float Size);
	void DrawSpeed(const moto::Rider& Me);
	void DrawNews();
	void DrawResults(const AMotoGameMode& Game);
	void DrawRows(const AMotoGameMode& Game, float X, float Y, float W);

	/** Positions and sizes are for a screen 1080 high; U turns them into pixels. */
	void Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align = EAlign::Left, bool bBig = true, bool bShadow = true);
	float WidthOf(const FString& Text, float Tall, bool bBig = true) const;
	void Box(float X, float Y, float W, float H, const FLinearColor& Tint);
	/** A box that leans the way the letters do. */
	void Slant(float X, float Y, float W, float H, const FLinearColor& Tint);
	void Dot(float X, float Y, float Size, const FLinearColor& Tint);
	UFont* LoadFont(const TCHAR* File);
	static FString Clock(float Seconds, bool bHundredths = true);

	UPROPERTY()
	TObjectPtr<UFont> Big;
	UPROPERTY()
	TObjectPtr<UFont> Small;

	struct FNews
	{
		FString Text;
		FString More;
		FLinearColor Tint;
		float Age = 0.f;
	};
	TArray<FNews> News;
	TArray<FBox2D> Rows;
	TArray<FVector2D> Outline; // the track, from 0 to 1
	float U = 1.f;
	float Wide = 1920.f;
	float ShownBoost = 0.f;
	float PlaceFlash = 0.f;
	int32 PlaceWas = 0;
};
