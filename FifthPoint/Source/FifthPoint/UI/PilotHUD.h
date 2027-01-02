// Everything drawn on the screen: menus, the briefing, the pilot's display, the radio, and what you did.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Mission/Mission.h"
#include "PilotHUD.generated.h"

class APointGameMode;
class UFont;

UCLASS()
class APilotHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	void AddEvents(const fp::Mission& M);
	/** Which line of a menu is there, or -1. */
	int32 RowAt(const FVector2D& Cursor) const;
	/** Which system on the star map the pointer is on, or -1. */
	int32 StarUnder() const { return Star; }
	/** Which line of what the search has found, or -1. */
	int32 MatchAt(const FVector2D& Cursor) const;

private:
	enum class EAlign { Left, Centre, Right };

	void DrawTitle(const APointGameMode& Game);
	void DrawShips(const APointGameMode& Game);
	void DrawMap(const APointGameMode& Game);
	/** The mission board: who is talking and what they say on the left, and what they are pointing at on the right. */
	void DrawBriefing(const APointGameMode& Game);
	void DrawBoardWing(const fp::Mission& M, float X, float Y, float W, float H, float Age);
	void DrawBoardPath(const fp::Mission& M, bool bFight, float X, float Y, float W, float H, float Age);
	void DrawBoardStars(const APointGameMode& Game, float X, float Y, float W, float H, float Age);
	void DrawTalking(float X, float Y, float Light);
	/** Somebody's face, as it arrives over the radio. Said is what they are saying, and For how long they have been at it. */
	void DrawFace(const FString& Who, const FString& Said, float For, float X, float Y, float Size, float Light);
	/** Who is on the radio: their name and face, at the top right. */
	void DrawSpeaker(const fp::Mission& M);
	/** The player's own ship, in light. */
	void DrawOwn(const APointGameMode& Game, const fp::Mission& M);
	/** Torpedoes: how many there have been, and what became of them. */
	void DrawStrike(const fp::Mission& M);
	void DrawSearch(const APointGameMode& Game);
	void DrawFlying(const APointGameMode& Game);
	void DrawAim(const APointGameMode& Game, const fp::Mission& M);
	void DrawGauges(const fp::Mission& M);
	void DrawThings(const fp::Mission& M);
	void DrawTarget(const fp::Mission& M);
	/** Where to go next, and after that. */
	void DrawWaypoints(const fp::Mission& M);
	/** Who is winning, how much more anybody can take, and how much the player can. */
	void DrawScore(const fp::Mission& M);
	/** Something the player has to be told now, in the middle and large, for a few seconds. */
	void DrawNotice(const fp::Mission& M);
	/** What is broken, in the order in which it is repaired, and what is left of the armour. */
	void DrawDamage(const fp::Mission& M);
	/** What has become of the player, once there is no ship. */
	void DrawLost(const fp::Mission& M);
	static const TCHAR* NameOf(int32 Which);
	/** Where the player belongs in the formation. */
	void DrawSlot(const fp::Mission& M);
	/** Who is in the wing, and where everybody is, from above. */
	void DrawWing(const fp::Mission& M);
	void DrawWarning(const fp::Mission& M);
	void DrawArrow(const fp::Mission& M, const fp::V3& To, const FLinearColor& Tint);
	void DrawRadio(const fp::Mission& M);
	/** The guns, the missiles, and what they are pointed at. */
	void DrawArms(const fp::Mission& M);
	/** Who is being aimed at, and the keys that change it. */
	void DrawTargeting(const APointGameMode& Game, const fp::Mission& M);
	/** A fighter from above, with the parts of it that have been hit. Flash is how long since the last one. */
	void DrawPlan(float X, float Y, float Size, const int (&Parts)[static_cast<int>(fp::Part::Count)], int32 Last, float Flash, int32 Need);
	void DrawRing(float X, float Y, float R, const FLinearColor& Tint, float Thick = 2.f, float Share = 1.f, int32 Bits = 48);
	void DrawGoal(const fp::Mission& M);
	void DrawDebrief(const APointGameMode& Game);
	void DrawRows(const APointGameMode& Game, float X, float Y, float W);
	void DrawShade(float From, float To, float Dark);

	/** Positions and sizes are for a screen 1080 high; U turns them into pixels. */
	void Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align = EAlign::Left, bool bBig = false);
	/** The same, on as many lines as it takes. Gives back where the next line would go. */
	float WriteLong(const FString& Text, float X, float Y, float W, float Tall, const FLinearColor& Tint);
	float WidthOf(const FString& Text, float Tall, bool bBig = false) const;
	void Box(float X, float Y, float W, float H, const FLinearColor& Tint);
	void Stroke(float X0, float Y0, float X1, float Y1, const FLinearColor& Tint, float Thick = 2.f);
	/** Where something in the world is on the screen. False if it is behind. */
	bool Spot(const FVector& World, FVector2D& Out) const;
	static FString Metres(float Far);
	UFont* LoadFont(const TCHAR* File);

	UPROPERTY()
	TObjectPtr<UFont> Big;
	UPROPERTY()
	TObjectPtr<UFont> Small;

	TArray<FBox2D> Rows;
	TArray<FBox2D> Found;
	float U = 1.f;
	float Wide = 1920.f;
	float GoalAge = 0.f;
	float ScrapeAge = 9.f;
	float HitAge = 9.f;
	float TagAge = 9.f;
	float HurtAge = 9.f;
	float WayAge = 9.f;
	FString Notice;
	FString NoticeUnder;
	float NoticeAge = 99.f;
	bool bNoticeBad = false;
	float CrashAge = 9.f;
	float CrashHard = 0.f;
	float Lagging = 0.f;
	FString Tag;
	int32 GoalWas = -1;
	FString Done;
	float DoneAge = 9.f;
	/** What is being looked at, and for how long. */
	int32 Seen = -1;
	int32 Star = -1;
};
