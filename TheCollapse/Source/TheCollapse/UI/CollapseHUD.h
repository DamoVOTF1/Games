// Everything drawn on the screen: the start screen and menus, clock, bars, slots, map, compass and numbers.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Gameplay/Scores.h"
#include "Gameplay/Simulation.h"
#include "CollapseHUD.generated.h"

class FCollapseMenu;
class FCollapseParty;
class FCollapseOptions;
class UFont;
struct FMenuRow;

UCLASS()
class ACollapseHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Turns damage, healing and loot into floating numbers. */
	void AddEvents(const std::vector<collapse::Event>& Events);

	// What a click can land on, besides the rows of a menu, which count up from 0.
	static constexpr int32 HotShop = 100;
	static constexpr int32 HotWare = 150;
	static constexpr int32 HotSold = 180;
	static constexpr int32 HotNext = 200;
	static constexpr int32 HotPut = 210;
	static constexpr int32 HotMoney = 220;
	/** What the buttons for money put in: three for gold, and three for gems. */
	static constexpr int32 Piles[6] = {-10, 10, 100, -1, 1, 5};
	static constexpr int32 HotAgree = 230;
	static constexpr int32 HotStat = 300;
	static constexpr int32 HotPortrait = 350;
	static constexpr int32 HotBrawl = 360;
	static constexpr int32 HotAnvil = 370;
	static constexpr int32 HotWeld = 380;
	static constexpr int32 HotHone = 381;
	// From here on, things that can be picked up and dropped somewhere else.
	static constexpr int32 HotWeapon = 400;
	static constexpr int32 HotWorn = 500;
	static constexpr int32 HotSpell = 600;
	static constexpr int32 HotDrink = 650;
	static constexpr int32 HotBook = 700;
	static constexpr int32 HotBag = 1000;
	/** What the mouse is over, going by what was last drawn, or -1. Cursor is in pixels. */
	int32 HotAt(const FVector2D& Cursor) const;
	/** How far along a slider the mouse is, from 0 to 1. */
	float ShareAt(int32 Id, const FVector2D& Cursor) const;

private:
	/** Somewhere that can be clicked, in pixels. */
	struct FHot
	{
		int32 Id;
		FBox2D Area;
		FVector2D Slider; // where its slider starts and ends
	};

	struct FNumber
	{
		FVector At;
		FString Text;
		FLinearColor Colour;
		float Age = 0.f;
	};

	enum class EAlign { Left, Centre, Right };

	void DrawPlaying(const collapse::Simulation& Sim);
	FString Rests(const collapse::Simulation& Sim) const;
	void DrawHero(const collapse::Simulation& Sim);
	/** That you have just gone up a level, and then that there is something to spend, until it is spent. */
	void DrawLevel(const collapse::Simulation& Sim);
	/** Shut in with a boss, and how long until it starts. */
	void DrawCountdown(const collapse::Simulation& Sim);
	/** bSheet is for the character screen, where every slot shows and things can be dropped on them. */
	/** What to press for a slot, counted as in Simulation::LastSlot. */
	FString SlotKey(int32 Slot) const;
	void DrawSlots(const collapse::Simulation& Sim, bool bSheet = false);
	/** The pickaxe and whatever the other button does, each with its button. Returns how wide that was. */
	float DrawHands(const collapse::Simulation& Sim, float X, float Top, float Size);
	/** A mouse, with one of its buttons lit. */
	void DrawMouse(float X, float Y, bool bRight);
	/** What is being done to you, for good or ill, and how long it lasts. */
	void DrawEffects(const collapse::Simulation& Sim, float X, float Y);
	void DrawFind(const collapse::Simulation& Sim);
	/** A skill just learnt, or gone up. */
	/** Prices over a shop table, and what you are standing at. */
	void DrawWares(const collapse::Simulation& Sim);
	void DrawLate(const collapse::Simulation& Sim);
	// Playing together.
	/** Whoever you have joined up with, down the left. */
	void DrawTeam(const collapse::Simulation& Sim, const FCollapseParty& Party);
	/** Names over the heads of the others, and asking them along. */
	void DrawOthers(const collapse::Simulation& Sim, const FCollapseParty& Party);
	/** What people have said, and what you are typing. */
	void DrawChat(const FCollapseParty& Party, float X, float Y, float W, int32 Most, bool bAll);
	void DrawLobby(const FCollapseParty& Party, const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	void DrawTogether(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	/** How everybody did. */
	void DrawLast(const FCollapseParty& Party);
	/** A head and shoulders for somebody: what their class carries. */
	void Likeness(const collapse::Simulation& Sim, const collapse::HeroSheet& Sheet, float X, float Y, float Size, bool bDead);
	/** One line that takes something in, with what is in it. */
	void Field(const FMenuRow& Row, float Y, float W, bool bPicked, bool bTyping, int32 Id);
	static FString HonesTo(const collapse::Simulation& Sim, const collapse::ItemDef& Item, int32 Times);
	/** Over a front door that you are standing at: whether it is locked, and what would open it. */
	void DrawDoors(const collapse::Simulation& Sim);
	void DrawSkill(const collapse::Simulation& Sim);
	/** The skills learnt so far, down the side of the character screen. */
	void DrawSkills(const collapse::Simulation& Sim, float X, float Y, float W);
	/** The floor as far as the player knows it, in a square Size across with the player in the middle. It takes in more as
	    more is known, up to Most blocks each way. */
	void DrawMap(const collapse::Simulation& Sim, float Left, float Top, float Size, float Most);
	void DrawCompass(const collapse::Simulation& Sim);
	void DrawBoss(const collapse::Simulation& Sim);
	void DrawRoom(const collapse::Simulation& Sim);
	/** You against whatever you have just been shut in with. */
	void DrawCard(const collapse::Simulation& Sim);
	void DrawNumbers();
	void DrawStartScreen(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	void DrawHeroes(const collapse::Simulation& Stage, const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	void DrawPage(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	void DrawHelp();
	/** The best runs on this PC. Place is the one to pick out, or -1. Returns where it ends. */
	float DrawScores(const std::vector<collapse::RunScore>& Best, int32 Place, float Y, int32 Most);
	/** What to do next in the training room. */
	void DrawLesson(const collapse::Simulation& Sim);
	/** A line of text to click on. Lit up when it is picked out. */
	void Choice(const FString& Text, float X, float Y, float W, const char* Size, bool bPicked, int32 Id);
	void Next(const FString& Text, float Y);
	/** The one screen for everything of yours: stats, what you wear, your bag and your slots. In a shop, what there is to buy
	    takes the place of the stats. Dragging is what the mouse is holding, or -1. */
	void DrawSheet(const collapse::Simulation& Sim, bool bShop, int32 Dragging);
	void DrawAnvil(const collapse::Simulation& Sim, float X, float Y, float W, float Tall, int32& Over, FString& About);
	bool Press(const FString& Text, float X, float Y, float W, bool bCan, const FLinearColor& Tint, int32 Id);
	bool bAnvil = false; // whether that is what is on the screen
	/** What you would give another player, and what they would give you. */
	void DrawSwap(const collapse::Simulation& Sim, float X, float Y, float W, int32& Over, FString& About);
	/** What somebody says over their head, with an arrow down to them. */
	void Beckon(const FString& Text, const FVector& At, const FLinearColor& Tint);
	/** Whoever is lying about waiting for help, and how it is going. */
	void DrawRescues(const collapse::Simulation& Sim, const FCollapseParty& Party);
	/** A friend on Steam who wants you to come along. */
	void DrawInvite();
	void DrawFriends(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows);
	/** The colour of a player, from 0. */
	FLinearColor Player(int32 Which) const;
	/** The four stats to put points into, or the classes to choose from. */
	void DrawPoints(const collapse::Simulation& Sim, float X, float Y, float W);
	/** What something fetches, in the corner of its square. */
	void PriceTag(int32 Gold, float X, float Y, float Size);
	/** What something would take the place of. */
	/** Why you cannot read a book, if you cannot. */
	FString Beyond(const collapse::Simulation& Sim, int32 Item) const;
	void DrawEnd(const collapse::Simulation& Sim, const std::vector<collapse::RunScore>& Best, int32 Place);

	/** Positions and sizes below are for a screen this many units high; U turns them into pixels. */
	void Fit(float Scale);
	void Hot(int32 Id, float X, float Y, float W, float H, float SliderFrom = 0.f, float SliderTo = 0.f);
	bool IsUnderCursor(float X, float Y, float W, float H) const;
	UFont* LoadFont(const char* Key);
	/** Which font a size of text uses. */
	UFont* FontFor(const char* Size) const;
	void Write(const FString& Text, float X, float Y, const char* Size, const FLinearColor& Tint, EAlign Align = EAlign::Left);
	float WidthOf(const FString& Text, const char* Size) const;
	/** Writes a paragraph in centred lines no wider than W. Returns where it ends. */
	float WriteLines(const FString& Text, float X, float Y, float W, const char* Size, const FLinearColor& Tint);
	void Box(float X, float Y, float W, float H, const FLinearColor& Tint);
	void Bar(float X, float Y, float W, float H, float Share, const FLinearColor& Tint);
	void Backdrop();
	/** A dark socket with a rim. */
	void Panel(float X, float Y, float W, float H, const FLinearColor& Edge);
	/** A slab of stone in a bronze frame, for everything else to go on. */
	void Slab(float X, float Y, float W, float H);
	/** One of the UI_ pictures in Content/Textures. */
	void Sign(const char* Name, float X, float Y, float W, float H, const FLinearColor& Tint = FLinearColor::White);
	/** The same, but only what is between its corners grows. CornerPixels is how big they are in the picture. */
	void Stretch(const char* Name, float X, float Y, float W, float H, float Corner, float CornerPixels, const FLinearColor& Tint);
	/** Light, from one of the pictures that are added to what is behind them. X and Y are the middle of it. */
	void Shine(const TCHAR* Name, float X, float Y, float W, float H, const FLinearColor& Tint);
	/** The name of part of a screen, with a line under it. */
	void Section(const FString& Text, float X, float Y, float W);
	/** From 0 to 1 and back, for what wants looking at. */
	float Pulse() const;
	/** One of the Icon_ pictures in Content/Textures. */
	void Icon(const FString& Name, float X, float Y, float Size, const FLinearColor& Tint = FLinearColor::White);
	/** The red circle round whatever is in use. */
	void Circle(float X, float Y, float Size);
	void ItemPicture(const collapse::ItemDef& Item, float X, float Y, float Size);
	struct FItemLine
	{
		FString Text;
		FLinearColor Tint;
	};
	/** Everything there is to say about an item. */
	/** What sort of weapon something is, to go under its name. Nothing if it is not one. */
	static FString WeaponSort(const collapse::Simulation& Sim, const collapse::ItemDef& Item);
	void DrawSkillNote(const std::string& Title, const TArray<FItemLine>& Lines, const FLinearColor& Tint, float Left);
	/** What would change if you had this on in place of what you have now. Nothing for what you cannot wear, or are wearing. */
	TArray<FItemLine> Changes(const collapse::Simulation& Sim, const collapse::ItemDef& Item) const;
	/** What is better and worse about Then than Now. bAll puts in the small things as well. */
	void Differences(const collapse::HeroSheet& Now, const collapse::HeroSheet& Then, bool bAll, TArray<FItemLine>& Lines) const;
	/** What a stat is for and what one more point in it would do, while the mouse is on it. */
	void DrawStatNote(const collapse::Simulation& Sim, float X, float Y, float W);
	TArray<FItemLine> ItemLines(const collapse::Simulation& Sim, const collapse::ItemDef& Item) const;
	/** Its picture, tier, name, everything it does, and one more line. Returns how tall that was. Sells
	    is what it would fetch in a shop, or -1 to leave that out. */
	float ItemCard(const collapse::Simulation& Sim, const collapse::ItemDef& Item, float X, float Y, float W, const FString& More, const FLinearColor& MoreTint, int32 Sells = -1);
	/** A square with an item in it, or an empty one. True if the mouse is over it. */
	bool ItemSquare(const collapse::Simulation& Sim, int32 Item, float X, float Y, float Size, int32 Id);
	/** The bag, in rows that fill W by H. Returns which of it the mouse is over, or -1. */
	int32 DrawBag(const collapse::Simulation& Sim, float X, float Y, float W, float H, bool bSelling);
	/** Cuts a text into lines no wider than W. */
	TArray<FString> Wrap(const FString& Text, float W, const char* Size) const;
	/** The colour of a weapon's tier. */
	FLinearColor TierColour(const collapse::Simulation& Sim, int32 Weapon) const;
	FLinearColor Colour(const char* Name) const;
	float Layout(const char* Name) const;
	/** What a control's key is called, for example "Left Mouse Button". */
	FString KeyName(const char* Action) const;

	/** For titles, for everything else, and for when neither could be read. */
	UPROPERTY()
	TObjectPtr<UFont> Heading;

	UPROPERTY()
	TObjectPtr<UFont> Plain;

	UPROPERTY()
	TObjectPtr<UFont> Typeface;

	const collapse::Tuning* Tune = nullptr; // set at the start of each DrawHUD
	TArray<FNumber> Numbers;
	int32 GoldWas = -1;       // on the screen for buying and selling, and what it last went up or down by
	int32 GoldBy = 0;
	float GoldFor = 0.f;
	float LevelledFor = 0.f; // seconds the news of a new level stays up
	TArray<FHot> Hots;
	FVector2D Mouse = FVector2D::ZeroVector;
	float U = 1.f;
	float Wide = 1920.f;
	float High = 1080.f;
};
