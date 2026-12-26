#include "UI/CollapseHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/CollapseGameMode.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"
#include "Rendering/SlateRenderer.h"
#include "UI/CollapseMenu.h"

namespace
{
	/** 1, 2.4 or 12: no more digits than are worth reading. */
	FString Neat(float Value)
	{
		const bool bWhole = Value >= 10.f || FMath::IsNearlyEqual(Value, FMath::RoundToFloat(Value), 0.05f);
		return bWhole ? FString::FromInt(FMath::RoundToInt32(Value)) : FString::Printf(TEXT("%.1f"), Value);
	}
}

// ---- Drawing helpers --------------------------------------------------------------

FLinearColor ACollapseHUD::Colour(const char* Name) const
{
	return CollapseStyle::Colour(*Tune, "UI", "Colours", Name);
}

FString ACollapseHUD::KeyName(const char* Action) const
{
	// The first one, if there are several.
	FString Name = CollapseStyle::Text(*Tune, "Controls", "Keys", Action);
	FString Others;
	Name.Split(TEXT(","), &Name, &Others);
	return FKey(FName(*Name)).GetDisplayName().ToString();
}

float ACollapseHUD::Layout(const char* Name) const
{
	return Tune->Number("UI", "Layout", Name);
}

UFont* ACollapseHUD::LoadFont(const char* Key)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts") / CollapseStyle::Text(*Tune, "UI", "Text", Key);
	if (!FPaths::FileExists(Path) || !FSlateApplication::IsInitialized())
	{
		UE_LOG(LogCollapse, Error, TEXT("Could not read font %s"), *Path);
		return nullptr;
	}
	UFont* Font = NewObject<UFont>(this);
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->LegacyFontSize = 24;
	Font->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Default"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	// Names can have letters these fonts lack, so those come from the ones that ship with Unreal.
	const FString Spare = FPaths::EngineContentDir() / TEXT("Slate") / TEXT("Fonts");
	FCompositeFont& All = Font->GetMutableInternalCompositeFont();
	if (FPaths::FileExists(Spare / TEXT("Roboto-Bold.ttf")))
	{
		FCompositeSubFont& More = All.SubTypefaces.AddDefaulted_GetRef();
		More.CharacterRanges.Add(FInt32Range(0x100, 0x530)); // the rest of the Latin letters, Greek and Cyrillic
		More.Typeface.AppendFont(TEXT("Default"), Spare / TEXT("Roboto-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	if (FPaths::FileExists(Spare / TEXT("DroidSansFallback.ttf")))
	{
		All.FallbackTypeface.Typeface.AppendFont(TEXT("Default"), Spare / TEXT("DroidSansFallback.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	return Font;
}

UFont* ACollapseHUD::FontFor(const char* Size) const
{
	const bool bBig = FCStringAnsi::Strcmp(Size, "Large") == 0 || FCStringAnsi::Strcmp(Size, "Title") == 0 || FCStringAnsi::Strcmp(Size, "Menu") == 0;
	return bBig ? Heading.Get() : Plain.Get();
}

void ACollapseHUD::Write(const FString& Text, float X, float Y, const char* Size, const FLinearColor& Tint, EAlign Align)
{
	const float Tall = Tune->Number("UI", "Text", Size) * U;
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.8f * Tint.A);
	const auto LeftOf = [X, this, Align](float W) { return X * U - (Align == EAlign::Centre ? W * 0.5f : Align == EAlign::Right ? W : 0.f); };
	if (UFont* Font = FontFor(Size))
	{
		// Drawn at its real size, so it stays sharp. Letters are as tall as UI.ini says, whatever the font.
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const float Per100 = static_cast<float>(Measure->GetMaxCharacterHeight(FSlateFontInfo(Font, 100.f)));
		const FSlateFontInfo Info(Font, FMath::Max(1.f, FMath::RoundToFloat(Tall * 100.f / FMath::Max(Per100, 1.f))));
		const FVector2D Area(Measure->Measure(Text, Info));
		FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(LeftOf(static_cast<float>(Area.X))), FMath::RoundToFloat(Y * U)), FText::FromString(Text), Info, Tint);
		Item.EnableShadow(Shadow, FVector2D(FMath::Max(1.f, Tall * 0.06f)));
		Canvas->DrawItem(Item);
		return;
	}
	if (!Typeface)
	{
		return;
	}
	float W = 0.f;
	float H = 0.f;
	GetTextSize(TEXT("Ag"), W, H, Typeface, 1.f);
	const float Scale = Tall / FMath::Max(H, 1.f);
	GetTextSize(Text, W, H, Typeface, Scale);
	DrawText(Text, Shadow, LeftOf(W) + 2.f * U, Y * U + 2.f * U, Typeface, Scale);
	DrawText(Text, Tint, LeftOf(W), Y * U, Typeface, Scale);
}

float ACollapseHUD::WidthOf(const FString& Text, const char* Size) const
{
	const float Tall = Tune->Number("UI", "Text", Size) * U;
	if (UFont* Font = FontFor(Size))
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const float Per100 = static_cast<float>(Measure->GetMaxCharacterHeight(FSlateFontInfo(Font, 100.f)));
		const FSlateFontInfo Info(Font, FMath::Max(1.f, FMath::RoundToFloat(Tall * 100.f / FMath::Max(Per100, 1.f))));
		return static_cast<float>(Measure->Measure(Text, Info).X) / U;
	}
	return static_cast<float>(Text.Len()) * Tall * 0.45f / U;
}

float ACollapseHUD::WriteLines(const FString& Text, float X, float Y, float W, const char* Size, const FLinearColor& Tint)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	const float Step = Tune->Number("UI", "Text", Size) * 1.25f;
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		if (!Line.IsEmpty() && WidthOf(Longer, Size) > W)
		{
			Write(Line, X, Y, Size, Tint, EAlign::Centre);
			Y += Step;
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	Write(Line, X, Y, Size, Tint, EAlign::Centre);
	return Y + Step;
}

void ACollapseHUD::Fit(float Scale)
{
	U = static_cast<float>(Canvas->SizeY) / 1080.f * Scale;
	High = static_cast<float>(Canvas->SizeY) / U;
	Wide = static_cast<float>(Canvas->SizeX) / U;
}

void ACollapseHUD::Hot(int32 Id, float X, float Y, float W, float H, float SliderFrom, float SliderTo)
{
	Hots.Add(FHot{Id, FBox2D(FVector2D(X, Y) * U, FVector2D(X + W, Y + H) * U), FVector2D(SliderFrom, SliderTo) * U});
}

bool ACollapseHUD::IsUnderCursor(float X, float Y, float W, float H) const
{
	return FBox2D(FVector2D(X, Y) * U, FVector2D(X + W, Y + H) * U).IsInside(Mouse);
}

int32 ACollapseHUD::HotAt(const FVector2D& Cursor) const
{
	for (const FHot& Spot : Hots)
	{
		if (Spot.Area.IsInside(Cursor))
		{
			return Spot.Id;
		}
	}
	return -1;
}

float ACollapseHUD::ShareAt(int32 Id, const FVector2D& Cursor) const
{
	for (const FHot& Spot : Hots)
	{
		if (Spot.Id == Id && Spot.Slider.Y > Spot.Slider.X)
		{
			return FMath::Clamp(static_cast<float>((Cursor.X - Spot.Slider.X) / (Spot.Slider.Y - Spot.Slider.X)), 0.f, 1.f);
		}
	}
	return 0.f;
}

void ACollapseHUD::Box(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	DrawRect(Tint, X * U, Y * U, W * U, H * U);
}

void ACollapseHUD::Bar(float X, float Y, float W, float H, float Share, const FLinearColor& Tint)
{
	Box(X - 2.f, Y - 2.f, W + 4.f, H + 4.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
	Box(X, Y, W * FMath::Clamp(Share, 0.f, 1.f), H, Tint);
}

void ACollapseHUD::Backdrop()
{
	FLinearColor Panel = Colour("Panel");
	Panel.A = Tune->Number("UI", "Colours", "PanelOpacity");
	Box(0.f, 0.f, Wide, High, Panel);
}

void ACollapseHUD::Panel(float X, float Y, float W, float H, const FLinearColor& Edge)
{
	Box(X - 2.f, Y - 2.f, W + 4.f, H + 4.f, Edge);
	FLinearColor Inside = Colour("Panel");
	Inside.A = 0.94f;
	Box(X, Y, W, H, Inside);
	// A little lighter along the top, as if lit from above.
	Box(X, Y, W, 2.f, FLinearColor(1.f, 1.f, 1.f, 0.07f));
}

void ACollapseHUD::Icon(const FString& Name, float X, float Y, float Size, const FLinearColor& Tint)
{
	if (UTexture2D* Picture = CollapseStyle::Picture(TEXT("Icon_") + Name))
	{
		DrawTexture(Picture, X * U, Y * U, Size * U, Size * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
	}
}

void ACollapseHUD::ItemPicture(const collapse::ItemDef& Item, float X, float Y, float Size)
{
	Icon(CollapseStyle::ToFString(Item.Look), X, Y, Size);
	if (Item.Spell >= 0)
	{
		// Which spell is in it.
		const std::vector<std::string> Spells = Tune->Sections("Spells", "Spell.");
		Icon(CollapseStyle::ToFString(Spells[Item.Spell].substr(6)), X + Size * 0.52f, Y + Size * 0.52f, Size * 0.5f);
	}
}

TArray<FString> ACollapseHUD::Wrap(const FString& Text, float W, const char* Size) const
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	TArray<FString> Lines;
	for (const FString& Word : Words)
	{
		if (Lines.IsEmpty() || WidthOf(Lines.Last() + TEXT(" ") + Word, Size) > W)
		{
			Lines.Add(Word);
		}
		else
		{
			Lines.Last() += TEXT(" ") + Word;
		}
	}
	return Lines;
}

TArray<ACollapseHUD::FItemLine> ACollapseHUD::ItemLines(const collapse::Simulation& Sim, const collapse::ItemDef& Item) const
{
	TArray<FItemLine> Lines;
	const FLinearColor Plainly = Colour("Text");
	if (Item.Spell >= 0)
	{
		// What it is, and then what somebody thought of it.
		const collapse::SpellDef& Spell = Sim.Rules.Spells[Item.Spell];
		const FString Name = CollapseStyle::ToFString(Spell.Label);
		Lines.Add({Item.Scroll ? FString::Printf(TEXT("Casts %s once"), *Name) : FString::Printf(TEXT("Teaches you %s. Takes %d Intelligence"), *Name, Spell.Intelligence), Plainly});
		Lines.Add({CollapseStyle::ToFString(Spell.About), Colour("Dim")});
		return Lines;
	}
	FString Points;
	for (int32 I = 0; I < collapse::AttributeCount; ++I)
	{
		if (Item.Points[I] > 0)
		{
			Points += FString::Printf(TEXT("%s+%d %s"), Points.IsEmpty() ? TEXT("") : TEXT(", "), Item.Points[I], UTF8_TO_TCHAR(collapse::AttributeName(I)));
		}
	}
	if (!Points.IsEmpty())
	{
		Lines.Add({Points, Colour("Xp")});
	}
	if (Item.Weapon >= 0)
	{
		const collapse::WeaponDef& Weapon = Sim.Rules.Gear.Weapons[Item.Weapon];
		const FString Kind = Weapon.Kind == collapse::WeaponKind::Bow ? TEXT("Bow, goes by Dexterity") : Weapon.Kind == collapse::WeaponKind::Staff ? TEXT("Staff, goes by Intelligence") : TEXT("Up close, goes by Strength");
		Lines.Add({FString::Printf(TEXT("%s damage a hit for you, %s hits a second. %s"), *Neat(Sim.Sheet().WeaponDamage(Sim.Rules, Item.Weapon)), *Neat(1.f / Weapon.Interval), *Kind), Plainly});
	}
	if (Item.Health > 0)
	{
		Lines.Add({FString::Printf(TEXT("+%d health"), Item.Health), Plainly});
	}
	if (Item.Discount > 0.f)
	{
		Lines.Add({FString::Printf(TEXT("Everything in the shops is %.0f%% cheaper"), Item.Discount * 100.f), Plainly});
	}
	if (Item.Gives > 0.f)
	{
		const FString What = Item.Slot == collapse::ItemSlot::HealthPotion ? TEXT("health") : TEXT("mana");
		Lines.Add({Item.Gives >= 1.f ? FString::Printf(TEXT("Gives back all of your %s"), *What) : FString::Printf(TEXT("Gives back %.0f%% of your %s"), Item.Gives * 100.f, *What), Plainly});
	}
	for (const collapse::ItemSkill Skill : Item.Skills)
	{
		const collapse::ItemSkillDef& Does = Sim.Rules.Gear.Skills[static_cast<int32>(Skill)];
		Lines.Add({CollapseStyle::ToFString(Does.Label + ": " + Does.About), Colour("Gold")});
	}
	if (Lines.IsEmpty())
	{
		Lines.Add({TEXT("Does absolutely nothing"), Colour("Dim")});
	}
	return Lines;
}

float ACollapseHUD::ItemCard(const collapse::Simulation& Sim, const collapse::ItemDef& Item, float X, float Y, float W, const FString& More, const FLinearColor& MoreTint)
{
	const float Inside = W - 180.f;
	TArray<FItemLine> Rows;
	for (const FItemLine& Line : ItemLines(Sim, Item))
	{
		for (const FString& Part : Wrap(Line.Text, Inside, "Small"))
		{
			Rows.Add({Part, Line.Tint});
		}
	}
	if (!More.IsEmpty())
	{
		Rows.Add({More, MoreTint});
	}
	const TArray<FString> Name = Wrap(CollapseStyle::ToFString(Item.Label), Inside, "Medium");
	const float Tall = FMath::Max(150.f, 50.f + 34.f * static_cast<float>(Name.Num()) + 27.f * static_cast<float>(Rows.Num()));
	const FLinearColor Tint = Colour(collapse::TierName(Item.Rank));
	Panel(X, Y, W, Tall, Tint);
	ItemPicture(Item, X + 10.f, Y + 10.f, 130.f);
	const FString Kind = Item.Spell >= 0 ? (Item.Scroll ? TEXT("scroll") : TEXT("book")) : Item.Gives > 0.f ? TEXT("potion") : CollapseStyle::ToFString(collapse::SlotName(Item.Slot)).ToLower();
	float At = Y + 10.f;
	Write(CollapseStyle::ToFString(collapse::TierName(Item.Rank)) + TEXT(", ") + Kind, X + 160.f, At, "Small", Tint);
	At += 27.f;
	for (const FString& Part : Name)
	{
		Write(Part, X + 160.f, At, "Medium", Tint);
		At += 34.f;
	}
	At += 3.f;
	for (const FItemLine& Row : Rows)
	{
		Write(Row.Text, X + 160.f, At, "Small", Row.Tint);
		At += 27.f;
	}
	return Tall;
}

bool ACollapseHUD::ItemSquare(const collapse::Simulation& Sim, int32 Item, float X, float Y, float Size, int32 Id)
{
	const bool bOver = IsUnderCursor(X, Y, Size, Size);
	const collapse::ItemDef* What = Item >= 0 ? &Sim.Rules.Gear.Items[Item] : nullptr;
	if (bOver && What)
	{
		Box(X - 5.f, Y - 5.f, Size + 10.f, Size + 10.f, Colour("Text"));
	}
	Panel(X, Y, Size, Size, What ? Colour(collapse::TierName(What->Rank)) : FLinearColor(0.20f, 0.17f, 0.13f, 0.9f));
	if (What)
	{
		ItemPicture(*What, X + Size * 0.05f, Y + Size * 0.05f, Size * 0.9f);
		if (Id >= 0)
		{
			Hot(Id, X, Y, Size, Size);
		}
	}
	return bOver && What;
}

int32 ACollapseHUD::DrawBag(const collapse::Simulation& Sim, float X, float Y, int32 Across)
{
	const std::vector<int>& Bag = Sim.Sheet().Bag;
	int32 Over = -1;
	for (int32 I = 0; I < static_cast<int32>(Bag.size()); ++I)
	{
		if (ItemSquare(Sim, Bag[I], X + 92.f * static_cast<float>(I % Across), Y + 92.f * static_cast<float>(I / Across), 80.f, HotBag + I))
		{
			Over = I;
		}
	}
	if (Bag.empty())
	{
		Write(TEXT("Nothing in it yet"), X, Y + 10.f, "Medium", Colour("Dim"));
	}
	return Over;
}

void ACollapseHUD::DrawThings(const collapse::Simulation& Sim)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Left = Wide * 0.5f - 800.f;
	Numbers.Reset();
	Backdrop();
	Write(TEXT("Your things"), Wide * 0.5f, 90.f, "Large", Colour("Title"), EAlign::Centre);
	int32 Over = -1;
	FString About;
	Write(TEXT("Wearing"), Left, 190.f, "Medium", Colour("Gold"));
	for (int32 I = 0; I < collapse::WornPlaces; ++I)
	{
		const float X = Left + 98.f * static_cast<float>(I);
		if (ItemSquare(Sim, Sheet.Worn[I], X, 240.f, 84.f, -1))
		{
			Over = Sheet.Worn[I];
			About = TEXT("You are wearing it");
		}
		Write(CollapseStyle::ToFString(collapse::SlotName(collapse::SlotOfPlace(I))), X + 42.f, 330.f, "Tiny", Colour("Dim"), EAlign::Centre);
	}
	Write(TEXT("Weapons"), Left, 385.f, "Medium", Colour("Gold"));
	for (int32 I = 0; I < collapse::WeaponSlots; ++I)
	{
		const float X = Left + 98.f * static_cast<float>(I);
		const int32 Item = Sheet.Weapons[I] >= 0 ? Sim.Rules.Gear.Weapons[Sheet.Weapons[I]].Item : -1;
		if (I == Sheet.Held)
		{
			Box(X - 5.f, 430.f, 94.f, 94.f, Colour("Gold"));
		}
		if (ItemSquare(Sim, Item, X, 435.f, 84.f, -1))
		{
			Over = Item;
			About = I == Sheet.Held ? FString(TEXT("In your hand")) : FString::Printf(TEXT("%d puts it in your hand"), I + 1);
		}
		Write(FString::FromInt(I + 1), X + 42.f, 525.f, "Tiny", Colour("Dim"), EAlign::Centre);
	}
	Write(TEXT("Bag"), Left, 580.f, "Medium", Colour("Gold"));
	Write(TEXT("Click something to swap it for what is in its place. A weapon goes in your hand"), Left + 70.f, 586.f, "Small", Colour("Dim"));
	if (const int32 Which = DrawBag(Sim, Left, 630.f, 9); Which >= 0)
	{
		Over = Sheet.Bag[Which];
		About = FString::Printf(TEXT("Click to use it. Sells for %d gold"), Sim.SellPrice(Over));
	}
	if (Over >= 0)
	{
		ItemCard(Sim, Sim.Rules.Gear.Items[Over], Left + 930.f, 240.f, 670.f, About, Colour("Dim"));
	}
	Next(FString::Printf(TEXT("Carry on (%s)"), *KeyName("Bag")), High - 90.f);
}

FLinearColor ACollapseHUD::TierColour(const collapse::Simulation& Sim, int32 Weapon) const
{
	for (const collapse::ItemDef& Item : Sim.Rules.Gear.Items)
	{
		if (Item.Weapon == Weapon)
		{
			return Colour(collapse::TierName(Item.Rank));
		}
	}
	return Colour("Dim");
}

// ---- Entry point ------------------------------------------------------------------

void ACollapseHUD::DrawHUD()
{
	Super::DrawHUD();
	const ACollapseGameMode* Mode = GetWorld()->GetAuthGameMode<ACollapseGameMode>();
	if (!Mode || !Mode->GetSimulation() || !Mode->GetTuning() || !Canvas)
	{
		return;
	}
	Tune = Mode->GetTuning();
	const collapse::Simulation& Sim = *Mode->GetSimulation();
	Fit(1.f);
	Hots.Reset();
	float MouseX = -1.f;
	float MouseY = -1.f;
	GetOwningPlayerController()->GetMousePosition(MouseX, MouseY);
	Mouse = FVector2D(MouseX, MouseY);
	if (!Typeface)
	{
		Typeface = LoadObject<UFont>(nullptr, *CollapseStyle::Text(*Tune, "UI", "Text", "Fallback"));
		if (!Typeface)
		{
			Typeface = GEngine->GetLargeFont();
		}
		Heading = LoadFont("HeadingFont");
		Plain = LoadFont("Font");
	}

	const FCollapseMenu& Menu = Mode->GetMenu();
	const TArray<FMenuRow> Rows = Menu.Rows(*Tune, Sim, Mode->GetOptions());
	switch (Sim.State)
	{
	case collapse::Phase::Title:
		Numbers.Reset();
		if (Menu.Page == EMenuPage::Main)
		{
			DrawStartScreen(Menu, Rows);
		}
		else if (Menu.Page == EMenuPage::Heroes && Mode->GetStage())
		{
			DrawHeroes(*Mode->GetStage(), Menu, Rows);
		}
		else
		{
			DrawPage(Menu, Rows);
		}
		break;
	case collapse::Phase::Playing:
	case collapse::Phase::Rest:
		Fit(Layout("Scale"));
		DrawPlaying(Sim);
		Fit(1.f);
		Hots.Reset();
		if (Menu.IsOpen())
		{
			DrawPage(Menu, Rows);
		}
		else if (Mode->IsCharacterOpen())
		{
			DrawCharacter(Sim);
		}
		else if (Mode->IsBagOpen())
		{
			DrawThings(Sim);
		}
		else if (Mode->IsTradeOpen())
		{
			DrawShop(Sim);
		}
		else if (Mode->IsMapOpen())
		{
			const float Size = Layout("BigMapSize");
			DrawMap(Sim, (Wide - Size) * 0.5f, (High - Size) * 0.5f, Size);
			if (!Sim.HasMap)
			{
				Write(TEXT("Only what you have seen. Bosses carry a map of the whole floor."), Wide * 0.5f, (High + Size) * 0.5f - 40.f, "Small", Colour("Dim"), EAlign::Centre);
			}
		}
		break;
	default:
		DrawEnd(Sim);
		break;
	}
	// Everything comes up out of the dark.
	const float Dark = 1.f - Mode->SinceShown() / FMath::Max(0.05f, Layout("FadeTime"));
	if (Dark > 0.f)
	{
		Box(0.f, 0.f, Wide, High, FLinearColor(0.f, 0.f, 0.f, FMath::Min(1.f, Dark)));
	}
}

// ---- In play ----------------------------------------------------------------------

void ACollapseHUD::DrawPlaying(const collapse::Simulation& Sim)
{
	if (Sim.CardFor > 0.f)
	{
		DrawCard(Sim);
		return;
	}
	const float Edge = Layout("Margin");
	const float Middle = Wide * 0.5f;

	const int32 Seconds = FMath::CeilToInt32(Sim.TimeLeft);
	const bool bFlash = Sim.Collapsing() && FMath::Fmod(Sim.TimeLeft, 1.f) > 0.5f;
	const bool bResting = Sim.State == collapse::Phase::Rest;
	Write(bResting ? FString(TEXT("Rest")) :FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Middle, Edge, "Large",
		Sim.Collapsing() ? (bFlash ? Colour("Text") : Colour("Warning")) : Colour("Text"), EAlign::Centre);
	Write(bResting ? FString::Printf(TEXT("The gate leads down to floor %d"), Sim.Plan.Number + 1) : FString::Printf(TEXT("Floor %d of %d"), Sim.Plan.Number, Sim.FloorCount), Middle, Edge + 56.f, "Small", Colour("Dim"), EAlign::Centre);

	Write(FString::Printf(TEXT("%d gold"), Sim.Purse.Gold), Edge, Edge, "Medium", Colour("Gold"));
	Write(FString::Printf(TEXT("%d gems"), Sim.Purse.Gems), Edge, Edge + 32.f, "Medium", Colour("Gems"));

	DrawNumbers();
	if (Sim.SlowFor > 0.f)
	{
		Box(0.f, 0.f, Wide, High, FLinearColor(0.05f, 0.5f, 0.15f, 0.10f * FMath::Min(1.f, Sim.SlowFor)));
		Write(FString::Printf(TEXT("%.1f"), Sim.SlowFor), Wide * 0.5f, 150.f, "Menu", FLinearColor(0.42f, 1.f, 0.54f), EAlign::Centre);
	}
	DrawHero(Sim);
	DrawSlots(Sim);
	DrawFind(Sim);
	DrawSkill(Sim);
	DrawWares(Sim);
	DrawMap(Sim, Wide - Edge - Layout("MapSize"), Edge, Layout("MapSize"));
	DrawCompass(Sim);
	DrawBoss(Sim);
	if (Sim.BannerFor > 0.f)
	{
		Write(CollapseStyle::ToFString(Sim.Banner), Middle, 230.f, "Medium", Colour("Text"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawHero(const collapse::Simulation& Sim)
{
	const collapse::Unit& Hero = Sim.Leader();
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Edge = Layout("Margin");
	const float W = Layout("BarWidth");
	const float H = Layout("BarHeight");
	float Y = High - Edge - 236.f;
	Write(FString::Printf(TEXT("%s, level %d"), *CollapseStyle::ToFString(Sim.HeroName()), Sheet.Level), Edge, Y, "Small", Colour("Text"));
	Y += 28.f;
	Bar(Edge, Y, W, H, Hero.Health / Hero.MaxHealth, Colour("Health"));
	Write(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt32(Hero.Health), FMath::RoundToInt32(Hero.MaxHealth)), Edge + W + 12.f, Y - 5.f, "Small", Colour("Dim"));
	if (Hero.SafeFor > 0.f || Hero.ShieldLeft > 0.f)
	{
		// The shield lies over the health it is keeping.
		Bar(Edge, Y, W, H * 0.4f, Hero.SafeFor > 0.f ? 1.f : FMath::Min(1.f, Hero.ShieldLeft / Hero.MaxHealth), Hero.SafeFor > 0.f ? Colour("Gold") : Colour("Mana"));
		Write(Hero.SafeFor > 0.f ? FString::Printf(TEXT("%.1f"), Hero.SafeFor) : FString::Printf(TEXT("+%d"), FMath::CeilToInt32(Hero.ShieldLeft)),
			Edge + W + 130.f, Y - 5.f, "Small", Hero.SafeFor > 0.f ? Colour("Gold") : Colour("Mana"));
	}
	Y += H + 8.f;
	if (Sheet.KnowsMagic())
	{
		Bar(Edge, Y, W, H * 0.7f, Sheet.MaxMana > 0.f ? Sheet.Mana / Sheet.MaxMana : 0.f, Colour("Mana"));
	}
	Y += H * 0.7f + 8.f;
	Bar(Edge, Y, W, H * 0.4f, Sheet.SprintLeft / Sheet.MaxSprint, Sheet.Winded ? Colour("Dim") : Colour("Sprint"));
	Y += H * 0.4f + 8.f;
	const int32 Needed = Sim.XpToLevel();
	Bar(Edge, Y, W, H * 0.4f, static_cast<float>(Sheet.Xp) / static_cast<float>(FMath::Max(1, Needed)), Colour("Xp"));
	Write(FString::Printf(TEXT("%d / %d XP"), Sheet.Xp, Needed), Edge + W + 12.f, Y - 9.f, "Small", Colour("Dim"));
	Y += 24.f;
	Write(Hero.JumpIn <= 0.f ? FString::Printf(TEXT("%s: jump"), *KeyName("Jump")) : FString::Printf(TEXT("Jump in %.1f"), Hero.JumpIn),
		Edge, Y, "Small", Hero.JumpIn <= 0.f ? Colour("Text") : Colour("Dim"));

	if (Sheet.Unspent > 0 || Sim.CanChooseClass())
	{
		const FString What = Sim.CanChooseClass() ? FString(TEXT("choose your class")) : FString::Printf(TEXT("%d points to spend"), Sheet.Unspent);
		Write(FString::Printf(TEXT("%s: %s"), *KeyName("Character"), *What), Wide * 0.5f, High - 190.f, "Medium", Colour("Xp"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawSlots(const collapse::Simulation& Sim)
{
	// Along the bottom: weapons on 1 to 4, then whatever spells there are on 5 to 0, then the potions.
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Size = Layout("SlotSize");
	const float Step = Size + 10.f;
	const float Top = High - Layout("Margin") - Size - 22.f;
	int32 Magic = collapse::SpellSlots;
	while (Magic > 0 && Sheet.Spells[Magic - 1] < 0)
	{
		--Magic;
	}
	const float Left = Wide * 0.5f - (Step * static_cast<float>(collapse::WeaponSlots + Magic + 2) + 24.f) * 0.5f;
	const FLinearColor Edge(0.20f, 0.17f, 0.13f, 0.9f);
	const FLinearColor Faded(0.35f, 0.35f, 0.35f, 0.45f);
	const int32 PotionSlot = collapse::WeaponSlots + Magic;
	// Mana only once there is a use for it.
	const int32 Last = PotionSlot + (Sheet.KnowsMagic() || Sheet.PotionCount(Sim.Rules, collapse::ItemSlot::ManaPotion) > 0 ? 1 : 0);
	for (int32 Slot = 0; Slot <= Last; ++Slot)
	{
		const bool bWeapon = Slot < collapse::WeaponSlots;
		const bool bPotion = Slot >= PotionSlot;
		const bool bMana = Slot > PotionSlot;
		const float X = Left + static_cast<float>(Slot) * Step + (bWeapon ? 0.f : bPotion ? 24.f : 12.f);
		const float Inset = Size * 0.06f;
		FString Note;
		FString Key = bPotion ? KeyName(bMana ? "ManaPotion" : "Potion") : FString::FromInt((Slot + 1) % 10);
		FLinearColor Tint = Colour("Dim");
		if (bPotion)
		{
			// The one that would be drunk now.
			const collapse::ItemSlot Sort = bMana ? collapse::ItemSlot::ManaPotion : collapse::ItemSlot::HealthPotion;
			const collapse::Unit& Hero = Sim.Leader();
			const int32 NextOne = Sheet.NextPotion(Sim.Rules, Sort, bMana ? 1.f - Sheet.Mana / FMath::Max(1.f, Sheet.MaxMana) : 1.f - Hero.Health / Hero.MaxHealth);
			Panel(X, Top, Size, Size, Edge);
			Icon(NextOne >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Items[NextOne].Look) : bMana ? FString(TEXT("CupOfThinking")) : FString(TEXT("MugOfFeelingBetter")), X + Inset, Top + Inset, Size - 2.f * Inset, NextOne >= 0 ? FLinearColor::White : Faded);
			Note = NextOne >= 0 ? FString::Printf(TEXT("%.0f%%  x %d"), Sim.Rules.Gear.Items[NextOne].Gives * 100.f, Sheet.PotionCount(Sim.Rules, Sort)) : FString(TEXT("none"));
			Tint = NextOne >= 0 ? Colour(bMana ? "Mana" : "Heal") : Colour("Dim");
		}
		else if (bWeapon)
		{
			const int32 Weapon = Sheet.Weapons[Slot];
			const bool bHeld = Slot == Sheet.Held && Weapon >= 0;
			if (bHeld)
			{
				Box(X - 5.f, Top - 5.f, Size + 10.f, Size + 10.f, Colour("Gold"));
			}
			Panel(X, Top, Size, Size, Weapon >= 0 ? TierColour(Sim, Weapon) : Edge);
			if (Weapon >= 0)
			{
				Icon(CollapseStyle::ToFString(Sim.Rules.Gear.Weapons[Weapon].Id), X + Inset, Top + Inset, Size - 2.f * Inset);
				Note = FString::Printf(TEXT("%s dmg"), *Neat(Sheet.WeaponDamage(Sim.Rules, Weapon)));
				Tint = bHeld ? Colour("Text") : Colour("Dim");
			}
		}
		else
		{
			const int32 Index = Sheet.Spells[Slot - collapse::WeaponSlots];
			if (Index < 0)
			{
				continue;
			}
			const bool bCan = Sim.CanCast(Index);
			const collapse::SpellDef& Spell = Sim.Rules.Spells[Index];
			const FLinearColor Rank = Colour(collapse::TierName(Spell.Rank));
			Panel(X, Top, Size, Size, bCan ? Rank : Edge);
			if (IsUnderCursor(X, Top, Size, Size))
			{
				Write(CollapseStyle::ToFString(Spell.Label + ": " + Spell.About), Wide * 0.5f, Top - 44.f, "Small", Rank, EAlign::Centre);
			}
			const int32 Scrolls = Sheet.Scrolls[Index];
			const bool bClever = Sheet.Get(collapse::Attribute::Intelligence) >= Spell.Intelligence;
			Icon(CollapseStyle::ToFString(Spell.Id), X + Inset, Top + Inset, Size - 2.f * Inset, Scrolls > 0 || Sheet.CanCastUnaided(Sim.Rules, Index) ? FLinearColor::White : Faded);
			if (Sheet.SpellIn[Index] > 0.f)
			{
				// The shade drains away as the spell comes back.
				const float Share = FMath::Clamp(Sheet.SpellIn[Index] / FMath::Max(0.1f, Spell.Wait), 0.f, 1.f);
				Box(X, Top + Size * (1.f - Share), Size, Size * Share, FLinearColor(0.f, 0.f, 0.f, 0.7f));
			}
			if (Scrolls > 0)
			{
				Write(FString::Printf(TEXT("x %d"), Scrolls), X + Size - 5.f, Top + Size - 24.f, "Tiny", Colour("Gold"), EAlign::Right);
			}
			Note = !Sheet.Known[Index] ? FString(TEXT("scroll")) : bClever ? FString::Printf(TEXT("%.0f mana"), Spell.Mana) : FString::Printf(TEXT("%d Int"), Spell.Intelligence);
			Tint = bCan ? Colour("Text") : Colour("Dim");
		}
		Write(Key, X + 5.f, Top + 2.f, "Tiny", Colour("Gold"));
		Write(Note, X + Size * 0.5f, Top + Size + 5.f, "Tiny", Tint, EAlign::Centre);
	}
}

void ACollapseHUD::DrawFind(const collapse::Simulation& Sim)
{
	if (Sim.LastItemFor <= 0.f || Sim.LastItem < 0)
	{
		return;
	}
	FString Where = FString::Printf(TEXT("On key %d"), (Sim.LastSlot + 1) % 10);
	switch (Sim.LastSlot)
	{
	case collapse::Simulation::PutOn: Where = TEXT("You put it on"); break;
	case collapse::Simulation::InBag: Where = FString::Printf(TEXT("In your bag (%s)"), *KeyName("Bag")); break;
	case collapse::Simulation::WithHealth: Where = FString::Printf(TEXT("%s drinks it"), *KeyName("Potion")); break;
	case collapse::Simulation::WithMana: Where = FString::Printf(TEXT("%s drinks it"), *KeyName("ManaPotion")); break;
	default: break;
	}
	ItemCard(Sim, Sim.Rules.Gear.Items[Sim.LastItem], Wide * 0.5f - 390.f, 230.f, 780.f, Where, Colour("Dim"));
}

void ACollapseHUD::DrawWares(const collapse::Simulation& Sim)
{
	const auto Price = [&Sim](const collapse::Ware& Ware)
	{
		return Ware.Gems > 0 ? FString::Printf(TEXT("%d gold + %d gems"), Sim.Cost(Ware.Gold), Ware.Gems) : FString::Printf(TEXT("%d gold"), Sim.Cost(Ware.Gold));
	};
	const int32 Here = Sim.WareAt();
	for (int32 I = 0; I < static_cast<int32>(Sim.Wares.size()); ++I)
	{
		const collapse::Ware& Ware = Sim.Wares[I];
		if (Ware.Sold || (Ware.Pos - Sim.Leader().Pos).Length() > 6.f || !Sim.Map.Cells[Sim.Map.IndexAt(Ware.Pos)].Seen)
		{
			continue;
		}
		const FVector Spot = Project(CollapseStyle::ToWorld(Ware.Pos, 1.75f));
		if (Spot.Z > 0.0)
		{
			Write(FString::FromInt(Sim.Cost(Ware.Gold)), static_cast<float>(Spot.X) / U, static_cast<float>(Spot.Y) / U, "Small", I == Here ? Colour("Gold") : Colour("Dim"), EAlign::Centre);
		}
	}
	const float Middle = Wide * 0.5f;
	const float Top = High - 380.f;
	if (Sim.AtKeeper() && Here < 0)
	{
		Panel(Middle - 260.f, Top + 80.f, 520.f, 56.f, Colour("Gold"));
		Write(FString::Printf(TEXT("%s: see what else he has"), *KeyName("Dig")), Middle, Top + 91.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	if (Here < 0)
	{
		return;
	}
	const collapse::Ware& Ware = Sim.Wares[Here];
	const bool bCan = Sim.CanBuyWare(Here);
	ItemCard(Sim, Sim.Rules.Gear.Items[Ware.Item], Middle - 390.f, Top - 90.f, 780.f, bCan ? FString::Printf(TEXT("%s: buy for %s"), *KeyName("Dig"), *Price(Ware)) : Price(Ware) + TEXT(": more than you have"),
		bCan ? Colour("Gold") : Colour("Dim"));
}

void ACollapseHUD::DrawSkill(const collapse::Simulation& Sim)
{
	if (Sim.LastSkillFor <= 0.f || Sim.LastSkill < 0)
	{
		return;
	}
	const collapse::SkillDef& Skill = Sim.Rules.Skills.All[Sim.LastSkill];
	const int32 Level = Sim.Sheet().Skills[Sim.LastSkill].Level;
	const bool bFinal = Level >= Sim.Rules.Skills.Ultimate;
	const FString Name = CollapseStyle::ToFString(Skill.Name(Sim.Sheet().HeldKind(Sim.Rules)));
	const FString Said = Level == 1 ? FString(TEXT("You have learnt")) : bFinal ? Name + TEXT(" has become") : FString(TEXT("You are getting better at"));
	FLinearColor Tint = CollapseStyle::Colour(*Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour");
	const float Shown = FMath::Clamp(Sim.LastSkillFor * 2.f, 0.f, 1.f);
	Tint.A = Shown;
	FLinearColor Dim = Colour("Dim");
	Dim.A = Shown;
	const float Middle = Wide * 0.5f;
	const float Top = Sim.LastItemFor > 0.f ? 530.f : 290.f;
	Write(Said, Middle, Top, "Medium", Dim, EAlign::Centre);
	Write(bFinal ? CollapseStyle::ToFString(Skill.Final) : Name, Middle, Top + 34.f, "Large", Tint, EAlign::Centre);
	if (Level > 1 && !bFinal)
	{
		Write(FString::Printf(TEXT("Level %d"), Level), Middle, Top + 102.f, "Medium", Dim, EAlign::Centre);
	}
}

void ACollapseHUD::DrawSkills(const collapse::Simulation& Sim)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float W = 330.f;
	const float X = Wide - Layout("Margin") - W;
	float Y = 290.f;
	for (int32 I = 0; I < static_cast<int32>(Sheet.Skills.size()); ++I)
	{
		const collapse::SkillProgress& Own = Sheet.Skills[I];
		if (Own.Level <= 0)
		{
			continue;
		}
		if (Y < 291.f)
		{
			// Only once there is something to show, so that nobody goes looking for it.
			Write(TEXT("Skills"), X, 236.f, "Medium", Colour("Gold"));
		}
		const collapse::SkillDef& Skill = Sim.Rules.Skills.All[I];
		const int32 Needed = Sim.Rules.Skills.KillsFor(Own.Level);
		const FLinearColor Tint = CollapseStyle::Colour(*Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour");
		Write(CollapseStyle::ToFString(Needed > 0 ? Skill.Name(Sheet.HeldKind(Sim.Rules)) : Skill.Final), X, Y, "Medium", Tint);
		Write(FString::FromInt(Own.Level), X + W, Y, "Medium", Colour("Text"), EAlign::Right);
		Bar(X, Y + 38.f, W, 6.f, Needed > 0 ? static_cast<float>(Own.Kills) / static_cast<float>(Needed) : 1.f, Tint);
		Y += 66.f;
	}
}

void ACollapseHUD::DrawMap(const collapse::Simulation& Sim, float Left, float Top, float Size)
{
	using collapse::Tile;
	const collapse::FloorMap& Map = Sim.Map;
	const float Dot = Size / Map.Extent();
	Box(Left - 4.f, Top - 4.f, Size + 8.f, Size + 8.f, FLinearColor(0.f, 0.f, 0.f, 0.7f));

	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	const FLinearColor Open(0.35f, 0.32f, 0.28f, 0.9f);
	const FLinearColor Unvisited(0.17f, 0.155f, 0.135f, 0.9f); // known only from the map
	const FLinearColor Lava(0.9f, 0.25f, 0.03f, 0.9f);
	const FLinearColor Obsidian(0.10f, 0.06f, 0.16f, 0.9f);
	const FLinearColor Gold = Colour("Gold");
	const FLinearColor Gems = Colour("Gems");
	const auto Shade = [&](const collapse::Cell& C) -> const FLinearColor&
	{
		if (!C.Seen && !Sim.HasMap)
		{
			return Clear;
		}
		switch (C.Kind)
		{
		case Tile::Rock: return Clear;
		case Tile::Bedrock: return C.Seen ? Obsidian : Clear;
		case Tile::Gold: return Gold;
		case Tile::Gem: return Gems;
		case Tile::Pool: return Lava;
		default: return C.Seen ? Open : Unvisited;
		}
	};
	// Map X runs up and map Y runs right, so the camera looks towards the top right corner.
	// Tiles of one colour in a row are drawn as a single strip to keep this cheap.
	const float Along = collapse::Hex::Width * Dot;
	const float Thick = collapse::Hex::RowStep * Dot;
	for (int32 Row = 0; Row < Map.Rows; ++Row)
	{
		const float Shift = Row % 2 == 0 ? 0.f : 0.5f;
		int32 Start = 0;
		for (int32 Column = 1; Column <= Map.Columns; ++Column)
		{
			const FLinearColor& Strip = Shade(Map.Cells[Row * Map.Columns + Start]);
			if (Column < Map.Columns && &Shade(Map.Cells[Row * Map.Columns + Column]) == &Strip)
			{
				continue;
			}
			if (Strip.A > 0.f)
			{
				Box(Left + static_cast<float>(Row) * Thick, Top + Size - (static_cast<float>(Column) + Shift) * Along,
					Thick, static_cast<float>(Column - Start) * Along, Strip);
			}
			Start = Column;
		}
	}
	const auto Mark = [&](collapse::Vec P, float Side, const FLinearColor& Tint)
	{
		Box(Left + P.Y * Dot - Side * 0.5f, Top + Size - P.X * Dot - Side * 0.5f, Side, Side, Tint);
	};
	if (Sim.HasMap || Map.Cells[Map.IndexAt(Map.Exit)].Seen)
	{
		Mark(Map.Exit, 10.f, Colour("Exit"));
	}
	if (Sim.HasShop && (Sim.HasMap || Map.Cells[Map.IndexAt(Sim.ShopAt)].Seen))
	{
		Mark(Sim.ShopAt, 9.f, Colour("Gold"));
	}
	for (const collapse::Loot& Loot : Sim.Drops)
	{
		Mark(Loot.Pos, 6.f, Colour("Heal"));
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Unit.Kind == collapse::UnitKind::Hero)
		{
			Mark(Unit.Pos, &Unit == &Sim.Leader() ? 8.f : 5.f, Colour("Text"));
		}
		else if (Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && !Unit.Hidden && Map.Cells[Map.IndexAt(Unit.Pos)].Seen)
		{
			Mark(Unit.Pos, 9.f, Colour("Warning"));
		}
	}
}

void ACollapseHUD::DrawCompass(const collapse::Simulation& Sim)
{
	collapse::Vec Way;
	const float Glow = Sim.CompassGlow();
	if (Glow <= 0.f || !Sim.Compass(Way))
	{
		return;
	}
	// An arrow around the player, in the direction the goal lies on screen.
	const FVector From = Project(CollapseStyle::ToWorld(Sim.Leader().Pos, 0.5f));
	const FVector To = Project(CollapseStyle::ToWorld(Sim.Leader().Pos + Way * 2.f, 0.5f));
	const FVector2D Dir = FVector2D(To.X - From.X, To.Y - From.Y).GetSafeNormal();
	const FVector2D Side(-Dir.Y, Dir.X);
	const FVector2D Center(From.X, From.Y);
	const FVector2D Tip = Center + Dir * (190.f * U);
	const FVector2D Back = Center + Dir * (160.f * U);
	FLinearColor Tint = Colour("Exit") * Glow;
	Tint.A = Glow;
	for (const float Which : {-1.f, 1.f})
	{
		const FVector2D Wing = Back + Side * (14.f * U * Which);
		DrawLine(static_cast<float>(Tip.X), static_cast<float>(Tip.Y), static_cast<float>(Wing.X), static_cast<float>(Wing.Y), Tint, 5.f * U * Glow);
	}
}

void ACollapseHUD::DrawBoss(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && Unit.Alive)
		{
			Write(CollapseStyle::ToFString(Sim.StatsOf(Unit).Label), Middle, 118.f, "Medium", Colour("Text"), EAlign::Centre);
			Bar(Middle - 300.f, 152.f, 600.f, 18.f, Unit.Health / Unit.MaxHealth, Colour("Health"));
			for (int32 Life = 0; Life < Unit.Lives; ++Life)
			{
				Box(Middle - 300.f + 20.f * static_cast<float>(Life), 178.f, 14.f, 8.f, Colour("Health"));
			}
		}
	}
}

void ACollapseHUD::DrawCard(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const collapse::Stats& Boss = Sim.Cast.Bosses[Sim.CardBoss];
	const float Age = Tune->Number("Gameplay", "Boss", "CardTime") - Sim.CardFor;
	// The two names come in from either side and meet.
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.45f, 0.f, 1.f), 3.f);
	const float Out = FMath::Clamp(Sim.CardFor / 0.3f, 0.f, 1.f);
	const float Top = 96.f * In * Out;
	const float Bottom = 372.f * In * Out;
	Box(0.f, 0.f, Wide, Top, FLinearColor(0.f, 0.f, 0.f, 0.92f));
	Box(0.f, High - Bottom, Wide, Bottom, FLinearColor(0.f, 0.f, 0.f, 0.88f));
	Box(0.f, High - Bottom, Wide, 2.f, Colour("Warning"));
	const auto Faded = [Out](FLinearColor Tint, float Share) { Tint.A *= FMath::Clamp(Share, 0.f, 1.f) * Out; return Tint; };
	const float Y = High - 340.f;
	const float Slide = (1.f - In) * Wide * 0.6f;
	const FString You = CollapseStyle::ToFString(Sim.HeroName()).ToUpper();
	const FString Them = CollapseStyle::ToFString(Boss.Label).ToUpper();
	const float Gap = 56.f;
	const float Versus = WidthOf(TEXT("VS"), "Menu");
	const float Whole = WidthOf(You, "Large") + WidthOf(Them, "Large") + Versus + 2.f * Gap;
	float X = Middle - Whole * 0.5f;
	Write(You, X - Slide, Y, "Large", Faded(Colour("Text"), In));
	X += WidthOf(You, "Large") + Gap;
	Write(TEXT("VS"), X, Y + 9.f, "Menu", Faded(Colour("Gold"), (Age - 0.35f) * 5.f));
	Write(Them, X + Versus + Gap + Slide, Y, "Large", Faded(Colour("Warning"), In));
	WriteLines(CollapseStyle::ToFString(Boss.About), Middle, Y + 104.f, 1180.f, "Medium", Faded(Colour("Text"), (Age - 0.7f) * 3.f));
	Write(TEXT("Click to fight"), Middle, High - 52.f, "Small", Faded(Colour("Dim"), (Age - 1.4f) * 3.f), EAlign::Centre);
}

// ---- Floating numbers -------------------------------------------------------------

void ACollapseHUD::AddEvents(const std::vector<collapse::Event>& Events)
{
	if (!Tune)
	{
		return;
	}
	using collapse::EventKind;
	for (const collapse::Event& Event : Events)
	{
		FNumber Number;
		Number.At = CollapseStyle::ToWorld(Event.Pos, 1.3f);
		switch (Event.Kind)
		{
		case EventKind::EnemyHurt: Number.Text = Neat(Event.Damage); Number.Colour = Colour("Text"); break;
		case EventKind::HeroHurt: Number.Text = FString::Printf(TEXT("-%d"), Event.Amount); Number.Colour = Colour("Warning"); break;
		case EventKind::Saved:
		case EventKind::Healed: Number.Text = FString::Printf(TEXT("+%d"), Event.Amount); Number.Colour = Colour("Heal"); break;
		case EventKind::GoldFound: Number.Text = FString::Printf(TEXT("+%d gold"), Event.Amount); Number.Colour = Colour("Gold"); break;
		case EventKind::GemFound: Number.Text = FString::Printf(TEXT("+%d gem"), Event.Amount); Number.Colour = Colour("Gems"); break;
		case EventKind::XpGained: Number.At.Z += 60.f; Number.Text = FString::Printf(TEXT("+%d XP"), Event.Amount); Number.Colour = Colour("Xp"); break;
		case EventKind::LevelUp: Number.Text = FString::Printf(TEXT("Level %d!"), Event.Amount); Number.Colour = Colour("Xp"); break;
		default: continue;
		}
		Numbers.Add(Number);
	}
}

void ACollapseHUD::DrawNumbers()
{
	const float Lasts = FMath::Max(0.1f, Tune->Number("UI", "Text", "NumberTime"));
	for (int32 I = Numbers.Num() - 1; I >= 0; --I)
	{
		FNumber& Number = Numbers[I];
		Number.Age += GetWorld()->GetDeltaSeconds();
		if (Number.Age >= Lasts)
		{
			Numbers.RemoveAt(I);
			continue;
		}
		const FVector Screen = Project(Number.At);
		if (Screen.Z <= 0.0)
		{
			continue; // behind the camera
		}
		FLinearColor Tint = Number.Colour;
		Tint.A = FMath::Min(1.f, 2.f * (1.f - Number.Age / Lasts));
		Write(Number.Text, static_cast<float>(Screen.X) / U, static_cast<float>(Screen.Y) / U - 60.f * Number.Age, "Small", Tint, EAlign::Centre);
	}
}

// ---- Menus ------------------------------------------------------------------------

void ACollapseHUD::Choice(const FString& Text, float X, float Y, float W, const char* Size, bool bPicked, int32 Id)
{
	const float H = Tune->Number("UI", "Text", Size) + 14.f;
	if (bPicked)
	{
		// A band of light that fades out to both sides.
		if (UTexture2D* Light = CollapseStyle::Picture(TEXT("Soft")))
		{
			DrawTexture(Light, (X - W * 0.6f) * U, (Y - H * 0.55f) * U, W * 1.2f * U, H * 2.f * U, 0.f, 0.f, 1.f, 1.f, Colour("Gold") * 0.30f, BLEND_Additive);
		}
	}
	Write(Text, X, Y, Size, bPicked ? Colour("Gold") : Colour("Text"), EAlign::Centre);
	Hot(Id, X - W * 0.5f, Y - 6.f, W, H);
}

void ACollapseHUD::Next(const FString& Text, float Y)
{
	const float W = 520.f;
	Choice(Text, Wide * 0.5f, Y, W, "Medium", IsUnderCursor(Wide * 0.5f - W * 0.5f, Y - 6.f, W, 42.f), HotNext);
}

void ACollapseHUD::DrawStartScreen(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	const float Middle = Wide * 0.5f;
	const float Now = GetWorld()->GetTimeSeconds();
	// The name, with an ember glow that breathes behind it.
	if (UTexture2D* Light = CollapseStyle::Picture(TEXT("Soft")))
	{
		const float Glow = 0.20f + 0.05f * FMath::Sin(Now * 1.7f);
		DrawTexture(Light, (Middle - 760.f) * U, 10.f * U, 1520.f * U, 300.f * U, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 0.30f, 0.06f) * Glow, BLEND_Additive);
	}
	Write(TEXT("THE COLLAPSE"), Middle, 78.f, "Title", Colour("Title"), EAlign::Centre);
	Write(TEXT("Find the way out before the floor caves in"), Middle, 216.f, "Medium", Colour("Dim"), EAlign::Centre);
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		Choice(Rows[I].Label, Middle, High - 330.f + 66.f * static_cast<float>(I), 420.f, "Menu", I == Menu.Selected, I);
	}
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	Write(TEXT("v") + Version, Wide - Layout("Margin"), High - Layout("Margin") - 20.f, "Small", Colour("Dim"), EAlign::Right);
}

void ACollapseHUD::DrawHeroes(const collapse::Simulation& Stage, const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	Write(Menu.Title(), Wide * 0.5f, 70.f, "Large", Colour("Title"), EAlign::Centre);
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const bool bPicked = I == Menu.Selected;
		if (Rows[I].Does != EMenuDoes::Start)
		{
			Choice(Rows[I].Label, Wide * 0.5f, High - 90.f, 260.f, "Medium", bPicked, I);
			continue;
		}
		// Beside wherever that hero is standing on the screen, on the outer side.
		const collapse::HeroStart& Start = Stage.Rules.Starts[Rows[I].Which];
		const FVector Feet = Project(CollapseStyle::ToWorld(Stage.Units[Rows[I].Which].Pos));
		const float Stands = static_cast<float>(Feet.X) / U;
		const float Side = Stands < Wide * 0.5f ? -1.f : 1.f;
		const float X = Stands + Side * 290.f;
		const float W = 340.f;
		const float Top = High - 450.f;
		Panel(X - W * 0.5f, Top, W, 250.f, bPicked ? Colour("Gold") : FLinearColor(0.2f, 0.17f, 0.13f, 0.9f));
		Write(CollapseStyle::ToFString(Start.Label), X, Top + 12.f, "Menu", bPicked ? Colour("Gold") : Colour("Text"), EAlign::Centre);
		for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
		{
			const float Y = Top + 76.f + 40.f * static_cast<float>(Stat);
			Write(FString(UTF8_TO_TCHAR(collapse::AttributeName(Stat))), X - W * 0.5f + 24.f, Y, "Small", Colour("Dim"));
			for (int32 Pip = 0; Pip < 5; ++Pip)
			{
				Box(X + 24.f + 25.f * static_cast<float>(Pip), Y + 5.f, 19.f, 12.f, Pip < Start.Points[Stat] ? Colour("Xp") : FLinearColor(1.f, 1.f, 1.f, 0.08f));
			}
		}
		// The hero can be clicked as well as the panel.
		Hot(I, FMath::Min(X - W * 0.5f, Stands - 120.f), Top - 60.f, FMath::Abs(X - Stands) + W * 0.5f + 120.f, 420.f);
	}
}

void ACollapseHUD::DrawPage(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	const float Middle = Wide * 0.5f;
	Backdrop();
	Write(Menu.Title(), Middle, 90.f, "Large", Colour("Title"), EAlign::Centre);
	if (Menu.Page == EMenuPage::Help)
	{
		DrawHelp();
		Choice(Rows[0].Label, Middle, High - 110.f, 260.f, "Medium", true, 0);
		return;
	}
	const bool bList = Menu.Page == EMenuPage::Options || Menu.Page == EMenuPage::Controls;
	const float Step = Menu.Page == EMenuPage::Controls ? 50.f : bList ? 54.f : 72.f;
	const float W = 860.f;
	float Y = bList ? 190.f : 340.f;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FMenuRow& Row = Rows[I];
		const bool bPicked = I == Menu.Selected;
		const bool bSetting = Row.Does == EMenuDoes::Setting || Row.Does == EMenuDoes::Rebind;
		if (!bSetting)
		{
			Choice(Row.Label, Middle, Y + (bList ? 10.f : 0.f), 520.f, bList ? "Medium" : "Menu", bPicked, I);
			Y += Step;
			continue;
		}
		const float Left = Middle - W * 0.5f;
		Box(Left, Y, W, Step - 8.f, bPicked ? FLinearColor(1.f, 0.75f, 0.35f, 0.13f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
		Write(Row.Label, Left + 22.f, Y + 9.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"));
		const float Right = Left + W - 22.f;
		if (Row.Share >= 0.f)
		{
			const float From = Right - 330.f;
			const float To = Right - 90.f;
			Bar(From, Y + 19.f, To - From, 8.f, Row.Share, bPicked ? Colour("Gold") : Colour("Dim"));
			Box(From + (To - From) * Row.Share - 6.f, Y + 11.f, 12.f, 24.f, Colour("Text"));
			Write(Row.Value, Right, Y + 9.f, "Medium", Colour("Text"), EAlign::Right);
			Hot(I, Left, Y, W, Step - 8.f, From, To);
		}
		else
		{
			const bool bWaiting = Row.Does == EMenuDoes::Rebind && Menu.Waiting == Row.Which;
			Write(Row.Value, Right, Y + 9.f, "Medium", bWaiting ? Colour("Warning") : bPicked ? Colour("Gold") : Colour("Text"), EAlign::Right);
			Hot(I, Left, Y, W, Step - 8.f);
		}
		Y += Step;
	}
	if (!Menu.Note.IsEmpty())
	{
		Write(Menu.Note, Middle, Y + 14.f, "Small", Colour("Warning"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawHelp()
{
	const float Middle = Wide * 0.5f;
	const auto Key = [this](const char* Action) { return KeyName(Action); };
	const TPair<FString, FString> Lines[] = {
		{Key("Up") + TEXT(" ") + Key("Left") + TEXT(" ") + Key("Down") + TEXT(" ") + Key("Right"), TEXT("Move")},
		{FCollapseOptions::KeyNames(*Tune, "Dig"), TEXT("Swing your pickaxe, at rock or at whatever is in the way. Hold to keep going")},
		{FCollapseOptions::KeyNames(*Tune, "Weapon"), TEXT("Use your weapon. One press, one attack")},
		{Key("Stand"), TEXT("Hold to stand still while you aim")},
		{Key("Dig"), TEXT("In a shop, buy what you are standing at, or talk")},
		{TEXT("1 to 4"), TEXT("Choose a weapon. You have to find one first")},
		{TEXT("5 to 0"), TEXT("Cast a spell. Books teach you them, and a scroll casts one once")},
		{Key("Sprint"), TEXT("Sprint, for as long as your Dexterity allows")},
		{Key("Jump"), TEXT("Jump over lava, and out of the way")},
		{Key("Potion") + TEXT(" ") + Key("ManaPotion"), TEXT("Drink a potion of health, or of mana")},
		{Key("Bag"), TEXT("What you are wearing and carrying")},
		{Key("Character"), TEXT("Your character: spend points, and choose a class at level 3")},
		{Key("Map"), TEXT("The map of what you have seen")}};
	float Y = 170.f;
	for (const TPair<FString, FString>& Line : Lines)
	{
		Write(Line.Key, Middle - 330.f, Y, "Medium", Colour("Gold"), EAlign::Right);
		Write(Line.Value, Middle - 290.f, Y, "Medium", Colour("Text"));
		Y += 42.f;
	}
	Write(TEXT("Your pickaxe is ethereal: always there when you want it, and not much use in a fight."), Middle, Y + 4.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(TEXT("Every floor has a way out, and a clock. When the clock runs out, the floor comes down."), Middle, Y + 34.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(TEXT("Some caves have something big living in them. You will know when you are inside."), Middle, Y + 74.f, "Medium", Colour("Dim"), EAlign::Centre);
}

void ACollapseHUD::DrawCharacter(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	Backdrop();
	const FString Trade = Sheet.Class == 0 ? FString() : TEXT(" ") + CollapseStyle::ToFString(Sheet.Now.Label).ToLower();
	Write(FString::Printf(TEXT("%s, level %d%s"), *CollapseStyle::ToFString(Sim.HeroName()), Sheet.Level, *Trade), Middle, 130.f, "Large", Colour("Text"), EAlign::Centre);

	if (Sim.CanChooseClass())
	{
		Write(TEXT("Choose your class. This is for good."), Middle, 230.f, "Medium", Colour("Gold"), EAlign::Centre);
		for (int32 I = 1; I < static_cast<int32>(Sim.Rules.Classes.size()); ++I)
		{
			const collapse::ClassDef& Job = Sim.Rules.Classes[I];
			const float Y = 320.f + 120.f * static_cast<float>(I - 1);
			const bool bOver = IsUnderCursor(Middle - 500.f, Y - 12.f, 1000.f, 96.f);
			Panel(Middle - 500.f, Y - 12.f, 1000.f, 96.f, bOver ? Colour("Gold") : FLinearColor(0.2f, 0.17f, 0.13f, 0.9f));
			Hot(HotStat + I - 1, Middle - 500.f, Y - 12.f, 1000.f, 96.f);
			FString Bonus;
			for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
			{
				if (Job.Bonus[Stat] > 0)
				{
					Bonus += FString::Printf(TEXT("%s+%d %s"), Bonus.IsEmpty() ? TEXT("") : TEXT(", "), Job.Bonus[Stat], UTF8_TO_TCHAR(collapse::AttributeName(Stat)));
				}
			}
			Write(FString::Printf(TEXT("%d   %s"), I, *CollapseStyle::ToFString(Job.Label)), Middle - 470.f, Y, "Large", Colour("Text"));
			Write(CollapseStyle::ToFString(Job.About), Middle - 120.f, Y + 2.f, "Medium", Colour("Text"));
			Write(Bonus, Middle - 120.f, Y + 42.f, "Small", Colour("Xp"));
		}
	}
	else
	{
		Write(Sheet.Unspent > 0 ? FString::Printf(TEXT("%d points to spend"), Sheet.Unspent) : FString(TEXT("No points to spend")),
			Middle, 230.f, "Medium", Sheet.Unspent > 0 ? Colour("Gold") : Colour("Dim"), EAlign::Centre);
		const FString Does[collapse::AttributeCount] = {
			FString::Printf(TEXT("%d hits to break a tile here"), Sim.HitsToBreak()),
			FString::Printf(TEXT("%.0f health"), Sheet.Now.Health),
			FString::Printf(TEXT("%.0f mana, %.1f back a second"), Sheet.MaxMana, Sheet.ManaBack),
			FString::Printf(TEXT("%.1f seconds of sprint, back in %.0f, a jump every %.1f"), Sheet.MaxSprint, Sheet.MaxSprint / FMath::Max(0.01f, Sheet.SprintBack), Sheet.JumpWait)};
		for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
		{
			const float Y = 310.f + 60.f * static_cast<float>(Stat);
			if (Sheet.Unspent > 0)
			{
				Hot(HotStat + Stat, Middle - 420.f, Y - 8.f, 880.f, 48.f);
				Box(Middle - 420.f, Y - 8.f, 880.f, 48.f, IsUnderCursor(Middle - 420.f, Y - 8.f, 880.f, 48.f) ? FLinearColor(1.f, 0.75f, 0.35f, 0.16f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
			}
			Write(FString::Printf(TEXT("%d   %s"), Stat + 1, UTF8_TO_TCHAR(collapse::AttributeName(Stat))), Middle - 400.f, Y, "Medium", Colour("Text"));
			Write(FString::FromInt(Sheet.Get(static_cast<collapse::Attribute>(Stat))), Middle - 90.f, Y, "Medium", Colour("Gold"), EAlign::Right);
			Write(Does[Stat], Middle - 50.f, Y, "Medium", Colour("Dim"));
		}
		Write(FString::Printf(TEXT("%s: %s damage"), *CollapseStyle::ToFString(Sheet.InHand(Sim.Rules).Label), *Neat(Sheet.Now.Damage)), Middle, 560.f, "Medium", Colour("Text"), EAlign::Centre);
		Write(FString::Printf(TEXT("%s: what you are wearing and carrying"), *KeyName("Bag")), Middle, 620.f, "Medium", Colour("Dim"), EAlign::Centre);
		// What unique and legendary things are doing for you.
		float Y = 680.f;
		for (int32 I = 0; I < collapse::ItemSkillCount; ++I)
		{
			if (Sheet.Can(static_cast<collapse::ItemSkill>(I)) && Y < 850.f)
			{
				Write(CollapseStyle::ToFString(Sim.Rules.Gear.Skills[I].Label + ": " + Sim.Rules.Gear.Skills[I].About), Middle, Y, "Small", Colour("Gold"), EAlign::Centre);
				Y += 30.f;
			}
		}
	}
	DrawSkills(Sim);
	Next(FString::Printf(TEXT("Carry on (%s)"), *KeyName("Character")), 870.f);
}

void ACollapseHUD::DrawShop(const collapse::Simulation& Sim)
{
	const float Left = Wide * 0.5f - 800.f;
	Numbers.Reset();
	Backdrop();
	Write(TEXT("What else he has"), Wide * 0.5f, 90.f, "Large", Colour("Title"), EAlign::Centre);
	Write(FString::Printf(TEXT("%d gold"), Sim.Purse.Gold), Wide * 0.5f - 30.f, 180.f, "Menu", Colour("Gold"), EAlign::Right);
	Write(FString::Printf(TEXT("%d gems"), Sim.Purse.Gems), Wide * 0.5f + 30.f, 180.f, "Menu", Colour("Gems"));
	int32 Over = -1;
	FString About;
	for (int32 I = 0; I < static_cast<int32>(Sim.KeeperHas.size()); ++I)
	{
		const int32 Which = Sim.KeeperHas[I];
		const collapse::ItemDef& Item = Sim.Rules.Gear.Items[Which];
		const float Y = 280.f + 66.f * static_cast<float>(I);
		const bool bCan = Sim.CanBuyFromKeeper(Which);
		const bool bOver = IsUnderCursor(Left, Y, 860.f, 58.f);
		Box(Left, Y, 860.f, 58.f, bCan && bOver ? FLinearColor(1.f, 0.75f, 0.35f, 0.16f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
		Hot(HotShop + I, Left, Y, 860.f, 58.f);
		ItemPicture(Item, Left + 6.f, Y + 3.f, 52.f);
		Write(FString::Printf(TEXT("%d   %s"), I + 1, *CollapseStyle::ToFString(Item.Label)), Left + 70.f, Y + 11.f, "Medium", bCan ? Colour("Text") : Colour("Dim"));
		const bool bFull = Item.Gives > 0.f && Sim.Sheet().PotionCount(Sim.Rules, Item.Slot) >= Tune->Whole("Items", "Potions", "Most");
		Write(bFull ? FString(TEXT("full")) : FString::Printf(TEXT("%d gold"), Sim.Cost(Sim.Rules.Gear.GoldPrice(Which))), Left + 845.f, Y + 11.f, "Medium", bCan ? Colour("Gold") : Colour("Dim"), EAlign::Right);
		if (bOver)
		{
			Over = Which;
			About = FString::Printf(TEXT("You have %d of these"), Item.Gives > 0.f ? Sim.Sheet().Potions[Which] : 0);
		}
	}
	const float Down = 320.f + 66.f * static_cast<float>(Sim.KeeperHas.size());
	Write(TEXT("Your bag"), Left, Down, "Medium", Colour("Gold"));
	Write(TEXT("Click something to sell it"), Left + 140.f, Down + 6.f, "Small", Colour("Dim"));
	if (const int32 Which = DrawBag(Sim, Left, Down + 50.f, 9); Which >= 0)
	{
		Over = Sim.Sheet().Bag[Which];
		About = FString::Printf(TEXT("He will give you %d gold for it"), Sim.SellPrice(Over));
	}
	if (Over >= 0)
	{
		ItemCard(Sim, Sim.Rules.Gear.Items[Over], Left + 930.f, 280.f, 670.f, About, Colour("Gold"));
	}
	Next(FString::Printf(TEXT("Done (%s)"), *KeyName("Dig")), High - 90.f);
}

void ACollapseHUD::DrawEnd(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const bool bWon = Sim.State == collapse::Phase::Won;
	Numbers.Reset();
	Backdrop();
	Write(bWon ? TEXT("You escaped!") : Sim.TimeLeft <= 0.f ? TEXT("Buried") : TEXT("You died"), Middle, 300.f, "Title", bWon ? Colour("Exit") : Colour("Warning"), EAlign::Centre);
	Write(bWon ? FString(TEXT("All ten floors cleared.")) : CollapseStyle::ToFString(Sim.LostReason), Middle, 440.f, "Medium", Colour("Text"), EAlign::Centre);
	Write(FString::Printf(TEXT("Floor %d    Level %d    %d kills    %d gold earned"), Sim.Plan.Number, Sim.Sheet().Level, Sim.Kills, Sim.Purse.GoldEarned),
		Middle, 510.f, "Medium", Colour("Dim"), EAlign::Centre);
	Next(FString::Printf(TEXT("Back to the start screen (%s)"), *KeyName("Confirm")), 660.f);
}
