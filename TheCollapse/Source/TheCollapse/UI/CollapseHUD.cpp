#include "UI/CollapseHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Game/CollapseGameMode.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Models/CollapseStyle.h"

// ---- Drawing helpers --------------------------------------------------------------

FLinearColor ACollapseHUD::Colour(const char* Name) const
{
	return CollapseStyle::Colour(*Tune, "UI", "Colours", Name);
}

FString ACollapseHUD::KeyName(const char* Action) const
{
	return FKey(FName(*CollapseStyle::Text(*Tune, "Controls", "Keys", Action))).GetDisplayName().ToString();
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
		if (Mode->IsGamePaused())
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
	DrawTeam(Sim);
	DrawMinimap(Sim);
	DrawCompass(Sim);
	DrawBoss(Sim);
	if (Sim.BannerFor > 0.f)
	{
		Write(CollapseStyle::ToFString(Sim.Banner), Middle, 230.f, "Medium", Colour("Text"), EAlign::Centre);
	}
}

void ACollapseHUD::DrawTeam(const collapse::Simulation& Sim)
{
	const float Edge = Layout("Margin");
	const float W = Layout("BarWidth");
	const float H = Layout("BarHeight");
	const float Row = H + 40.f;
	float Y = High - Edge - Row * static_cast<float>(Sim.HeroCount()) - 74.f;
	for (int32 I = 0; I < Sim.HeroCount(); ++I)
	{
		const collapse::Unit& Hero = Sim.Units[I];
		const FString Name = CollapseStyle::ToFString(Sim.StatsOf(Hero).Label);
		const FString Line = !Hero.Alive ? FString::Printf(TEXT("%s: back in %d"), *Name, FMath::CeilToInt32(Hero.ReviveIn))
			: I == Sim.Controlled ? FString::Printf(TEXT("%s (you)"), *Name) : Name;
		Write(Line, Edge, Y, "Small", I == Sim.Controlled ? Colour("Text") : Colour("Dim"));
		Bar(Edge, Y + 26.f, W, H, Hero.Health / Hero.MaxHealth, Colour("Health"));
		Y += Row;
	}
	Write(FString::Printf(TEXT("Level %d"), Sim.Level), Edge, Y, "Small", Colour("Text"));
	Bar(Edge, Y + 26.f, W, H * 0.5f, static_cast<float>(Sim.Xp) / static_cast<float>(FMath::Max(1, Sim.XpToLevel())), Colour("Xp"));
	Write(FString::Printf(TEXT("%s: potion (%d)"), *KeyName("Potion"), Sim.Purse.Owned("Potion")),
		Edge, Y + 42.f, "Small", Sim.Purse.Owned("Potion") > 0 ? Colour("Heal") : Colour("Dim"));
}

void ACollapseHUD::DrawMinimap(const collapse::Simulation& Sim)
{
	using collapse::Tile;
	const float Size = Layout("MapSize");
	const float Left = Wide - Layout("Margin") - Size;
	const float Top = Layout("Margin");
	const collapse::FloorMap& Map = Sim.Map;
	const float Dot = Size / static_cast<float>(Map.Size);
	Box(Left - 4.f, Top - 4.f, Size + 8.f, Size + 8.f, FLinearColor(0.f, 0.f, 0.f, 0.7f));

	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);
	const FLinearColor Open(0.35f, 0.32f, 0.28f, 0.9f);
	const FLinearColor Boss(0.45f, 0.06f, 0.08f, 0.9f);
	const FLinearColor Lava(0.9f, 0.25f, 0.03f, 0.9f);
	const FLinearColor Gold = Colour("Gold");
	const FLinearColor Gems = Colour("Gems");
	const auto Shade = [&](const collapse::Cell& C) -> const FLinearColor&
	{
		if (!C.Seen)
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
		default: return C.Arena >= 0 ? Boss : Open;
		}
	};
	// Map X runs up and map Y runs right, so the camera looks towards the top right corner.
	// Neighbouring cells of one colour are drawn as a single strip to keep this cheap.
	for (int32 X = 0; X < Map.Size; ++X)
	{
		int32 Start = 0;
		for (int32 Y = 1; Y <= Map.Size; ++Y)
		{
			const FLinearColor& Strip = Shade(Map.Cells[Map.Index(X, Start)]);
			if (Y < Map.Size && &Shade(Map.Cells[Map.Index(X, Y)]) == &Strip)
			{
				continue;
			}
			if (Strip.A > 0.f)
			{
				Box(Left + static_cast<float>(Start) * Dot, Top + Size - static_cast<float>(X + 1) * Dot,
					static_cast<float>(Y - Start) * Dot, Dot, Strip);
			}
			Start = Y;
		}
	}
	const auto Mark = [&](collapse::Vec P, float Side, const FLinearColor& Tint)
	{
		Box(Left + P.Y * Dot - Side * 0.5f, Top + Size - P.X * Dot - Side * 0.5f, Side, Side, Tint);
	};
	if (Map.Cells[Map.IndexAt(Map.Exit)].Seen)
	{
		Mark(Map.Exit, 10.f, Colour("Exit"));
	}
	for (const collapse::Unit& Unit : Sim.Units)
	{
		if (Unit.Kind == collapse::UnitKind::Hero)
		{
			Mark(Unit.Pos, &Unit == &Sim.Leader() ? 8.f : 5.f, Colour("Text"));
		}
		else if (Unit.Awake && Map.Cells[Map.IndexAt(Unit.Pos)].Seen)
		{
			Mark(Unit.Pos, Unit.Kind == collapse::UnitKind::Boss ? 9.f : 4.f, Colour("Warning"));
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
	const FLinearColor Tint = Sim.ExitOpen() ? Colour("Exit") : Colour("Warning");
	for (const float Which : {-1.f, 1.f})
	{
		const FVector2D Wing = Back + Side * (14.f * U * Which);
		DrawLine(static_cast<float>(Tip.X), static_cast<float>(Tip.Y), static_cast<float>(Wing.X), static_cast<float>(Wing.Y), Tint, 5.f * U);
	}
}

void ACollapseHUD::DrawBoss(const collapse::Simulation& Sim)
{
	const float Middle = Wide * 0.5f;
	for (const collapse::Arena& Room : Sim.Map.Arenas)
	{
		if (Room.State == collapse::ArenaState::Closing)
		{
			Write(FString::Printf(TEXT("Boss room: gate seals in %d"), FMath::CeilToInt32(Room.SealIn)), Middle, 300.f, "Large", Colour("Warning"), EAlign::Centre);
		}
	}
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
	Write(TEXT("Choose your hero"), Middle, 420.f, "Large", Colour("Gold"), EAlign::Centre);
	for (int32 I = 0; I < static_cast<int32>(Sim.Cast.Heroes.size()); ++I)
	{
		const collapse::Stats& Hero = Sim.Cast.Heroes[I];
		const TCHAR* Style = Hero.HealPower > 0.f ? TEXT("shoots, and heals when a companion")
			: Hero.Projectile > 0.f ? TEXT("shoots from range") : TEXT("tough, and digs fastest");
		Write(FString::Printf(TEXT("%d   %s: %s"), I + 1, *CollapseStyle::ToFString(Hero.Label), Style),
			Middle, 510.f + 44.f * static_cast<float>(I), "Medium", Colour("Text"), EAlign::Centre);
	}
	Write(FString::Printf(TEXT("%s%s%s%s move    %s dig and attack    %s dodge    %s potion    %s pause    %s quit"),
		*Key("Up"), *Key("Left"), *Key("Down"), *Key("Right"), *Key("Attack"), *Key("Dodge"), *Key("Potion"), *Key("Pause"), *Key("Quit")),
		Middle, 800.f, "Small", Colour("Dim"), EAlign::Centre);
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
	Write(bWon ? TEXT("You escaped!") : TEXT("Buried"), Middle, 300.f, "Title", bWon ? Colour("Exit") : Colour("Warning"), EAlign::Centre);
	Write(bWon ? FString(TEXT("All ten floors cleared.")) : CollapseStyle::ToFString(Sim.LostReason), Middle, 440.f, "Medium", Colour("Text"), EAlign::Centre);
	Write(FString::Printf(TEXT("Floor %d    Level %d    %d kills    %d gold earned"), Sim.Plan.Number, Sim.Level, Sim.Kills, Sim.Purse.GoldEarned),
		Middle, 510.f, "Medium", Colour("Dim"), EAlign::Centre);
	Write(FString::Printf(TEXT("%s to go back to the title"), *KeyName("Confirm")), Middle, 640.f, "Medium", Colour("Text"), EAlign::Centre);
}
