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
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"
#include "Party/CollapseSteam.h"
#include "Party/CollapseParty.h"
#include "Rendering/SlateRenderer.h"
#include "UI/CollapseMenu.h"

namespace
{
	/** 1, 2.4 or 12: no more digits than are worth reading. */
	/** "1 gem", "2 gems". */
	FString HowMany(int32 Number, const TCHAR* What)
	{
		return FString::Printf(TEXT("%d %s%s"), Number, What, Number == 1 ? TEXT("") : TEXT("s"));
	}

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
	const bool bBig = FCStringAnsi::Strcmp(Size, "Large") == 0 || FCStringAnsi::Strcmp(Size, "Title") == 0 || FCStringAnsi::Strcmp(Size, "Menu") == 0
		|| FCStringAnsi::Strcmp(Size, "Heading") == 0 || FCStringAnsi::Strcmp(Size, "Level") == 0;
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
	const float Full = W * FMath::Clamp(Share, 0.f, 1.f);
	const FLinearColor Rim = Colour("Bronze");
	Box(X - 3.f, Y - 3.f, W + 6.f, H + 6.f, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Box(X - 2.f, Y - 2.f, W + 4.f, 1.f, Rim * FLinearColor(1.f, 1.f, 1.f, 0.7f));
	Box(X - 2.f, Y + H + 1.f, W + 4.f, 1.f, Rim * FLinearColor(0.5f, 0.5f, 0.5f, 0.7f));
	Box(X, Y, W, H, FLinearColor(0.02f, 0.017f, 0.014f, 0.9f));
	Box(X, Y, Full, H, Tint);
	// Rounded, by the light on it.
	Box(X, Y, Full, H * 0.4f, FLinearColor(1.f, 1.f, 1.f, 0.16f));
	Box(X, Y + H * 0.72f, Full, H * 0.28f, FLinearColor(0.f, 0.f, 0.f, 0.28f));
}

void ACollapseHUD::Backdrop()
{
	FLinearColor Panel = Colour("Panel");
	Panel.A = Tune->Number("UI", "Colours", "PanelOpacity");
	Box(0.f, 0.f, Wide, High, Panel);
}

void ACollapseHUD::Panel(float X, float Y, float W, float H, const FLinearColor& Edge)
{
	// A socket sunk into the stone, with a rim in whatever colour it is worth.
	const float Corner = FMath::Clamp(FMath::Min(W, H) * 0.16f, 6.f, 14.f);
	Stretch("Slot", X - 3.f, Y - 3.f, W + 6.f, H + 6.f, Corner, 20.f, FLinearColor::White);
	Stretch("Rim", X - 3.f, Y - 3.f, W + 6.f, H + 6.f, Corner, 20.f, Edge);
}

void ACollapseHUD::Slab(float X, float Y, float W, float H)
{
	Stretch("Panel", X, Y, W, H, FMath::Min(34.f, FMath::Min(W, H) * 0.45f), 52.f, FLinearColor::White);
}

void ACollapseHUD::Sign(const char* Name, float X, float Y, float W, float H, const FLinearColor& Tint)
{
	if (UTexture2D* Drawn = CollapseStyle::Picture(FString(TEXT("UI_")) + UTF8_TO_TCHAR(Name)))
	{
		DrawTexture(Drawn, X * U, Y * U, W * U, H * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
	}
}

void ACollapseHUD::Stretch(const char* Name, float X, float Y, float W, float H, float Corner, float CornerPixels, const FLinearColor& Tint)
{
	UTexture2D* Drawn = CollapseStyle::Picture(FString(TEXT("UI_")) + UTF8_TO_TCHAR(Name));
	if (!Drawn)
	{
		Box(X, Y, W, H, FLinearColor(0.f, 0.f, 0.f, 0.9f));
		return;
	}
	// In whole pixels, so that there is no seam between the nine pieces.
	const float Part = CornerPixels / static_cast<float>(Drawn->GetSizeX());
	const float Round = FMath::Max(1.f, FMath::RoundToFloat(Corner * U));
	const float AtX[4] = {FMath::RoundToFloat(X * U), FMath::RoundToFloat(X * U) + Round, FMath::RoundToFloat((X + W) * U) - Round, FMath::RoundToFloat((X + W) * U)};
	const float AtY[4] = {FMath::RoundToFloat(Y * U), FMath::RoundToFloat(Y * U) + Round, FMath::RoundToFloat((Y + H) * U) - Round, FMath::RoundToFloat((Y + H) * U)};
	const float From[4] = {0.f, Part, 1.f - Part, 1.f};
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 3; ++Column)
		{
			const float Across = AtX[Column + 1] - AtX[Column];
			const float Down = AtY[Row + 1] - AtY[Row];
			if (Across > 0.f && Down > 0.f)
			{
				DrawTexture(Drawn, AtX[Column], AtY[Row], Across, Down, From[Column], From[Row], From[Column + 1] - From[Column], From[Row + 1] - From[Row], Tint, BLEND_Translucent);
			}
		}
	}
}

void ACollapseHUD::Shine(const TCHAR* Name, float X, float Y, float W, float H, const FLinearColor& Tint)
{
	if (UTexture2D* Light = CollapseStyle::Picture(Name))
	{
		DrawTexture(Light, (X - W * 0.5f) * U, (Y - H * 0.5f) * U, W * U, H * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Additive);
	}
}

void ACollapseHUD::Section(const FString& Text, float X, float Y, float W)
{
	Write(Text, X + W * 0.5f, Y, "Heading", Colour("Title"), EAlign::Centre);
	Sign("Line", X, Y + Tune->Number("UI", "Text", "Heading") + 1.f, W, 16.f, Colour("Bronze"));
}

float ACollapseHUD::Pulse() const
{
	return 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.5f);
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

FString ACollapseHUD::WeaponSort(const collapse::Simulation& Sim, const collapse::ItemDef& Item)
{
	if (Item.Weapon < 0)
	{
		return FString();
	}
	const collapse::WeaponKind Kind = Sim.Rules.Gear.Weapons[Item.Weapon].Kind;
	return Kind == collapse::WeaponKind::Bow ? TEXT("Ranged weapon") : Kind == collapse::WeaponKind::Staff ? TEXT("Magic weapon") : TEXT("Melee weapon");
}

/** What being improved so many times does for something. */
FString ACollapseHUD::HonesTo(const collapse::Simulation& Sim, const collapse::ItemDef& Item, int32 Times)
{
	return Item.Weapon >= 0 ? FString::Printf(TEXT("+%.0f%% damage"), Sim.Rules.Gear.HoneDamage * 100.f * static_cast<float>(Times))
		: FString::Printf(TEXT("+%d %s"), Times, UTF8_TO_TCHAR(collapse::AttributeName(Item.Best())));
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
		Lines.Add({Item.Scroll ? FString::Printf(TEXT("Casts %s once"), *Name) : FString::Printf(TEXT("Teaches you %s. Takes %d Intelligence."), *Name, Spell.Intelligence), Plainly});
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
	const int32 Which = static_cast<int32>(&Item - Sim.Rules.Gear.Items.data());
	if (const int32 Better = Which < static_cast<int32>(Sim.Sheet().Honed.size()) ? Sim.Sheet().Honed[Which] : 0; Better > 0)
	{
		Lines.Add({FString::Printf(TEXT("Improved %s by Dave: %s"), Better == 1 ? TEXT("once") : Better == 2 ? TEXT("twice") : *FString::Printf(TEXT("%d times"), Better), *HonesTo(Sim, Item, Better)), Colour("Gems")});
	}
	if (Item.Weapon >= 0)
	{
		const collapse::WeaponDef& Weapon = Sim.Rules.Gear.Weapons[Item.Weapon];
		const FString Kind = Weapon.Kind == collapse::WeaponKind::Bow ? TEXT("Goes by Dexterity.") : Weapon.Kind == collapse::WeaponKind::Staff ? TEXT("Goes by Intelligence.") : TEXT("Goes by Strength.");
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
		if (Item.Slot == collapse::ItemSlot::HealthPotion && Sim.Rules.Gear.AtOnce < 1.f)
		{
			Lines.Add({FString::Printf(TEXT("%.0f%% of that at once, and the rest over %.0f seconds"), Sim.Rules.Gear.AtOnce * 100.f, Sim.Rules.Gear.RestOver), Plainly});
		}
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

float ACollapseHUD::ItemCard(const collapse::Simulation& Sim, const collapse::ItemDef& Item, float X, float Y, float W, const FString& More, const FLinearColor& MoreTint, int32 Sells)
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
	const int32 Own = Rows.Num(); // and below these, how it compares
	for (const FItemLine& Line : Sells < -1 ? TArray<FItemLine>() : Changes(Sim, Item))
	{
		for (const FString& Part : Wrap(Line.Text, Inside, "Small"))
		{
			Rows.Add({Part, Line.Tint});
		}
	}
	const float Apart = Rows.Num() > Own ? 16.f : 0.f;
	const int32 Last = Rows.Num();
	for (const FString& Part : More.IsEmpty() ? TArray<FString>() : Wrap(More, Inside, "Small"))
	{
		Rows.Add({Part, MoreTint});
	}
	const TArray<FString> Name = Wrap(CollapseStyle::ToFString(Item.Label), Inside, "Medium");
	const FString Sort = WeaponSort(Sim, Item);
	const float Tall = FMath::Max(150.f, (Sort.IsEmpty() ? 50.f : 77.f) + 34.f * static_cast<float>(Name.Num()) + 27.f * static_cast<float>(Rows.Num()) + Apart * (Last < Rows.Num() ? 2.f : 1.f));
	// Kept on the screen, wherever it was asked for.
	Y = FMath::Clamp(Y, 10.f, High - Tall - 10.f);
	const FLinearColor Tint = Colour(collapse::TierName(Item.Rank));
	Panel(X, Y, W, Tall, Tint);
	Shine(TEXT("Soft"), X + 76.f, Y + 76.f, 230.f, 230.f, Tint * 0.22f);
	ItemPicture(Item, X + 10.f, Y + 10.f, 130.f);
	const FString Kind = Item.Spell >= 0 ? (Item.Scroll ? TEXT("Scroll") : TEXT("Book")) : Item.Gives > 0.f ? TEXT("Potion") : CollapseStyle::ToFString(collapse::SlotName(Item.Slot));
	float At = Y + 10.f;
	Write(CollapseStyle::ToFString(collapse::TierName(Item.Rank)) + (Sort.IsEmpty() ? TEXT(" ") + Kind : FString()), X + 160.f, At, "Small", Tint);
	if (Sells >= 0)
	{
		const FString Price = FString::Printf(TEXT("sells for %d"), Sells);
		Write(Price, X + W - 14.f, At + 3.f, "Tiny", Colour("Gold"), EAlign::Right);
		Sign("Coin", X + W - 40.f - WidthOf(Price, "Tiny"), At + 3.f, 20.f, 20.f);
	}
	At += 27.f;
	for (const FString& Part : Name)
	{
		Write(Part, X + 160.f, At, "Medium", Tint);
		At += 34.f;
	}
	if (!Sort.IsEmpty())
	{
		Write(Sort, X + 160.f, At, "Small", Colour("Title"));
		At += 27.f;
	}
	At += 3.f;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FItemLine& Row = Rows[I];
		if (Apart > 0.f && (I == Own || I == Last))
		{
			Box(X + 160.f, At + Apart * 0.5f, W - 180.f, 1.5f, Colour("Empty"));
			At += Apart;
		}
		Write(Row.Text, X + 160.f, At, "Small", Row.Tint);
		At += 27.f;
	}
	return Tall;
}

bool ACollapseHUD::ItemSquare(const collapse::Simulation& Sim, int32 Item, float X, float Y, float Size, int32 Id)
{
	const bool bOver = IsUnderCursor(X, Y, Size, Size);
	const collapse::ItemDef* What = Item >= 0 ? &Sim.Rules.Gear.Items[Item] : nullptr;
	Panel(X, Y, Size, Size, bOver && What ? Colour("Text") : What ? Colour(collapse::TierName(What->Rank)) : Colour("Empty"));
	if (What)
	{
		Shine(TEXT("Soft"), X + Size * 0.5f, Y + Size * 0.5f, Size * 0.94f, Size * 0.94f, Colour(collapse::TierName(What->Rank)) * (bOver ? 0.55f : 0.28f));
		ItemPicture(*What, X + Size * 0.05f, Y + Size * 0.05f, Size * 0.9f);
		const std::vector<int>& Honed = Sim.Sheet().Honed;
		if (Item < static_cast<int32>(Honed.size()) && Honed[Item] > 0 && (Id >= HotWeapon || (bAnvil && Id < 0)))
		{
			const FString Plus = FString::Printf(TEXT("+%d"), Honed[Item]);
			Box(X + 3.f, Y + 3.f, WidthOf(Plus, "Small") + 8.f, 24.f, FLinearColor(0.f, 0.f, 0.f, 0.8f));
			Write(Plus, X + 7.f, Y + 1.f, "Small", Colour("Gems"));
		}
		if (bAnvil && Id >= HotWeapon)
		{
			// What is on the anvil already, and what is no use with it.
			const std::vector<int>& On = Sim.Anvil;
			const bool bOn = std::find(On.begin(), On.end(), Item) != On.end();
			if (bOn)
			{
				const float Beat = 0.35f + 0.35f * Pulse();
				Shine(TEXT("Soft"), X + Size * 0.5f, Y + Size * 0.5f, Size * 1.7f, Size * 1.7f, FLinearColor(1.f, 0.42f, 0.10f) * Beat);
			}
			else if (!Sim.Workable(Item) || On.size() >= 3 || (On.size() == 2 && Sim.Rules.Gear.Items[On[0]].Rank != What->Rank))
			{
				Box(X, Y, Size, Size, FLinearColor(0.f, 0.f, 0.f, 0.62f));
			}
		}
	}
	if (Id >= 0)
	{
		Hot(Id, X, Y, Size, Size); // empty ones too: something can be dropped there
	}
	return bOver && What;
}

int32 ACollapseHUD::DrawBag(const collapse::Simulation& Sim, float X, float Y, float W, float H, bool bSelling)
{
	const std::vector<int>& Bag = Sim.Sheet().Bag;
	const int32 Count = static_cast<int32>(Bag.size());
	// As big as will fit, with some squares to spare.
	int32 Across = 5;
	while (Across < 12 && Across * FMath::FloorToInt32(H / (W / static_cast<float>(Across))) <= Count)
	{
		++Across;
	}
	const float Step = W / static_cast<float>(Across);
	const int32 Down = FMath::FloorToInt32(H / Step);
	const float Size = Step - 8.f;
	int32 Over = -1;
	for (int32 I = 0; I < Across * Down; ++I)
	{
		const float Left = X + Step * static_cast<float>(I % Across);
		const float Top = Y + Step * static_cast<float>(I / Across);
		if (ItemSquare(Sim, I < Count ? Bag[I] : -1, Left, Top, Size, HotBag + I))
		{
			Over = I;
		}
		if (bSelling && I < Count)
		{
			PriceTag(Sim.SellPrice(Bag[I]), Left, Top, Size);
		}
	}
	return Over;
}

void ACollapseHUD::PriceTag(int32 Gold, float X, float Y, float Size)
{
	const FString Price = FString::FromInt(Gold);
	const float W = WidthOf(Price, "Small") + 30.f;
	Box(X + Size - W, Y + Size - 25.f, W, 25.f, FLinearColor(0.f, 0.f, 0.f, 0.82f));
	Sign("Coin", X + Size - W + 3.f, Y + Size - 22.f, 19.f, 19.f);
	Write(Price, X + Size - 5.f, Y + Size - 27.f, "Small", Colour("Gold"), EAlign::Right);
}

FString ACollapseHUD::Beyond(const collapse::Simulation& Sim, int32 Item) const
{
	const collapse::ItemDef& Book = Sim.Rules.Gear.Items[Item];
	if (Book.Spell < 0 || Book.Scroll || Sim.Sheet().CanLearn(Sim.Rules, Item))
	{
		return FString();
	}
	return FString::Printf(TEXT("Beyond you. It takes %d Intelligence, and you have %d."), Sim.Rules.Spells[Book.Spell].Intelligence, Sim.Sheet().Get(collapse::Attribute::Intelligence));
}

void ACollapseHUD::Differences(const collapse::HeroSheet& Now, const collapse::HeroSheet& Then, bool bAll, TArray<FItemLine>& Lines) const
{
	// Finer than usual, because one point of something does not always come to much.
	const auto Fine = [](float Value) { return FMath::Abs(Value) >= 10.f ? Neat(Value) : FString::Printf(TEXT("%.2f"), Value).Replace(TEXT(".00"), TEXT("")); };
	const auto Change = [&](float Was, float Is, const TCHAR* What, bool bLess = false)
	{
		if (bAll ? Fine(Was) != Fine(Is) : Neat(Was) != Neat(Is))
		{
			const auto Say = [&](float Value) { return bAll ? Fine(Value) : Neat(Value); };
			Lines.Add({FString::Printf(TEXT("%s%s %s (%s to %s)"), Is > Was ? TEXT("+") : TEXT("-"), *Say(FMath::Abs(Is - Was)), What, *Say(Was), *Say(Is)), (Is > Was) != bLess ? Colour("Heal") : Colour("Health")});
		}
	};
	Change(Now.Now.Damage / FMath::Max(0.05f, Now.Now.Interval), Then.Now.Damage / FMath::Max(0.05f, Then.Now.Interval), TEXT("damage a second"));
	Change(Now.Now.Health, Then.Now.Health, TEXT("health"));
	Change(Now.MaxMana, Then.MaxMana, TEXT("mana"));
	if (bAll)
	{
		Change(Now.Digging, Then.Digging, TEXT("digging"));
		Change(Now.HealthBack, Then.HealthBack, TEXT("health back a second"));
		Change(Now.ManaBack, Then.ManaBack, TEXT("mana back a second"));
		Change(Now.PotionWait[0], Then.PotionWait[0], TEXT("seconds between health potions"), true);
		Change(Now.PotionWait[1], Then.PotionWait[1], TEXT("seconds between mana potions"), true);
		Change(static_cast<float>(Now.PotionCharges), static_cast<float>(Then.PotionCharges), TEXT("potions in a row"));
		Change(Now.MaxSprint, Then.MaxSprint, TEXT("seconds of running"));
		Change(Now.JumpCost, Then.JumpCost, TEXT("stamina for a jump"), true);
	}
}

void ACollapseHUD::DrawStatNote(const collapse::Simulation& Sim, float X, float Y, float W)
{
	for (int32 Stat = 0; Stat < collapse::AttributeCount && !Sim.CanChooseClass(); ++Stat)
	{
		if (!IsUnderCursor(X, Y + 56.f + 78.f * static_cast<float>(Stat), W, 70.f))
		{
			continue;
		}
		const char* const Name = collapse::AttributeName(Stat);
		TArray<FItemLine> Lines;
		Lines.Add({CollapseStyle::Text(*Tune, "UI", "StatAbout", Name), Colour("Text")});
		Lines.Add({TEXT("One more point:"), Colour("Title")});
		const collapse::HeroSheet& Now = Sim.Sheet();
		collapse::HeroSheet Then = Now;
		++Then.Points[Stat];
		Then.Refresh(*Tune, Sim.Rules);
		Differences(Now, Then, true, Lines);
		for (const auto& [Takes, Spell] : Sim.Rules.Classes[Now.Class].Learns)
		{
			// What a mage works out next.
			if (Stat == static_cast<int32>(collapse::Attribute::Intelligence) && !Now.Known[Spell])
			{
				Lines.Add({FString::Printf(TEXT("At %d of your own you work out %s"), Takes, *CollapseStyle::ToFString(Sim.Rules.Spells[Spell].Label)), Colour("Mana")});
				break;
			}
		}
		DrawSkillNote(Name, Lines, Colour("Gold"), X + W + 24.f);
	}
}

TArray<ACollapseHUD::FItemLine> ACollapseHUD::Changes(const collapse::Simulation& Sim, const collapse::ItemDef& Item) const
{
	TArray<FItemLine> Lines;
	const collapse::GearRules& Gear = Sim.Rules.Gear;
	collapse::HeroSheet Now = Sim.Sheet();
	const int32 Which = static_cast<int32>(&Item - Gear.Items.data());
	if (Item.Spell >= 0 || Item.Gives > 0.f || std::find(Now.Worn, Now.Worn + collapse::WornPlaces, Which) != Now.Worn + collapse::WornPlaces || (Item.Weapon >= 0 && Now.Weapons[Now.Held] == Item.Weapon))
	{
		return Lines;
	}
	int Old = -1;
	const collapse::HeroSheet Then = Now.Wearing(*Tune, Sim.Rules, Which, Old);
	Now.Empty = false;
	Now.Refresh(*Tune, Sim.Rules);
	const FLinearColor Better = Colour("Heal");
	const FLinearColor Worse = Colour("Health");
	Lines.Add({Old >= 0 ? TEXT("Compared with ") + CollapseStyle::ToFString(Gear.Items[Old].Label) + TEXT(":") : Item.Weapon >= 0 ? FString(TEXT("Compared with your bare hands:")) : FString(TEXT("You have nothing on there. This would give you:")), Colour("Title")});
	Differences(Now, Then, false, Lines);
	for (const bool bUp : {true, false})
	{
		// All that goes up on one line, and all that goes down on another.
		FString Points;
		for (int32 I = 0; I < collapse::AttributeCount; ++I)
		{
			const int32 More = Then.Extra[I] - Now.Extra[I];
			if (More != 0 && (More > 0) == bUp)
			{
				Points += FString::Printf(TEXT("%s%+d %s"), Points.IsEmpty() ? TEXT("") : TEXT(", "), More, UTF8_TO_TCHAR(collapse::AttributeName(I)));
			}
		}
		if (!Points.IsEmpty())
		{
			Lines.Add({Points, bUp ? Better : Worse});
		}
	}
	if (Now.HeldKind(Sim.Rules) != Then.HeldKind(Sim.Rules) && Old >= 0)
	{
		Lines.Add({FString::Printf(TEXT("%s, not a %s"), *WeaponSort(Sim, Item), *WeaponSort(Sim, Gear.Items[Old]).ToLower()), Colour("Text")});
	}
	for (int32 I = 0; I < UE_ARRAY_COUNT(Gear.Skills); ++I)
	{
		const collapse::ItemSkill Skill = static_cast<collapse::ItemSkill>(I);
		if (Now.Can(Skill) && !Then.Can(Skill))
		{
			Lines.Add({TEXT("You lose ") + CollapseStyle::ToFString(Gear.Skills[I].Label), Worse});
		}
	}
	if (Lines.Num() == 1)
	{
		Lines.Add({TEXT("No difference, apart from the look"), Colour("Dim")});
	}
	return Lines;
}

void ACollapseHUD::DrawPoints(const collapse::Simulation& Sim, float X, float Y, float W)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Beat = Pulse();
	if (Sim.CanChooseClass())
	{
		const bool bFour = Sim.CanBrawl(); // and that takes some squeezing in
		Section(bFour ? TEXT("Choose your class, for good") : TEXT("Choose your class"), X, Y, W);
		if (!bFour)
		{
			Write(TEXT("This is for good"), X + W * 0.5f, Y + 52.f, "Small", Colour("Dim"), EAlign::Centre);
		}
		for (int32 I = 1; I < static_cast<int32>(Sim.Rules.Classes.size()); ++I)
		{
			const collapse::ClassDef& Job = Sim.Rules.Classes[I];
			if (Job.Secret && !(I == Sim.Rules.Brawler && Sim.CanBrawl()))
			{
				continue;
			}
			const float Tall = bFour ? 162.f : 196.f;
			const float Top = Y + (bFour ? 60.f : 92.f) + (Tall + (bFour ? 4.f : 14.f)) * static_cast<float>(I - 1);
			const bool bOver = IsUnderCursor(X, Top, W, Tall);
			Panel(X, Top, W, Tall, bOver ? Colour("Gold") : Colour("Bronze"));
			if (bOver)
			{
				Shine(TEXT("Soft"), X + 74.f, Top + 74.f, 260.f, 260.f, Colour("Gold") * 0.35f);
			}
			Hot(HotStat + I - 1, X, Top, W, Tall);
			Sign("Medal", X + 14.f, Top + 14.f, 116.f, 116.f);
			Icon(CollapseStyle::Text(*Tune, "UI", "ClassPictures", Job.Id.c_str()), X + 34.f, Top + 34.f, 76.f);
			FString Bonus;
			for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
			{
				if (Job.Bonus[Stat] > 0)
				{
					Bonus += FString::Printf(TEXT("%s+%d %s"), Bonus.IsEmpty() ? TEXT("") : TEXT(", "), Job.Bonus[Stat], UTF8_TO_TCHAR(collapse::AttributeName(Stat)));
				}
			}
			float Line = Top + 16.f;
			Write(CollapseStyle::ToFString(Job.Label), X + 146.f, Line, "Heading", bOver ? Colour("Gold") : Colour("Title"));
			Line += 42.f;
			TArray<FItemLine> Rows;
			Rows.Add({Bonus, Colour("Xp")});
			Rows.Add({CollapseStyle::ToFString(Job.About), Colour("Text")});
			if (Job.Fists > 0.f)
			{
				Rows.Add({FString::Printf(TEXT("Bare hands do %s for each point of Strength"), *Neat(Job.Fists)), Colour("Heal")});
			}
			if (Job.Gift >= 0)
			{
				Rows.Add({TEXT("Comes with a ") + CollapseStyle::ToFString(Sim.Rules.Gear.Items[Job.Gift].Label), Colour("Heal")});
			}
			for (const FItemLine& Row : Rows)
			{
				for (const FString& Part : Wrap(Row.Text, W - 162.f, "Small"))
				{
					Write(Part, X + 146.f, Line, "Small", Row.Tint);
					Line += 25.f;
				}
			}
		}
		return;
	}
	const bool bCan = Sheet.Unspent > 0;
	if (bCan)
	{
		// The first thing to see on the whole screen.
		Shine(TEXT("Soft"), X + W * 0.5f, Y + 20.f, W * 1.1f, 130.f, Colour("Gold") * (0.16f + 0.20f * Beat));
		Write(FString::Printf(TEXT("%d %s to spend"), Sheet.Unspent, Sheet.Unspent == 1 ? TEXT("point") : TEXT("points")), X + W * 0.5f, Y, "Heading", FMath::Lerp(Colour("Gold"), Colour("Text"), 0.5f * Beat), EAlign::Centre);
		Sign("Line", X, Y + Tune->Number("UI", "Text", "Heading") + 1.f, W, 16.f, Colour("Gold"));
	}
	else
	{
		Section(TEXT("Attributes"), X, Y, W);
	}
	const FString Does[collapse::AttributeCount] = {
		FString::Printf(TEXT("%s in %d %s, %.2f health a second"), Sheet.Get(collapse::Attribute::Strength) >= Tune->Whole("Gameplay", "Digging", "TwoTilesAt") ? TEXT("Two tiles") : TEXT("A tile"), Sim.HitsToBreak(), Sim.HitsToBreak() == 1 ? TEXT("hit") : TEXT("hits"), Sheet.HealthBack),
		Sheet.PotionCharges > 1 ? FString::Printf(TEXT("%.0f health, %d potions, %.0f s each"), Sheet.Now.Health, Sheet.PotionCharges, Sheet.PotionWait[0])
			: FString::Printf(TEXT("%.0f health, a potion every %.0f s"), Sheet.Now.Health, Sheet.PotionWait[0]),
		FString::Printf(TEXT("%.0f mana, %.1f a second, potion %.0f s"), Sheet.MaxMana, Sheet.ManaBack, Sheet.PotionWait[1]),
		FString::Printf(TEXT("Runs %.1f s, jumps %d times, sells at %.0f%%"), Sheet.MaxSprint, FMath::FloorToInt32(Sheet.MaxSprint / FMath::Max(0.01f, Sheet.JumpCost)), Sim.SellShare() * 100.f)};
	for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
	{
		const float Top = Y + 56.f + 78.f * static_cast<float>(Stat);
		const float Tall = 70.f;
		// In the tutorial there is only one of them to click at a time.
		const bool bThis = bCan && (!Sim.InLesson() || collapse::Simulation::StatOf(Sim.Lessons[Sim.Lesson].Goal) == Stat);
		const bool bOver = bThis && IsUnderCursor(X, Top, W, Tall);
		Box(X + 36.f, Top + 3.f, W - 36.f, Tall - 6.f, bOver ? FLinearColor(1.f, 0.75f, 0.35f, 0.18f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
		Box(X + 36.f, Top + Tall - 4.f, W - 36.f, 1.f, Colour("Bronze") * FLinearColor(1.f, 1.f, 1.f, 0.5f));
		Sign("Medal", X, Top, Tall, Tall);
		Sign(collapse::AttributeName(Stat), X + 16.f, Top + 16.f, Tall - 32.f, Tall - 32.f);
		const float Right = bCan ? X + W - 62.f : X + W - 14.f;
		if (bThis)
		{
			Hot(HotStat + Stat, X, Top, W, Tall);
			const float Grow = bOver ? 4.f : 2.f * Beat;
			Shine(TEXT("Soft"), X + W - 30.f, Top + Tall * 0.5f, 110.f, 110.f, Colour("Gold") * (0.15f + 0.35f * Beat));
			Sign("Plus", X + W - 52.f - Grow, Top + Tall * 0.5f - 22.f - Grow, 44.f + 2.f * Grow, 44.f + 2.f * Grow);
		}
		Write(UTF8_TO_TCHAR(collapse::AttributeName(Stat)), X + Tall + 12.f, Top + 5.f, "Medium", Colour("Text"));
		Write(FString::FromInt(Sheet.Get(static_cast<collapse::Attribute>(Stat))), Right, Top + 1.f, "Heading", Colour("Gold"), EAlign::Right);
		Write(Does[Stat], X + Tall + 12.f, Top + 41.f, "Tiny", Colour("Dim"));
	}
}

void ACollapseHUD::DrawSkills(const collapse::Simulation& Sim, float X, float Y, float W)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::SkillRules& All = Sim.Rules.Skills;
	float Top = Y + 52.f;
	int32 Over = -1;
	// All of them have to fit, however many there are.
	const int32 Many = static_cast<int32>(std::count_if(Sheet.Skills.begin(), Sheet.Skills.end(), [](const collapse::SkillProgress& Own) { return Own.Level > 0; })) + (Sheet.Punched >= All.BareShows ? 1 : 0);
	const float Step = Many > 5 ? 200.f / static_cast<float>(Many) : 35.f;
	for (int32 I = 0; I < static_cast<int32>(Sheet.Skills.size()); ++I)
	{
		const collapse::SkillProgress& Own = Sheet.Skills[I];
		if (Own.Level <= 0)
		{
			continue; // only once it has been learnt, so that nobody goes looking for it
		}
		const collapse::SkillDef& Skill = All.All[I];
		const int32 Needed = All.KillsFor(Own.Level);
		const FLinearColor Tint = CollapseStyle::Colour(*Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour");
		if (IsUnderCursor(X, Top, W, Step - 1.f))
		{
			Over = I;
			Box(X, Top, W, Step - 1.f, FLinearColor(1.f, 1.f, 1.f, 0.07f));
		}
		Write(CollapseStyle::ToFString(Needed > 0 ? Skill.Name(Sheet.HeldKind(Sim.Rules)) : Skill.Final), X + 14.f, Top - (35.f - Step) * 0.4f, "Small", Tint);
		Write(FString::Printf(TEXT("level %d"), Own.Level), X + W - 14.f, Top - (35.f - Step) * 0.4f, "Small", Colour("Text"), EAlign::Right);
		Bar(X + 14.f, Top + Step - (Many > 5 ? 4.f : 7.f), W - 28.f, 2.f, Needed > 0 ? static_cast<float>(Own.Kills) / static_cast<float>(Needed) : 1.f, Tint);
		Top += Step;
	}
	const bool bBrawler = Sim.Rules.Classes[Sheet.Class].Fists > 0.f;
	bool bBare = false;
	if (Sheet.Punched >= All.BareShows)
	{
		bBare = IsUnderCursor(X, Top, W, Step - 1.f);
		if (bBare)
		{
			Box(X, Top, W, Step - 1.f, FLinearColor(1.f, 1.f, 1.f, 0.07f));
		}
		if (Sim.CanBrawl())
		{
			// An offer, for as long as they like.
			Shine(TEXT("Soft"), X + W * 0.5f, Top + Step * 0.5f, W * 1.1f, 90.f, Colour("Gold") * (0.12f + 0.16f * Pulse()));
			Hot(HotBrawl, X, Top, W, Step - 1.f);
		}
		const FString Named = CollapseStyle::ToFString(bBrawler ? Sim.Rules.Classes[Sheet.Class].Label : All.BareLabel);
		const bool bAsking = GetWorld()->GetAuthGameMode<ACollapseGameMode>()->IsAsking();
		Write(!Sim.CanBrawl() ? Named : bAsking ? FString(TEXT("Sure? Click again")) : TEXT("Become a ") + CollapseStyle::ToFString(Sim.Rules.Classes[Sim.Rules.Brawler].Label), X + 14.f, Top - (35.f - Step) * 0.4f, "Small", Colour(Sim.CanBrawl() ? "Gold" : "Health"));
		Write(FString::Printf(TEXT("level %d"), Sheet.Punched), X + W - 14.f, Top - (35.f - Step) * 0.4f, "Small", Colour("Text"), EAlign::Right);
		Bar(X + 14.f, Top + Step - (Many > 5 ? 4.f : 7.f), W - 28.f, 2.f, 1.f, Colour("Health"));
		Top += Step;
	}
	if (Top > Y + 53.f)
	{
		Section(TEXT("Skills"), X, Y, W);
	}
	if (Over < 0 && !bBare)
	{
		return;
	}
	// What it does, and then what somebody thought of it.
	TArray<FItemLine> Lines;
	if (bBare)
	{
		Lines.Add({FString::Printf(TEXT("%s damage a hit with nothing in your hands"), *Neat(Sheet.WeaponDamage(Sim.Rules, Sim.Rules.Gear.Fists))), Colour("Text")});
		if (bBrawler)
		{
			Lines.Add({FString::Printf(TEXT("%s for every point of Strength"), *Neat(Sim.Rules.Classes[Sheet.Class].Fists)), Colour("Text")});
		}
		if (Sim.CanBrawl())
		{
			const collapse::ClassDef& Job = Sim.Rules.Classes[Sim.Rules.Brawler];
			FString Gets;
			for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
			{
				if (Job.Bonus[Stat] > 0)
				{
					Gets += FString::Printf(TEXT("%s+%d %s"), Gets.IsEmpty() ? TEXT("") : TEXT(", "), Job.Bonus[Stat], UTF8_TO_TCHAR(collapse::AttributeName(Stat)));
				}
			}
			int32 Back = 0;
			for (const int Points : Sheet.Spent)
			{
				Back += Points;
			}
			Lines.Add({FString::Printf(TEXT("As a %s: %s, and %s damage for every point of Strength"), *CollapseStyle::ToFString(Job.Label), *Gets, *Neat(Job.Fists)), Colour("Gold")});
			Lines.Add({FString::Printf(TEXT("You get back the %d points you have spent, and stop being %s. For good."), Back, *CollapseStyle::ToFString(collapse::WithA(Sim.Rules.Classes[Sheet.Class].Label))), Colour("Gold")});
		}
		Lines.Add({CollapseStyle::ToFString(bBrawler ? All.BrawlerAbout : All.BareAbout), Colour("Dim")});
		DrawSkillNote(bBrawler ? Sim.Rules.Classes[Sheet.Class].Label : All.BareLabel, Lines, Colour("Health"), X + W + 24.f);
		return;
	}
	const collapse::SkillDef& Skill = All.All[Over];
	const int32 Level = Sheet.Skills[Over].Level;
	const FLinearColor Tint = CollapseStyle::Colour(*Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour");
	Lines.Add({FString::Printf(TEXT("%.0f%% of your usual damage"), Skill.Power * All.Times(Level) * 100.f), Colour("Text")});
	if (All.Look(Level) > 0)
	{
		Lines.Add({FString::Printf(TEXT("Reaches %.0f%% further"), All.ReachPerLook * static_cast<float>(All.Look(Level)) * 100.f), Colour("Text")});
	}
	if (Level >= All.Ultimate)
	{
		const FString Also = Skill.Shape == collapse::SkillShape::Ring ? FString::Printf(TEXT("hits everything within %.1f blocks"), Skill.Size)
			: Skill.Shape == collapse::SkillShape::Line ? FString::Printf(TEXT("goes on for %.1f blocks in front of you"), Skill.Size) : FString::Printf(TEXT("throws %.0f more in all directions ahead"), Skill.Size);
		Lines.Add({FString::Printf(TEXT("Every %.0f seconds it also %s"), All.UltimateEvery, *Also), Colour("Gold")});
	}
	else
	{
		Lines.Add({FString::Printf(TEXT("%s with it for level %d"), *HowMany(All.KillsFor(Level) - Sheet.Skills[Over].Kills, TEXT("more kill")), Level + 1), Colour("Dim")});
	}
	Lines.Add({CollapseStyle::ToFString(Skill.About), Colour("Dim")});
	DrawSkillNote(Level >= All.Ultimate ? Skill.Final : Skill.Name(Sheet.HeldKind(Sim.Rules)), Lines, Tint, X + W + 24.f);
}

/** What goes beside a skill while the mouse is on it. */
void ACollapseHUD::DrawSkillNote(const std::string& Title, const TArray<FItemLine>& Lines, const FLinearColor& Tint, float Left)
{
	TArray<FItemLine> Rows;
	for (const FItemLine& Line : Lines)
	{
		for (const FString& Part : Wrap(Line.Text, 480.f, "Small"))
		{
			Rows.Add({Part, Line.Tint});
		}
	}
	const float Tall = 62.f + 27.f * static_cast<float>(Rows.Num());
	float Line = FMath::Min(static_cast<float>(Mouse.Y) / U - 20.f, High - Tall - 10.f);
	Panel(Left, Line, 520.f, Tall, Tint);
	Write(CollapseStyle::ToFString(Title), Left + 20.f, Line + 10.f, "Medium", Tint);
	Line += 50.f;
	for (const FItemLine& Row : Rows)
	{
		Write(Row.Text, Left + 20.f, Line, "Small", Row.Tint);
		Line += 27.f;
	}
}

/** Something to press, that looks like it. True while the mouse is on it. */
bool ACollapseHUD::Press(const FString& Text, float X, float Y, float W, bool bCan, const FLinearColor& Tint, int32 Id)
{
	const bool bOver = IsUnderCursor(X, Y, W, 58.f);
	if (bCan)
	{
		Shine(TEXT("Soft"), X + W * 0.5f, Y + 29.f, W * 1.25f, 130.f, Tint * (bOver ? 0.55f : 0.18f + 0.14f * Pulse()));
	}
	Panel(X, Y, W, 58.f, bCan ? (bOver ? Colour("Text") : Tint) : Colour("Empty"));
	Write(Text, X + W * 0.5f, Y + 12.f, "Medium", bCan ? (bOver ? Colour("Text") : Tint) : Colour("Dim"), EAlign::Centre);
	Hot(Id, X, Y, W, 58.f);
	return bOver;
}

/** Dave's side of the screen: three places on the anvil, and what can be done with whatever is on them. */
void ACollapseHUD::DrawAnvil(const collapse::Simulation& Sim, float X, float Y, float W, float Tall, int32& Over, FString& About)
{
	const collapse::GearRules& Gear = Sim.Rules.Gear;
	const std::vector<int>& On = Sim.Anvil;
	const int32 Count = static_cast<int32>(On.size());
	const float Middle = X + W * 0.5f;
	const auto Say = [&](const FString& Text, float& At, const FLinearColor& Tint)
	{
		for (const FString& Part : Wrap(Text, W, "Small"))
		{
			Write(Part, Middle, At, "Small", Tint, EAlign::Centre);
			At += 27.f;
		}
	};
	const auto Named = [](collapse::Tier Rank) { return CollapseStyle::ToFString(collapse::TierName(Rank)); };
	Section(TEXT("Dave's anvil"), X, Y + 20.f, W);

	// ---- The three places.
	const float Size = 116.f;
	const float Apart = 44.f;
	const float Row = Y + 92.f;
	Shine(TEXT("Soft"), Middle, Row + Size * 0.5f, W * 1.3f, Size * 2.4f, FLinearColor(1.f, 0.36f, 0.07f) * (0.10f + 0.05f * Pulse() + 0.07f * static_cast<float>(Count)));
	for (int32 I = 0; I < 3; ++I)
	{
		const float At = Middle - Size * 1.5f - Apart + (Size + Apart) * static_cast<float>(I);
		if (ItemSquare(Sim, I < Count ? On[I] : -1, At, Row, Size, -1))
		{
			Over = On[I];
			About = TEXT("Click to take it off the anvil");
		}
		Hot(HotAnvil + I, At, Row, Size, Size);
		if (I > 0)
		{
			Write(TEXT("+"), At - Apart * 0.5f, Row + Size * 0.5f - 24.f, "Menu", Colour(Count == 3 ? "Gold" : "Dim"), EAlign::Centre);
		}
	}
	float At = Row + Size + 26.f;

	if (Count == 0 && Sim.Welded >= 0)
	{
		// Look what he has made.
		const collapse::ItemDef& Made = Gear.Items[Sim.Welded];
		const bool bHoly = Made.Rank == collapse::Tier::God;
		const FLinearColor Tint = Colour(collapse::TierName(Made.Rank));
		const float Heart = At + 82.f;
		Shine(TEXT("UI_Rays"), Middle, Heart, bHoly ? 560.f : 400.f, bHoly ? 330.f : 250.f, Tint * (0.45f + 0.35f * Pulse()));
		Shine(TEXT("Soft"), Middle, Heart, 420.f, 280.f, Tint * (bHoly ? 0.6f : 0.3f));
		ItemPicture(Made, Middle - 82.f, Heart - 82.f, 164.f);
		At = Heart + 88.f;
		Write(bHoly ? FString(TEXT("The heavens open")) : FString(TEXT("Dave has made you this")), Middle, At, "Heading", bHoly ? Tint : Colour("Title"), EAlign::Centre);
		At += 46.f;
		ItemCard(Sim, Made, X, At, W, FString(), Colour("Dim"), -2);
		return;
	}
	if (Count == 0)
	{
		Say(TEXT("Click things to put them on the anvil. What you're wearing and what's in your hands will do as well."), At, Colour("Text"));
		At += 22.f;
		Section(TEXT("Three of a tier"), X, At, W);
		At += 60.f;
		Say(TEXT("Dave makes one thing of the next tier out of them. He won't say what until it's done, but three of the same sort make another of that sort. He does it for nothing. He likes the noise."), At, Colour("Dim"));
		At += 14.f;
		// The ladder.
		const float Rung = (W - 10.f) / static_cast<float>(collapse::TierCount);
		for (int32 I = 0; I < collapse::TierCount; ++I)
		{
			const FLinearColor Tint = Colour(collapse::TierName(static_cast<collapse::Tier>(I)));
			const float Left = X + 5.f + Rung * static_cast<float>(I);
			Box(Left, At + 10.f, Rung - 8.f, 12.f, Tint);
			Write(I + 1 < collapse::TierCount ? Named(static_cast<collapse::Tier>(I)) : FString(TEXT("???")), Left + (Rung - 8.f) * 0.5f, At + (I % 2 ? 46.f : 26.f), "Tiny", Tint, EAlign::Centre);
		}
		At += 86.f;
		Section(TEXT("One you want to keep"), X, At, W);
		At += 60.f;
		Say(FString::Printf(TEXT("Dave improves it, for gems, up to %d times. A weapon hits harder, and anything else gets another point in its best stat."), Gear.HoneMost), At, Colour("Dim"));
		return;
	}

	const collapse::ItemDef& First = Gear.Items[On[0]];
	const FLinearColor Now = Colour(collapse::TierName(First.Rank));
	if (Count == 1)
	{
		Say(CollapseStyle::ToFString(First.Label), At, Now);
		At += 14.f;
		Section(TEXT("Improve it"), X, At, W);
		At += 62.f;
		const int32 Done = Sim.Sheet().Honed[On[0]];
		const int32 Most = Gear.HoneMost;
		for (int32 I = 0; I < Most; ++I)
		{
			const float Step = (W - 40.f) / static_cast<float>(Most);
			const float Left = X + 20.f + Step * static_cast<float>(I);
			const bool bNextOne = I == Done;
			Panel(Left + 4.f, At, Step - 8.f, 66.f, I < Done ? Colour("Gems") : bNextOne ? FMath::Lerp(Colour("Empty"), Colour("Gems"), Pulse()) : Colour("Empty"));
			Write(FString::Printf(TEXT("+%d"), I + 1), Left + Step * 0.5f, At + 2.f, "Medium", I < Done ? Colour("Gems") : Colour("Text"), EAlign::Centre);
			Write(HonesTo(Sim, First, I + 1), Left + Step * 0.5f, At + 40.f, "Tiny", I < Done ? Colour("Gems") : Colour("Dim"), EAlign::Centre);
		}
		At += 90.f;
		if (First.Spell >= 0)
		{
			Say(TEXT("Dave doesn't improve books. He says he's read one."), At, Colour("Dim"));
		}
		else if (Done >= Most)
		{
			Say(TEXT("It's as good as it gets. Dave has stepped back to look at it."), At, Colour("Gold"));
		}
		else
		{
			const int32 Cost = Sim.HoneCost(On[0]);
			const bool bCan = Sim.CanHone(On[0]);
			Press(FString::Printf(TEXT("Improve it for %s"), *HowMany(Cost, TEXT("gem"))), X + 50.f, At, W - 100.f, bCan, Colour("Gems"), HotHone);
			At += 72.f;
			if (!bCan)
			{
				Say(FString::Printf(TEXT("You have %s."), *HowMany(Sim.Purse.Gems, TEXT("gem"))), At, Colour("Dim"));
			}
		}
		At += 30.f;
		Section(TEXT("Or use it up"), X, At, W);
		At += 60.f;
		if (First.Rank >= collapse::Tier::God)
		{
			Say(TEXT("There's nothing above this. Dave has been up there and looked."), At, Colour("Dim"));
		}
		else
		{
			Say(FString::Printf(TEXT("Two more %s things, and it all becomes one that's %s."), *Named(First.Rank), *Named(static_cast<collapse::Tier>(static_cast<int32>(First.Rank) + 1))), At, Colour("Dim"));
		}
		return;
	}

	const std::vector<int> Could = Sim.WeldsInto();
	const bool bTop = First.Rank >= collapse::Tier::God;
	const collapse::Tier Next = bTop ? First.Rank : static_cast<collapse::Tier>(static_cast<int32>(First.Rank) + 1);
	const FLinearColor Tint = Colour(collapse::TierName(Next));
	const float Big = 190.f;
	Write(TEXT("="), Middle, At - 14.f, "Menu", Colour(Could.empty() ? "Dim" : "Gold"), EAlign::Centre);
	At += 48.f;
	Panel(Middle - Big * 0.5f, At, Big, Big, Could.empty() ? Colour("Empty") : Tint);
	if (!Could.empty())
	{
		Shine(TEXT("UI_Rays"), Middle, At + Big * 0.5f, 440.f, 300.f, Tint * (0.25f + 0.30f * Pulse()));
		Shine(TEXT("Soft"), Middle, At + Big * 0.5f, Big * 1.8f, Big * 1.8f, Tint * 0.35f);
	}
	Write(TEXT("?"), Middle, At + Big * 0.5f - 62.f, "Level", Could.empty() ? Colour("Dim") : Tint, EAlign::Centre);
	At += Big + 22.f;
	if (bTop)
	{
		Say(TEXT("There's nothing above this. Dave has been up there and looked."), At, Colour("Dim"));
		return;
	}
	if (Count == 2)
	{
		Say(FString::Printf(TEXT("One more %s thing."), *Named(First.Rank)), At, Colour("Text"));
		return;
	}
	if (Could.empty())
	{
		Say(TEXT("You've had everything he knows how to make."), At, Colour("Dim"));
		return;
	}
	Say(Next == collapse::Tier::God ? FString(TEXT("Dave has gone very quiet. He's put his good apron on.")) : FString::Printf(TEXT("One %s thing. He won't say what."), *Named(Next)), At, Tint);
	At += 14.f;
	Press(Next == collapse::Tier::God ? FString(TEXT("Do it, Dave")) : FString(TEXT("Hit it, Dave")), X + 50.f, At, W - 100.f, true, Tint, HotWeld);
	At += 80.f;
	const bool bWorked = std::any_of(On.begin(), On.end(), [&Sim](int Item) { return Sim.Sheet().Honed[Item] > 0; });
	Say(bWorked ? FString(TEXT("The three on the anvil go for good, and so does what you paid to improve them.")) : FString(TEXT("The three on the anvil go for good.")), At, bWorked ? Colour("Warning") : Colour("Dim"));
}

void ACollapseHUD::DrawSheet(const collapse::Simulation& Sim, bool bShop, int32 Dragging)
{
	const bool bSwap = bShop && GetWorld()->GetAuthGameMode<ACollapseGameMode>()->IsSwapping();
	bAnvil = bShop && !bSwap && Sim.AtForge();
	bShop = bShop && !bAnvil && !bSwap;
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::GearRules& Gear = Sim.Rules.Gear;
	const float Middle = Wide * 0.5f;
	const float W = 520.f;
	const float Left = Middle - 930.f;
	const float Right = Middle + 410.f;
	const float Top = 24.f;
	const float Tall = 868.f;
	Numbers.Reset();
	int32 Over = -1; // the item the mouse is on
	FString About;

	// ---- Left: who you are and what to spend, or what there is to buy.
	Slab(Left, Top, W, Tall);
	if (bAnvil)
	{
		DrawAnvil(Sim, Left + 24.f, Top, W - 48.f, Tall, Over, About);
	}
	else if (bSwap)
	{
		DrawSwap(Sim, Left + 24.f, Top, W - 48.f, Over, About);
	}
	else if (bShop)
	{
		Section(TEXT("For sale"), Left + 24.f, Top + 20.f, W - 48.f);
		float Y = Top + 78.f;
		const auto Row = [&](int32 Id, int32 Item, int32 Gold, int32 GemPrice, bool bCan, const FString& Instead)
		{
			const bool bOver = IsUnderCursor(Left + 22.f, Y, W - 44.f, 78.f);
			Box(Left + 22.f, Y, W - 44.f, 78.f, bCan && bOver ? FLinearColor(1.f, 0.75f, 0.35f, 0.16f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
			Hot(Id, Left + 22.f, Y, W - 44.f, 78.f);
			ItemSquare(Sim, Item, Left + 28.f, Y + 7.f, 64.f, -1);
			float Line = Y + 4.f;
			for (const FString& Part : Wrap(CollapseStyle::ToFString(Gear.Items[Item].Label), W - 146.f, "Small"))
			{
				Write(Part, Left + 106.f, Line, "Small", bCan ? Colour(collapse::TierName(Gear.Items[Item].Rank)) : Colour("Dim"));
				Line += 24.f;
			}
			Write(WeaponSort(Sim, Gear.Items[Item]), Left + 106.f, Line + 2.f, "Tiny", Colour("Dim"));
			const FString Price = !Instead.IsEmpty() ? Instead : GemPrice > 0 ? FString::Printf(TEXT("%d gold + %s"), Gold, *HowMany(GemPrice, TEXT("gem"))) : FString::Printf(TEXT("%d gold"), Gold);
			Write(Price, Left + W - 32.f, Y + 50.f, "Small", bCan ? Colour("Gold") : Colour("Dim"), EAlign::Right);
			if (bOver)
			{
				Over = Item;
				About = bCan ? (Beyond(Sim, Item).IsEmpty() ? FString(TEXT("Click to buy it")) : TEXT("Click to buy it. ") + Beyond(Sim, Item)) : Beyond(Sim, Item);
			}
			Y += 84.f;
		};
		for (int32 I = 0; I < static_cast<int32>(Sim.Wares.size()); ++I)
		{
			const collapse::Ware& Ware = Sim.Wares[I];
			if (!Ware.Sold)
			{
				Row(HotWare + I, Ware.Item, Sim.Cost(Ware.Gold), Ware.Gems, Sim.CanBuyWare(I), FString());
			}
		}
		for (int32 I = 0; I < static_cast<int32>(Sim.KeeperHas.size()); ++I)
		{
			const int32 Item = Sim.KeeperHas[I];
			const bool bFull = Sheet.PotionCount(Sim.Rules, Gear.Items[Item].Slot) >= Tune->Whole("Items", "Potions", "Most");
			Row(HotShop + I, Item, Sim.Cost(Gear.GoldPrice(Item)), 0, Sim.CanBuyFromKeeper(Item), Sim.KeeperLeft(Item) <= 0 ? FString(TEXT("Sold out")) : bFull ? FString(TEXT("You can carry no more")) : FString::Printf(TEXT("%d left, %d gold each"), Sim.KeeperLeft(Item), Sim.Cost(Gear.GoldPrice(Item))));
		}
	}
	else
	{
		// Who you are, with your level on a medal.
		const FString Name = CollapseStyle::ToFString(Sim.HeroName());
		const float Across = W - 48.f;
		const float Medal = 104.f;
		Sign("Medal", Left + 22.f, Top + 22.f, Medal, Medal);
		Write(FString::FromInt(Sheet.Level), Left + 22.f + Medal * 0.5f, Top + 46.f, "Menu", Colour("Gold"), EAlign::Centre);
		const float Beside = Left + 22.f + Medal + 16.f;
		const float Room = Left + W - 24.f - Beside;
		Write(Name, Beside, Top + 26.f, WidthOf(Name, "Heading") < Room ? "Heading" : "Small", Colour("Title"));
		const int32 Needed = Sim.XpToLevel();
		Write(CollapseStyle::ToFString(Sim.Rules.Classes[Sheet.Class].Label), Beside, Top + 66.f, "Small", Colour("Dim"));
		Write(FString::Printf(TEXT("%d / %d XP"), Sheet.Xp, Needed), Left + W - 24.f, Top + 66.f, "Small", Colour("Xp"), EAlign::Right);
		Bar(Beside, Top + 102.f, Room, 12.f, static_cast<float>(Sheet.Xp) / static_cast<float>(FMath::Max(1, Needed)), Colour("Xp"));
		DrawPoints(Sim, Left + 24.f, Top + 146.f, Across);
		if (!Sim.CanChooseClass())
		{
			// What is in your hand, in numbers.
			const float Row = Top + 526.f;
			const collapse::WeaponDef& Hand = Sheet.InHand(Sim.Rules);
			const FString Numbers_[3] = {Neat(Sheet.Now.Damage), Neat(1.f / FMath::Max(0.05f, Hand.Interval)), Neat(Sheet.Now.Damage / FMath::Max(0.05f, Hand.Interval))};
			const TCHAR* const Names[3] = {TEXT("damage a hit"), TEXT("hits a second"), TEXT("damage a second")};
			const float Step = (Across + 10.f) / 3.f;
			for (int32 I = 0; I < 3; ++I)
			{
				const float At = Left + 24.f + Step * static_cast<float>(I);
				Panel(At, Row, Step - 10.f, 62.f, Colour("Empty"));
				Write(Numbers_[I], At + (Step - 10.f) * 0.5f, Row + 3.f, "Medium", Colour("Text"), EAlign::Centre);
				Write(Names[I], At + (Step - 10.f) * 0.5f, Row + 36.f, "Tiny", Colour("Dim"), EAlign::Centre);
			}
		}
	}

	const bool bHis = Over >= 0; // it is not yours to sell
	const auto OnTable = [&Sim](int32 Item) { return Sim.CanPut(Item) ? FString(TEXT("Click to offer it")) : Sim.IsTrading() ? FString(TEXT("They can't use another, or it's in there already")) : FString(TEXT("They haven't said yes yet")); };
	const auto OnAnvil = [&Sim](int32 Item)
	{
		return std::find(Sim.Anvil.begin(), Sim.Anvil.end(), Item) != Sim.Anvil.end() ? FString(TEXT("Click to take it off the anvil")) : Sim.Workable(Item) ? FString(TEXT("Click to put it on the anvil")) : FString(TEXT("No use to Dave"));
	};

	// ---- Middle: what you are wearing, round the hero, who is really standing there.
	const int32 Order[collapse::WornPlaces] = {0, 1, 2, 3, 8, 6, 7, 4, 5};
	for (int32 I = 0; I < collapse::WornPlaces; ++I)
	{
		const int32 Place = Order[I];
		const float X = I < 4 ? Middle - 384.f : Middle + 288.f;
		const float Y = Top + 26.f + 132.f * static_cast<float>(I < 4 ? I : I - 4);
		if (ItemSquare(Sim, Sheet.Worn[Place], X, Y, 96.f, HotWorn + Place))
		{
			Over = Sheet.Worn[Place];
			About = bSwap ? OnTable(Over) : bAnvil ? OnAnvil(Over) : bShop ? FString(TEXT("You are wearing it")) : FString(TEXT("Click to put it in your bag"));
		}
		const char* const Slot = collapse::SlotName(collapse::SlotOfPlace(Place));
		if (Sheet.Worn[Place] < 0)
		{
			// The shadow of what could go there.
			Icon(CollapseStyle::Text(*Tune, "UI", "EmptyPictures", Slot), X + 12.f, Y + 12.f, 72.f, FLinearColor(0.10f, 0.09f, 0.08f, 0.55f));
		}
		Write(CollapseStyle::ToFString(Slot), X + 48.f, Y + 100.f, "Tiny", Colour("Dim"), EAlign::Centre);
	}
	Write(TEXT("Hold the left mouse button to turn round"), Middle, Top + Tall - 26.f, "Tiny", Colour("Dim"), EAlign::Centre);

	// ---- Right: the bag, and any spells.
	Slab(Right, Top, W, Tall);
	Section(TEXT("Bag"), Right + 24.f, Top + 20.f, W - 48.f);
	const FString Gold = FString::FromInt(Sim.Purse.Gold);
	const FString Gems = FString::FromInt(Sim.Purse.Gems);
	Sign("Coin", Right + 28.f, Top + 74.f, 34.f, 34.f);
	Write(Gold, Right + 70.f, Top + 74.f, "Medium", Colour("Gold"));
	Sign("Gem", Right + 92.f + WidthOf(Gold, "Medium"), Top + 74.f, 34.f, 34.f);
	Write(Gems, Right + 134.f + WidthOf(Gold, "Medium"), Top + 74.f, "Medium", Colour("Gems"));
	// What you have just been paid, or have paid.
	if (GoldWas >= 0 && GoldWas != Sim.Purse.Gold)
	{
		GoldBy = Sim.Purse.Gold - GoldWas;
		GoldFor = 2.5f;
	}
	GoldWas = Sim.Purse.Gold;
	if (GoldFor > 0.f)
	{
		GoldFor -= GetWorld()->GetDeltaSeconds();
		FLinearColor Tint = GoldBy > 0 ? Colour("Heal") : Colour("Warning");
		Tint.A = FMath::Clamp(GoldFor * 2.f, 0.f, 1.f);
		Write(FString::Printf(TEXT("%s%d gold"), GoldBy > 0 ? TEXT("+") : TEXT(""), GoldBy), Right + W - 28.f, Top + 74.f, "Medium", Tint, EAlign::Right);
	}
	else
	{
		Write(bShop ? FString::Printf(TEXT("Click to sell, at %.0f%% of its worth"), Sim.SellShare() * 100.f) : bAnvil ? FString(TEXT("Click to put it on the anvil")) : bSwap ? FString(TEXT("Click to offer it")) : FString(TEXT("Click to use, or drag")), Right + W - 28.f, Top + 80.f, "Tiny", Colour("Dim"), EAlign::Right);
	}
	TArray<int32> Book;
	for (int32 I = 0; I < static_cast<int32>(Sheet.Known.size()); ++I)
	{
		if (Sheet.Known[I] || Sheet.Scrolls[I] > 0)
		{
			Book.Add(I);
		}
	}
	if (bShop || bAnvil)
	{
		Book.Reset(); // there is no use for them here, and he needs the shelf
	}
	const bool bSold = bShop && !Sim.Sold.empty();
	const float BookTall = bSold ? 156.f : Book.IsEmpty() ? 0.f : 78.f + 68.f * static_cast<float>((Book.Num() + 6) / 7);
	if (const int32 Which = DrawBag(Sim, Right + 28.f, Top + 122.f, W - 48.f, Tall - 146.f - BookTall, bShop); Which >= 0)
	{
		Over = Sheet.Bag[Which];
		About = bSwap ? OnTable(Over) : bAnvil ? OnAnvil(Over) : bShop ? FString::Printf(TEXT("Click to sell it for %d gold"), Sim.SellPrice(Over)) : Sheet.CanLearn(Sim.Rules, Over) ? FString(TEXT("Click to learn it")) : Beyond(Sim, Over);
	}
	int32 Sells = Over >= 0 && !bHis ? Sim.SellPrice(Over) : -1; // whatever of yours the mouse is on
	if (bSold)
	{
		const float Shelf = Top + Tall - BookTall;
		Section(TEXT("Buy back"), Right + 24.f, Shelf, W - 48.f);
		for (int32 I = 0; I < static_cast<int32>(Sim.Sold.size()); ++I)
		{
			const collapse::Simulation::Sale& Was = Sim.Sold[I];
			const float X = Right + 28.f + 67.5f * static_cast<float>(I);
			if (ItemSquare(Sim, Was.Item, X, Shelf + 54.f, 60.f, HotSold + I))
			{
				Over = Was.Item;
				Sells = -1;
				About = Sim.CanBuyBack(I) ? FString::Printf(TEXT("Click to buy it back for %d gold"), Was.Gold) : FString::Printf(TEXT("He wants %d gold for it"), Was.Gold);
			}
			Write(FString::FromInt(Was.Gold), X + 30.f, Shelf + 115.f, "Tiny", Sim.CanBuyBack(I) ? Colour("Gold") : Colour("Dim"), EAlign::Centre);
		}
	}
	int32 Spell = -1;
	for (int32 I = 0; I < Book.Num(); ++I)
	{
		const float X = Right + 28.f + 67.5f * static_cast<float>(I % 7);
		const float Y = Top + Tall - BookTall + 56.f + 68.f * static_cast<float>(I / 7);
		const collapse::SpellDef& Def = Sim.Rules.Spells[Book[I]];
		if (I == 0)
		{
			Section(TEXT("Spells"), Right + 24.f, Y - 62.f, W - 48.f);
			Write(bSwap ? TEXT("Click a scroll to offer it") : TEXT("Drag to a key"), Right + W - 28.f, Y - 52.f, "Tiny", Colour("Dim"), EAlign::Right);
		}
		Panel(X, Y, 60.f, 60.f, Colour(collapse::TierName(Def.Rank)));
		Icon(CollapseStyle::ToFString(Def.Id), X + 3.f, Y + 3.f, 54.f);
		Hot(HotBook + Book[I], X, Y, 60.f, 60.f);
		Spell = IsUnderCursor(X, Y, 60.f, 60.f) ? Book[I] : Spell;
	}

	// Anywhere else on the hero turns them round.
	Hot(HotPortrait, Middle - 280.f, Top, 560.f, Tall - 40.f);

	// ---- Below: the slots it all feeds.
	DrawSlots(Sim, true);
	for (int32 I = 0; I < collapse::QuickSlots; ++I)
	{
		if (HotAt(Mouse) == HotWeapon + I && Sheet.Weapons[I] >= 0)
		{
			Over = Gear.Weapons[Sheet.Weapons[I]].Item;
			Sells = Sim.SellPrice(Over);
			About = bSwap ? OnTable(Over) : bAnvil ? OnAnvil(Over) : bShop ? FString::Printf(TEXT("Click to sell it for %d gold"), Sim.SellPrice(Over)) : I == Sheet.Held ? FString(TEXT("In your hand")) : FString(TEXT("Click to take it in your hand"));
		}
	}
	Next(bShop || bAnvil || bSwap ? FString::Printf(TEXT("Done (%s)"), *KeyName("Use")) : FString::Printf(TEXT("Carry on (%s)"), *KeyName("Character")), High - 44.f);
	if (!bShop && !bAnvil && !bSwap)
	{
		DrawStatNote(Sim, Left + 24.f, Top + 146.f, W - 48.f);
		if (!Sim.CanChooseClass())
		{
			DrawSkills(Sim, Left + 24.f, Top + 604.f, W - 48.f);
		}
	}

	const float X = static_cast<float>(Mouse.X) / U;
	const float Y = static_cast<float>(Mouse.Y) / U;
	if (Dragging >= 0)
	{
		const float Size = 84.f;
		const std::vector<int>& Bag = Sheet.Bag;
		const int32 Slot = Dragging - HotWeapon;
		const int32 Item = Dragging >= HotBag ? (Dragging - HotBag < static_cast<int32>(Bag.size()) ? Bag[Dragging - HotBag] : -1)
			: Dragging >= HotWorn && Dragging < HotWorn + collapse::WornPlaces ? Sheet.Worn[Dragging - HotWorn]
			: Slot >= 0 && Slot < collapse::QuickSlots && Sheet.Weapons[Slot] >= 0 ? Gear.Weapons[Sheet.Weapons[Slot]].Item : -1;
		const int32 Drink = Slot >= 0 && Slot < collapse::QuickSlots ? Sheet.Drinks[Slot] : Dragging >= HotDrink && Dragging < HotDrink + 2 ? Dragging - HotDrink : -1;
		const int32 Cast = Slot >= 0 && Slot < collapse::QuickSlots ? Sheet.SpellAt(Slot) : Dragging >= HotBook && Dragging < HotBag ? Dragging - HotBook : Dragging >= HotSpell && Dragging < HotSpell + collapse::SpellSlots ? Sheet.Spells[Dragging - HotSpell] : -1;
		if (Item >= 0)
		{
			ItemPicture(Gear.Items[Item], X - Size * 0.5f, Y - Size * 0.5f, Size);
		}
		else if (Cast >= 0)
		{
			Icon(CollapseStyle::ToFString(Sim.Rules.Spells[Cast].Id), X - Size * 0.5f, Y - Size * 0.5f, Size);
		}
		else if (Drink >= 0)
		{
			Icon(Drink == 0 ? TEXT("MugOfFeelingBetter") : TEXT("CupOfThinking"), X - Size * 0.5f, Y - Size * 0.5f, Size);
		}
	}
	else if (Over >= 0)
	{
		ItemCard(Sim, Gear.Items[Over], X < Middle ? X + 30.f : X - 610.f, Y - 60.f, 580.f, About, bShop && About.StartsWith(TEXT("Click")) ? Colour("Gold") : Colour("Dim"), Sells);
	}
	else if (Spell >= 0)
	{
		const collapse::SpellDef& Def = Sim.Rules.Spells[Spell];
		const FString Needs = Sheet.Known[Spell] ? FString::Printf(TEXT("%.0f mana, and %d Intelligence"), Def.Mana, Def.Intelligence) : HowMany(Sheet.Scrolls[Spell], TEXT("scroll")) + TEXT(" of it");
		const float Up = FMath::Min(Y - 60.f, High - 150.f);
		Panel(X - 610.f, Up, 580.f, 122.f, Colour(collapse::TierName(Def.Rank)));
		Write(CollapseStyle::ToFString(Def.Label), X - 590.f, Up + 10.f, "Medium", Colour(collapse::TierName(Def.Rank)));
		Write(Needs, X - 590.f, Up + 50.f, "Small", Colour("Text"));
		Write(CollapseStyle::ToFString(Def.About), X - 590.f, Up + 80.f, "Small", Colour("Dim"));
	}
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
	const TArray<FMenuRow> Rows = Menu.Rows(*Tune, Sim, Mode->GetOptions(), Mode->GetParty());
	const FCollapseParty* const Party = Mode->GetParty();
	if (Mode->IsTogether() && Party->Get().Shown().IsOver() && !Menu.IsOpen())
	{
		DrawLast(*Party);
		return;
	}
	switch (Sim.State)
	{
	case collapse::Phase::Title:
		Numbers.Reset();
		if (Menu.Page == EMenuPage::Lobby && Party)
		{
			DrawLobby(*Party, Menu, Rows);
		}
		else if (Menu.Page == EMenuPage::Friends)
		{
			DrawFriends(Menu, Rows);
		}
		else if (Menu.Page == EMenuPage::Together)
		{
			DrawTogether(Menu, Rows);
		}
		else if (Menu.Page == EMenuPage::Main)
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
		GoldWas = Mode->IsSheetOpen() ? GoldWas : -1;
		if (!Menu.IsOpen() && Mode->IsSheetOpen())
		{
			DrawSheet(Sim, Mode->IsTradeOpen(), Mode->GetDragging());
			if (Mode->IsTogether())
			{
				// It goes on without you, so this had better show.
				const collapse::Unit& Me = Sim.Leader();
				Bar(Wide * 0.5f - 230.f, 700.f, 460.f, 18.f, Me.Health / Me.MaxHealth, Colour("Health"));
				if (Me.SinceHurt < 1.2f)
				{
					Write(TEXT("Something is hitting you"), Wide * 0.5f, 660.f, "Medium", FMath::Lerp(Colour("Warning"), Colour("Text"), Pulse()), EAlign::Centre);
				}
			}
			break;
		}
		Fit(Layout("Scale"));
		DrawPlaying(Sim);
		if (Mode->IsTogether())
		{
			DrawOthers(Sim, *Party);
			DrawTeam(Sim, *Party);
			DrawChat(*Party, Layout("Margin"), High - 330.f, 560.f, 7, Mode->IsTyping());
		}
		Fit(1.f);
		Hots.Reset();
		if (Menu.IsOpen())
		{
			DrawPage(Menu, Rows);
		}
		else if (Mode->IsMapOpen())
		{
			const float Size = Layout("BigMapSize");
			DrawMap(Sim, (Wide - Size) * 0.5f, (High - Size) * 0.5f, Size, 1000.f);
			if (!Sim.HasMap)
			{
				Write(TEXT("Only what you have seen. Bosses carry a map of the whole floor."), Wide * 0.5f, (High + Size) * 0.5f - 40.f, "Small", Colour("Dim"), EAlign::Centre);
			}
		}
		break;
	default:
		if (Menu.IsOpen())
		{
			DrawPage(Menu, Rows);
			break;
		}
		if (Mode->IsFalling() > 0.f)
		{
			// Nothing to say until it has finished coming down.
			Numbers.Reset();
			Box(0.f, 0.f, Wide, High, FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(Mode->IsFalling() * 4.f - 3.f, 0.f, 1.f)));
			break;
		}
		DrawEnd(Sim, Mode->GetBest(), Mode->GetPlace());
		break;
	}
	Fit(1.f);
	DrawInvite();
	// Everything comes up out of the dark.
	const float Dark = 1.f - Mode->SinceShown() / FMath::Max(0.05f, Layout("FadeTime"));
	if (Dark > 0.f)
	{
		Box(0.f, 0.f, Wide, High, FLinearColor(0.f, 0.f, 0.f, FMath::Min(1.f, Dark)));
	}
}

// ---- In play ----------------------------------------------------------------------

/** What it says at the top of the rest area. */
FString ACollapseHUD::Rests(const collapse::Simulation& Sim) const
{
	const ACollapseGameMode* const Mode = GetWorld()->GetAuthGameMode<ACollapseGameMode>();
	if (!Mode || !Mode->IsTogether())
	{
		return FString::Printf(TEXT("The gate leads down to floor %d"), Sim.Plan.Number + 1);
	}
	const collapse::Dungeon& All = Mode->GetParty()->Get().Shown();
	int32 Above = 0;
	int32 Below = 0;
	for (int32 P = 0; P < All.Players(); ++P)
	{
		Above += All.WhereIs(P) == collapse::Dungeon::Where::Floor;
		Below += All.WhereIs(P) == collapse::Dungeon::Where::Below;
	}
	const FString Waiting = Below > 0 ? FString::Printf(TEXT(". %d waiting below"), Below) : FString();
	if (All.CaveFor < 0.f)
	{
		return FString::Printf(TEXT("%d still up there"), Above) + Waiting;
	}
	const int32 Left = FMath::CeilToInt32(All.CaveFor);
	return FString::Printf(TEXT("This comes down in %d:%02d. The gate leads to floor %d"), Left / 60, Left % 60, Sim.Plan.Number + 1) + Waiting;
}

void ACollapseHUD::DrawPlaying(const collapse::Simulation& Sim)
{
	if (Sim.CardFor > 0.f)
	{
		DrawCard(Sim);
		return;
	}
	if (Sim.GateFor > 0.f)
	{
		// Nothing to look at but the gate.
		const float In = FMath::Clamp((Tune->Number("Gameplay", "Boss", "GateTime") - Sim.GateFor) / 0.3f, 0.f, 1.f);
		Box(0.f, 0.f, Wide, 96.f * In, FLinearColor(0.f, 0.f, 0.f, 0.92f));
		Box(0.f, High - 96.f * In, Wide, 96.f * In, FLinearColor(0.f, 0.f, 0.f, 0.92f));
		return;
	}
	const float Edge = Layout("Margin");
	const float Middle = Wide * 0.5f;

	DrawLesson(Sim);
	const int32 Seconds = FMath::CeilToInt32(Sim.TimeLeft);
	const bool bStopped = Sim.ClockStopped();
	const bool bFlash = Sim.Collapsing() && !bStopped && FMath::Fmod(Sim.TimeLeft, 1.f) > 0.5f;
	const bool bResting = Sim.State == collapse::Phase::Rest;
	if (!Sim.InLesson())
	{
		Write(bResting ? FString(TEXT("Rest")) :FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Middle, Edge, "Large",
			bStopped ? Colour("Dim") : Sim.Collapsing() ? (bFlash ? Colour("Text") : Colour("Warning")) : Colour("Text"), EAlign::Centre);
		Write(bStopped ? FString(TEXT("The clock has stopped to watch")) : bResting ? Rests(Sim) : FString::Printf(TEXT("Floor %d of %d"), Sim.Plan.Number, Sim.FloorCount), Middle, Edge + 64.f, "Small", Colour("Dim"), EAlign::Centre);
	}

	Sign("Coin", Edge, Edge + 2.f, 30.f, 30.f);
	Write(FString::FromInt(Sim.Purse.Gold), Edge + 38.f, Edge, "Medium", Colour("Gold"));
	Sign("Gem", Edge, Edge + 36.f, 30.f, 30.f);
	Write(FString::FromInt(Sim.Purse.Gems), Edge + 38.f, Edge + 34.f, "Medium", Colour("Gems"));

	DrawNumbers();
	if (Sim.SlowFor > 0.f)
	{
		Box(0.f, 0.f, Wide, High, FLinearColor(0.05f, 0.5f, 0.15f, 0.10f * FMath::Min(1.f, Sim.SlowFor)));
		Write(FString::Printf(TEXT("%.1f"), Sim.SlowFor), Wide * 0.5f, 150.f, "Menu", FLinearColor(0.42f, 1.f, 0.54f), EAlign::Centre);
	}
	DrawHero(Sim);
	DrawSlots(Sim);
	DrawLevel(Sim);
	DrawCountdown(Sim);
	DrawFind(Sim);
	DrawSkill(Sim);
	DrawWares(Sim);
	DrawLate(Sim);
	DrawDoors(Sim);
	DrawMap(Sim, Wide - Edge - Layout("MapSize"), Edge, Layout("MapSize"), Layout("MapReach"));
	DrawCompass(Sim);
	DrawBoss(Sim);
	DrawRoom(Sim);
	// In the tutorial his line is up there with what to do.
	if (Sim.SayingFor > 0.f && !(Sim.InLesson() && Sim.SayingId == Sim.Lessons[Sim.Lesson].Say))
	{
		const float Fade = FMath::Min(1.f, Sim.SayingFor * 3.f);
		FLinearColor Tint = Colour("Title");
		Tint.A = Fade;
		const FString Said = TEXT("\u201C") + CollapseStyle::ToFString(Sim.Saying) + TEXT("\u201D");
		const float W = WidthOf(Said, "Medium") + 48.f;
		Box(Middle - W * 0.5f, High - 406.f, W, 52.f, FLinearColor(0.f, 0.f, 0.f, 0.55f * Fade));
		Write(Said, Middle, High - 398.f, "Medium", Tint, EAlign::Centre);
	}
	if (!bResting && !bStopped && Sim.TimeLeft <= Tune->Number("Gameplay", "Collapse", "ConstantFrom"))
	{
		// The last few seconds, right across the screen.
		FLinearColor Tint = Colour("Warning");
		Tint.A = 0.75f * FMath::Frac(Sim.TimeLeft);
		Write(FString::FromInt(Seconds), Middle, High * 0.22f, "Title", Tint, EAlign::Centre);
	}
	if (Sim.BannerFor > 0.f)
	{
		Write(CollapseStyle::ToFString(Sim.Banner), Middle, Sim.FightIn() > 0.f ? 396.f : LevelledFor > 0.f ? 342.f : 230.f, "Medium", Colour("Text"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawHero(const collapse::Simulation& Sim)
{
	const collapse::Unit& Hero = Sim.Leader();
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Edge = Layout("Margin");

	// Top left, under the money: who you are, and what there is to do about it.
	const float Small = Layout("BarWidth");
	float Y = Edge + 76.f;
	Write(FString::Printf(TEXT("%s, level %d"), *CollapseStyle::ToFString(Sim.HeroName()), Sheet.Level), Edge, Y, "Small", Colour("Text"));
	Y += 32.f;
	const int32 Needed = Sim.XpToLevel();
	Bar(Edge, Y, Small, 7.f, static_cast<float>(Sheet.Xp) / static_cast<float>(FMath::Max(1, Needed)), Colour("Xp"));
	Write(FString::Printf(TEXT("%d / %d XP"), Sheet.Xp, Needed), Edge + Small + 12.f, Y - 12.f, "Small", Colour("Dim"));

	// In the middle, over the keys: health, then mana, then stamina.
	const float W = Layout("HealthWidth");
	const float H = Layout("HealthHeight");
	const float Left = (Wide - W) * 0.5f;
	const float Over = High - Edge - Layout("SlotSize") - 22.f - 16.f;
	const float Stamina = Over - 10.f;
	const float Mana = Stamina - 18.f;
	const float Health = Mana - 10.f - H;
	const bool bMagic = Sheet.UsesMana(Sim.Rules);
	if (Sim.WarmFor > 0.f)
	{
		// By a fire, and feeling the good of it.
		const float Beat = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
		const float Glow = FMath::Min(1.f, Sim.WarmFor * 3.f) * (0.35f + 0.65f * Beat);
		if (UTexture2D* Light = CollapseStyle::Picture(TEXT("Soft")))
		{
			DrawTexture(Light, (Left - 90.f) * U, (Health - 46.f) * U, (W + 180.f) * U, (H + 92.f) * U, 0.f, 0.f, 1.f, 1.f, Colour("Heal") * (0.8f * Glow), BLEND_Additive);
		}
		Box(Left - 5.f, Health - 5.f, W + 10.f, H + 10.f, Colour("Heal") * FLinearColor(1.f, 1.f, 1.f, Glow));
		Bar(Left, Health, W, H, Hero.Health / Hero.MaxHealth, FMath::Lerp(Colour("Health"), Colour("Heal"), Glow));
	}
	else
	{
		Bar(Left, Health, W, H, Hero.Health / Hero.MaxHealth, Colour("Health"));
	}
	if (Hero.Mending > 0.f)
	{
		// What a potion has yet to do.
		const float From = W * FMath::Clamp(Hero.Health / Hero.MaxHealth, 0.f, 1.f);
		const float To = W * FMath::Clamp((Hero.Health + Hero.Mending) / Hero.MaxHealth, 0.f, 1.f);
		Box(Left + From, Health, To - From, H, Colour("Heal") * FLinearColor(1.f, 1.f, 1.f, 0.35f + 0.2f * Pulse()));
	}
	if (Hero.SafeFor > 0.f || Hero.ShieldLeft > 0.f)
	{
		// The shield lies over the health it is keeping.
		Box(Left, Health, W * (Hero.SafeFor > 0.f ? 1.f : FMath::Min(1.f, Hero.ShieldLeft / Hero.MaxHealth)), H * 0.28f, Hero.SafeFor > 0.f ? Colour("Gold") : Colour("Mana"));
	}
	Write(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt32(Hero.Health), FMath::RoundToInt32(Hero.MaxHealth)), Wide * 0.5f, Health + H * 0.5f - 15.f, "Small", Colour("Text"), EAlign::Centre);
	if (bMagic)
	{
		Bar(Left, Mana, W, 11.f, Sheet.MaxMana > 0.f ? Sheet.Mana / Sheet.MaxMana : 0.f, Colour("Mana"));
	}
	Bar(Left, Stamina, W, 10.f, Sheet.SprintLeft / Sheet.MaxSprint, Sheet.Winded ? Colour("Dim") : Colour("Sprint"));
	if (Sheet.Empty && Sheet.HeldKind(Sim.Rules) == collapse::WeaponKind::Bow)
	{
		// Said right where it has run out, for as long as it lasts.
		const FLinearColor Alarm = FMath::Lerp(Colour("Warning"), Colour("Text"), Pulse());
		Box(Left - 2.f, Stamina - 2.f, W + 4.f, 2.f, Alarm);
		Box(Left - 2.f, Stamina + 10.f, W + 4.f, 2.f, Alarm);
		Write(TEXT("Out of breath: slow shots"), Left + W + 14.f, Stamina - 10.f, "Small", Alarm);
	}
	for (float Jump = Sheet.JumpCost; Jump < Sheet.MaxSprint; Jump += FMath::Max(0.1f, Sheet.JumpCost))
	{
		// A notch for each jump there is in it.
		Box(Left + W * Jump / Sheet.MaxSprint - 1.f, Stamina, 2.f, 10.f, FLinearColor(0.f, 0.f, 0.f, 0.8f));
	}
	DrawEffects(Sim, Wide * 0.5f, Health - 96.f);

	{
		// Who they are, over their head, and what they do for a living under that.
		const FVector Head = Project(CollapseStyle::ToWorld(Hero.Pos, Layout("NameHeight")));
		if (Head.Z > 0.0)
		{
			const float X = static_cast<float>(Head.X) / U;
			const float Up = static_cast<float>(Head.Y) / U - 26.f;
			Write(CollapseStyle::ToFString(Sim.HeroName()), X, Up - (Sheet.Class > 0 ? 24.f : 0.f), "Small", Colour("Text"), EAlign::Centre);
			if (Sheet.Class > 0)
			{
				Write(CollapseStyle::ToFString(Sheet.Now.Label), X, Up, "Small", Colour("Title"), EAlign::Centre);
			}
		}
	}
}

void ACollapseHUD::DrawLevel(const collapse::Simulation& Sim)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const bool bClass = Sim.CanChooseClass();
	const bool bSpend = bClass || Sheet.Unspent > 0;
	const float Beat = Pulse();
	const float Middle = Wide * 0.5f;
	const FString Key = KeyName("Character");
	if (LevelledFor > 0.f)
	{
		const float Whole = Layout("LevelUpTime");
		const float Since = Whole - LevelledFor;
		const float Fade = FMath::Min(1.f, LevelledFor * 2.f);
		const float In = 1.f - FMath::Square(1.f - FMath::Clamp(Since / 0.3f, 0.f, 1.f));
		LevelledFor -= GetWorld()->GetDeltaSeconds();
		FLinearColor Big = Colour("Gold");
		Big.A = Fade;
		FLinearColor Under = Colour("Text");
		Under.A = Fade * FMath::Clamp((Since - 0.25f) * 4.f, 0.f, 1.f);
		const float Y = Sim.InLesson() ? 420.f : 236.f; // under the panel in the tutorial
		Shine(TEXT("UI_Rays"), Middle, Y, 1000.f * In, 420.f * In, Colour("Gold") * (0.55f * Fade));
		Shine(TEXT("Soft"), Middle, Y, 900.f, 260.f, FLinearColor(1.f, 0.5f, 0.12f) * (0.30f * Fade));
		Write(FString::Printf(TEXT("LEVEL %d"), Sheet.Level), Middle, Y - 70.f + 24.f * (1.f - In), "Level", Big, EAlign::Centre);
		FLinearColor Rule = Colour("Gold");
		Rule.A = Fade;
		Sign("Line", Middle - 260.f * In, Y + 34.f, 520.f * In, 18.f, Rule);
		if (bSpend)
		{
			Write(bClass ? FString::Printf(TEXT("Press %s to choose your class"), *Key) : FString::Printf(TEXT("%d %s to spend. Press %s"), Sheet.Unspent, Sheet.Unspent == 1 ? TEXT("point") : TEXT("points"), *Key), Middle, Y + 56.f, "Medium", Under, EAlign::Centre);
		}
	}
	if (!bSpend)
	{
		return;
	}
	// To the right of the keys, for as long as there is something to spend.
	const float Size = Layout("HandSize") + 8.f;
	const float X = Middle + Layout("SpendAt");
	const float Y = High - Layout("Margin") - 52.f - Size * 0.5f;
	const float Grow = 5.f * Beat;
	Shine(TEXT("Soft"), X, Y, Size * 2.6f, Size * 2.6f, Colour("Gold") * (0.20f + 0.45f * Beat));
	Sign("Medal", X - Size * 0.5f - Grow, Y - Size * 0.5f - Grow, Size + 2.f * Grow, Size + 2.f * Grow);
	if (bClass)
	{
		Write(TEXT("?"), X, Y - 31.f, "Large", Colour("Gold"), EAlign::Centre);
	}
	else
	{
		Write(FString::Printf(TEXT("+%d"), Sheet.Unspent), X, Y - 23.f, "Menu", Colour("Gold"), EAlign::Centre);
	}
	Write(FString::Printf(TEXT("Press %s"), *Key), X, Y - Size * 0.5f - 36.f, "Small", FMath::Lerp(Colour("Gold"), Colour("Text"), Beat), EAlign::Centre);
	Write(bClass ? TEXT("Choose your class") : TEXT("Points to spend"), X, Y + Size * 0.5f + 8.f, "Small", Colour("Text"), EAlign::Centre);
}

void ACollapseHUD::DrawCountdown(const collapse::Simulation& Sim)
{
	const float Left = Sim.FightIn();
	if (Left <= 0.f)
	{
		return;
	}
	const float Middle = Wide * 0.5f;
	const float Beat = FMath::Frac(Left); // 1 as the number changes, and then down to 0
	const FLinearColor Blue = Colour("Shield");
	const float Y = 176.f;
	Shine(TEXT("Soft"), Middle, Y + 76.f, 1200.f, 330.f, Blue * (0.16f + 0.16f * Beat));
	Write(TEXT("You have entered a boss room"), Middle, Y, "Menu", Colour("Text"), EAlign::Centre);
	Sign("Line", Middle - 300.f, Y + 54.f, 600.f, 18.f, Blue);
	Write(TEXT("Battle starts in"), Middle, Y + 74.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(FString::FromInt(FMath::CeilToInt32(Left)), Middle, Y + 104.f - 8.f * Beat, "Level", FMath::Lerp(Blue, Colour("Text"), Beat), EAlign::Centre);
}

void ACollapseHUD::DrawMouse(float X, float Y, bool bRight)
{
	const FLinearColor Body(0.62f, 0.58f, 0.52f, 0.95f);
	const FLinearColor Dark(0.f, 0.f, 0.f, 0.75f);
	Box(X - 2.f, Y - 2.f, 26.f, 36.f, Dark);
	Box(X, Y, 10.f, 13.f, bRight ? Body : Colour("Gold"));
	Box(X + 12.f, Y, 10.f, 13.f, bRight ? Colour("Gold") : Body);
	Box(X, Y + 15.f, 22.f, 17.f, Body);
}

float ACollapseHUD::DrawHands(const collapse::Simulation& Sim, float X, float Top, float Size)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::Unit& Hero = Sim.Leader();
	const int32 Weapon = Sheet.Weapons[Sheet.Held];
	const float Step = 142.f;
	for (int32 I = 0; I < 2; ++I)
	{
		const bool bRight = I == 1;
		const char* const Action = bRight ? "Weapon" : "Dig";
		const float Middle = X + Step * (static_cast<float>(I) + 0.5f);
		const float Left = Middle - Size * 0.5f;
		// Named after the mouse button, unless the player has moved it to a key.
		const FString Keys = CollapseStyle::Text(*Tune, "Controls", "Keys", Action);
		const bool bLeftButton = Keys.Contains(TEXT("LeftMouseButton"));
		const bool bRightButton = Keys.Contains(TEXT("RightMouseButton"));
		const FString Button = bLeftButton ? FString(TEXT("Left mouse")) : bRightButton ? FString(TEXT("Right mouse")) : KeyName(Action);
		Panel(Left, Top, Size, Size, bRight && Weapon >= 0 ? TierColour(Sim, Weapon) : Colour("Empty"));
		const FString Look = !bRight ? FString(TEXT("EtherealPickaxe")) : Weapon >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Weapons[Weapon].Id) : FString(TEXT("Fist"));
		const bool bSpent = bRight && Weapon >= 0 && Sheet.Empty;
		Icon(Look, Left + 3.f, Top + 3.f, Size - 6.f, bSpent ? FLinearColor(0.3f, 0.3f, 0.3f, 0.8f) : FLinearColor::White);
		if (bSpent)
		{
			// Still in your hand, but it will not shoot until some of it comes back.
			Box(Left, Top + Size * 0.5f - 15.f, Size, 30.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
			Write(Sheet.HeldKind(Sim.Rules) == collapse::WeaponKind::Staff ? TEXT("NO MANA") : TEXT("SLOW"), Middle, Top + Size * 0.5f - 13.f, "Tiny", FMath::Lerp(Colour("Warning"), Colour("Text"), Pulse()), EAlign::Centre);
		}
		if ((bRight ? Hero.SinceSwing : Hero.SinceDig) < 0.25f && (!bRight || Hero.SinceDig > Hero.SinceSwing + 0.01f))
		{
			Circle(Left, Top, Size);
		}
		const float W = WidthOf(Button, "Tiny") + 30.f;
		if (bLeftButton || bRightButton)
		{
			DrawMouse(Middle - W * 0.5f, Top - 42.f, bRightButton && !bLeftButton);
		}
		Write(Button, Middle - W * 0.5f + 30.f, Top - 36.f, "Tiny", Colour("Gold"));
		const float Damage = bRight ? Sheet.Now.Damage : Sheet.WeaponDamage(Sim.Rules, Sim.Rules.Gear.Pickaxe);
		Write(!bRight ? FString(TEXT("Ethereal pickaxe")) : Weapon < 0 ? FString(TEXT("Unarmed")) : Sheet.Empty && Sheet.HeldKind(Sim.Rules) == collapse::WeaponKind::Bow ? FString(TEXT("out of breath")) : Sheet.Empty ? FString::Printf(TEXT("%s, as a stick"), *Neat(Damage)) : FString::Printf(TEXT("%s damage"), *Neat(Damage)), Middle, Top + Size + 5.f, "Tiny", bRight && Weapon >= 0 && Sheet.Empty ? Colour("Warning") : Colour("Text"), EAlign::Centre);
	}
	return Step * 2.f;
}

void ACollapseHUD::Circle(float X, float Y, float Size)
{
	Icon(TEXT("Circle"), X - Size * 0.16f, Y - Size * 0.16f, Size * 1.32f, FLinearColor(1.f, 0.08f, 0.05f, 1.f));
}

FString ACollapseHUD::SlotKey(int32 Slot) const
{
	return Slot == 4 ? KeyName("SlotFive") : Slot == 5 ? KeyName("SlotSix") : FString::FromInt((Slot + 1) % 10);
}

void ACollapseHUD::DrawSlots(const collapse::Simulation& Sim, bool bSheet)
{
	// Along the bottom: the two hands, the six keys that anything goes on, then the ones for spells only, then the potions.
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Size = Layout("SlotSize");
	const float Step = Size + 10.f;
	const float Top = High - Layout("Margin") - Size - 22.f - (bSheet ? 38.f : 0.f);
	int32 Magic = collapse::SpellSlots;
	while (Magic > 0 && Sheet.Spells[Magic - 1] < 0 && !(bSheet && Sheet.KnowsMagic()))
	{
		--Magic;
	}
	const int32 PotionSlot = collapse::QuickSlots + Magic;
	// Mana only once there is a use for it.
	const int32 Last = PotionSlot + (Sheet.UsesMana(Sim.Rules) || Sheet.PotionCount(Sim.Rules, collapse::ItemSlot::ManaPotion) > 0 ? 1 : 0);
	const float Row = Step * static_cast<float>(Last + 1) + 24.f;
	// In the middle of the screen, with the hands beside them.
	const float Left = Wide * 0.5f - Row * 0.5f;
	if (bSheet)
	{
		Slab(Left - 26.f, Top - 20.f, Row + 42.f, Size + 62.f);
	}
	if (!bSheet)
	{
		const float Big = Layout("HandSize");
		DrawHands(Sim, Left - 142.f * 2.f - 16.f, Top + Size - Big, Big);
	}
	const FLinearColor Edge = Colour("Empty");
	const FLinearColor Faded(0.35f, 0.35f, 0.35f, 0.45f);
	for (int32 Slot = 0; Slot <= Last; ++Slot)
	{
		const bool bFirst = Slot < collapse::QuickSlots;
		const bool bWeapon = bFirst && !Sheet.Taken(Slot);
		const bool bPotion = Slot >= PotionSlot;
		const bool bDrink = bPotion || (bFirst && Sheet.Drinks[Slot] >= 0);
		const bool bMana = bPotion ? Slot > PotionSlot : bFirst && Sheet.Drinks[Slot] == 1;
		const float X = Left + static_cast<float>(Slot) * Step + (bFirst ? 0.f : bPotion ? 24.f : 12.f);
		const float Inset = Size * 0.06f;
		// The shade drains away as something comes back.
		const auto Shade = [&](float Left_, float Whole)
		{
			if (Left_ > 0.f)
			{
				const float Share = FMath::Clamp(Left_ / FMath::Max(0.1f, Whole), 0.f, 1.f);
				Box(X, Top + Size * (1.f - Share), Size, Size * Share, FLinearColor(0.f, 0.f, 0.f, 0.7f));
				Write(FString::Printf(TEXT("%d"), FMath::CeilToInt32(Left_)), X + Size * 0.5f, Top + Size * 0.5f - 18.f, "Medium", Colour("Text"), EAlign::Centre);
			}
		};
		FString Note;
		FString Key = bPotion ? KeyName(bMana ? "ManaPotion" : "Potion") : SlotKey(Slot);
		FLinearColor Tint = Colour("Dim");
		bool bInUse = false;
		if (bDrink)
		{
			if (bSheet)
			{
				Hot(bFirst ? HotWeapon + Slot : HotDrink + (bMana ? 1 : 0), X, Top, Size, Size);
			}
			// The one that would be drunk now.
			const collapse::ItemSlot Sort = bMana ? collapse::ItemSlot::ManaPotion : collapse::ItemSlot::HealthPotion;
			const collapse::Unit& Hero = Sim.Leader();
			const int32 NextOne = Sheet.NextPotion(Sim.Rules, Sort, bMana ? 1.f - Sheet.Mana / FMath::Max(1.f, Sheet.MaxMana) : FMath::Max(0.01f, 1.f - (Hero.Health + Hero.Mending) / Hero.MaxHealth));
			Panel(X, Top, Size, Size, Edge);
			Icon(NextOne >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Items[NextOne].Look) : bMana ? FString(TEXT("CupOfThinking")) : FString(TEXT("MugOfFeelingBetter")), X + Inset, Top + Inset, Size - 2.f * Inset, NextOne >= 0 ? FLinearColor::White : Faded);
			Note = NextOne >= 0 ? FString::Printf(TEXT("%.0f%%  x %d"), Sim.Rules.Gear.Items[NextOne].Gives * 100.f, Sheet.PotionCount(Sim.Rules, Sort)) : FString(TEXT("none"));
			Tint = NextOne >= 0 ? Colour(bMana ? "Mana" : "Heal") : Colour("Dim");
			// Shaded only when there is nothing left to drink with, for as long as the first charge to come back takes.
			const float (&Waits)[collapse::HeroSheet::MostCharges] = Sheet.PotionIn[bMana ? 1 : 0];
			const float Whole = Sheet.PotionWait[bMana ? 1 : 0];
			float Soonest = Waits[0];
			for (int32 Charge = 1; Charge < Sheet.PotionCharges; ++Charge)
			{
				Soonest = FMath::Min(Soonest, Waits[Charge]);
			}
			Shade(Soonest, Whole);
			// A bar for each charge, which fills up as it comes back.
			for (int32 Charge = 0; Charge < Sheet.PotionCharges && Sheet.PotionCharges > 1; ++Charge)
			{
				const float Room = (Size - 12.f) / static_cast<float>(Sheet.PotionCharges);
				const float Back = 1.f - FMath::Clamp(Waits[Charge] / FMath::Max(0.1f, Whole), 0.f, 1.f);
				const float From = X + 6.f + Room * static_cast<float>(Charge);
				Box(From + 1.f, Top + Size - 11.f, Room - 2.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.85f));
				FLinearColor Full = Colour(bMana ? "Mana" : "Heal");
				Full.A = Back >= 1.f ? 1.f : 0.5f;
				Box(From + 1.f, Top + Size - 11.f, (Room - 2.f) * Back, 6.f, Full);
			}
		}
		else if (bWeapon)
		{
			const int32 Weapon = Sheet.Weapons[Slot];
			bInUse = Slot == Sheet.Held && Weapon >= 0;
			Panel(X, Top, Size, Size, Weapon >= 0 ? TierColour(Sim, Weapon) : Edge);
			if (Weapon >= 0)
			{
				Icon(CollapseStyle::ToFString(Sim.Rules.Gear.Weapons[Weapon].Id), X + Inset, Top + Inset, Size - 2.f * Inset);
				Note = FString::Printf(TEXT("%s dmg"), *Neat(Sheet.WeaponDamage(Sim.Rules, Weapon)));
				Tint = bInUse ? Colour("Text") : Colour("Dim");
			}
			if (bSheet)
			{
				Hot(HotWeapon + Slot, X, Top, Size, Size);
			}
		}
		else
		{
			const int32 Which = bFirst ? collapse::SpellSlots + Slot : Slot - collapse::QuickSlots;
			const int32 Index = Sheet.Spells[Which];
			if (bSheet)
			{
				Hot(bFirst ? HotWeapon + Slot : HotSpell + Which, X, Top, Size, Size);
			}
			if (Index < 0)
			{
				if (bSheet)
				{
					Panel(X, Top, Size, Size, Edge);
					Write(Key, X + 5.f, Top + 2.f, "Tiny", Colour("Gold"));
				}
				continue;
			}
			const bool bCan = Sim.CanCast(Index);
			const collapse::SpellDef& Spell = Sim.Rules.Spells[Index];
			const FLinearColor Rank = Colour(collapse::TierName(Spell.Rank));
			Panel(X, Top, Size, Size, bCan ? Rank : Edge);
			if (IsUnderCursor(X, Top, Size, Size))
			{
				Write(CollapseStyle::ToFString(Spell.Label + ": " + Spell.About), Wide * 0.5f, Top - (bSheet ? 34.f : 206.f), "Small", Rank, EAlign::Centre);
			}
			const int32 Scrolls = Sheet.Scrolls[Index];
			const bool bClever = Sheet.Get(collapse::Attribute::Intelligence) >= Spell.Intelligence;
			Icon(CollapseStyle::ToFString(Spell.Id), X + Inset, Top + Inset, Size - 2.f * Inset, Scrolls > 0 || Sheet.CanCastUnaided(Sim.Rules, Index) ? FLinearColor::White : Faded);
			Shade(Sheet.SpellIn[Index], Spell.Wait);
			// Just cast.
			bInUse = Sheet.SpellIn[Index] > Spell.Wait - 0.4f && Spell.Wait > 0.4f;
			if (Scrolls > 0)
			{
				Write(FString::Printf(TEXT("x %d"), Scrolls), X + Size - 5.f, Top + Size - 24.f, "Tiny", Colour("Gold"), EAlign::Right);
			}
			Note = !Sheet.Known[Index] ? FString(TEXT("scroll")) : bClever ? FString::Printf(TEXT("%.0f mana"), Spell.Mana) : FString::Printf(TEXT("%d Int"), Spell.Intelligence);
			Tint = bCan ? Colour("Text") : Colour("Dim");
		}
		if (bInUse)
		{
			Circle(X, Top, Size);
		}
		Write(Key, X + 5.f, Top + 2.f, "Tiny", Colour("Gold"));
		Write(Note, X + Size * 0.5f, Top + Size + 5.f, "Tiny", Tint, EAlign::Centre);
	}
}

void ACollapseHUD::DrawEffects(const collapse::Simulation& Sim, float X, float Y)
{
	struct FEffect
	{
		FString Picture;
		FString Name;
		FString About;
		FString Note; // under it: how long, or how much
		bool bGood;
	};
	const collapse::Unit& Hero = Sim.Leader();
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const auto Number = [this](const char* Area, const char* Section, const char* Key) { return Tune->Number(Area, Section, Key); };
	const auto Seconds = [](float Left) { return FString::Printf(TEXT("%.0f s"), FMath::CeilToFloat(Left)); };
	TArray<FEffect> All;
	if (Hero.SafeFor > 0.f)
	{
		All.Add({TEXT("Invulnerability"), TEXT("Invulnerable"), TEXT("Nothing hurts"), Seconds(Hero.SafeFor), true});
	}
	if (Hero.ShieldLeft > 0.f)
	{
		All.Add({TEXT("Shield"), TEXT("Shielded"), FString::Printf(TEXT("Takes the next %.0f damage, for %s"), FMath::CeilToFloat(Hero.ShieldLeft), *Seconds(Hero.ShieldFor)), FString::Printf(TEXT("+%.0f"), FMath::CeilToFloat(Hero.ShieldLeft)), true});
	}
	if (Hero.HasteFor > 0.f)
	{
		All.Add({TEXT("Haste"), TEXT("Hasty"), FString::Printf(TEXT("You move %.0f%% faster"), (Number("Spells", "Effects", "HasteSpeed") - 1.f) * 100.f), Seconds(Hero.HasteFor), true});
	}
	if (Hero.ArrowsFor > 0.f && Hero.Arrows >= 0)
	{
		const collapse::SpellDef& Coat = Sim.Rules.Spells[Hero.Arrows];
		All.Add({CollapseStyle::ToFString(Coat.Id), CollapseStyle::ToFString(Coat.Label), Coat.Burn > 0.f
			? FString::Printf(TEXT("What you shoot burns for %.0f seconds, for %.0f%% of the arrow's damage each second"), Coat.Burn, Coat.Scorch * 100.f)
			: FString::Printf(TEXT("What you shoot goes at %.0f%% speed for %s seconds"), (1.f - Number("Spells", "Effects", "ChillSlow")) * 100.f, *Neat(Coat.Chill)), Seconds(Hero.ArrowsFor), true});
	}
	if (Sim.SlowFor > 0.f)
	{
		All.Add({TEXT("BulletTime"), TEXT("Slow motion"), FString::Printf(TEXT("Everything but you goes at %.0f%% speed"), Number("Spells", "Effects", "SlowSpeed") * 100.f), Seconds(Sim.SlowFor), true});
	}
	if (Sim.FlareFor > 0.f)
	{
		All.Add({TEXT("Flare"), TEXT("Lit up"), TEXT("You can see a lot further"), FString(TEXT("this floor")), true});
	}
	if (Hero.Rush > 0.f)
	{
		All.Add({TEXT("TheOneRingRoad"), TEXT("Rush hour"), FString::Printf(TEXT("You move %.0f%% faster"), Hero.Rush * 100.f), Seconds(Hero.RushFor), true});
	}
	if (Hero.Owed >= 0.5f)
	{
		All.Add({TEXT("SlippersOfDoingItTomorrow"), TEXT("Tomorrow's problem"), FString::Printf(TEXT("%.0f damage you have not dealt with yet"), FMath::CeilToFloat(Hero.Owed)), FString::Printf(TEXT("-%.0f"), FMath::CeilToFloat(Hero.Owed)), false});
	}
	if (Hero.BurnFor > 0.f)
	{
		All.Add({TEXT("Fireball"), TEXT("On fire"), FString::Printf(TEXT("%s damage a second. Stop, drop and complain."), *Neat(Hero.BurnHurts)), Seconds(Hero.BurnFor), false});
	}
	if (Hero.ChillFor > 0.f)
	{
		All.Add({TEXT("IceBolt"), TEXT("Freezing"), FString::Printf(TEXT("You move %.0f%% slower, and should have worn a coat"), Number("Spells", "Effects", "ChillSlowHero") * 100.f), Seconds(Hero.ChillFor), false});
	}
	if (Hero.ClampFor > 0.f)
	{
		All.Add({TEXT("TrafficCone"), TEXT("Clamped"), FString::Printf(TEXT("You move %.0f%% slower. You were on a double yellow."), (1.f - Number("Gameplay", "Hazards", "ClampSpeed")) * 100.f), Seconds(Hero.ClampFor), false});
	}
	if (Sim.GoldFireFor > 0.f)
	{
		All.Add({TEXT("Fireball"), TEXT("Your gold is on fire"), TEXT("Whoever lit it knows how it goes out"), Seconds(Sim.GoldFireFor), false});
	}
	if (Hero.Sandy > 0.001f)
	{
		All.Add({TEXT("Sandy"), TEXT("Sand in your boots"), FString::Printf(TEXT("You move %.0f%% slower. Walk it off somewhere less beachy."), Hero.Sandy * 100.f), FString::Printf(TEXT("-%.0f%%"), Hero.Sandy * 100.f), false});
	}
	if (Sheet.Winded)
	{
		All.Add({TEXT("Winded"), TEXT("Out of breath"), TEXT("No running until you have got some back"), FString(), false});
	}
	const float Size = 54.f;
	const float First = X - ((Size + 14.f) * static_cast<float>(All.Num()) - 14.f) * 0.5f;
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const FEffect& Now = All[I];
		const float Left = First + (Size + 14.f) * static_cast<float>(I);
		const FLinearColor Tint = Now.bGood ? Colour("Heal") : Colour("Warning");
		Panel(Left, Y, Size, Size, Tint);
		Icon(Now.Picture, Left + 3.f, Y + 3.f, Size - 6.f);
		// Which way it goes, for anyone who cannot tell red from green.
		Write(Now.bGood ? TEXT("+") : TEXT("-"), Left + Size - 5.f, Y - 5.f, "Small", Tint, EAlign::Right);
		Write(Now.Note, Left + Size * 0.5f, Y + Size + 3.f, "Tiny", Tint, EAlign::Centre);
		if (IsUnderCursor(Left, Y, Size, Size))
		{
			Write(Now.Name + TEXT(": ") + Now.About, X, Y - 38.f, "Small", Tint, EAlign::Centre);
		}
	}
}

void ACollapseHUD::DrawFind(const collapse::Simulation& Sim)
{
	if (Sim.LastItemFor <= 0.f || Sim.LastItem < 0)
	{
		return;
	}
	FString Where = FString::Printf(TEXT("On key %s"), *SlotKey(Sim.LastSlot));
	switch (Sim.LastSlot)
	{
	case collapse::Simulation::PutOn: Where = TEXT("You put it on"); break;
	case collapse::Simulation::InBag: Where = FString::Printf(TEXT("In your bag (%s)"), *KeyName("Character")); break;
	case collapse::Simulation::WithHealth: Where = FString::Printf(TEXT("%s drinks it"), *KeyName("Potion")); break;
	case collapse::Simulation::WithMana: Where = FString::Printf(TEXT("%s drinks it"), *KeyName("ManaPotion")); break;
	default: break;
	}
	const int32 Weapon = Sim.Rules.Gear.Items[Sim.LastItem].Weapon;
	const bool bInHand = Weapon >= 0 && Sim.Sheet().Weapons[Sim.Sheet().Held] == Weapon;
	if (bInHand)
	{
		Where = FString::Printf(TEXT("In your hand now (key %s), as it does more damage"), *SlotKey(Sim.Sheet().Held));
	}
	ItemCard(Sim, Sim.Rules.Gear.Items[Sim.LastItem], Wide * 0.5f - 390.f, 230.f, 780.f, Where, Colour(bInHand ? "Gold" : "Dim"));
}

void ACollapseHUD::DrawDoors(const collapse::Simulation& Sim)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	for (const collapse::Chamber& Room : Sim.Map.Chambers)
	{
		const collapse::Cell& Door = Sim.Map.Cells[Room.Door];
		const collapse::Vec At = Sim.Map.CenterOf(Room.Door);
		const float Far = (At - Sim.Leader().Pos).Length();
		if (Door.Kind != collapse::Tile::Brick || !Door.Seen || Far > Layout("DoorSign") || (Sim.Leader().Pos - At).Dot(Room.Front) < 0.f)
		{
			continue;
		}
		const FVector Spot = Project(CollapseStyle::ToWorld(At + Room.Front * 0.5f, 2.3f));
		if (Spot.Z <= 0.0)
		{
			continue;
		}
		const auto Goes = [&Door](float Each) { return FMath::CeilToInt32(Door.Health / FMath::Max(0.01f, Each)); };
		const FString Key = KeyName("Dig");
		const TCHAR* Picture = TEXT("DoorOpen");
		FString Title;
		FString How;
		FLinearColor Tint = Colour("Gold");
		float Whole = 0.f;
		if (Room.Way == collapse::WayIn::Strength)
		{
			Title = TEXT("Not locked");
			How = TEXT("Walk into the door to push it open");
			Tint = Colour("Heal");
		}
		else if (Room.Way == collapse::WayIn::Lock)
		{
			const int32 Left = Goes(static_cast<float>(Sheet.Get(collapse::Attribute::Dexterity)));
			Picture = TEXT("DoorLocked");
			Title = TEXT("Padlocked");
			How = FString::Printf(TEXT("Hit the door to pick the lock (%s): %d more %s. More Dexterity, fewer goes."), *Key, Left, Left == 1 ? TEXT("go") : TEXT("goes"));
			Whole = Tune->Number("Rooms", "Rooms", "LockHealth");
		}
		else
		{
			const int32 Left = Goes(Sheet.Digging * Tune->Number("Rooms", "Rooms", "RuneDoor"));
			Picture = TEXT("DoorSealed");
			Title = TEXT("Sealed by magic");
			How = FString::Printf(TEXT("Shoot it with a spell or a staff, or hit it with the pickaxe: %d more %s (%s)"), Left, Left == 1 ? TEXT("swing") : TEXT("swings"), *Key);
			Tint = Colour("Mana");
			Whole = Tune->Number("Rooms", "Rooms", "RuneHealth");
		}
		const float X = static_cast<float>(Spot.X) / U;
		const float Y = static_cast<float>(Spot.Y) / U;
		if (Far > Layout("DoorReach"))
		{
			// From further off, only what sort of door it is.
			const float Bob = 4.f * Pulse();
			Shine(TEXT("Soft"), X, Y - 60.f - Bob, 150.f, 150.f, Tint * 0.35f);
			Icon(Picture, X - 34.f, Y - 94.f - Bob, 68.f);
			Write(Title, X, Y - 26.f - Bob, "Small", Tint, EAlign::Centre);
			continue;
		}
		const float Broad = FMath::Max(WidthOf(Title, "Medium"), WidthOf(How, "Small")) + 128.f;
		const bool bStarted = Whole > 0.f && Door.Health < Whole - 0.01f;
		const float Words = X + 40.f;
		Panel(X - Broad * 0.5f, Y - 78.f, Broad, bStarted ? 86.f : 74.f, Tint);
		Icon(Picture, X - Broad * 0.5f + 10.f, Y - 77.f, 72.f);
		Write(Title, Words, Y - 74.f, "Medium", Tint, EAlign::Centre);
		Write(How, Words, Y - 40.f, "Small", Colour("Text"), EAlign::Centre);
		if (bStarted)
		{
			Bar(X - Broad * 0.5f + 20.f, Y - 8.f, Broad - 40.f, 6.f, 1.f - Door.Health / Whole, Tint);
		}
	}
}

/** Who everybody round the fire was, and whatever one of them is saying. */
void ACollapseHUD::DrawLate(const collapse::Simulation& Sim)
{
	const auto Over = [&](const collapse::Unit& Unit, FVector& Spot)
	{
		const collapse::Stats& Stats = Sim.StatsOf(Unit);
		Spot = Project(CollapseStyle::ToWorld(Unit.Pos, Tune->Number("Models", "Character." + Stats.Id, "Height") * Unit.Size + 0.35f));
		return Spot.Z > 0.0;
	};
	const collapse::Unit* Talker = nullptr;
	for (const collapse::Unit& Unit : Sim.Units)
	{
		FVector Spot;
		if (Unit.Guest < 0 || !Over(Unit, Spot))
		{
			continue;
		}
		if (Unit.Id == Sim.Talker && Sim.TalkFor > 0.f)
		{
			Talker = &Unit;
			continue; // it goes on top of everything
		}
		const float X = static_cast<float>(Spot.X) / U;
		const float Y = static_cast<float>(Spot.Y) / U;
		const collapse::Simulation::Departed& Late = Sim.Late[Unit.Guest];
		Write(CollapseStyle::ToFString(Sim.StatsOf(Unit).Label) + CollapseStyle::Text(*Tune, "UI", "Late", "After"), X, Y - 26.f, "Small", Colour("Text"), EAlign::Centre);
		Write(Late.Times == 1 ? FString(TEXT("killed by you")) : Late.Times == 2 ? FString(TEXT("killed by you, twice")) : FString::Printf(TEXT("killed by you, %d times"), Late.Times), X, Y - 2.f, "Tiny", Colour("Dim"), EAlign::Centre);
	}
	FVector Spot;
	if (!Talker || !Over(*Talker, Spot))
	{
		return;
	}
	const TArray<FString> Lines = Wrap(CollapseStyle::ToFString(Sim.Talk), 470.f, "Small");
	float W = WidthOf(CollapseStyle::ToFString(Sim.StatsOf(*Talker).Label), "Small");
	for (const FString& Line : Lines)
	{
		W = FMath::Max(W, WidthOf(Line, "Small"));
	}
	W += 40.f;
	const float H = 27.f * static_cast<float>(Lines.Num()) + 52.f;
	const float X = FMath::Clamp(static_cast<float>(Spot.X) / U, W * 0.5f + 10.f, Wide - W * 0.5f - 10.f);
	const float Y = FMath::Clamp(static_cast<float>(Spot.Y) / U - 20.f, H + 130.f, High - 220.f);
	Panel(X - W * 0.5f, Y - H, W, H, Colour("Shield"));
	// A tail, down to whoever it is.
	for (int32 I = 0; I < 9; ++I)
	{
		Box(X - 9.f + static_cast<float>(I), Y + 2.f * static_cast<float>(I), 18.f - 2.f * static_cast<float>(I), 2.f, Colour("Shield"));
	}
	Write(CollapseStyle::ToFString(Sim.StatsOf(*Talker).Label), X, Y - H + 8.f, "Small", Colour("Title"), EAlign::Centre);
	float At = Y - H + 37.f;
	for (const FString& Line : Lines)
	{
		Write(Line, X, At, "Small", Colour("Text"), EAlign::Centre);
		At += 27.f;
	}
}

void ACollapseHUD::Beckon(const FString& Text, const FVector& At, const FLinearColor& Tint)
{
	const FVector Spot = Project(At);
	if (Spot.Z <= 0.0)
	{
		return;
	}
	const float Bob = 7.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f);
	const float X = static_cast<float>(Spot.X) / U;
	const float Y = FMath::Max(static_cast<float>(Spot.Y) / U, 215.f) + Bob;
	const float W = WidthOf(Text, "Small") + 28.f;
	Shine(TEXT("Soft"), X, Y - 6.f, W * 1.1f, 120.f, Tint * 0.25f);
	Panel(X - W * 0.5f, Y - 72.f, W, 38.f, Tint);
	Write(Text, X, Y - 67.f, "Small", Colour("Text"), EAlign::Centre);
	for (int32 I = 0; I < 15; ++I)
	{
		// Wide at the top, and down to a point.
		const float Half = 17.f - static_cast<float>(I) * 1.15f;
		Box(X - Half, Y - 28.f + 2.f * static_cast<float>(I), Half * 2.f, 2.f, Tint);
	}
}

void ACollapseHUD::DrawWares(const collapse::Simulation& Sim)
{
	const auto Price = [&Sim](const collapse::Ware& Ware)
	{
		return Ware.Gems > 0 ? FString::Printf(TEXT("%d gold + %s"), Sim.Cost(Ware.Gold), *HowMany(Ware.Gems, TEXT("gem"))) : FString::Printf(TEXT("%d gold"), Sim.Cost(Ware.Gold));
	};
	if (Sim.State == collapse::Phase::Rest && Sim.HasForge && !Sim.AtForge())
	{
		for (const collapse::Unit& Unit : Sim.Units)
		{
			if (Unit.Kind == collapse::UnitKind::Friend && Sim.StatsOf(Unit).Id == "Smith")
			{
				Beckon(TEXT("Talk to me for more upgrade options"), CollapseStyle::ToWorld(Unit.Pos, 2.45f), FLinearColor(1.f, 0.42f, 0.10f));
			}
		}
	}
	if (Sim.HasShop && !Sim.AtKeeper() && (Sim.ShopAt - Sim.Leader().Pos).Length() < 9.f && Sim.Map.Cells[Sim.Map.IndexAt(Sim.ShopAt)].Seen)
	{
		Beckon(TEXT("Talk to me to buy and sell"), CollapseStyle::ToWorld(Sim.ShopAt, 2.45f), Colour("Gold"));
	}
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
	if (Sim.AtForge())
	{
		Panel(Middle - 260.f, Top + 80.f, 520.f, 56.f, FLinearColor(1.f, 0.42f, 0.10f));
		Write(FString::Printf(TEXT("%s: have a word with Dave"), *KeyName("Use")), Middle, Top + 91.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	if (Sim.AtKeeper() && Here < 0)
	{
		Panel(Middle - 260.f, Top + 80.f, 520.f, 56.f, Colour("Gold"));
		Write(FString::Printf(TEXT("%s: buy and sell"), *KeyName("Use")), Middle, Top + 91.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	if (Here < 0)
	{
		return;
	}
	const collapse::Ware& Ware = Sim.Wares[Here];
	const bool bCan = Sim.CanBuyWare(Here);
	const FString Instead = Beyond(Sim, Ware.Item);
	if (!Instead.IsEmpty())
	{
		const float Long = WidthOf(Instead, "Small") + 32.f;
		Panel(Middle - Long * 0.5f, Top - 142.f, Long, 40.f, Colour("Empty"));
		Write(Instead, Middle, Top - 137.f, "Small", Colour("Dim"), EAlign::Centre);
	}
	ItemCard(Sim, Sim.Rules.Gear.Items[Ware.Item], Middle - 390.f, Top - 90.f, 780.f, bCan ? FString::Printf(TEXT("%s: buy for %s"), *KeyName("Use"), *Price(Ware)) : Price(Ware) + TEXT(": more than you have"),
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
	const float Top = Sim.LastItemFor > 0.f ? 530.f : LevelledFor > 0.f ? 390.f : 290.f;
	Write(Said, Middle, Top, "Medium", Dim, EAlign::Centre);
	Write(bFinal ? CollapseStyle::ToFString(Skill.Final) : Name, Middle, Top + 34.f, "Large", Tint, EAlign::Centre);
	if (Level > 1 && !bFinal)
	{
		Write(FString::Printf(TEXT("Level %d"), Level), Middle, Top + 102.f, "Medium", Dim, EAlign::Centre);
	}
}

void ACollapseHUD::DrawMap(const collapse::Simulation& Sim, float Left, float Top, float Size, float Most)
{
	using collapse::Tile;
	const collapse::FloorMap& Map = Sim.Map;
	// The player is always in the middle, so where that is on the floor is for them to work out. It takes in as much as they
	// have seen, and no more.
	const collapse::Vec Centre = Sim.Leader().Pos;
	float Reach = Layout("MapNear");
	for (int32 I = 0; I < Map.Count(); ++I)
	{
		if (Map.Cells[I].Seen || (Sim.HasMap && Map.Cells[I].Kind != Tile::Bedrock && Map.Cells[I].Kind != Tile::Rock))
		{
			const collapse::Vec Off = Map.CenterOf(I) - Centre;
			Reach = FMath::Max3(Reach, FMath::Abs(Off.X) + 1.f, FMath::Abs(Off.Y) + 1.f);
		}
	}
	const float Dot = Size * 0.5f / FMath::Min(Reach, Most);
	const float MidX = Left + Size * 0.5f - Centre.Y * Dot;
	const float MidY = Top + Size * 0.5f + Centre.X * Dot;
	/** A box, cut off at the edge of the map. */
	const auto Clipped = [&](float X, float Y, float W, float H, const FLinearColor& Tint)
	{
		const float X0 = FMath::Max(X, Left);
		const float Y0 = FMath::Max(Y, Top);
		const float X1 = FMath::Min(X + W, Left + Size);
		const float Y1 = FMath::Min(Y + H, Top + Size);
		if (X1 > X0 && Y1 > Y0)
		{
			Box(X0, Y0, X1 - X0, Y1 - Y0, Tint);
		}
	};
	Box(Left - 4.f, Top - 4.f, Size + 8.f, Size + 8.f, FLinearColor(0.f, 0.f, 0.f, 0.7f));

	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	const FLinearColor Open(0.35f, 0.32f, 0.28f, 0.9f);
	const FLinearColor Unvisited(0.17f, 0.155f, 0.135f, 0.9f); // known only from the map
	const FLinearColor Lava(0.9f, 0.25f, 0.03f, 0.9f);
	const FLinearColor Obsidian(0.10f, 0.06f, 0.16f, 0.9f);
	const FLinearColor Walls(0.62f, 0.25f, 0.16f, 0.95f);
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
		case Tile::Brick: return Walls;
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
				Clipped(MidX + static_cast<float>(Row) * Thick, MidY - (static_cast<float>(Column) + Shift) * Along,
					Thick, static_cast<float>(Column - Start) * Along, Strip);
			}
			Start = Column;
		}
	}
	const auto Mark = [&](collapse::Vec P, float Side, const FLinearColor& Tint)
	{
		Clipped(MidX + P.Y * Dot - Side * 0.5f, MidY - P.X * Dot - Side * 0.5f, Side, Side, Tint);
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
		Mark(Loot.Pos, 6.f, Loot.Item == collapse::Loot::Money ? Colour("Gold") : Colour("Heal"));
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Unit.Kind == collapse::UnitKind::Hero)
		{
			const bool bUs = &Unit == &Sim.Leader();
			if (bUs && !Sim.Together)
			{
				Mark(Unit.Pos, 8.f, Colour("Text"));
			}
			else if (!Unit.Away && (bUs || Sim.SameTeam(Unit.Type, Sim.Controlled)))
			{
				// The rest have to be found. White round the edge is you, and somebody lying about blinks.
				Mark(Unit.Pos, bUs ? 13.f : 11.f, bUs ? Colour("Text") : FLinearColor(0.f, 0.f, 0.f, 0.8f));
				Mark(Unit.Pos, bUs ? 9.f : 8.f, Player(Unit.Type) * (Unit.Alive ? 1.f : 0.25f + 0.75f * Pulse()));
			}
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
	FLinearColor Tint = Colour(Sim.HasMap ? "MapArrow" : "Exit") * Glow;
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

/** Whose room this is, for a moment, and how the one in charge is doing. */
void ACollapseHUD::DrawRoom(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const bool bFighting = std::any_of(Sim.Units.begin(), Sim.Units.end(), [](const collapse::Unit& Unit) { return Unit.Kind == collapse::UnitKind::Boss && Unit.Awake && Unit.Alive; });
	const collapse::Unit* Elite = Sim.EliteOf(Sim.Map.ChamberAt(Sim.Leader().Pos));
	for (const collapse::Unit& Unit : Sim.Units)
	{
		// It may well have followed you out.
		Elite = !Elite && Unit.Alive && Unit.Trait >= 0 && Unit.Awake && !Unit.Dozing && (Unit.Pos - Sim.Leader().Pos).Length() < 7.f ? &Unit : Elite;
	}
	if (Elite && !bFighting && Sim.RoomFor <= 0.f)
	{
		Write(CollapseStyle::ToFString(Sim.NameOf(*Elite)), Middle, 118.f, "Small", Elite->Dozing ? Colour("Dim") : Colour("Text"), EAlign::Centre);
		Bar(Middle - 200.f, 146.f, 400.f, 12.f, Elite->Health / Elite->MaxHealth, Colour("Health"));
	}
	if (Sim.RoomFor <= 0.f || Sim.RoomCard < 0 || Sim.RoomCard >= static_cast<int32>(Sim.Map.Chambers.size()))
	{
		return;
	}
	const collapse::RoomDef& Room = Sim.Cast.Rooms[Sim.Map.Chambers[Sim.RoomCard].Who];
	const float Age = Tune->Number("Rooms", "Rooms", "IntroTime") - Sim.RoomFor;
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.18f, 0.f, 1.f), 3.f);
	const float Out = FMath::Clamp(Sim.RoomFor / 0.25f, 0.f, 1.f);
	const auto Faded = [Out](FLinearColor Tint, float Share) { Tint.A *= FMath::Clamp(Share, 0.f, 1.f) * Out; return Tint; };
	const float Top = 176.f;
	Box(0.f, Top, Wide, 178.f * In, FLinearColor(0.f, 0.f, 0.f, 0.72f * Out));
	Box(0.f, Top, Wide, 2.f, Faded(Colour("Gold"), In));
	Box(0.f, Top + 178.f * In, Wide, 2.f, Faded(Colour("Gold"), In));
	Write(CollapseStyle::ToFString(Room.Label).ToUpper(), Middle - (1.f - In) * 260.f, Top + 14.f, "Large", Faded(Colour("Text"), In), EAlign::Centre);
	Write(CollapseStyle::ToFString(Room.About), Middle, Top + 84.f, "Medium", Faded(Colour("Dim"), (Age - 0.12f) * 6.f), EAlign::Centre);
	if (const collapse::Unit* Boss = Sim.EliteOf(Sim.RoomCard))
	{
		Write(TEXT("With ") + CollapseStyle::ToFString(Sim.NameOf(*Boss)), Middle, Top + 124.f, "Medium", Faded(Colour("Warning"), (Age - 0.24f) * 6.f), EAlign::Centre);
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
		case EventKind::GoldBurnt:
		case EventKind::Ticketed:
		case EventKind::Robbed: Number.Text = FString::Printf(TEXT("-%d gold"), Event.Amount); Number.Colour = Colour("Warning"); break;
		case EventKind::GoldFound: Number.Text = FString::Printf(TEXT("+%d gold"), Event.Amount); Number.Colour = Colour("Gold"); break;
		case EventKind::GemFound: Number.Text = TEXT("+") + HowMany(Event.Amount, TEXT("gem")); Number.Colour = Colour("Gems"); break;
		case EventKind::XpGained: Number.At.Z += 60.f; Number.Text = FString::Printf(TEXT("+%d XP"), Event.Amount); Number.Colour = Colour("Xp"); break;
		case EventKind::LevelUp: LevelledFor = Layout("LevelUpTime"); continue; // right across the screen instead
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
		Choice(Rows[I].Label, Middle, High - 38.f - 62.f * static_cast<float>(Rows.Num() - I), 420.f, "Menu", I == Menu.Selected, I);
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
		Panel(X - W * 0.5f, Top, W, 250.f, bPicked ? Colour("Gold") : Colour("Empty"));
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
	if (Menu.Page == EMenuPage::Scores)
	{
		const ACollapseGameMode* const Mode = GetWorld()->GetAuthGameMode<ACollapseGameMode>();
		Write(Mode->GetBoardNote(), Middle, 158.f, "Small", Colour("Dim"), EAlign::Centre);
		DrawScores(Mode->GetBest(), -1, 196.f, FCollapseOptions::MostScores);
		Choice(Rows[0].Label, Middle, High - 96.f, 260.f, "Medium", true, 0);
		return;
	}
	if (Menu.Page == EMenuPage::Credits)
	{
		// What the licences of what is in here ask for, and what anybody might like to know.
		float Y = 190.f;
		for (const std::string& Which : Tune->Sections("UI", "Credit."))
		{
			Section(CollapseStyle::Text(*Tune, "UI", Which.c_str(), "Title"), Middle - 620.f, Y, 1240.f);
			Y += 58.f;
			for (const FString& Line : Wrap(CollapseStyle::Text(*Tune, "UI", Which.c_str(), "Words"), 1240.f, "Small"))
			{
				Write(Line, Middle, Y, "Small", Colour("Text"), EAlign::Centre);
				Y += 29.f;
			}
			Y += 24.f;
		}
		Choice(Rows[0].Label, Middle, High - 96.f, 260.f, "Medium", true, 0);
		return;
	}
	if (Menu.Page == EMenuPage::Help)
	{
		DrawHelp();
		Choice(Rows[0].Label, Middle, High - 110.f, 260.f, "Medium", true, 0);
		return;
	}
	const bool bList = Menu.Page == EMenuPage::Options || Menu.Page == EMenuPage::Controls;
	const bool bKeys = Menu.Page == EMenuPage::Controls;
	const float W = 860.f;
	float Y = bKeys ? 160.f : bList ? 190.f : 340.f;
	const float Step = bKeys ? FMath::Min(50.f, (High - 30.f - Y) / static_cast<float>(FMath::Max(1, Rows.Num()))) : bList ? 54.f : 72.f;
	const float Down = bKeys ? Step * 0.5f - 18.f : 9.f;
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
		Write(Row.Label, Left + 22.f, Y + Down, "Medium", bPicked ? Colour("Gold") : Colour("Text"));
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
			Write(Row.Value, Right, Y + Down, "Medium", bWaiting ? Colour("Warning") : bPicked ? Colour("Gold") : Colour("Text"), EAlign::Right);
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
		{FCollapseOptions::KeyNames(*Tune, "Dig"), TEXT("Swing your pickaxe, at rock or at whatever is in the way. Hold to keep going.")},
		{FCollapseOptions::KeyNames(*Tune, "Weapon"), TEXT("Use your weapon. One press, one attack.")},
		{Key("Stand"), TEXT("Hold to stand still while you aim")},
		{Key("Use"), TEXT("In a shop, buy what you are standing at, or talk to buy and sell")},
		{TEXT("1 to 4, ") + Key("SlotFive") + TEXT(" ") + Key("SlotSix"), TEXT("Take that weapon in your hand, cast that spell or drink that potion")},
		{TEXT("7 to 0"), TEXT("Cast a spell. Books teach you them, and a scroll casts one once.")},
		{Key("Sprint"), TEXT("Run while you walk, or dig faster while you dig, for as long as your stamina lasts")},
		{Key("Jump"), TEXT("Jump over lava, and out of the way. It takes stamina.")},
		{Key("Potion") + TEXT(" ") + Key("ManaPotion"), TEXT("Drink a potion of health, or of mana")},
		{Key("Character"), TEXT("Everything of yours: stats, what you wear, your bag and your slots")},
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

float ACollapseHUD::DrawScores(const std::vector<collapse::RunScore>& Best, int32 Place, float Y, int32 Most)
{
	const float W = 1500.f;
	const float Left = (Wide - W) * 0.5f;
	const float Row = 58.f;
	const int32 Count = FMath::Min(Most, static_cast<int32>(Best.size()));
	const float Tall = 96.f + Row * static_cast<float>(FMath::Max(Count, 1)) + 20.f;
	Slab(Left, Y, W, Tall);
	if (Count == 0)
	{
		Write(TEXT("Nobody has gone down yet. Or nobody has come back to say so."), Wide * 0.5f, Y + 72.f, "Medium", Colour("Dim"), EAlign::Centre);
		return Y + Tall;
	}
	// Where each column starts, or ends if it is a number.
	const float Who = Left + 110.f, Floor = Left + 640.f, Level = Left + 740.f, Bosses = Left + 860.f, Gold = Left + 1010.f, Time = Left + 1120.f, Ending = Left + 1150.f;
	const auto Heads = [&](const TCHAR* Text, float X, EAlign Align) { Write(Text, X, Y + 34.f, "Small", Colour("Dim"), Align); };
	Heads(TEXT("Who"), Who, EAlign::Left);
	Heads(TEXT("Floor"), Floor, EAlign::Right);
	Heads(TEXT("Level"), Level, EAlign::Right);
	Heads(TEXT("Bosses"), Bosses, EAlign::Right);
	Heads(TEXT("Gold"), Gold, EAlign::Right);
	Heads(TEXT("Time"), Time, EAlign::Right);
	Heads(TEXT("What became of them"), Ending, EAlign::Left);
	Sign("Line", Left + 40.f, Y + 62.f, W - 80.f, 16.f, Colour("Bronze"));
	const FLinearColor Medals[3] = {Colour("Gold"), Colour("Common"), FLinearColor(0.60f, 0.28f, 0.10f)};
	float Top = Y + 84.f;
	for (int32 I = 0; I < Count; ++I)
	{
		const collapse::RunScore& Run = Best[I];
		const bool bMine = I == Place;
		const FLinearColor Tint = bMine ? Colour("Gold") : Colour("Text");
		Box(Left + 34.f, Top, W - 68.f, Row - 6.f, bMine ? FLinearColor(1.f, 0.75f, 0.35f, 0.10f + 0.10f * Pulse()) : FLinearColor(1.f, 1.f, 1.f, I % 2 == 0 ? 0.035f : 0.f));
		Write(FString::FromInt(I + 1), Left + 72.f, Top + 7.f, "Heading", I < 3 ? Medals[I] : Colour("Dim"), EAlign::Centre);
		const FString Name = CollapseStyle::ToFString(Run.Name);
		Write(Name, Who, Top + 8.f, "Medium", Tint);
		Write(CollapseStyle::ToFString(Run.Class), Who + WidthOf(Name, "Medium") + 14.f, Top + 14.f, "Small", Colour("Dim"));
		Write(Run.Won ? FString(TEXT("Out!")) : FString::FromInt(Run.Floor), Floor, Top + 8.f, "Medium", Run.Won ? Colour("Exit") : Tint, EAlign::Right);
		Write(FString::FromInt(Run.Level), Level, Top + 8.f, "Medium", Tint, EAlign::Right);
		Write(FString::FromInt(Run.Bosses), Bosses, Top + 8.f, "Medium", Tint, EAlign::Right);
		const FString Earned = FString::FromInt(Run.Gold);
		Write(Earned, Gold, Top + 8.f, "Medium", Colour("Gold"), EAlign::Right);
		Sign("Coin", Gold - WidthOf(Earned, "Medium") - 32.f, Top + 12.f, 26.f, 26.f);
		Write(FString::Printf(TEXT("%d:%02d"), Run.Seconds / 60, Run.Seconds % 60), Time, Top + 8.f, "Medium", Tint, EAlign::Right);
		const TArray<FString> Said = Wrap(CollapseStyle::ToFString(Run.Ending), Left + W - 44.f - Ending, "Tiny");
		for (int32 Line = 0; Line < FMath::Min(2, Said.Num()); ++Line)
		{
			Write(Said[Line], Ending, Top + (Said.Num() == 1 ? 15.f : 5.f) + 21.f * static_cast<float>(Line), "Tiny", Colour("Dim"));
		}
		Top += Row;
	}
	return Y + Tall;
}

void ACollapseHUD::DrawLesson(const collapse::Simulation& Sim)
{
	if (!Sim.InLesson())
	{
		return;
	}
	const collapse::Simulation::LessonStep& Now = Sim.Lessons[Sim.Lesson];
	// The keys are filled in here, because the player may have moved them.
	FString Task = CollapseStyle::ToFString(Now.Task);
	FString Before;
	FString After;
	while (Task.Split(TEXT("{"), &Before, &After))
	{
		FString Action;
		FString Rest;
		if (!After.Split(TEXT("}"), &Action, &Rest))
		{
			break;
		}
		Task = Before + KeyName(TCHAR_TO_UTF8(*Action)) + Rest;
	}
	const float Middle = Wide * 0.5f;
	const float W = 1000.f;
	// What he said stays up until the next step, for anybody who was busy hitting Gary.
	const TArray<FString> Said = Wrap(TEXT("\u201C") + CollapseStyle::Text(*Tune, "Gameplay", ("Say." + Now.Say).c_str(), "Words") + TEXT("\u201D"), W - 90.f, "Medium");
	const TArray<FString> Lines = Wrap(Task, W - 90.f, "Medium");
	const float Tall = 132.f + 36.f * static_cast<float>(Said.Num() + Lines.Num());
	const float Y = 18.f;
	Slab(Middle - W * 0.5f, Y, W, Tall);
	Section(FString::Printf(TEXT("Tutorial, %d of %d"), Sim.Lesson + 1, static_cast<int32>(Sim.Lessons.size())), Middle - W * 0.5f + 30.f, Y + 16.f, W - 60.f);
	float Top = Y + 68.f;
	for (const FString& Line : Said)
	{
		Write(Line, Middle, Top, "Medium", Colour("Title"), EAlign::Centre);
		Top += 36.f;
	}
	Top += 10.f;
	for (const FString& Line : Lines)
	{
		Write(Line, Middle, Top, "Medium", Colour("Text"), EAlign::Centre);
		Top += 36.f;
	}
	const float Share = Sim.LessonDone / FMath::Max(0.01f, Now.Many);
	Bar(Middle - 200.f, Top + 12.f, 400.f, 8.f, Share, Share >= 1.f ? Colour("Heal") : Colour("Gold"));
	Write(FString::Printf(TEXT("%s to skip this one"), *KeyName("Confirm")), Middle + W * 0.5f - 36.f, Top + 4.f, "Tiny", Colour("Dim"), EAlign::Right);
}

void ACollapseHUD::DrawEnd(const collapse::Simulation& Sim, const std::vector<collapse::RunScore>& Best, int32 Place)
{
	const float Middle = Wide * 0.5f;
	const bool bWon = Sim.State == collapse::Phase::Won;
	Numbers.Reset();
	Backdrop();
	Write(bWon ? TEXT("You escaped!") : Sim.TimeLeft <= 0.f ? TEXT("Buried") : TEXT("You died"), Middle, 40.f, "Title", bWon ? Colour("Exit") : Colour("Warning"), EAlign::Centre);
	Write(bWon ? FString(TEXT("All ten floors cleared.")) : CollapseStyle::ToFString(Sim.LostReason), Middle, 180.f, "Medium", Colour("Text"), EAlign::Centre);
	Write(CollapseStyle::ToFString(Sim.Guilt()), Middle, 218.f, "Medium", Colour("Warning"), EAlign::Centre);
	// What there is to show for it.
	const TPair<FString, FString> Shows[] = {{FString::FromInt(Sim.Plan.Number), TEXT("floor")}, {FString::FromInt(Sim.Sheet().Level), TEXT("level")}, {FString::FromInt(Sim.BossesBeaten), TEXT("bosses")},
		{FString::FromInt(Sim.Kills), TEXT("kills")}, {FString::FromInt(Sim.Purse.GoldEarned), TEXT("gold earned")}};
	const float Step = 210.f;
	float X = Middle - Step * 2.5f + 8.f;
	for (const TPair<FString, FString>& Thing : Shows)
	{
		Panel(X, 270.f, Step - 16.f, 92.f, Colour("Bronze"));
		Write(Thing.Key, X + (Step - 16.f) * 0.5f, 276.f, "Menu", Colour("Gold"), EAlign::Centre);
		Write(Thing.Value, X + (Step - 16.f) * 0.5f, 330.f, "Small", Colour("Dim"), EAlign::Centre);
		X += Step;
	}
	const ACollapseGameMode* const Mode = GetWorld()->GetAuthGameMode<ACollapseGameMode>();
	const bool bShared = Mode->IsShared();
	const FString Standing = bShared && !Mode->IsRanked() ? FString(TEXT("You are keeping your runs to yourself"))
		: Place < 0 ? FString(TEXT("Not one for the leaderboard")) : Place == 0 ? FString(bShared ? TEXT("Nobody anywhere has done better") : TEXT("The best run yet"))
		: FString::Printf(TEXT("%s number %d on the leaderboard"), bShared ? TEXT("Your best is") : TEXT("That is"), Place + 1);
	Write(Standing, Middle, 388.f, "Heading", Place >= 0 ? Colour("Title") : Colour("Dim"), EAlign::Centre);
	DrawScores(Best, Place, 440.f, 7);
	Next(FString::Printf(TEXT("Back to the start screen (%s)"), *KeyName("Confirm")), High - 62.f);
}

// ---- Playing together ----------------------------------------------------------------------------

void ACollapseHUD::Likeness(const collapse::Simulation& Sim, const collapse::HeroSheet& Sheet, float X, float Y, float Size, bool bDead)
{
	const std::string& Class = Sim.Rules.Classes[Sheet.Class].Id;
	const FString Picture = Tune->Has("UI", "ClassPictures", Class) ? CollapseStyle::Text(*Tune, "UI", "ClassPictures", Class.c_str()) : FString(TEXT("EtherealPickaxe"));
	Panel(X, Y, Size, Size, bDead ? Colour("Empty") : Colour("Bronze"));
	Icon(Picture, X + Size * 0.08f, Y + Size * 0.08f, Size * 0.84f, bDead ? FLinearColor(0.25f, 0.25f, 0.25f, 0.7f) : FLinearColor::White);
}

FLinearColor ACollapseHUD::Player(int32 Which) const
{
	return CollapseStyle::OfPlayer(*Tune, Which);
}

void ACollapseHUD::DrawRescues(const collapse::Simulation& Sim, const FCollapseParty& Party)
{
	const float Whole = Tune->Number("Gameplay", "Together", "RescueTime");
	const auto Going = [&](const FString& Text, float Y, float Helped)
	{
		const float W = FMath::Max(360.f, WidthOf(Text, "Medium") + 60.f);
		const float X = Wide * 0.5f - W * 0.5f;
		Panel(X, Y, W, 74.f, Colour("Heal"));
		Write(Text, Wide * 0.5f, Y + 9.f, "Medium", Colour("Text"), EAlign::Centre);
		Bar(X + 20.f, Y + 50.f, W - 40.f, 12.f, Helped / Whole, Colour("Heal"));
	};
	const auto Left = [Whole](float Helped) { return FMath::Max(1, FMath::CeilToInt32(Whole - Helped)); };
	if (Party.IsWatching())
	{
		// Somebody may be doing something about us.
		const int32 Me = Party.Get().Me();
		const collapse::Unit& Us = Party.Get().Shown().BodyOf(Me);
		if (!Us.Alive && !Us.Away && Us.HelpedBy >= 0)
		{
			Going(FString::Printf(TEXT("%s is bringing you round: %d"), *Party.NameOf(Us.HelpedBy), Left(Us.Helped)), 236.f, Us.Helped);
		}
		return;
	}
	for (int32 P = 0; P < Sim.HeroCount(); ++P)
	{
		const collapse::Unit& Body = Sim.Units[P];
		if (Body.Alive || Body.Away || P == Sim.Controlled || !Sim.Map.Cells[Sim.Map.IndexAt(Body.Pos)].Seen)
		{
			continue;
		}
		const bool bOurs = Sim.SameTeam(P, Sim.Controlled);
		const FVector Spot = Project(CollapseStyle::ToWorld(Body.Pos, 0.6f));
		if (Spot.Z > 0.0)
		{
			const float X = static_cast<float>(Spot.X) / U;
			const float Y = static_cast<float>(Spot.Y) / U;
			Write(Party.NameOf(P), X, Y - 74.f, "Small", Player(P), EAlign::Centre);
			Write(!bOurs ? TEXT("dead, and not one of yours") : Body.HelpedBy >= 0 ? TEXT("coming round") : TEXT("stand here to bring them round"), X, Y - 50.f, "Tiny", bOurs ? FMath::Lerp(Colour("Heal"), Colour("Text"), Pulse()) : Colour("Dim"), EAlign::Centre);
			if (Body.HelpedBy >= 0)
			{
				Bar(X - 60.f, Y - 24.f, 120.f, 8.f, Body.Helped / Whole, Colour("Heal"));
			}
		}
		if (Body.HelpedBy == Sim.Controlled)
		{
			Going(Sim.Leader().SinceHurt < 1.f && Body.Helped < 1.f ? FString(TEXT("You were hit. Starting again")) : FString::Printf(TEXT("Bringing %s round: %d. Don't get hit"), *Party.NameOf(P), Left(Body.Helped)), 620.f, Body.Helped);
		}
	}
}

void ACollapseHUD::DrawSwap(const collapse::Simulation& Sim, float X, float Y, float W, int32& Over, FString& About)
{
	const FCollapseParty* const Party = GetWorld()->GetAuthGameMode<ACollapseGameMode>()->GetParty();
	const int32 Who = Sim.TradeWith;
	const float Middle = X + W * 0.5f;
	if (!Party || Who < 0)
	{
		Section(TEXT("Trade"), X, Y + 20.f, W);
		return;
	}
	const FString Name = Party->NameOf(Who);
	const collapse::Personal& Them = Sim.Of(Who);
	const bool bOpen = Sim.IsTrading();
	const float Size = 84.f;
	const float Step = (W - Size) / 3.f;
	const auto Table = [&](const std::vector<int>& Puts, float Top, int32 Id, const FLinearColor& Edge)
	{
		for (int32 I = 0; I < collapse::Simulation::MostPuts; ++I)
		{
			const float Left = X + Step * static_cast<float>(I % 4);
			const float Row = Top + 92.f * static_cast<float>(I / 4);
			const bool bThere = I < static_cast<int32>(Puts.size());
			if (ItemSquare(Sim, bThere ? Puts[I] : -1, Left, Row, Size, -1))
			{
				Over = Puts[I];
				About = Id < 0 ? FString::Printf(TEXT("%s would give you this"), *Name) : FString(TEXT("Click to take it back"));
			}
			if (Id >= 0)
			{
				Hot(Id + I, Left, Row, Size, Size);
			}
			if (bThere)
			{
				Box(Left, Row + Size - 4.f, Size, 4.f, Edge);
			}
		}
	};

	// ---- Yours.
	Section(TEXT("You give"), X, Y + 20.f, W);
	Table(Sim.Puts, Y + 74.f, HotPut, Player(Sim.Controlled));
	float At = Y + 264.f;
	for (int32 Sort = 0; Sort < 2; ++Sort)
	{
		Sign(Sort == 0 ? "Coin" : "Gem", X, At + 4.f, 34.f, 34.f);
		Write(FString::FromInt(Sort == 0 ? Sim.PutsGold : Sim.PutsGems), X + 46.f, At + 4.f, "Medium", Colour(Sort == 0 ? "Gold" : "Gems"));
		for (int32 I = 0; I < 3; ++I)
		{
			const int32 Which = Sort * 3 + I;
			const float Left = X + W - 252.f + 86.f * static_cast<float>(I);
			const bool bLit = bOpen && IsUnderCursor(Left, At, 80.f, 42.f);
			Panel(Left, At, 80.f, 42.f, bLit ? Colour("Gold") : Colour("Empty"));
			Write(FString::Printf(TEXT("%+d"), Piles[Which]), Left + 40.f, At + 7.f, "Small", bOpen ? Colour("Text") : Colour("Dim"), EAlign::Centre);
			Hot(HotMoney + Which, Left, At, 80.f, 42.f);
		}
		At += 50.f;
	}

	// ---- Theirs.
	At += 6.f;
	Section(FString::Printf(TEXT("%s gives"), *Name), X, At, W);
	Table(Them.Puts, At + 54.f, -1, Player(Who));
	At += 244.f;
	Sign("Coin", X, At, 34.f, 34.f);
	Write(FString::FromInt(Them.PutsGold), X + 46.f, At, "Medium", Colour("Gold"));
	Sign("Gem", X + W * 0.5f, At, 34.f, 34.f);
	Write(FString::FromInt(Them.PutsGems), X + W * 0.5f + 46.f, At, "Medium", Colour("Gems"));
	At += 52.f;

	// ---- And whether that is that.
	if (!bOpen)
	{
		Write(FString::Printf(TEXT("Waiting for %s"), *Name), Middle, At, "Medium", FMath::Lerp(Colour("Warning"), Colour("Text"), Pulse()), EAlign::Centre);
		Write(FString::Printf(TEXT("They press %s next to you"), *KeyName("Use")), Middle, At + 38.f, "Small", Colour("Dim"), EAlign::Centre);
		return;
	}
	const bool bNothing = Sim.Puts.empty() && Them.Puts.empty() && Sim.PutsGold + Sim.PutsGems + Them.PutsGold + Them.PutsGems == 0;
	const bool bGift = !bNothing && Them.Puts.empty() && Them.PutsGold + Them.PutsGems == 0;
	Write(Them.Agreed ? FString::Printf(TEXT("%s has said yes"), *Name) : bNothing ? FString(TEXT("Click your things to offer them")) : bGift ? FString(TEXT("You'd get nothing for that")) : FString::Printf(TEXT("%s hasn't said yes yet"), *Name),
		Middle, At, "Small", Them.Agreed ? Colour("Heal") : bGift ? Colour("Warning") : Colour("Dim"), EAlign::Centre);
	Press(Sim.Agreed ? FString(TEXT("On second thoughts")) : FString(TEXT("It's a deal")), X + 50.f, At + 36.f, W - 100.f, !bNothing, Sim.Agreed ? Colour("Warning") : Colour("Heal"), HotAgree);
	Write(TEXT("Any change takes both answers back"), Middle, At + 104.f, "Tiny", Colour("Dim"), EAlign::Centre);
}

void ACollapseHUD::DrawInvite()
{
	const FCollapseSteam::FInvite* const Asked = FCollapseSteam::Get().Asked();
	if (!Asked)
	{
		return;
	}
	const FString Text = FString::Printf(TEXT("%s wants you to come and play. %s: go, %s: not now"), *Asked->From, *KeyName("ComeAlong"), *KeyName("NotNow"));
	const float W = WidthOf(Text, "Medium") + 60.f;
	const float X = Wide * 0.5f;
	Shine(TEXT("Soft"), X, 28.f, W * 1.2f, 130.f, Colour("Heal") * (0.2f + 0.25f * Pulse()));
	Panel(X - W * 0.5f, 4.f, W, 48.f, Colour("Heal"));
	Write(Text, X, 11.f, "Medium", Colour("Text"), EAlign::Centre);
}

void ACollapseHUD::DrawFriends(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	const float Middle = Wide * 0.5f;
	Backdrop();
	Write(Menu.Title(), Middle, 60.f, "Large", Colour("Title"), EAlign::Centre);
	Write(TEXT("They need The Collapse open to get the invitation. It comes up at the top of their screen."), Middle, 134.f, "Small", Colour("Dim"), EAlign::Centre);
	const float Left = Middle - 430.f;
	float Y = 190.f;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FMenuRow& Row = Rows[I];
		const bool bPicked = I == Menu.Selected;
		if (Row.Does != EMenuDoes::AskAlong)
		{
			Choice(Row.Label, Middle, Y + 20.f, 420.f, "Menu", bPicked, I);
			continue;
		}
		Box(Left, Y, 860.f, 46.f, bPicked ? FLinearColor(1.f, 0.75f, 0.35f, 0.13f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
		Write(Row.Label, Left + 22.f, Y + 7.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"));
		const FCollapseSteam::FFriend* const One = FCollapseSteam::Get().Friends().IsValidIndex(Row.Which) ? &FCollapseSteam::Get().Friends()[Row.Which] : nullptr;
		Write(bPicked && One && !One->bInvited ? FString(TEXT("Invite")) : Row.Value, Left + 838.f, Y + 9.f, "Small", One && One->bInvited ? Colour("Heal") : One && One->bPlaying ? Colour("Gold") : Colour("Dim"), EAlign::Right);
		Hot(I, Left, Y, 860.f, 46.f);
		Y += 51.f;
	}
	if (Rows.Num() <= 1)
	{
		Write(TEXT("Nobody on your friends list is online"), Middle, 200.f + 120.f, "Medium", Colour("Dim"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawTeam(const collapse::Simulation& Sim, const FCollapseParty& Party)
{
	const collapse::Session& Net = Party.Get();
	const collapse::Dungeon& All = Net.Shown();
	const float X = Layout("Margin");
	float Y = X + 176.f;
	const float Size = 62.f;
	const float W = 210.f;
	for (int32 P = 0; P < All.Players(); ++P)
	{
		if (P == Party.Watched() || !(All.MindOf(P).Party >= 0 && All.MindOf(P).Party == All.MindOf(Party.Watched()).Party))
		{
			continue;
		}
		const collapse::Unit& Body = All.BodyOf(P);
		const collapse::HeroSheet& Sheet = All.SheetOf(P);
		const collapse::Dungeon::Where Where = All.WhereIs(P);
		const bool bDead = Where == collapse::Dungeon::Where::Dead;
		Likeness(Sim, Sheet, X, Y, Size, bDead);
		Box(X - 7.f, Y, 4.f, Size, Player(P));
		Write(Party.NameOf(P), X + Size + 12.f, Y - 5.f, "Small", bDead ? Colour("Dim") : Player(P));
		Write(FString::Printf(TEXT("%s, level %d"), *CollapseStyle::ToFString(Sim.Rules.Classes[Sheet.Class].Label), Sheet.Level), X + Size + 12.f, Y + 19.f, "Tiny", Colour("Dim"));
		const bool bWaits = bDead && !Party.IsWatching() && !Body.Away && Sim.Units.size() > static_cast<size_t>(P) && &All.PlaceOf(P) == &All.PlaceOf(Party.Watched());
		const TCHAR* const Else = bWaits ? TEXT("dead: go and stand over them") : bDead ? TEXT("dead") : !Net.Guests()[P].Here ? TEXT("lost touch") : Where == collapse::Dungeon::Where::Below ? TEXT("waiting below") : Where == collapse::Dungeon::Where::Out ? TEXT("got out")
			: Where == All.WhereIs(Party.Watched()) ? nullptr : Where == collapse::Dungeon::Where::Cave ? TEXT("resting") : TEXT("still up there");
		if (Else)
		{
			Write(Else, X + Size + 12.f, Y + 40.f, "Tiny", bDead ? Colour("Warning") : Colour("Title"));
		}
		else
		{
			Bar(X + Size + 12.f, Y + 45.f, W, 13.f, Body.Health / FMath::Max(1.f, Body.MaxHealth), Colour("Health"));
		}
		Y += Size + 18.f;
	}
}

void ACollapseHUD::DrawOthers(const collapse::Simulation& Sim, const FCollapseParty& Party)
{
	const float Middle = Wide * 0.5f;
	for (int32 P = 0; P < Sim.HeroCount(); ++P)
	{
		const collapse::Unit& Unit = Sim.Units[P];
		if (P == Sim.Controlled || !Sim.IsUp(P) || !Sim.Map.Cells[Sim.Map.IndexAt(Unit.Pos)].Seen)
		{
			continue;
		}
		const FVector Head = Project(CollapseStyle::ToWorld(Unit.Pos, Layout("NameHeight")));
		if (Head.Z <= 0.0)
		{
			continue;
		}
		const float X = static_cast<float>(Head.X) / U;
		const float Up = static_cast<float>(Head.Y) / U - 26.f;
		const bool bFriend = Sim.SameTeam(P, Sim.Controlled);
		Write(Party.NameOf(P), X, Up - 24.f, "Small", Player(P), EAlign::Centre);
		Write(CollapseStyle::ToFString(Sim.Rules.Classes[Sim.Sheets[P].Class].Label), X, Up, "Tiny", Colour("Dim"), EAlign::Centre);
		if (bFriend)
		{
			Bar(X - 45.f, Up + 24.f, 90.f, 6.f, Unit.Health / FMath::Max(1.f, Unit.MaxHealth), Colour("Health"));
		}
	}
	DrawRescues(Sim, Party);
	if (Party.IsWatching())
	{
		const collapse::Dungeon& All = Party.Get().Shown();
		const int32 Me = Party.Get().Me();
		const bool bFight = All.IsPlaying(Me);
		Box(Middle - 470.f, 148.f, 940.f, 76.f, FLinearColor(0.f, 0.f, 0.f, 0.75f));
		Write(FString::Printf(TEXT("%s %s"), bFight ? TEXT("There is a fight on. You are watching") : TEXT("You are watching"), *Party.NameOf(Party.Watched())), Middle, 154.f, "Medium", Colour("Title"), EAlign::Centre);
		const FString Why = All.WhereIs(Me) == collapse::Dungeon::Where::Dead ? CollapseStyle::ToFString(All.MindOf(Me).LostReason) : All.WhereIs(Me) == collapse::Dungeon::Where::Below ? FString(TEXT("You are down already")) : FString(TEXT("You got out"));
		Write(bFight ? FString(TEXT("Nothing can happen to you meanwhile")) : FString::Printf(TEXT("%s. %s: somebody else"), *Why.Replace(TEXT("."), TEXT("")), *KeyName("Character")), Middle, 192.f, "Small", Colour("Dim"), EAlign::Centre);
		return;
	}
	// In the rest area, a swap. It goes under joining up, which may well be there too.
	if (const int32 Near = Sim.Trader(); Near >= 0 && (Sim.Of(Near).TradeWith == Sim.Controlled || !(Sim.AtKeeper() || Sim.AtForge() || Sim.WareAt() >= 0)))
	{
		const bool bAsked = Sim.Of(Near).TradeWith == Sim.Controlled;
		const FString Text = bAsked ? FString::Printf(TEXT("%s wants to trade. %s: have a look"), *Party.NameOf(Near), *KeyName("Use")) : FString::Printf(TEXT("%s: trade with %s"), *KeyName("Use"), *Party.NameOf(Near));
		const float W = WidthOf(Text, "Medium") + 60.f;
		if (bAsked)
		{
			Shine(TEXT("Soft"), Middle, 388.f, W * 1.2f, 150.f, Colour("Gold") * (0.2f + 0.25f * Pulse()));
		}
		Panel(Middle - W * 0.5f, 360.f, W, 56.f, bAsked ? Colour("Gold") : Colour("Empty"));
		Write(Text, Middle, 371.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	const FString Key = KeyName("Team");
	if (Sim.AskedFor > 0.f && Sim.Asked >= 0 && !Sim.SameTeam(Sim.Asked, Sim.Controlled))
	{
		const float Beat = Pulse();
		const FString Text = FString::Printf(TEXT("%s wants to join up with you. %s: yes"), *Party.NameOf(Sim.Asked), *Key);
		const float W = WidthOf(Text, "Medium") + 60.f;
		Shine(TEXT("Soft"), Middle, 318.f, W * 1.2f, 150.f, Colour("Heal") * (0.2f + 0.25f * Beat));
		Panel(Middle - W * 0.5f, 290.f, W, 56.f, Colour("Heal"));
		Write(Text, Middle, 301.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	else if (const int32 Who = Sim.Stranger(); Who >= 0)
	{
		const FString Text = FString::Printf(TEXT("%s: ask %s to join up with you"), *Key, *Party.NameOf(Who));
		const float W = WidthOf(Text, "Medium") + 60.f;
		Panel(Middle - W * 0.5f, 290.f, W, 56.f, Colour("Empty"));
		Write(Text, Middle, 301.f, "Medium", Colour("Text"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawChat(const FCollapseParty& Party, float X, float Y, float W, int32 Most, bool bAll)
{
	const ACollapseGameMode* const Mode = GetWorld()->GetAuthGameMode<ACollapseGameMode>();
	const double Now = FPlatformTime::Seconds();
	// From the bottom up.
	if (Mode->IsTyping())
	{
		const FString Said = Mode->GetTyped() + (FMath::Frac(Now * 1.6) < 0.5 ? TEXT("|") : TEXT(""));
		const TArray<FString> Parts = Wrap(Said.IsEmpty() ? FString(TEXT(" ")) : Said, W - 30.f, "Small");
		const float Tall = 27.f * static_cast<float>(FMath::Max(1, Parts.Num())) + 14.f;
		Panel(X, Y - Tall + 34.f, W, Tall, Colour("Gold"));
		float At = Y - Tall + 41.f;
		for (const FString& Part : Parts)
		{
			Write(Part, X + 14.f, At, "Small", Colour("Text"));
			At += 27.f;
		}
		Y -= Tall + 4.f;
	}
	const TArray<FCollapseParty::FLine>& Lines = Party.GetLines();
	for (int32 I = Lines.Num() - 1; I >= 0 && Most > 0; --I)
	{
		const FCollapseParty::FLine& Line = Lines[I];
		const float Age = static_cast<float>(Now - Line.At);
		if (!bAll && Age > 12.f)
		{
			break;
		}
		const float Fade = bAll ? 1.f : FMath::Clamp(12.f - Age, 0.f, 1.f);
		const FString Who = Line.From >= 0 ? Party.NameOf(Line.From) + TEXT(": ") : FString();
		const TArray<FString> Parts = Wrap(Who + Line.Text, W - 20.f, "Small");
		for (int32 Part = Parts.Num() - 1; Part >= 0 && Most > 0; --Part, --Most)
		{
			FLinearColor Tint = Line.From >= 0 ? Colour("Text") : Colour("Dim");
			Tint.A = Fade;
			Box(X, Y, WidthOf(Parts[Part], "Small") + 20.f, 27.f, FLinearColor(0.f, 0.f, 0.f, 0.5f * Fade));
			Write(Parts[Part], X + 10.f, Y, "Small", Tint);
			if (Part == 0 && Line.From >= 0)
			{
				FLinearColor Name = Player(Line.From);
				Name.A = Fade;
				Write(Who, X + 10.f, Y, "Small", Name);
			}
			Y -= 28.f;
		}
	}
}

void ACollapseHUD::Field(const FMenuRow& Row, float Y, float W, bool bPicked, bool bTyping, int32 Id)
{
	const float Left = Wide * 0.5f - W * 0.5f;
	const float Half = W * 0.5f;
	Write(Row.Label, Left, Y + 11.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"));
	Panel(Left + Half, Y, Half, 54.f, bTyping ? Colour("Gold") : bPicked ? Colour("Bronze") : Colour("Empty"));
	const FString Shows = Row.Value + (bTyping && FMath::Frac(FPlatformTime::Seconds() * 1.6) < 0.5 ? TEXT("|") : TEXT(""));
	Write(Shows.IsEmpty() ? FString(TEXT("Click to type")) : Shows, Left + Half + 16.f, Y + 11.f, "Medium", Shows.IsEmpty() ? Colour("Dim") : Colour("Text"));
	Hot(Id, Left, Y, W, 54.f);
}

void ACollapseHUD::DrawTogether(const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	const float Middle = Wide * 0.5f;
	Backdrop();
	Write(Menu.Title(), Middle, 90.f, "Large", Colour("Title"), EAlign::Centre);
	Write(TEXT("Everybody wakes up somewhere else in the same dungeon. Whether you look for each other is up to you."), Middle, 164.f, "Small", Colour("Dim"), EAlign::Centre);
	float Y = 250.f;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FMenuRow& Row = Rows[I];
		const bool bPicked = I == Menu.Selected;
		if (Row.Does == EMenuDoes::EditName || Row.Does == EMenuDoes::EditAddress)
		{
			Field(Row, Y, 1000.f, bPicked, Menu.Typing == I, I);
			Y += Row.Does == EMenuDoes::EditName ? 100.f : 78.f;
			continue;
		}
		if (Row.Does == EMenuDoes::Follow)
		{
			// Whoever is hosting just now.
			Panel(Middle - 330.f, Y, 660.f, 54.f, bPicked ? Colour("Gold") : Colour("Heal"));
			Write(Row.Label, Middle, Y + 10.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"), EAlign::Centre);
			Hot(I, Middle - 330.f, Y, 660.f, 54.f);
			Y += 64.f;
			continue;
		}
		Choice(Row.Label, Middle, Y, 520.f, "Menu", bPicked, I);
		Y += Row.Does == EMenuDoes::Host ? 118.f : 92.f;
	}
	if (!Menu.Note.IsEmpty())
	{
		Write(Menu.Note, Middle, Y + 10.f, "Medium", Colour("Warning"), EAlign::Centre);
	}
	const bool bSteam = FCollapseSteam::Get().IsOn();
	Write(bSteam ? TEXT("Friends on Steam who are hosting come up here by themselves, wherever they are. Addresses are for the same network.")
		: TEXT("Steam isn't answering, so this only works on the same network. Start Steam first, and friends anywhere can join."), Middle, High - 70.f, "Small", Colour("Dim"), EAlign::Centre);
}

void ACollapseHUD::DrawLobby(const FCollapseParty& Party, const FCollapseMenu& Menu, const TArray<FMenuRow>& Rows)
{
	const float Middle = Wide * 0.5f;
	const collapse::Session& Net = Party.Get();
	const collapse::Simulation& Sim = *GetWorld()->GetAuthGameMode<ACollapseGameMode>()->GetSimulation();
	Backdrop();
	Write(Net.Now() == collapse::Session::Stage::Joining ? FString(TEXT("Knocking")) : Menu.Title(), Middle, 60.f, "Large", Colour("Title"), EAlign::Centre);
	if (Net.IsHost())
	{
		Write(FCollapseSteam::Get().HasRoom() ? (Party.Address.IsEmpty() ? FString(TEXT("Invite your friends, or let them find you under Play together")) : FString::Printf(TEXT("Invite your friends, or on the same network tell them %s"), *Party.Address))
			: Party.Address.IsEmpty() ? FString(TEXT("Your friends need the address of this PC")) : FString::Printf(TEXT("Tell your friends: %s"), *Party.Address), Middle, 132.f, "Medium", Colour("Gold"), EAlign::Centre);
	}
	else if (Net.Now() == collapse::Session::Stage::Joining)
	{
		Write(TEXT("Waiting for somebody to come to the door"), Middle, 132.f, "Medium", Colour("Dim"), EAlign::Centre);
	}
	const std::vector<collapse::Session::Guest>& All = Net.Guests();
	const int32 Places = FMath::Max(Tune->Whole("Online", "Together", "Players"), static_cast<int32>(All.size()));
	const float Step = FMath::Min(300.f, 1500.f / static_cast<float>(Places));
	const float W = Step - 24.f;
	const float Top = 200.f;
	for (int32 P = 0; P < Places; ++P)
	{
		const float X = Middle - Step * 0.5f * static_cast<float>(Places) + Step * static_cast<float>(P) + 12.f;
		const bool bHere = P < static_cast<int32>(All.size()) && All[P].Here && Net.Now() != collapse::Session::Stage::Joining;
		Panel(X, Top, W, 210.f, !bHere ? Colour("Empty") : All[P].Ready ? Colour("Heal") : Colour("Bronze"));
		if (!bHere)
		{
			Write(TEXT("Nobody yet"), X + W * 0.5f, Top + 88.f, "Small", Colour("Dim"), EAlign::Centre);
			continue;
		}
		const collapse::Session::Guest& One = All[P];
		Box(X + 6.f, Top + 6.f, W - 12.f, 5.f, Player(P));
		Icon(TEXT("EtherealPickaxe"), X + W * 0.5f - 42.f, Top + 14.f, 84.f);
		Write(CollapseStyle::ToFString(One.Name), X + W * 0.5f, Top + 104.f, "Medium", P == Net.Me() ? Colour("Gold") : Colour("Text"), EAlign::Centre);
		Write(CollapseStyle::ToFString(Sim.Rules.Starts[FMath::Clamp(One.Start, 0, static_cast<int32>(Sim.Rules.Starts.size()) - 1)].Label), X + W * 0.5f, Top + 140.f, "Small", Colour("Dim"), EAlign::Centre);
		Write(P == 0 ? TEXT("hosting") : One.Ready ? TEXT("ready") : TEXT("getting dressed"), X + W * 0.5f, Top + 170.f, "Small", One.Ready ? Colour("Heal") : Colour("Warning"), EAlign::Centre);
	}
	float Y = 440.f;
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const FMenuRow& Row = Rows[I];
		const bool bPicked = I == Menu.Selected;
		if (Row.Does == EMenuDoes::Friends)
		{
			Choice(Row.Label, Middle, Y, 720.f, "Medium", bPicked, I);
			Y += 56.f;
			continue;
		}
		if (Row.Does == EMenuDoes::PickHero || Row.Does == EMenuDoes::Fighting)
		{
			const float Left = Middle - 430.f;
			Box(Left, Y, 860.f, 50.f, bPicked ? FLinearColor(1.f, 0.75f, 0.35f, 0.13f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
			Write(Row.Label, Left + 22.f, Y + 9.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"));
			Write(Row.Value, Left + 838.f, Y + 9.f, "Medium", bPicked ? Colour("Gold") : Colour("Text"), EAlign::Right);
			Hot(I, Left, Y, 860.f, 50.f);
			Y += 58.f;
			continue;
		}
		Choice(Row.Label, Middle, Y + 14.f, 620.f, "Menu", bPicked, I);
		Y += 72.f;
	}
	if (!Menu.Note.IsEmpty())
	{
		Write(Menu.Note, Middle, Y + 12.f, "Small", Colour("Warning"), EAlign::Centre);
	}
	Write(FString::Printf(TEXT("%s to say something"), *KeyName("Chat")), Middle - 430.f, High - 70.f, "Small", Colour("Dim"));
	DrawChat(Party, Middle - 430.f, High - 110.f, 860.f, 6, true);
}

void ACollapseHUD::DrawLast(const FCollapseParty& Party)
{
	const float Middle = Wide * 0.5f;
	const collapse::Dungeon& All = Party.Get().Shown();
	const collapse::Simulation& Sim = All.Floor;
	Numbers.Reset();
	Backdrop();
	Write(All.Won() ? TEXT("You escaped!") : TEXT("That is everybody"), Middle, 40.f, "Title", All.Won() ? Colour("Exit") : Colour("Warning"), EAlign::Centre);
	Write(FString::Printf(TEXT("You got to floor %d"), Sim.Plan.Number), Middle, 180.f, "Medium", Colour("Text"), EAlign::Centre);
	const float Left = Middle - 700.f;
	const float At[] = {90.f, 520.f, 640.f, 760.f, 880.f, 1040.f};
	const TCHAR* const Heads[] = {TEXT("Who"), TEXT("Level"), TEXT("Kills"), TEXT("Bosses"), TEXT("Gold"), TEXT("How it went")};
	float Y = 250.f;
	for (int32 I = 0; I < 6; ++I)
	{
		Write(Heads[I], Left + At[I], Y, "Small", Colour("Dim"));
	}
	Y += 38.f;
	for (int32 P = 0; P < All.Players(); ++P)
	{
		const collapse::Personal& Mind = All.MindOf(P);
		const collapse::HeroSheet& Sheet = All.SheetOf(P);
		const bool bOut = All.WhereIs(P) == collapse::Dungeon::Where::Out;
		Panel(Left, Y, 1400.f, 84.f, P == Party.Get().Me() ? Colour("Gold") : Colour("Empty"));
		Likeness(Sim, Sheet, Left + 11.f, Y + 11.f, 62.f, false);
		Write(Party.NameOf(P), Left + At[0], Y + 12.f, "Medium", Colour("Text"));
		Write(CollapseStyle::ToFString(Sim.Rules.Classes[Sheet.Class].Label), Left + At[0], Y + 48.f, "Small", Colour("Dim"));
		const int32 Figures[] = {Sheet.Level, Mind.Kills, Mind.BossesBeaten, Mind.Purse.GoldEarned};
		for (int32 I = 0; I < 4; ++I)
		{
			Write(FString::FromInt(Figures[I]), Left + At[I + 1], Y + 24.f, "Medium", I == 3 ? Colour("Gold") : Colour("Text"));
		}
		float Line = Y + (bOut ? 28.f : 14.f);
		for (const FString& Part : Wrap(bOut ? FString(TEXT("Got out alive")) : CollapseStyle::ToFString(Mind.LostReason), 340.f, "Small"))
		{
			Write(Part, Left + At[5], Line, "Small", bOut ? Colour("Exit") : Colour("Warning"));
			Line += 27.f;
		}
		Y += 96.f;
	}
	DrawChat(Party, Left, High - 130.f, 900.f, 5, true);
	if (Party.Get().IsHost())
	{
		Next(FString::Printf(TEXT("Back to the lobby (%s)"), *KeyName("Confirm")), High - 62.f);
	}
	else
	{
		Write(TEXT("Waiting for the host"), Middle, High - 62.f, "Medium", Colour("Dim"), EAlign::Centre);
	}
}
