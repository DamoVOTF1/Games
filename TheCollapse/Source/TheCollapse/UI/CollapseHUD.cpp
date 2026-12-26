#include "UI/CollapseHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Game/CollapseGameMode.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Models/CollapseStyle.h"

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

void ACollapseHUD::Write(const FString& Text, float X, float Y, const char* Size, const FLinearColor& Tint, EAlign Align)
{
	if (!Typeface)
	{
		return;
	}
	// Scale from the font's own height, so sizes in UI.ini are real letter heights.
	float W = 0.f;
	float H = 0.f;
	GetTextSize(TEXT("Ag"), W, H, Typeface, 1.f);
	const float Scale = Tune->Number("UI", "Text", Size) * U / FMath::Max(H, 1.f);
	GetTextSize(Text, W, H, Typeface, Scale);
	const float Left = X * U - (Align == EAlign::Centre ? W * 0.5f : Align == EAlign::Right ? W : 0.f);
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.8f * Tint.A), Left + 2.f * U, Y * U + 2.f * U, Typeface, Scale);
	DrawText(Text, Tint, Left, Y * U, Typeface, Scale);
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
	U = static_cast<float>(Canvas->SizeY) / High * Layout("Scale");
	Wide = static_cast<float>(Canvas->SizeX) / U;
	if (!Typeface)
	{
		Typeface = LoadObject<UFont>(nullptr, *CollapseStyle::Text(*Tune, "UI", "Text", "Font"));
		if (!Typeface)
		{
			Typeface = GEngine->GetLargeFont();
		}
	}

	switch (Sim.State)
	{
	case collapse::Phase::Title:
		DrawTitle(Sim);
		break;
	case collapse::Phase::Playing:
		DrawPlaying(Sim);
		if (Mode->IsMapOpen() && !Mode->IsCharacterOpen() && !Mode->IsGamePaused())
		{
			const float Size = Layout("BigMapSize");
			DrawMap(Sim, (Wide - Size) * 0.5f, (High - Size) * 0.5f, Size);
			if (!Sim.HasMap)
			{
				Write(TEXT("Only what you have seen. Bosses carry a map of the whole floor."), Wide * 0.5f, (High + Size) * 0.5f - 40.f, "Small", Colour("Dim"), EAlign::Centre);
			}
		}
		if (Mode->IsCharacterOpen())
		{
			DrawCharacter(Sim);
		}
		else if (Mode->IsGamePaused())
		{
			Backdrop();
			Write(TEXT("Paused"), Wide * 0.5f, 480.f, "Title", Colour("Text"), EAlign::Centre);
			Write(FString::Printf(TEXT("%s to carry on, %s to quit"), *KeyName("Pause"), *KeyName("Quit")),
				Wide * 0.5f, 610.f, "Medium", Colour("Dim"), EAlign::Centre);
		}
		break;
	case collapse::Phase::Shop:
		DrawShop(Sim);
		break;
	default:
		DrawEnd(Sim);
		break;
	}
}

// ---- In play ----------------------------------------------------------------------

void ACollapseHUD::DrawPlaying(const collapse::Simulation& Sim)
{
	const float Edge = Layout("Margin");
	const float Middle = Wide * 0.5f;

	const int32 Seconds = FMath::CeilToInt32(Sim.TimeLeft);
	const bool bFlash = Sim.Collapsing() && FMath::Fmod(Sim.TimeLeft, 1.f) > 0.5f;
	Write(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Middle, Edge, "Large",
		Sim.Collapsing() ? (bFlash ? Colour("Text") : Colour("Warning")) : Colour("Text"), EAlign::Centre);
	Write(FString::Printf(TEXT("Floor %d of %d"), Sim.Plan.Number, Sim.FloorCount), Middle, Edge + 56.f, "Small", Colour("Dim"), EAlign::Centre);

	Write(FString::Printf(TEXT("%d gold"), Sim.Purse.Gold), Edge, Edge, "Medium", Colour("Gold"));
	Write(FString::Printf(TEXT("%d gems"), Sim.Purse.Gems), Edge, Edge + 32.f, "Medium", Colour("Gems"));

	DrawNumbers();
	DrawHero(Sim);
	DrawSlots(Sim);
	DrawFind(Sim);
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
	Write(FString::Printf(TEXT("%s, level %d"), *CollapseStyle::ToFString(Sheet.Now.Label), Sheet.Level), Edge, Y, "Small", Colour("Text"));
	Y += 28.f;
	Bar(Edge, Y, W, H, Hero.Health / Hero.MaxHealth, Colour("Health"));
	Write(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt32(Hero.Health), FMath::RoundToInt32(Hero.MaxHealth)), Edge + W + 12.f, Y - 5.f, "Small", Colour("Dim"));
	Y += H + 8.f;
	Bar(Edge, Y, W, H * 0.7f, Sheet.MaxMana > 0.f ? Sheet.Mana / Sheet.MaxMana : 0.f, Colour("Mana"));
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
	// Ten slots along the bottom: weapons on 1 to 4, spells on 5 to 0. Then the potions.
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	const float Size = Layout("SlotSize");
	const float Step = Size + 10.f;
	const float Top = High - Layout("Margin") - Size - 22.f;
	const float Left = Wide * 0.5f - Step * 5.5f - 12.f;
	const FLinearColor Edge(0.20f, 0.17f, 0.13f, 0.9f);
	const FLinearColor Faded(0.35f, 0.35f, 0.35f, 0.45f);
	for (int32 Slot = 0; Slot < 11; ++Slot)
	{
		const bool bWeapon = Slot < collapse::WeaponSlots;
		const bool bPotion = Slot == 10;
		const float X = Left + static_cast<float>(Slot) * Step + (bWeapon ? 0.f : bPotion ? 24.f : 12.f);
		const float Inset = Size * 0.06f;
		FString Note;
		FString Key = bPotion ? KeyName("Potion") : FString::FromInt((Slot + 1) % 10);
		FLinearColor Tint = Colour("Dim");
		if (bPotion)
		{
			const int32 Potions = Sim.Purse.Owned("Potion");
			Panel(X, Top, Size, Size, Edge);
			Icon(TEXT("Potion"), X + Inset, Top + Inset, Size - 2.f * Inset, Potions > 0 ? FLinearColor::White : Faded);
			Note = FString::Printf(TEXT("x %d"), Potions);
			Tint = Potions > 0 ? Colour("Heal") : Colour("Dim");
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
				Note = FString::Printf(TEXT("%s dmg"), *Neat(Sheet.WeaponDamage(Sim.Rules, Sim.Purse, Weapon)));
				Tint = bHeld ? Colour("Text") : Colour("Dim");
			}
		}
		else
		{
			const int32 Index = Slot - collapse::WeaponSlots;
			Panel(X, Top, Size, Size, Index < static_cast<int32>(Sim.Rules.Spells.size()) && Sim.CanCast(Index) ? Colour("Mana") : Edge);
			if (Index < static_cast<int32>(Sim.Rules.Spells.size()))
			{
				const collapse::SpellDef& Spell = Sim.Rules.Spells[Index];
				const bool bKnown = Sheet.Get(collapse::Attribute::Intelligence) >= Spell.Intelligence;
				Icon(CollapseStyle::ToFString(Spell.Id), X + Inset, Top + Inset, Size - 2.f * Inset, bKnown && Sheet.Mana >= Spell.Mana ? FLinearColor::White : Faded);
				if (bKnown && Sheet.SpellIn[Index] > 0.f)
				{
					// The shade drains away as the spell comes back.
					const float Share = FMath::Clamp(Sheet.SpellIn[Index] / FMath::Max(0.1f, Spell.Wait), 0.f, 1.f);
					Box(X, Top + Size * (1.f - Share), Size, Size * Share, FLinearColor(0.f, 0.f, 0.f, 0.7f));
				}
				Note = bKnown ? FString::Printf(TEXT("%.0f mana"), Spell.Mana) : FString::Printf(TEXT("%d Int"), Spell.Intelligence);
				Tint = Sim.CanCast(Index) ? Colour("Text") : Colour("Dim");
			}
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
	const collapse::ItemDef& Item = Sim.Rules.Gear.Items[Sim.LastItem];
	const FLinearColor Tint = Colour(collapse::TierName(Item.Rank));
	const float Left = Wide * 0.5f - 320.f;
	const float Top = 290.f;
	Panel(Left, Top, 640.f, 150.f, Tint);
	Icon(CollapseStyle::ToFString(Item.Weapon >= 0 ? Sim.Rules.Gear.Weapons[Item.Weapon].Id : Item.Id), Left + 10.f, Top + 10.f, 130.f);
	Write(FString(UTF8_TO_TCHAR(collapse::TierName(Item.Rank))), Left + 160.f, Top + 14.f, "Small", Tint);
	Write(CollapseStyle::ToFString(Item.Label), Left + 160.f, Top + 40.f, "Large", Tint);
	const FString Where = Sim.LastSlot >= 0 ? FString::Printf(TEXT(" (slot %d)"), Sim.LastSlot + 1) : FString();
	Write(CollapseStyle::ToFString(Item.About) + Where, Left + 160.f, Top + 108.f, "Small", Colour("Text"));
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
		case Tile::Rock:
		case Tile::Bedrock: return Clear;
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
	if (!Sim.Compass(Way))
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
	const FLinearColor Tint = Colour("Exit");
	for (const float Which : {-1.f, 1.f})
	{
		const FVector2D Wing = Back + Side * (14.f * U * Which);
		DrawLine(static_cast<float>(Tip.X), static_cast<float>(Tip.Y), static_cast<float>(Wing.X), static_cast<float>(Wing.Y), Tint, 5.f * U);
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
		}
	}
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
		case EventKind::EnemyHurt: Number.Text = FString::FromInt(Event.Amount); Number.Colour = Colour("Text"); break;
		case EventKind::HeroHurt: Number.Text = FString::Printf(TEXT("-%d"), Event.Amount); Number.Colour = Colour("Warning"); break;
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

void ACollapseHUD::DrawTitle(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const auto Key = [this](const char* Action) { return KeyName(Action); };
	Numbers.Reset();
	Backdrop();
	Write(TEXT("The Collapse"), Middle, 170.f, "Title", Colour("Text"), EAlign::Centre);
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	Write(TEXT("v") + Version, Wide - Layout("Margin"), High - Layout("Margin") - 20.f, "Small", Colour("Dim"), EAlign::Right);
	Write(TEXT("Find the exit gate before the floor caves in."), Middle, 300.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(TEXT("Who goes down?"), Middle, 400.f, "Large", Colour("Gold"), EAlign::Centre);
	for (int32 I = 0; I < static_cast<int32>(Sim.Rules.Starts.size()); ++I)
	{
		const collapse::HeroStart& Start = Sim.Rules.Starts[I];
		const float X = Middle + (static_cast<float>(I) - 0.5f * static_cast<float>(Sim.Rules.Starts.size() - 1)) * 420.f;
		Write(FString::Printf(TEXT("%d   %s"), I + 1, *CollapseStyle::ToFString(Start.Label)), X, 490.f, "Large", Colour("Text"), EAlign::Centre);
		for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
		{
			const float Y = 570.f + 34.f * static_cast<float>(Stat);
			Write(UTF8_TO_TCHAR(collapse::AttributeName(Stat)), X - 110.f, Y, "Medium", Colour("Dim"));
			Write(FString::FromInt(Start.Points[Stat]), X + 110.f, Y, "Medium", Colour("Text"), EAlign::Right);
		}
	}
	Write(FString::Printf(TEXT("%s%s%s%s move    %s dig    %s weapon    %s sprint    %s jump    %s potion"),
		*Key("Up"), *Key("Left"), *Key("Down"), *Key("Right"), *Key("Dig"), *Key("Weapon"), *Key("Sprint"), *Key("Jump"), *Key("Potion")),
		Middle, 800.f, "Small", Colour("Dim"), EAlign::Centre);
	Write(FString::Printf(TEXT("1 to 4 choose a weapon    5 to 0 cast spells    %s character    %s map    %s pause    %s quit"),
		*Key("Character"), *Key("Map"), *Key("Pause"), *Key("Quit")), Middle, 830.f, "Small", Colour("Dim"), EAlign::Centre);
}

void ACollapseHUD::DrawCharacter(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	const collapse::HeroSheet& Sheet = Sim.Sheet();
	Backdrop();
	Write(FString::Printf(TEXT("%s, level %d"), *CollapseStyle::ToFString(Sheet.Now.Label), Sheet.Level), Middle, 130.f, "Large", Colour("Text"), EAlign::Centre);

	if (Sim.CanChooseClass())
	{
		Write(TEXT("Choose your class. This is for good."), Middle, 230.f, "Medium", Colour("Gold"), EAlign::Centre);
		for (int32 I = 1; I < static_cast<int32>(Sim.Rules.Classes.size()); ++I)
		{
			const collapse::ClassDef& Job = Sim.Rules.Classes[I];
			const float Y = 320.f + 120.f * static_cast<float>(I - 1);
			FString Bonus;
			for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
			{
				if (Job.Bonus[Stat] > 0)
				{
					Bonus += FString::Printf(TEXT("%s+%d %s"), Bonus.IsEmpty() ? TEXT("") : TEXT(", "), Job.Bonus[Stat], UTF8_TO_TCHAR(collapse::AttributeName(Stat)));
				}
			}
			Write(FString::Printf(TEXT("%d   %s"), I, *CollapseStyle::ToFString(Job.Label)), Middle - 330.f, Y, "Large", Colour("Text"));
			Write(CollapseStyle::ToFString(Job.About), Middle - 30.f, Y + 4.f, "Medium", Colour("Text"));
			Write(Bonus, Middle - 30.f, Y + 38.f, "Small", Colour("Xp"));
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
			FString::Printf(TEXT("%.1f seconds of sprint, a jump every %.1f"), Sheet.MaxSprint, Sheet.JumpWait)};
		for (int32 Stat = 0; Stat < collapse::AttributeCount; ++Stat)
		{
			const float Y = 310.f + 60.f * static_cast<float>(Stat);
			Write(FString::Printf(TEXT("%d   %s"), Stat + 1, UTF8_TO_TCHAR(collapse::AttributeName(Stat))), Middle - 400.f, Y, "Medium", Colour("Text"));
			Write(FString::FromInt(Sheet.Get(static_cast<collapse::Attribute>(Stat))), Middle - 90.f, Y, "Medium", Colour("Gold"), EAlign::Right);
			Write(Does[Stat], Middle - 50.f, Y, "Medium", Colour("Dim"));
		}
		Write(FString::Printf(TEXT("%s: %s damage"), *(Sheet.Weapons[Sheet.Held] >= 0 ? CollapseStyle::ToFString(Sim.Rules.Gear.Weapons[Sheet.Weapons[Sheet.Held]].Label) : FString(TEXT("No weapon"))), *Neat(Sheet.Now.Damage)), Middle, 560.f, "Medium", Colour("Text"), EAlign::Centre);
		Write(Sheet.Charms.empty() ? TEXT("No charms yet. Monsters drop them, and bosses more often.") : TEXT("Charms"), Middle, 620.f, "Medium", Colour("Gold"), EAlign::Centre);
		for (int32 I = 0; I < static_cast<int32>(Sheet.Charms.size()); ++I)
		{
			const collapse::ItemDef& Item = Sim.Rules.Gear.Items[Sheet.Charms[I]];
			const float X = Middle + (I % 2 == 0 ? -430.f : 10.f);
			const float Y = 662.f + 44.f * static_cast<float>(I / 2);
			Icon(CollapseStyle::ToFString(Item.Id), X - 46.f, Y - 9.f, 40.f);
			Write(CollapseStyle::ToFString(Item.Label) + TEXT(": ") + CollapseStyle::ToFString(Item.About), X, Y, "Small", Colour(collapse::TierName(Item.Rank)));
		}
	}
	Write(FString::Printf(TEXT("Number keys to choose, %s to carry on"), *KeyName("Character")), Middle, 850.f, "Medium", Colour("Exit"), EAlign::Centre);
}

void ACollapseHUD::DrawShop(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	Numbers.Reset();
	Backdrop();
	Write(FString::Printf(TEXT("Floor %d cleared"), Sim.Plan.Number), Middle, 130.f, "Title", Colour("Text"), EAlign::Centre);
	Write(FString::Printf(TEXT("%d seconds left: +%d gold"), FMath::FloorToInt32(Sim.TimeLeft), Sim.TimeBonus), Middle, 260.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(FString::Printf(TEXT("%d gold"), Sim.Purse.Gold), Middle - 30.f, 330.f, "Large", Colour("Gold"), EAlign::Right);
	Write(FString::Printf(TEXT("%d gems"), Sim.Purse.Gems), Middle + 30.f, 330.f, "Large", Colour("Gems"));
	for (int32 I = 0; I < static_cast<int32>(Sim.Purse.Shop.size()); ++I)
	{
		const collapse::ShopItem& Item = Sim.Purse.Shop[I];
		const float Y = 440.f + 50.f * static_cast<float>(I);
		const FLinearColor Tint = Sim.Purse.CanBuy(I) ? Colour("Text") : Colour("Dim");
		Write(FString::Printf(TEXT("%d   %s"), I + 1, *CollapseStyle::ToFString(Item.Label)), Middle - 380.f, Y, "Medium", Tint);
		Write(FString::Printf(TEXT("%d / %d"), Item.Owned, Item.Max), Middle + 90.f, Y, "Medium", Colour("Dim"));
		FString Price = TEXT("full");
		if (Item.Owned < Item.Max)
		{
			Price = Item.GoldPrice() > 0 ? FString::Printf(TEXT("%d gold"), Item.GoldPrice()) : FString();
			if (Item.GemPrice() > 0)
			{
				Price += FString::Printf(TEXT("%s%d gems"), Price.IsEmpty() ? TEXT("") : TEXT(" + "), Item.GemPrice());
			}
		}
		Write(Price, Middle + 400.f, Y, "Medium", Tint, EAlign::Right);
	}
	Write(FString::Printf(TEXT("Number keys to buy, %s for floor %d"), *KeyName("Confirm"), Sim.Plan.Number + 1),
		Middle, 850.f, "Medium", Colour("Exit"), EAlign::Centre);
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
	Write(FString::Printf(TEXT("%s to go back to the title"), *KeyName("Confirm")), Middle, 640.f, "Medium", Colour("Text"), EAlign::Centre);
}
