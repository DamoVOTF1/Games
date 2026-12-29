// Everything drawn on the screen: menus, lap times, gaps, places, the state of your kart, the start lights and what just happened.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Race/Race.h"
#include "CircuitHUD.generated.h"

class ACircuitGameMode;
class UFont;

UCLASS()
class ACircuitHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	void AddEvents(const std::vector<circuit::Event>& Events);
	/** Which line of a menu is there, or -1. */
	int32 RowAt(const FVector2D& Cursor) const;

private:
	enum class EAlign { Left, Centre, Right };

	void DrawPlaces(const ACircuitGameMode& Game);
	void DrawClock(const ACircuitGameMode& Game);
	void DrawKart(const ACircuitGameMode& Game);
	/** What the marshals are telling you, if anything. */
	void DrawFlag(const circuit::Race& Race, float X, float Y, float W);
	void DrawMap(const ACircuitGameMode& Game);
	void DrawBox(const ACircuitGameMode& Game);
	void DrawArrival(const ACircuitGameMode& Game);
	void DrawLights(const circuit::Race& Race);
	void DrawLabel(const ACircuitGameMode& Game);
	/** Whose kart it is, over it. */
	void DrawTag(const circuit::Car& Whose, const FString& Name, const FLinearColor& Tint, float A, float Bob);
	void DrawNews();
	void DrawTitle(const ACircuitGameMode& Game);
	/** The menus with nothing beside them. */
	void DrawPlain(const ACircuitGameMode& Game);
	void DrawResults(const ACircuitGameMode& Game);
	void DrawStory(const ACircuitGameMode& Game);
	void DrawPaddock(const ACircuitGameMode& Game);
	void DrawWorkshop(const ACircuitGameMode& Game);
	void DrawDrivers(const ACircuitGameMode& Game);
	void DrawStandings(const ACircuitGameMode& Game);
	void DrawPrizes(const ACircuitGameMode& Game);
	void DrawFriends(const ACircuitGameMode& Game);
	void DrawGarage(const ACircuitGameMode& Game);
	/** A line across the bottom that says something for a few seconds. */
	void DrawNotice(const ACircuitGameMode& Game);
	/** The band at the left with a heading and the list. */
	void DrawBand(const ACircuitGameMode& Game, const FString& Title, const FString& Under);
	void DrawRows(const ACircuitGameMode& Game, float X, float Y, float W);
	/** The panel at the right. Says where what is in it starts. */
	float DrawSide(const FString& Title, float H);
	/** Your kart in the career: how good and how healthy it is, with what the next step of one part would do. */
	void DrawKartPanel(const ACircuitGameMode& Game, int32 Picked, const FString& Told, const FString& More);
	void DrawRatings(const circuit::Parts& Has, const circuit::League& In, int32 Picked, float X, float Y, float W);
	/** From -100 to 100, with the middle marked. */
	void DrawOpinion(float Opinion, float X, float Y, float W, float H);
	/** A kart from above, coloured by the state it is in. */
	void DrawCondition(const circuit::Entrant& Me, float X, float Y, float Tall, float Beat);

	/** Positions and sizes are for a screen 1080 high; U turns them into pixels. */
	void Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align = EAlign::Left, bool bBig = true, bool bShadow = false);
	/** As many lines as it takes. Says how far down it got. */
	float Paragraph(const std::string& Text, float X, float Y, float W, float Tall, const FLinearColor& Tint, bool bBig = false);
	float WidthOf(const FString& Text, float Tall, bool bBig) const;
	void Box(float X, float Y, float W, float H, const FLinearColor& Tint);
	void Sheet(float X, float Y, float W, float H, const FLinearColor& Tint);
	/** Turned clockwise by so many degrees about a place in the picture, from 0 to 1 each way. */
	void Show(const FString& Picture, float X, float Y, float W, float H, const FLinearColor& Tint, float Turn = 0.f, const FVector2D& About = FVector2D(0.5, 0.5));
	void Round(const TCHAR* Picture, float X, float Y, float Size, const FLinearColor& Tint);
	UFont* LoadFont(const TCHAR* File);
	static FString Clock(float Seconds);
	/** Seconds quicker or slower, with a sign. */
	static FString Than(float Seconds);

	UPROPERTY()
	TObjectPtr<UFont> Big;
	UPROPERTY()
	TObjectPtr<UFont> Small;

	struct FNews
	{
		FString Text;
		FString More;
		FLinearColor Tint;
		float Tall = 84.f;
		float Age = 0.f;
	};
	TArray<FNews> News;
	TArray<FBox2D> Rows;
	float U = 1.f;
	float Wide = 1920.f;
	float High = 1080.f;
	float HurtWas[4] = {0.f, 0.f, 0.f, 0.f};
	float HurtFlash[4] = {0.f, 0.f, 0.f, 0.f}; // 1 when something has just been broken, and then fades
	float GoneOut = 100.f; // seconds since the lights went out
};
