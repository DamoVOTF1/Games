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
	// Kept on the screen, wherever it was asked for.
	Y = FMath::Clamp(Y, 10.f, High - Tall - 10.f);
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
			Write(FString::FromInt(Sim.SellPrice(Bag[I])), Left + Size - 4.f, Top + Size - 22.f, "Tiny", Colour("Gold"), EAlign::Right);
		}
	}
	return Over;
}

FString ACollapseHUD::InsteadOf(const collapse::Simulation& Sim, int32 Item) const
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::ItemDef& New = Sim.Rules.Gear.Items[Item];
	int32 Old = -1;
	if (New.Weapon >= 0)
	{
		Old = Sheet.Weapons[Sheet.Held] >= 0 ? Sim.Rules.Gear.Weapons[Sheet.Weapons[Sheet.Held]].Item : -1;
	}
	for (int32 I = 0; I < collapse::WornPlaces && New.Weapon < 0; ++I)
	{
		Old = Old < 0 && collapse::SlotOfPlace(I) == New.Slot ? Sheet.Worn[I] : Old;
	}
	return Old < 0 ? FString() : (New.Weapon >= 0 ? TEXT("In your hand: ") : TEXT("Wearing: ")) + CollapseStyle::ToFString(Sim.Rules.Gear.Items[Old].Label);
}

void ACollapseHUD::DrawPoints(const collapse::Simulation& Sim, float X, float Y, float W)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const FLinearColor Quiet(1.f, 1.f, 1.f, 0.035f);
	const FLinearColor Lit(1.f, 0.75f, 0.35f, 0.16f);
	if (Sim.CanChooseClass())
	{
		Write(TEXT("Choose your class. This is for good"), X, Y, "Small", Colour("Gold"));
		for (int32 I = 1; I < static_cast<int32>(Sim.Rules.Classes.size()); ++I)
		{
			const collapse::ClassDef& Job = Sim.Rules.Classes[I];
			const float Top = Y + 42.f + 150.f * static_cast<float>(I - 1);
			const bool bOver = IsUnderCursor(X, Top, W, 140.f);
			Panel(X, Top, W, 140.f, bOver ? Colour("Gold") : FLinearColor(0.2f, 0.17f, 0.13f, 0.9f));
			Hot(HotStat + I - 1, X, Top, W, 140.f);
			FString Bonus;
			for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
			{
				if (Job.Bonus[Stat] > 0)
				{
					Bonus += FString::Printf(TEXT("%s+%d %s"), Bonus.IsEmpty() ? TEXT("") : TEXT(", "), Job.Bonus[Stat], UTF8_TO_TCHAR(collapse::AttributeName(Stat)));
				}
			}
			Write(CollapseStyle::ToFString(Job.Label), X + 16.f, Top + 8.f, "Medium", bOver ? Colour("Gold") : Colour("Text"));
			Write(Bonus, X + 16.f, Top + 46.f, "Small", Colour("Xp"));
			float Line = Top + 76.f;
			for (const FString& Part : Wrap(CollapseStyle::ToFString(Job.About), W - 32.f, "Small"))
			{
				Write(Part, X + 16.f, Line, "Small", Colour("Dim"));
				Line += 26.f;
			}
		}
		return;
	}
	Write(Sheet.Unspent > 0 ? FString::Printf(TEXT("%d points to spend: click a stat"), Sheet.Unspent) : FString(TEXT("No points to spend")), X, Y, "Small", Sheet.Unspent > 0 ? Colour("Gold") : Colour("Dim"));
	const FString Does[collapse::AttributeCount] = {
		FString::Printf(TEXT("%s in %d hits, %.2f health a second"), Sheet.Get(collapse::Attribute::Strength) >= Tune->Whole("Gameplay", "Digging", "TwoTilesAt") ? TEXT("Two tiles") : TEXT("A tile"), Sim.HitsToBreak(), Sheet.HealthBack),
		FString::Printf(TEXT("%.0f health, potions %.0f s apart"), Sheet.Now.Health, Sheet.PotionWait[0]),
		FString::Printf(TEXT("%.0f mana, %.1f a second, potions %.0f s apart"), Sheet.MaxMana, Sheet.ManaBack, Sheet.PotionWait[1]),
		FString::Printf(TEXT("Sprint %.1f s or jump %d times. Sell for %.0f%%"), Sheet.MaxSprint, FMath::FloorToInt32(Sheet.MaxSprint / FMath::Max(0.01f, Sheet.JumpCost)), Sim.SellShare() * 100.f)};
	for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
	{
		const float Top = Y + 36.f + 82.f * static_cast<float>(Stat);
		const bool bCan = Sheet.Unspent > 0;
		Box(X, Top, W, 74.f, bCan && IsUnderCursor(X, Top, W, 74.f) ? Lit : Quiet);
		if (bCan)
		{
			Hot(HotStat + Stat, X, Top, W, 74.f);
			Panel(X + W - 50.f, Top + 8.f, 38.f, 38.f, Colour("Gold"));
			Write(TEXT("+"), X + W - 31.f, Top + 8.f, "Medium", Colour("Gold"), EAlign::Centre);
		}
		Write(UTF8_TO_TCHAR(collapse::AttributeName(Stat)), X + 14.f, Top + 6.f, "Medium", Colour("Text"));
		Write(FString::FromInt(Sheet.Get(static_cast<collapse::Attribute>(Stat))), X + W - 66.f, Top + 6.f, "Medium", Colour("Gold"), EAlign::Right);
		Write(Does[Stat], X + 14.f, Top + 43.f, "Small", Colour("Dim"));
	}
}

void ACollapseHUD::DrawSkills(const collapse::Simulation& Sim, float X, float Y, float W)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::SkillRules& All = Sim.Rules.Skills;
	float Top = Y + 40.f;
	int32 Over = -1;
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
		if (IsUnderCursor(X, Top, W, 38.f))
		{
			Over = I;
			Box(X, Top, W, 38.f, FLinearColor(1.f, 1.f, 1.f, 0.07f));
		}
		Write(CollapseStyle::ToFString(Needed > 0 ? Skill.Name(Sheet.HeldKind(Sim.Rules)) : Skill.Final), X + 14.f, Top + 3.f, "Small", Tint);
		Write(FString::Printf(TEXT("level %d"), Own.Level), X + W - 14.f, Top + 3.f, "Small", Colour("Text"), EAlign::Right);
		Bar(X + 14.f, Top + 31.f, W - 28.f, 3.f, Needed > 0 ? static_cast<float>(Own.Kills) / static_cast<float>(Needed) : 1.f, Tint);
		Top += 40.f;
	}
	if (Top > Y + 41.f)
	{
		Write(TEXT("Skills"), X, Y, "Medium", Colour("Gold"));
	}
	if (Over < 0)
	{
		return;
	}
	// What it does, and then what somebody thought of it.
	const collapse::SkillDef& Skill = All.All[Over];
	const int32 Level = Sheet.Skills[Over].Level;
	const FLinearColor Tint = CollapseStyle::Colour(*Tune, "Models", ("Skill." + Skill.Id).c_str(), "Colour");
	TArray<FItemLine> Lines;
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
		Lines.Add({FString::Printf(TEXT("%d more kills with it for level %d"), All.KillsFor(Level) - Sheet.Skills[Over].Kills, Level + 1), Colour("Dim")});
	}
	Lines.Add({CollapseStyle::ToFString(Skill.About), Colour("Dim")});
	TArray<FItemLine> Rows;
	for (const FItemLine& Line : Lines)
	{
		for (const FString& Part : Wrap(Line.Text, 480.f, "Small"))
		{
			Rows.Add({Part, Line.Tint});
		}
	}
	const float Tall = 62.f + 27.f * static_cast<float>(Rows.Num());
	const float Left = X + W + 24.f;
	float Line = FMath::Min(static_cast<float>(Mouse.Y) / U - 20.f, High - Tall - 10.f);
	Panel(Left, Line, 520.f, Tall, Tint);
	Write(CollapseStyle::ToFString(Level >= All.Ultimate ? Skill.Final : Skill.Name(Sheet.HeldKind(Sim.Rules))), Left + 20.f, Line + 10.f, "Medium", Tint);
	Line += 50.f;
	for (const FItemLine& Row : Rows)
	{
		Write(Row.Text, Left + 20.f, Line, "Small", Row.Tint);
		Line += 27.f;
	}
}

void ACollapseHUD::DrawSheet(const collapse::Simulation& Sim, bool bShop, int32 Dragging)
{
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const collapse::GearRules& Gear = Sim.Rules.Gear;
	const float Middle = Wide * 0.5f;
	const float W = 520.f;
	const float Left = Middle - 930.f;
	const float Right = Middle + 410.f;
	const float Top = 24.f;
	const float Tall = 890.f;
	const FLinearColor Edge(0.20f, 0.17f, 0.13f, 0.9f);
	Numbers.Reset();
	int32 Over = -1; // the item the mouse is on
	FString About;

	// ---- Left: who you are and what to spend, or what there is to buy.
	Panel(Left, Top, W, Tall, Edge);
	if (bShop)
	{
		Write(TEXT("For sale"), Left + 20.f, Top + 14.f, "Medium", Colour("Gold"));
		float Y = Top + 60.f;
		const auto Row = [&](int32 Id, int32 Item, int32 Gold, int32 GemPrice, bool bCan, const FString& Instead)
		{
			const bool bOver = IsUnderCursor(Left + 12.f, Y, W - 24.f, 78.f);
			Box(Left + 12.f, Y, W - 24.f, 78.f, bCan && bOver ? FLinearColor(1.f, 0.75f, 0.35f, 0.16f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
			Hot(Id, Left + 12.f, Y, W - 24.f, 78.f);
			ItemPicture(Gear.Items[Item], Left + 18.f, Y + 6.f, 66.f);
			float Line = Y + 4.f;
			for (const FString& Part : Wrap(CollapseStyle::ToFString(Gear.Items[Item].Label), W - 130.f, "Small"))
			{
				Write(Part, Left + 96.f, Line, "Small", bCan ? Colour(collapse::TierName(Gear.Items[Item].Rank)) : Colour("Dim"));
				Line += 24.f;
			}
			const FString Price = !Instead.IsEmpty() ? Instead : GemPrice > 0 ? FString::Printf(TEXT("%d gold + %d gems"), Gold, GemPrice) : FString::Printf(TEXT("%d gold"), Gold);
			Write(Price, Left + W - 24.f, Y + 50.f, "Small", bCan ? Colour("Gold") : Colour("Dim"), EAlign::Right);
			if (bOver)
			{
				Over = Item;
				About = bCan ? TEXT("Click to buy it. ") + InsteadOf(Sim, Item) : InsteadOf(Sim, Item);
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
			Row(HotShop + I, Item, Sim.Cost(Gear.GoldPrice(Item)), 0, Sim.CanBuyFromKeeper(Item), bFull ? FString(TEXT("You can carry no more")) : FString());
		}
	}
	else
	{
		const FString Name = CollapseStyle::ToFString(Sim.HeroName());
		Write(Name, Left + 20.f, Top + 12.f, WidthOf(Name, "Menu") < W - 40.f ? "Menu" : "Medium", Colour("Text"));
		Write(FString::Printf(TEXT("Level %d%s"), Sheet.Level, Sheet.Class == 0 ? TEXT("") : *(TEXT(" ") + CollapseStyle::ToFString(Sheet.Now.Label).ToLower())), Left + 20.f, Top + 70.f, "Medium", Colour("Dim"));
		const int32 Needed = Sim.XpToLevel();
		Write(FString::Printf(TEXT("%d / %d XP"), Sheet.Xp, Needed), Left + W - 20.f, Top + 76.f, "Small", Colour("Xp"), EAlign::Right);
		Bar(Left + 20.f, Top + 114.f, W - 40.f, 8.f, static_cast<float>(Sheet.Xp) / static_cast<float>(FMath::Max(1, Needed)), Colour("Xp"));
		DrawPoints(Sim, Left + 20.f, Top + 140.f, W - 40.f);
		Write(FString::Printf(TEXT("%s: %s damage a hit"), *CollapseStyle::ToFString(Sheet.InHand(Sim.Rules).Label), *Neat(Sheet.Now.Damage)), Left + 20.f, Top + 594.f - (Sim.CanChooseClass() ? -46.f : 82.f), "Small", Colour("Text"));
	}

	// ---- Middle: what you are wearing, round the hero, who is really standing there.
	const int32 Order[collapse::WornPlaces] = {0, 1, 2, 3, 8, 6, 7, 4, 5};
	for (int32 I = 0; I < collapse::WornPlaces; ++I)
	{
		const int32 Place = Order[I];
		const float X = I < 4 ? Middle - 380.f : Middle + 288.f;
		const float Y = Top + 26.f + 126.f * static_cast<float>(I < 4 ? I : I - 4);
		if (ItemSquare(Sim, Sheet.Worn[Place], X, Y, 92.f, HotWorn + Place))
		{
			Over = Sheet.Worn[Place];
			About = bShop ? TEXT("You are wearing it") : TEXT("Click to put it in your bag");
		}
		Write(CollapseStyle::ToFString(collapse::SlotName(collapse::SlotOfPlace(Place))), X + 46.f, Y + 95.f, "Tiny", Colour("Dim"), EAlign::Centre);
	}

	// ---- Right: the bag, and any spells.
	Panel(Right, Top, W, Tall, Edge);
	Write(TEXT("Bag"), Right + 20.f, Top + 14.f, "Medium", Colour("Gold"));
	const FString Gems = FString::Printf(TEXT("%d gems"), Sim.Purse.Gems);
	Write(Gems, Right + W - 20.f, Top + 14.f, "Medium", Colour("Gems"), EAlign::Right);
	Write(FString::Printf(TEXT("%d gold"), Sim.Purse.Gold), Right + W - 44.f - WidthOf(Gems, "Medium"), Top + 14.f, "Medium", Colour("Gold"), EAlign::Right);
	Write(bShop ? FString::Printf(TEXT("Click to sell. He pays %.0f%% of what it is worth"), Sim.SellShare() * 100.f) : FString(TEXT("Click to use, or drag it to where you want it")), Right + 20.f, Top + 54.f, "Small", Colour("Dim"));
	TArray<int32> Book;
	for (int32 I = 0; I < static_cast<int32>(Sheet.Known.size()); ++I)
	{
		if (Sheet.Known[I] || Sheet.Scrolls[I] > 0)
		{
			Book.Add(I);
		}
	}
	const float BookTall = Book.IsEmpty() ? 0.f : 40.f + 68.f * static_cast<float>((Book.Num() + 6) / 7);
	if (const int32 Which = DrawBag(Sim, Right + 20.f, Top + 92.f, W - 32.f, Tall - 104.f - BookTall, bShop); Which >= 0)
	{
		Over = Sheet.Bag[Which];
		About = bShop ? FString::Printf(TEXT("Click to sell it for %d gold"), Sim.SellPrice(Over)) : InsteadOf(Sim, Over);
	}
	int32 Spell = -1;
	for (int32 I = 0; I < Book.Num(); ++I)
	{
		const float X = Right + 20.f + 69.f * static_cast<float>(I % 7);
		const float Y = Top + Tall - BookTall + 28.f + 68.f * static_cast<float>(I / 7);
		const collapse::SpellDef& Def = Sim.Rules.Spells[Book[I]];
		if (I == 0)
		{
			Write(TEXT("Spells: drag one to any key below"), X, Y - 30.f, "Small", Colour("Gold"));
		}
		Panel(X, Y, 60.f, 60.f, Colour(collapse::TierName(Def.Rank)));
		Icon(CollapseStyle::ToFString(Def.Id), X + 3.f, Y + 3.f, 54.f);
		Hot(HotBook + Book[I], X, Y, 60.f, 60.f);
		Spell = IsUnderCursor(X, Y, 60.f, 60.f) ? Book[I] : Spell;
	}

	// ---- Below: the slots it all feeds.
	DrawSlots(Sim, true);
	for (int32 I = 0; I < collapse::QuickSlots; ++I)
	{
		if (HotAt(Mouse) == HotWeapon + I && Sheet.Weapons[I] >= 0)
		{
			Over = Gear.Weapons[Sheet.Weapons[I]].Item;
			About = bShop ? FString::Printf(TEXT("Click to sell it for %d gold"), Sim.SellPrice(Over)) : I == Sheet.Held ? FString(TEXT("In your hand")) : FString(TEXT("Click to take it in your hand"));
		}
	}
	Next(bShop ? FString::Printf(TEXT("Done (%s)"), *KeyName("Use")) : FString::Printf(TEXT("Carry on (%s)"), *KeyName("Character")), High - 46.f);
	if (!bShop)
	{
		if (!Sim.CanChooseClass())
		{
			DrawSkills(Sim, Left + 20.f, Top + 560.f, W - 40.f);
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
		ItemCard(Sim, Gear.Items[Over], X < Middle ? X + 30.f : X - 610.f, Y - 60.f, 580.f, About, Colour("Dim"));
	}
	else if (Spell >= 0)
	{
		const collapse::SpellDef& Def = Sim.Rules.Spells[Spell];
		const FString Needs = Sheet.Known[Spell] ? FString::Printf(TEXT("%.0f mana, and %d Intelligence"), Def.Mana, Def.Intelligence) : FString::Printf(TEXT("%d scrolls of it"), Sheet.Scrolls[Spell]);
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
		if (!Menu.IsOpen() && Mode->IsSheetOpen())
		{
			DrawSheet(Sim, Mode->IsTradeOpen(), Mode->GetDragging());
			break;
		}
		Fit(Layout("Scale"));
		DrawPlaying(Sim);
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
		if (Mode->IsFalling() > 0.f)
		{
			// Nothing to say until it has finished coming down.
			Numbers.Reset();
			Box(0.f, 0.f, Wide, High, FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(Mode->IsFalling() * 4.f - 3.f, 0.f, 1.f)));
			break;
		}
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

	const int32 Seconds = FMath::CeilToInt32(Sim.TimeLeft);
	const bool bStopped = Sim.ClockStopped();
	const bool bFlash = Sim.Collapsing() && !bStopped && FMath::Fmod(Sim.TimeLeft, 1.f) > 0.5f;
	const bool bResting = Sim.State == collapse::Phase::Rest;
	Write(bResting ? FString(TEXT("Rest")) :FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Middle, Edge, "Large",
		bStopped ? Colour("Dim") : Sim.Collapsing() ? (bFlash ? Colour("Text") : Colour("Warning")) : Colour("Text"), EAlign::Centre);
	Write(bStopped ? FString(TEXT("The clock has stopped to watch")) : bResting ? FString::Printf(TEXT("The gate leads down to floor %d"), Sim.Plan.Number + 1) : FString::Printf(TEXT("Floor %d of %d"), Sim.Plan.Number, Sim.FloorCount), Middle, Edge + 64.f, "Small", Colour("Dim"), EAlign::Centre);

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
	DrawMap(Sim, Wide - Edge - Layout("MapSize"), Edge, Layout("MapSize"), Layout("MapReach"));
	DrawCompass(Sim);
	DrawBoss(Sim);
	DrawRoom(Sim);
	if (Sim.SayingFor > 0.f)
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
		Write(CollapseStyle::ToFString(Sim.Banner), Middle, 230.f, "Medium", Colour("Text"), EAlign::Centre);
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
	Y += 16.f;
	if (Sheet.Unspent > 0 || Sim.CanChooseClass())
	{
		const FString What = Sim.CanChooseClass() ? FString(TEXT("choose your class")) : FString::Printf(TEXT("%d points to spend"), Sheet.Unspent);
		Write(FString::Printf(TEXT("%s: %s"), *KeyName("Character"), *What), Edge, Y, "Medium", Colour("Xp"));
	}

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
	for (float Jump = Sheet.JumpCost; Jump < Sheet.MaxSprint; Jump += FMath::Max(0.1f, Sheet.JumpCost))
	{
		// A notch for each jump there is in it.
		Box(Left + W * Jump / Sheet.MaxSprint - 1.f, Stamina, 2.f, 10.f, FLinearColor(0.f, 0.f, 0.f, 0.8f));
	}
	DrawEffects(Sim, Wide * 0.5f, Health - 96.f);

	if (Sheet.Class > 0)
	{
		// What they do for a living, over their head.
		const FVector Head = Project(CollapseStyle::ToWorld(Hero.Pos, Layout("NameHeight")));
		if (Head.Z > 0.0)
		{
			Write(CollapseStyle::ToFString(Sheet.Now.Label), static_cast<float>(Head.X) / U, static_cast<float>(Head.Y) / U - 26.f, "Small", Colour("Title"), EAlign::Centre);
		}
	}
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
		Panel(Left, Top, Size, Size, bRight && Weapon >= 0 ? TierColour(Sim, Weapon) : FLinearColor(0.20f, 0.17f, 0.13f, 0.9f));
		const FString Look = !bRight ? FString(TEXT("EtherealPickaxe")) : Weapon >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Weapons[Weapon].Id) : FString(TEXT("Fist"));
		Icon(Look, Left + 3.f, Top + 3.f, Size - 6.f);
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
		Write(!bRight ? FString(TEXT("Ethereal pickaxe")) : Weapon < 0 ? FString(TEXT("Unarmed")) : Sheet.Empty ? FString::Printf(TEXT("%s: %s, as a stick"), Sheet.HeldKind(Sim.Rules) == collapse::WeaponKind::Staff ? TEXT("No mana") : TEXT("Tired"), *Neat(Damage)) : FString::Printf(TEXT("%s damage"), *Neat(Damage)), Middle, Top + Size + 5.f, "Tiny", bRight && Weapon >= 0 && Sheet.Empty ? Colour("Warning") : Colour("Text"), EAlign::Centre);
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
	const float Top = High - Layout("Margin") - Size - 22.f - (bSheet ? 26.f : 0.f);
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
	if (!bSheet)
	{
		const float Big = Layout("HandSize");
		DrawHands(Sim, Left - 142.f * 2.f - 16.f, Top + Size - Big, Big);
	}
	const FLinearColor Edge(0.20f, 0.17f, 0.13f, 0.9f);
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
			const int32 NextOne = Sheet.NextPotion(Sim.Rules, Sort, bMana ? 1.f - Sheet.Mana / FMath::Max(1.f, Sheet.MaxMana) : 1.f - Hero.Health / Hero.MaxHealth);
			Panel(X, Top, Size, Size, Edge);
			Icon(NextOne >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Items[NextOne].Look) : bMana ? FString(TEXT("CupOfThinking")) : FString(TEXT("MugOfFeelingBetter")), X + Inset, Top + Inset, Size - 2.f * Inset, NextOne >= 0 ? FLinearColor::White : Faded);
			Note = NextOne >= 0 ? FString::Printf(TEXT("%.0f%%  x %d"), Sim.Rules.Gear.Items[NextOne].Gives * 100.f, Sheet.PotionCount(Sim.Rules, Sort)) : FString(TEXT("none"));
			Tint = NextOne >= 0 ? Colour(bMana ? "Mana" : "Heal") : Colour("Dim");
			Shade(Sheet.PotionIn[bMana ? 1 : 0], Sheet.PotionWait[bMana ? 1 : 0]);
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
		const TCHAR* Picture;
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
	if (Sim.SlowFor > 0.f)
	{
		All.Add({TEXT("BulletTime"), TEXT("Bullet time"), FString::Printf(TEXT("Everything but you goes at %.0f%% speed"), Number("Spells", "Effects", "SlowSpeed") * 100.f), Seconds(Sim.SlowFor), true});
	}
	if (Sim.FlareFor > 0.f)
	{
		All.Add({TEXT("Flare"), TEXT("Lit up"), TEXT("You can see a lot further"), Seconds(Sim.FlareFor), true});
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
		All.Add({TEXT("Fireball"), TEXT("On fire"), FString::Printf(TEXT("%s damage a second. Stop, drop and complain"), *Neat(Hero.BurnHurts)), Seconds(Hero.BurnFor), false});
	}
	if (Hero.ChillFor > 0.f)
	{
		All.Add({TEXT("IceBolt"), TEXT("Freezing"), FString::Printf(TEXT("You move %.0f%% slower, and should have worn a coat"), Number("Spells", "Effects", "ChillSlowHero") * 100.f), Seconds(Hero.ChillFor), false});
	}
	if (Hero.Sandy > 0.001f)
	{
		All.Add({TEXT("Sandy"), TEXT("Sand in your boots"), FString::Printf(TEXT("You move %.0f%% slower. Walk it off somewhere less beachy"), Hero.Sandy * 100.f), FString::Printf(TEXT("-%.0f%%"), Hero.Sandy * 100.f), false});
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
		Write(FString::Printf(TEXT("%s: buy and sell"), *KeyName("Use")), Middle, Top + 91.f, "Medium", Colour("Text"), EAlign::Centre);
	}
	if (Here < 0)
	{
		return;
	}
	const collapse::Ware& Ware = Sim.Wares[Here];
	const bool bCan = Sim.CanBuyWare(Here);
	// Beside what it would take the place of.
	const FString Instead = InsteadOf(Sim, Ware.Item);
	if (!Instead.IsEmpty())
	{
		const float Long = WidthOf(Instead, "Small") + 32.f;
		Panel(Middle - Long * 0.5f, Top - 142.f, Long, 40.f, FLinearColor(0.20f, 0.17f, 0.13f, 0.9f));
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
	const float Top = Sim.LastItemFor > 0.f ? 530.f : 290.f;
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
		case EventKind::Robbed: Number.Text = FString::Printf(TEXT("-%d gold"), Event.Amount); Number.Colour = Colour("Warning"); break;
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
		{FCollapseOptions::KeyNames(*Tune, "Dig"), TEXT("Swing your pickaxe, at rock or at whatever is in the way. Hold to keep going")},
		{FCollapseOptions::KeyNames(*Tune, "Weapon"), TEXT("Use your weapon. One press, one attack")},
		{Key("Stand"), TEXT("Hold to stand still while you aim")},
		{Key("Use"), TEXT("In a shop, buy what you are standing at, or talk to buy and sell")},
		{TEXT("1 to 4, ") + Key("SlotFive") + TEXT(" ") + Key("SlotSix"), TEXT("Take that weapon in your hand, cast that spell or drink that potion")},
		{TEXT("7 to 0"), TEXT("Cast a spell. Books teach you them, and a scroll casts one once")},
		{Key("Sprint"), TEXT("Sprint, for as long as your Dexterity allows")},
		{Key("Jump"), TEXT("Jump over lava, and out of the way. It takes stamina")},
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
	Write(CollapseStyle::ToFString(Sim.Guilt()), Middle, 552.f, "Medium", Colour("Warning"), EAlign::Centre);
	Next(FString::Printf(TEXT("Back to the start screen (%s)"), *KeyName("Confirm")), 660.f);
}
