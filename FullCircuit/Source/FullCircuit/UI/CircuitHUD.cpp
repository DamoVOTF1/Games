#include "UI/CircuitHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/CircuitGameMode.h"
#include "Look/Panels.h"
#include "Look/Trackside.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "World/Bridge.h"

#include <algorithm>

namespace
{
	const FLinearColor Ink(0.006f, 0.008f, 0.012f, 0.62f); // behind numbers during a race
	const FLinearColor Panel(0.006f, 0.008f, 0.012f, 0.88f); // behind menus
	const FLinearColor Paper(0.88f, 0.88f, 0.84f, 1.f);
	const FLinearColor Grey(0.32f, 0.34f, 0.37f, 1.f);
	const FLinearColor Quiet(0.52f, 0.54f, 0.58f, 1.f); // names of things, next to the things
	const FLinearColor Empty(0.075f, 0.082f, 0.095f, 1.f);
	const FLinearColor Signal(0.95f, 0.60f, 0.04f, 1.f);
	const FLinearColor Red(0.80f, 0.022f, 0.022f, 1.f);
	const FLinearColor Purple(0.42f, 0.16f, 0.95f, 1.f);
	const FLinearColor Green(0.10f, 0.62f, 0.16f, 1.f);
	const FLinearColor Night(0.01f, 0.012f, 0.016f, 1.f); // writing on Paper

	FLinearColor Fade(const FLinearColor& C, float A)
	{
		return FLinearColor(C.R, C.G, C.B, C.A * A);
	}

	/** Lighter, and no more solid than it was. */
	FLinearColor Bright(const FLinearColor& C, float By)
	{
		return FLinearColor(FMath::Min(1.f, C.R * By), FMath::Min(1.f, C.G * By), FMath::Min(1.f, C.B * By), C.A);
	}

	const FLinearColor Fine(0.10f, 0.72f, 0.18f, 1.f);

	/** Green to start with, and down through yellow and orange to red. */
	FLinearColor Bad(const FLinearColor& Good, float How)
	{
		const FLinearColor Yellow(0.95f, 0.72f, 0.03f, 1.f);
		const FLinearColor Orange(1.f, 0.25f, 0.01f, 1.f);
		const FLinearColor Worst(0.90f, 0.015f, 0.01f, 1.f);
		return How < 0.35f ? FMath::Lerp(Good, Yellow, How / 0.35f) : How < 0.65f ? FMath::Lerp(Yellow, Orange, (How - 0.35f) / 0.3f) : FMath::Lerp(Orange, Worst, FMath::Clamp((How - 0.65f) / 0.25f, 0.f, 1.f));
	}

	/** When somebody has to be told to go to the pits. */
	bool NeedsPits(const circuit::Car& Car)
	{
		return Car.Worn() > 0.72f || Car.Broken() > 0.30f;
	}

	const TCHAR* Ending(int32 Number)
	{
		const int32 Last = Number % 100;
		if (Last >= 11 && Last <= 13)
		{
			return TEXT("th");
		}
		return Number % 10 == 1 ? TEXT("st") : Number % 10 == 2 ? TEXT("nd") : Number % 10 == 3 ? TEXT("rd") : TEXT("th");
	}
}

// ---- Drawing helpers ------------------------------------------------------------------------

UFont* ACircuitHUD::LoadFont(const TCHAR* File)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts") / File;
	if (!FPaths::FileExists(Path) || !FSlateApplication::IsInitialized())
	{
		UE_LOG(LogFullCircuit, Error, TEXT("Could not read the font %s"), *Path);
		return nullptr;
	}
	UFont* Font = NewObject<UFont>(this);
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->LegacyFontSize = 24;
	Font->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Default"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	return Font;
}

void ACircuitHUD::Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align, bool bBig, bool bShadow)
{
	const UFont* Font = bBig ? Big : Small;
	if (!Font || Text.IsEmpty() || Tint.A <= 0.f)
	{
		return;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float Per100 = static_cast<float>(Measure->GetMaxCharacterHeight(FSlateFontInfo(Font, 100.f)));
	const FSlateFontInfo Info(Font, FMath::Max(1.f, FMath::RoundToFloat(Tall * U * 100.f / FMath::Max(Per100, 1.f))));
	const float W = static_cast<float>(Measure->Measure(Text, Info).X);
	const float Left = X * U - (Align == EAlign::Centre ? W * 0.5f : Align == EAlign::Right ? W : 0.f);
	FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(Left), FMath::RoundToFloat(Y * U)), FText::FromString(Text), Info, Tint);
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.7f * Tint.A), FVector2D(FMath::Max(1.f, Tall * U * 0.035f)));
	}
	Canvas->DrawItem(Item);
}

float ACircuitHUD::WidthOf(const FString& Text, float Tall, bool bBig) const
{
	const UFont* Font = bBig ? Big : Small;
	if (!Font)
	{
		return 0.f;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float Per100 = static_cast<float>(Measure->GetMaxCharacterHeight(FSlateFontInfo(Font, 100.f)));
	const FSlateFontInfo Info(Font, FMath::Max(1.f, FMath::RoundToFloat(Tall * U * 100.f / FMath::Max(Per100, 1.f))));
	return static_cast<float>(Measure->Measure(Text, Info).X) / U;
}

float ACircuitHUD::Paragraph(const std::string& Text, float X, float Y, float W, float Tall, const FLinearColor& Tint, bool bBig)
{
	std::string Line;
	size_t At = 0;
	while (At < Text.size())
	{
		const size_t Space = std::min(Text.find(' ', At), Text.size());
		const std::string Longer = Line.empty() ? Text.substr(At, Space - At) : Line + " " + Text.substr(At, Space - At);
		if (!Line.empty() && WidthOf(Bridge::ToFString(Longer), Tall, bBig) > W)
		{
			Write(Bridge::ToFString(Line), X, Y, Tall, Tint, EAlign::Left, bBig);
			Y += Tall * 1.08f;
			Line.clear();
			continue;
		}
		Line = Longer;
		At = Space + 1;
	}
	if (!Line.empty())
	{
		Write(Bridge::ToFString(Line), X, Y, Tall, Tint, EAlign::Left, bBig);
		Y += Tall * 1.08f;
	}
	return Y;
}

void ACircuitHUD::Box(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	DrawRect(Tint, X * U, Y * U, W * U, H * U);
}

void ACircuitHUD::Show(const FString& Picture, float X, float Y, float W, float H, const FLinearColor& Tint, float Turn, const FVector2D& About)
{
	if (UTexture2D* Drawn = Bridge::Picture(Picture))
	{
		DrawTexture(Drawn, X * U, Y * U, W * U, H * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent, 1.f, false, Turn, About);
	}
}

void ACircuitHUD::Sheet(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	Box(X, Y, W, H, Tint);
}

void ACircuitHUD::Round(const TCHAR* Picture, float X, float Y, float Size, const FLinearColor& Tint)
{
	if (UTexture2D* Drawn = Bridge::Picture(Picture))
	{
		DrawTexture(Drawn, (X - Size * 0.5f) * U, (Y - Size * 0.5f) * U, Size * U, Size * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
	}
}

FString ACircuitHUD::Clock(float Seconds)
{
	const int32 Hundredths = FMath::Max(0, FMath::FloorToInt32(Seconds * 100.f));
	return FString::Printf(TEXT("%d:%02d.%02d"), Hundredths / 6000, Hundredths / 100 % 60, Hundredths % 100);
}

FString ACircuitHUD::Than(float Seconds)
{
	return FString::Printf(TEXT("%s%.2f"), Seconds < 0.f ? TEXT("-") : TEXT("+"), FMath::Abs(Seconds));
}

int32 ACircuitHUD::RowAt(const FVector2D& Cursor) const
{
	return Rows.IndexOfByPredicate([&Cursor](const FBox2D& Area) { return Area.IsInside(Cursor); });
}

// ---- What just happened ----------------------------------------------------------------------

void ACircuitHUD::AddEvents(const std::vector<circuit::Event>& Events)
{
	const ACircuitGameMode* Game = GetWorld()->GetAuthGameMode<ACircuitGameMode>();
	if (!Game || Game->GetScreen() != ECircuitScreen::Racing || !Game->GetRace())
	{
		News.Reset();
		GoneOut = 100.f;
		return;
	}
	const circuit::Race& Race = *Game->GetRace();
	const auto Say = [this](const FString& Text, const FString& More, const FLinearColor& Tint, float Tall = 84.f) {
		News.Insert(FNews{Text, More, Tint, Tall, 0.f}, 0);
		if (News.Num() > 2)
		{
			News.SetNum(2);
		}
	};
	for (const circuit::Event& Event : Events)
	{
		const bool bMine = Event.Who == 0;
		switch (Event.What)
		{
		case circuit::Happening::Go: GoneOut = 0.f; break;
		case circuit::Happening::Lap:
			if (bMine && !Race.Cars[0].HasFinished())
			{
				const circuit::Entrant& Me = Race.Cars[0];
				const bool bQuickest = Me.Lap > 1 && Event.Amount <= Race.Quickest + 0.0005f;
				// The first lap is from a standing start, so there is nothing to compare it with.
				const FString More = bQuickest ? FString(TEXT("Fastest lap of the race")) : Me.Lap < 2 ? FString(TEXT("Lap 1")) : FString::Printf(TEXT("%s  %s"), *Than(Me.Better), Me.Better < 0.f ? TEXT("your best so far") : TEXT("on your best"));
				Say(Clock(Event.Amount), More, bQuickest ? Bright(Purple, 1.7f) : Me.Better < 0.f ? Bright(Green, 1.5f) : Paper, 96.f);
			}
			break;
		case circuit::Happening::BestLap:
			if (!bMine && Race.Cars[Event.Who].Lap > 1)
			{
				Say(FString(TEXT("Fastest lap  ")) + Clock(Event.Amount), Bridge::ToFString(Race.Cars[Event.Who].Name), Bright(Purple, 1.6f), 44.f);
			}
			break;
		case circuit::Happening::PitDone:
			if (bMine)
			{
				Say(TEXT("Go"), TEXT("Fresh tyres and repairs"), Bright(Green, 1.5f), 84.f);
			}
			break;
		case circuit::Happening::LastLap:
			if (bMine)
			{
				Say(TEXT("Last lap"), FString(), Signal);
			}
			break;
		case circuit::Happening::Finished:
			if (bMine)
			{
				const int32 Place = Race.Cars[0].Place;
				Say(Place == 1 ? FString(TEXT("You win")) : FString::Printf(TEXT("%d%s"), Place, Ending(Place)), Clock(Event.Amount), Place <= 3 ? Signal : Paper);
			}
			break;
		case circuit::Happening::YouHurt:
			if (Game->IsCareer() && Event.Amount > 0.06f)
			{
				Say(FString::Printf(TEXT("You damaged %s"), *Bridge::ToFString(Race.Cars[Event.Who].Name)), FString(), Bright(Red, 1.5f), 40.f);
			}
			break;
		case circuit::Happening::HurtYou:
			if (Game->IsCareer() && Event.Amount > 0.06f)
			{
				Say(FString::Printf(TEXT("%s hit you"), *Bridge::ToFString(Race.Cars[Event.Who].Name)), FString(), Paper, 40.f);
			}
			break;
		case circuit::Happening::PutBack:
			if (bMine)
			{
				Say(TEXT("Back on track"), FString(), Paper);
			}
			break;
		default: break;
		}
	}
}

void ACircuitHUD::DrawNews()
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	const ACircuitGameMode* Game = GetWorld()->GetAuthGameMode<ACircuitGameMode>();
	float Y = High * (Game && Game->IsClose() ? 0.15f : 0.40f);
	for (FNews& One : News)
	{
		One.Age += Dt;
		const float In = FMath::Clamp(One.Age * 8.f, 0.f, 1.f);
		const float A = In * FMath::Clamp((2.4f - One.Age) * 3.f, 0.f, 1.f);
		Write(One.Text, Wide * 0.5f, Y - (1.f - In) * 24.f, One.Tall * 0.8f, Fade(One.Tint, A), EAlign::Centre, true, true);
		Write(One.More, Wide * 0.5f, Y + One.Tall * 0.98f, 32.f, Fade(Paper, A), EAlign::Centre, false, true);
		Y += One.Tall + (One.More.IsEmpty() ? 6.f : 42.f);
	}
	News.RemoveAll([](const FNews& One) { return One.Age > 2.4f; });
}

// ---- While racing ------------------------------------------------------------------------------

void ACircuitHUD::DrawCondition(const circuit::Entrant& Me, float Kx, float Ky, float KartHigh, float Beat)
{
	// Your kart from above, drawn from the real one. Green is as new. What is broken goes yellow, orange and red, hangs off at the angle
	// that it does on the track, and leaves a gap once it has fallen off.
	const circuit::Car& Car = Me.Machine;
	const float Dt = GetWorld()->GetDeltaSeconds();
	const float KartWide = KartHigh * 0.75f;
	const FLinearColor Rubber(0.05f, 0.42f, 0.10f, 1.f);
	Show(TEXT("UI_Kart_Edge"), Kx, Ky, KartWide, KartHigh, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	for (int32 K = 0; K < 4; ++K)
	{
		const circuit::Wheel& Tyre = Car.Wheels[K];
		// Lighter while it slides
		const FLinearColor Worn = Bad(Rubber, FMath::Clamp(Tyre.Wear * 1.15f, 0.f, 1.f));
		Show(FString::Printf(TEXT("UI_Kart_Tyre%d"), K), Kx, Ky, KartWide, KartHigh, FMath::Lerp(Worn, Paper, 0.55f * FMath::Clamp((Tyre.Slip - 1.2f) * 1.5f, 0.f, 1.f)));
	}
	Show(TEXT("UI_Kart_Frame"), Kx, Ky, KartWide, KartHigh, FLinearColor(0.42f, 0.44f, 0.47f, 1.f));
	const TCHAR* const Names[] = {TEXT("UI_Kart_Front"), TEXT("UI_Kart_Rear"), TEXT("UI_Kart_Left"), TEXT("UI_Kart_Right")};
	const FVector2D Hangs[] = {FVector2D(0.38, 0.18), FVector2D(0.65, 0.84), FVector2D(0.30, 0.58), FVector2D(0.70, 0.58)};
	const auto Bent = circuit::Panels(Car, 0.f);
	for (int32 K = 0; K < 4; ++K)
	{
		const float Hurt = Car.Damage[K];
		HurtFlash[K] = Hurt > HurtWas[K] + 0.02f ? 1.f : FMath::Max(0.f, HurtFlash[K] - Dt * 1.6f);
		HurtWas[K] = Hurt;
		if (Bent[K].bGone)
		{
			Show(Names[K], Kx, Ky, KartWide, KartHigh, FLinearColor(0.95f, 0.02f, 0.012f, 0.10f + 0.22f * Beat));
			continue;
		}
		const FLinearColor Tint = FMath::Lerp(Bad(Fine, FMath::Clamp(Hurt * 1.1f, 0.f, 1.f)), FLinearColor(1.f, 1.f, 1.f, 1.f), HurtFlash[K]);
		Show(Names[K], Kx, Ky, KartWide, KartHigh, Tint, static_cast<float>(Bridge::Degrees(Bent[K].Yaw)), Hangs[K]);
	}
	Show(TEXT("UI_Kart_Helmet"), Kx, Ky, KartWide, KartHigh, Bridge::ToColour(Me.Body));
}

void ACircuitHUD::DrawPlaces(const ACircuitGameMode& Game)
{
	// Where you are, which lap it is, and whoever is next to you. All of them when there is room, with the whole circuit on the screen.
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Entrant& Me = Race.Cars[0];
	const int32 Many = static_cast<int32>(Race.Order.size());
	const bool bAll = !Game.IsClose();
	constexpr float X = 16.f;
	constexpr float Y = 14.f;
	constexpr float W = 290.f;
	const float Line = bAll ? 25.f : 30.f;
	const int32 From = bAll ? 0 : FMath::Clamp(Me.Place - 2, 0, FMath::Max(0, Many - 3));
	const int32 To = bAll ? Many : FMath::Min(Many, From + 3);
	Sheet(X, Y, W, 100.f + Line * static_cast<float>(To - From) + 12.f, Ink);
	const FString Place = FString::FromInt(Me.Place);
	Write(Place, X + 18.f, Y - 2.f, 100.f, Me.Place <= 3 ? Signal : Paper);
	Write(FString::Printf(TEXT("/%d"), Many), X + 22.f + WidthOf(Place, 100.f, true), Y + 44.f, 40.f, Quiet);
	Write(TEXT("Lap"), X + W - 18.f, Y + 12.f, 24.f, Quiet, EAlign::Right, false);
	Write(FString::Printf(TEXT("%d/%d"), FMath::Min(Me.Lap + 1, Race.Laps), Race.Laps), X + W - 18.f, Y + 38.f, 44.f, Paper, EAlign::Right);
	for (int32 I = From; I < To; ++I)
	{
		const circuit::Entrant& One = Race.Cars[Race.Order[I]];
		const bool bMine = Race.Order[I] == 0;
		const float Top = Y + 100.f + Line * static_cast<float>(I - From);
		const FLinearColor Tint = bMine ? Paper : Quiet;
		Box(X + 18.f, Top + 6.f, 5.f, Line - 12.f, Bridge::ToColour(One.Body));
		Write(FString::FromInt(I + 1), X + 48.f, Top, 26.f, Tint, EAlign::Right);
		const FString Name = Bridge::ToFString(One.Name);
		Write(Name, X + 62.f, Top, 26.f, Tint, EAlign::Left, false);
		if (Race.Clock <= 2.f)
		{
			continue;
		}
		FString Gap;
		if (One.HasFinished())
		{
			Gap = I == 0 ? FString(TEXT("Finished")) : FString::Printf(TEXT("+%.1f"), One.Behind);
		}
		else if (Race.On().InPits(One.Machine.At))
		{
			Gap = TEXT("Pits");
		}
		else if (!bMine)
		{
			// Seconds from you
			const float Apart = I < Me.Place - 1 ? -(Me.Behind - One.Behind) : One.Behind - Me.Behind;
			Gap = FString::Printf(TEXT("%s%.1f"), Apart < 0.f ? TEXT("-") : TEXT("+"), FMath::Abs(Apart));
		}
		Write(Gap, X + W - 18.f, Top, 26.f, Tint, EAlign::Right, false);
	}
}

void ACircuitHUD::DrawClock(const ACircuitGameMode& Game)
{
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Entrant& Me = Race.Cars[0];
	// All in one line when the whole circuit is on the screen, because it comes up close to there
	const bool bLine = !Game.IsClose();
	const float W = bLine ? 580.f : 290.f;
	const float X = Wide * 0.5f - W * 0.5f;
	Sheet(X, bLine ? 6.f : 14.f, W, bLine ? 46.f : 90.f, Ink);
	const float Now = Race.Now != circuit::Stage::Racing ? 0.f : Me.HasFinished() ? Me.LastLap : Race.Clock - Me.LapStart;
	Write(Clock(Now), bLine ? X + 100.f : X + W * 0.5f, bLine ? 2.f : 10.f, bLine ? 46.f : 62.f, Paper, EAlign::Centre);
	const float Row = bLine ? 15.f : 72.f;
	const auto Part = [&](const TCHAR* Name, float Seconds, float At, const FLinearColor& Tint) {
		Write(Name, At, Row, 23.f, Quiet, EAlign::Left, false);
		Write(Seconds > 0.f ? Clock(Seconds) : FString(TEXT("-")), At + 44.f, Row - 1.f, 25.f, Tint);
	};
	const bool bQuickest = Me.BestLap > 0.f && Me.BestLap <= Race.Quickest + 0.0005f;
	Part(TEXT("Last"), Me.LastLap, X + (bLine ? 230.f : 18.f), Me.Lap > 1 ? (Me.Better < 0.f ? Bright(Green, 1.5f) : Paper) : Paper);
	Part(TEXT("Best"), Me.BestLap, X + (bLine ? 420.f : 156.f), bQuickest ? Bright(Purple, 1.8f) : Paper);
}

void ACircuitHUD::DrawKart(const ACircuitGameMode& Game)
{
	constexpr float W = 314.f;
	constexpr float H = 164.f;
	const float X = Wide - W - 16.f;
	const float Y = High - H - 14.f;
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Entrant& Me = Race.Cars[0];
	const circuit::Car& Car = Me.Machine;
	const float Beat = 0.5f + 0.5f * FMath::Sin(Game.GetShown() * 9.f);
	Sheet(X, Y, W, H, Ink);
	// The picture says how it is by its colours: green, yellow, orange, red.
	DrawCondition(Me, X + 14.f, Y + 10.f, 150.f, Beat);
	const float Rx = X + W - 20.f;
	Write(FString::FromInt(FMath::RoundToInt32(Car.Speed() * 3.6f)), Rx, Y + 6.f, 96.f, Paper, EAlign::Right);
	const int32 Towed = FMath::RoundToInt32((Car.Made.TopWith(Car.Tow) - Car.Made.Top()) * 3.6f);
	if (Car.Tow > 0.25f && Towed > 0 && Car.Speed() > 10.f)
	{
		Write(FString::Printf(TEXT("Draft +%d"), Towed), Rx, Y + 98.f, 28.f, Signal, EAlign::Right);
	}
	else
	{
		Write(TEXT("km/h"), Rx, Y + 100.f, 25.f, Quiet, EAlign::Right, false);
	}
	if (Car.Made.Gears.size() > 1)
	{
		Write(Car.bReverse ? FString(TEXT("R")) : FString::FromInt(Car.Gear + 1), X + 152.f, Y + 92.f, 38.f, Signal);
		Write(TEXT("gear"), X + 174.f, Y + 100.f, 25.f, Quiet, EAlign::Left, false);
	}
	// How far up its revs it is
	Box(X + 150.f, Y + 140.f, W - 170.f, 8.f, Empty);
	Box(X + 150.f, Y + 140.f, (W - 170.f) * FMath::Clamp(Car.Revs / Car.Made.Redline, 0.f, 1.f), 8.f, Car.Revs > Car.Made.Redline * 0.93f ? Bright(Red, 1.3f) : Paper);

	// What to do about it, only when there is something to do
	const float Foot = Y - 52.f;
	const auto Tell = [&](const FString& What, const FLinearColor& Back, const FLinearColor& Text) {
		Sheet(X, Foot, W, 42.f, Back);
		Write(What, X + W * 0.5f, Foot + 5.f, 30.f, Text, EAlign::Centre);
	};
	if (Me.PitLeft > 0.f && Me.PitLong > 0.f)
	{
		Tell(FString::Printf(TEXT("%.1f"), Me.PitLeft), Ink, Paper);
		Box(X + 14.f, Foot + 35.f, (W - 28.f) * (1.f - Me.PitLeft / Me.PitLong), 3.f, Bright(Green, 1.5f));
	}
	else if (Race.On().InPits(Car.At))
	{
		Tell(FString::Printf(TEXT("Stop in box %d"), Me.Brain.Box + 1), Signal, Night);
	}
	else if (NeedsPits(Car) && !Me.HasFinished())
	{
		Tell(Car.Worn() > 0.72f ? TEXT("Tyres worn") : TEXT("Kart damaged"), Fade(Red, 0.70f + 0.30f * Beat), Paper);
	}
	else if (!Game.IsClose())
	{
		DrawFlag(Race, X, Foot, W);
	}
	if (Game.IsClose())
	{
		DrawFlag(Race, Wide * 0.5f - 145.f, 112.f, 290.f);
	}
}

void ACircuitHUD::DrawFlag(const circuit::Race& Race, float X, float Y, float W)
{
	const circuit::Entrant& Me = Race.Cars[0];
	if (Me.HasFinished() || Race.Now != circuit::Stage::Racing || Race.On().InPits(Me.Machine.At))
	{
		return;
	}
	const float Far = Race.Crew.TroubleAhead(Me.Machine.At.S);
	const bool bYellow = Far < 85.f && Far > 3.f;
	if (!bYellow && !Race.Crew.IsBlue(0))
	{
		return;
	}
	const FLinearColor Cloth = Bridge::ToColour(circuit::ColourOf(bYellow ? circuit::Flag::Yellow : circuit::Flag::Blue));
	Sheet(X, Y, W, 42.f, Cloth);
	Write(bYellow ? FString::Printf(TEXT("Yellow flag  %d m"), FMath::RoundToInt32(Far)) : FString(TEXT("Blue flag: let them by")), X + W * 0.5f, Y + 5.f, 30.f, bYellow ? Night : Paper, EAlign::Centre);
}

void ACircuitHUD::DrawMap(const ACircuitGameMode& Game)
{
	// The whole circuit, small, for when the camera only shows some of it
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Track& On = Race.On();
	constexpr float Per = 1.30f; // for each metre
	constexpr float W = 290.f;
	constexpr float H = 170.f;
	constexpr float X = 16.f;
	const float Y = High - H - 14.f;
	Sheet(X, Y, W, H, Ink);
	const auto Place = [&](const circuit::V2& P) { return FVector2D(X + W * 0.5f + P.X * Per, Y + H * 0.5f + P.Y * Per); };
	constexpr int32 Many = 120;
	FVector2D Last = Place(On.Middle(0.f));
	for (int32 I = 1; I <= Many; ++I)
	{
		const FVector2D Next = Place(On.Middle(On.Lap() * static_cast<float>(I % Many) / static_cast<float>(Many)));
		DrawLine(static_cast<float>(Last.X) * U, static_cast<float>(Last.Y) * U, static_cast<float>(Next.X) * U, static_cast<float>(Next.Y) * U, FLinearColor(0.40f, 0.42f, 0.46f, 1.f), 5.f * U);
		Last = Next;
	}
	const FVector2D From = Place(On.At(0.f, -On.Half() * 1.4f));
	const FVector2D To = Place(On.At(0.f, On.Half() * 1.4f));
	DrawLine(static_cast<float>(From.X) * U, static_cast<float>(From.Y) * U, static_cast<float>(To.X) * U, static_cast<float>(To.Y) * U, Paper, 3.f * U);
	for (int32 I = static_cast<int32>(Race.Cars.size()) - 1; I >= 0; --I)
	{
		const FVector2D At = Place(Race.Cars[I].Machine.Where);
		const float Size = I == 0 ? 15.f : 11.f;
		if (I == 0 || (Game.GetGroup() && Game.GetGroup()->IsSomebody(I)))
		{
			Round(TEXT("UI_Dot"), static_cast<float>(At.X), static_cast<float>(At.Y), Size + 6.f, Paper);
		}
		Round(TEXT("UI_Dot"), static_cast<float>(At.X), static_cast<float>(At.Y), Size, Bridge::ToColour(Race.Cars[I].Body));
	}
}

void ACircuitHUD::DrawBox(const ACircuitGameMode& Game)
{
	// Points at your pit box when you need it, or are on your way there.
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Entrant& Me = Race.Cars[0];
	const bool bThere = Race.On().InPits(Me.Machine.At);
	if (!Race.On().Pits().bThere || Me.HasFinished() || Race.Now != circuit::Stage::Racing || Me.PitLeft > 0.f || !(NeedsPits(Me.Machine) || (bThere && Me.Machine.Worn() > 0.05f)))
	{
		return;
	}
	const circuit::Spot Spot = Race.On().PitBox(Me.Brain.Box);
	const FVector Seen = Canvas->Project(Bridge::ToWorld(Race.On().Hills().On(Race.On().At(Spot.S, Spot.D))));
	const float X = static_cast<float>(Seen.X) / U;
	const float Y = static_cast<float>(Seen.Y) / U - 58.f + 5.f * FMath::Sin(Game.GetShown() * 6.f);
	Box(X - 48.f, Y, 96.f, 30.f, Signal);
	Box(X - 7.f, Y + 30.f, 14.f, 5.f, Signal);
	Box(X - 3.f, Y + 35.f, 6.f, 5.f, Signal);
	Write(TEXT("Your box"), X, Y - 1.f, 27.f, Night, EAlign::Centre);
}

void ACircuitHUD::DrawLights(const circuit::Race& Race)
{
	GoneOut += GetWorld()->GetDeltaSeconds();
	const bool bLights = Race.Now == circuit::Stage::Lights;
	const float A = bLights ? 1.f : FMath::Clamp(2.5f - GoneOut * 2.5f, 0.f, 1.f);
	if (A <= 0.f)
	{
		return;
	}
	constexpr float Apart = 84.f;
	const float X = Wide * 0.5f - Apart * 2.f;
	const float Y = High * 0.44f;
	Box(X - 58.f, Y - 50.f, Apart * 4.f + 116.f, 100.f, Fade(Ink, A));
	for (int32 I = 0; I < 5; ++I)
	{
		const bool bOn = bLights && I < Race.Lights;
		Round(TEXT("UI_Dot"), X + Apart * static_cast<float>(I), Y, 68.f, Fade(bOn ? Red : FLinearColor(0.03f, 0.03f, 0.035f, 1.f), A));
		Round(TEXT("UI_Ring"), X + Apart * static_cast<float>(I), Y, 82.f, Fade(Grey, A * 0.7f));
	}
	if (!bLights)
	{
		Write(TEXT("Go"), Wide * 0.5f, Y - 62.f, 116.f, Fade(Paper, A), EAlign::Centre, true, true);
	}
}

void ACircuitHUD::DrawLabel(const ACircuitGameMode& Game)
{
	const circuit::Race& Race = *Game.GetRace();
	const float Until = Game.GetTuning()->Number("Camera", "Cars", "Label");
	const circuit::Car& Mine = Race.Cars[0].Machine;
	// At the start, and whenever there is a bridge in the way
	// Your friends can always be found.
	for (int32 I = static_cast<int32>(Race.Cars.size()) - 1; Game.GetGroup() && I > 0; --I)
	{
		if (Game.GetGroup()->IsSomebody(I))
		{
			DrawTag(Race.Cars[I].Machine, Bridge::ToFString(Race.Cars[I].Name).Left(14), Bright(Bridge::ToColour(Race.Cars[I].Body), 1.6f), 0.85f, 0.f);
		}
	}
	const float A = Race.Now != circuit::Stage::Racing || Race.On().IsUnder(Mine.Where, Mine.At.S) ? 1.f : FMath::Clamp((Until - Race.Clock) * 1.5f, 0.f, 1.f);
	if (A <= 0.f)
	{
		return;
	}
	DrawTag(Mine, TEXT("You"), Paper, A, 4.f * FMath::Sin(Game.GetShown() * 5.f));
}

void ACircuitHUD::DrawTag(const circuit::Car& Whose, const FString& Name, const FLinearColor& Tint, float A, float Bob)
{
	const FVector Seen = Canvas->Project(Bridge::ToWorld(Whose.Where, Whose.Level));
	const float X = static_cast<float>(Seen.X) / U;
	const float Y = static_cast<float>(Seen.Y) / U - 72.f + Bob;
	if (X < -200.f || X > Wide + 200.f || Y < -200.f || Y > High + 200.f)
	{
		return;
	}
	const float W = FMath::Max(60.f, WidthOf(Name, 28.f, true) + 20.f);
	Box(X - W * 0.5f, Y - 2.f, W, 32.f, Fade(Tint, A));
	Write(Name, X, Y, 28.f, Fade(Night, A), EAlign::Centre);
}

void ACircuitHUD::DrawArrival(const ACircuitGameMode& Game)
{
	const circuit::Race& Race = *Game.GetRace();
	const circuit::Entrant& Me = Race.Cars[0];
	const float A = Game.GetShot().Part == 2 ? FMath::Clamp(1.f - Game.GetShot().Climbed * 9.f, 0.f, 1.f) : FMath::Clamp(Game.GetShown() * 3.f, 0.f, 1.f);
	if (A > 0.f)
	{
		Write(Bridge::ToFString(Race.On().Name()), 56.f, High - 190.f, 92.f, Fade(Paper, A), EAlign::Left, true, true);
		Write(FString::Printf(TEXT("%d laps, starting %d%s"), Race.Laps, Me.Place, Ending(Me.Place)), 60.f, High - 98.f, 34.f, Fade(Paper, A), EAlign::Left, false, true);
	}
	Write(Game.GetGroup() ? TEXT("") : TEXT("A or Space to skip"), Wide - 56.f, High - 92.f, 27.f, Fade(Paper, 0.8f), EAlign::Right, false, true);
}

// ---- Menus --------------------------------------------------------------------------------------
//
// Every menu is the same: a band down the left with a heading and a list, and at the right only what belongs to it.

namespace
{
	constexpr float Band = 600.f; // how wide the one at the left is
	constexpr float Edge = 64.f; // how far in everything in it starts
	constexpr float ListFrom = 262.f;
	constexpr float ListLine = 58.f;
	constexpr float SideWide = 600.f; // and the panel at the right

	FString Placed(int32 Place)
	{
		return FString::Printf(TEXT("%d%s"), Place, Ending(Place));
	}

	/** Tenths, out of 10. */
	FString Rated(int32 Tenths)
	{
		return FString::Printf(TEXT("%d.%d"), Tenths / 10, Tenths % 10);
	}
}

void ACircuitHUD::DrawRows(const ACircuitGameMode& Game, float X, float Y, float W)
{
	const TArray<FCircuitRow> Menu = Game.GetRows();
	// The long ones are closer together.
	const float Line = Menu.Num() > 11 ? 52.f : ListLine;
	for (int32 I = 0; I < Menu.Num(); ++I)
	{
		const bool bOn = I == Game.GetSelected();
		const float Top = Y + Line * static_cast<float>(I);
		const FLinearColor Text = Menu[I].bOff ? Bright(Grey, bOn ? 1.3f : 0.9f) : bOn ? Paper : Quiet;
		if (bOn)
		{
			Box(X - 24.f, Top + 9.f, 6.f, Line - 18.f, Signal);
		}
		Write(Menu[I].Text, X, Top + 2.f, 42.f, Text);
		if (!Menu[I].Value.IsEmpty())
		{
			Write(bOn ? FString(TEXT("<  ")) + Menu[I].Value + TEXT("  >") : Menu[I].Value, X + W, Top + 8.f, 32.f, Text, EAlign::Right, false);
		}
		if (!Menu[I].Note.IsEmpty())
		{
			Write(Menu[I].Note, X + W, Top + 8.f, 32.f, Text, EAlign::Right, false);
		}
		Rows.Add(FBox2D(FVector2D((X - 24.f) * U, Top * U), FVector2D((X + W) * U, (Top + Line) * U)));
	}
}

void ACircuitHUD::DrawBand(const ACircuitGameMode& Game, const FString& Title, const FString& Under)
{
	Box(0.f, 0.f, Band, High, Panel);
	Write(Title, Edge - 4.f, 96.f, 84.f, Paper);
	Write(Under, Edge, 188.f, 30.f, Quiet, EAlign::Left, false);
	DrawRows(Game, Edge, ListFrom, Band - Edge * 2.f);
	Write(TEXT("A  select      B  back"), Edge, High - 72.f, 25.f, Bright(Grey, 1.1f), EAlign::Left, false);
}

float ACircuitHUD::DrawSide(const FString& Title, float H)
{
	const float X = Wide - SideWide - Edge;
	Sheet(X, 96.f, SideWide, H, Panel);
	Write(Title, X + 36.f, 118.f, 40.f, Paper);
	return X + 36.f;
}

void ACircuitHUD::DrawOpinion(float Opinion, float X, float Y, float W, float H)
{
	Box(X, Y, W, H, Empty);
	const float Middle = X + W * 0.5f;
	const float Long = W * 0.5f * FMath::Clamp(FMath::Abs(Opinion) / 100.f, 0.f, 1.f);
	Box(Opinion < 0.f ? Middle - Long : Middle, Y, Long, H, Opinion < 0.f ? Bright(Red, 1.2f) : Bright(Green, 1.3f));
	Box(Middle - 1.f, Y - 3.f, 2.f, H + 6.f, Quiet);
}

void ACircuitHUD::DrawRatings(const circuit::Parts& Has, const circuit::League& In, int32 Picked, float X, float Y, float W)
{
	// Each part on the scale from 0 to 10, with the bar showing how far through its class it is
	Write(FString::Printf(TEXT("%.2f"), Has.Overall()), X, Y, 104.f, Paper);
	Write(TEXT("/ 10  overall"), X + WidthOf(FString::Printf(TEXT("%.2f"), Has.Overall()), 104.f, true) + 14.f, Y + 58.f, 30.f, Quiet, EAlign::Left, false);
	for (int32 I = 0; I < circuit::Parts::Many; ++I)
	{
		const float Top = Y + 128.f + 46.f * static_cast<float>(I);
		const bool bPicked = I == Picked;
		const int32 Now = Has[I];
		const float Range = static_cast<float>(FMath::Max(1, In.High - In.Low));
		const float Full = W - 250.f;
		Write(Bridge::ToFString(circuit::Shop::NameOf(I)), X, Top, 31.f, bPicked ? Paper : Quiet, EAlign::Left, false);
		Box(X + 150.f, Top + 15.f, Full, 8.f, Empty);
		Box(X + 150.f, Top + 15.f, Full * FMath::Clamp(static_cast<float>(Now - In.Low) / Range, 0.f, 1.f), 8.f, Paper);
		if (bPicked && Now < In.High)
		{
			Box(X + 150.f + Full * static_cast<float>(Now - In.Low) / Range, Top + 15.f, Full / Range, 8.f, Signal);
		}
		Write(Rated(bPicked && Now < In.High ? Now + 1 : Now), X + W, Top - 3.f, 38.f, bPicked && Now < In.High ? Signal : Paper, EAlign::Right);
	}
}

void ACircuitHUD::DrawKartPanel(const ACircuitGameMode& Game, int32 Picked, const FString& Told, const FString& More)
{
	const circuit::Career& Mine = *Game.GetCareer();
	const circuit::Entrant& Me = Game.GetRace()->Cars[0];
	const float X = DrawSide(TEXT("Your kart"), Told.IsEmpty() ? 660.f : 760.f);
	constexpr float W = SideWide - 72.f;
	DrawRatings(Mine.Fitted, Mine.Class(), Picked, X, 164.f, W);
	const float Beat = 0.5f + 0.5f * FMath::Sin(Game.GetShown() * 5.f);
	DrawCondition(Me, X - 8.f, 556.f, 180.f, Beat);
	const auto Left = [&](const TCHAR* Name, float Used, float Much, float Top) {
		Write(Name, X + 158.f, Top + 6.f, 28.f, Quiet, EAlign::Left, false);
		Write(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32((1.f - FMath::Clamp(Used, 0.f, 1.f)) * 100.f)), X + W, Top, 40.f, Bad(Bright(Fine, 1.25f), FMath::Clamp(Used * Much, 0.f, 1.f)), EAlign::Right);
	};
	Left(TEXT("Condition"), Me.Machine.Broken(), 2.f, 568.f);
	Left(TEXT("Tyres"), Me.Machine.Worn(), 1.15f, 616.f);
	Write(TEXT("Top speed"), X + 158.f, 670.f, 28.f, Quiet, EAlign::Left, false);
	Write(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt32(Me.Machine.Made.Top() * 3.6f)), X + W, 664.f, 40.f, Paper, EAlign::Right);
	Write(Told, X, 756.f, 34.f, Signal, EAlign::Left, false);
	Write(More, X, 798.f, 28.f, Quiet, EAlign::Left, false);
}

void ACircuitHUD::DrawTitle(const ACircuitGameMode& Game)
{
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	DrawBand(Game, TEXT("Full Circuit"), TEXT("Kart racing"));
	Write(TEXT("v") + Version, Band - Edge, High - 72.f, 25.f, Bright(Grey, 1.1f), EAlign::Right, false);
}

void ACircuitHUD::DrawPlain(const ACircuitGameMode& Game)
{
	switch (Game.GetScreen())
	{
	case ECircuitScreen::Single: DrawBand(Game, TEXT("Single race"), Game.GetRecord() > 0.f ? FString(TEXT("Your best lap  ")) + Clock(Game.GetRecord()) : FString()); break;
	case ECircuitScreen::Settings: DrawBand(Game, TEXT("Settings"), FString()); break;
	case ECircuitScreen::Paused: DrawBand(Game, Game.GetGroup() ? TEXT("Menu") : TEXT("Paused"), Game.GetGroup() ? TEXT("The race carries on") : TEXT("")); break;
	case ECircuitScreen::StartAgain: DrawBand(Game, TEXT("New career"), TEXT("This replaces the career you have.")); break;
	default: break;
	}
}

void ACircuitHUD::DrawResults(const ACircuitGameMode& Game)
{
	const circuit::Race& Race = *Game.GetRace();
	const int32 Many = static_cast<int32>(Race.Order.size());
	const circuit::Entrant& Me = Race.Cars[0];
	DrawBand(Game, Me.Place == 1 ? FString(TEXT("You win")) : Placed(Me.Place) + TEXT(" place"), Game.IsNewRecord() ? FString(TEXT("New best lap  ")) + Clock(Game.GetRecord()) : FString(TEXT("Your best lap  ")) + Clock(Me.BestLap));
	constexpr float W = 860.f;
	constexpr float Line = 52.f;
	const float X = Wide - W - Edge;
	Sheet(X, 96.f, W, 96.f + Line * static_cast<float>(Many), Panel);
	Write(TEXT("Best lap"), X + W - 220.f, 116.f, 26.f, Quiet, EAlign::Right, false);
	Write(TEXT("Time"), X + W - 36.f, 116.f, 26.f, Quiet, EAlign::Right, false);
	for (int32 I = 0; I < Many; ++I)
	{
		const circuit::Entrant& One = Race.Cars[Race.Order[I]];
		const float Top = 160.f + Line * static_cast<float>(I);
		const FLinearColor Tint = Race.Order[I] == 0 ? Signal : Paper;
		Write(FString::FromInt(I + 1), X + 66.f, Top, 38.f, Tint, EAlign::Right);
		Box(X + 86.f, Top + 9.f, 6.f, 28.f, Bridge::ToColour(One.Body));
		Write(Bridge::ToFString(One.Name), X + 112.f, Top + 3.f, 34.f, Tint, EAlign::Left, false);
		const bool bQuickest = One.BestLap > 0.f && One.BestLap <= Race.Quickest + 0.0005f;
		Write(One.BestLap > 0.f ? Clock(One.BestLap) : FString(TEXT("-")), X + W - 220.f, Top + 4.f, 32.f, bQuickest ? Bright(Purple, 1.9f) : Quiet, EAlign::Right, false);
		Write(!One.HasFinished() ? FString(TEXT("-")) : I == 0 ? Clock(One.FinishTime) : FString::Printf(TEXT("+%.2f"), One.Behind), X + W - 36.f, Top + 4.f, 32.f, Tint, EAlign::Right, false);
	}
}

// ---- The career ---------------------------------------------------------------------------------

void ACircuitHUD::DrawStory(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	if (Mine.Story.empty())
	{
		return;
	}
	const circuit::Page& Now = Mine.Story.front();
	const float A = FMath::Clamp(Game.GetShown() * 3.f, 0.f, 1.f);
	constexpr float W = 1160.f;
	constexpr float H = 230.f;
	const float X = Wide * 0.5f - W * 0.5f;
	const float Y = High - H - 56.f;
	Sheet(X, Y, W, H, Panel);
	if (!Now.Who.empty())
	{
		Write(Bridge::ToFString(Now.Who), X + 44.f, Y + 22.f, 34.f, Fade(Signal, A));
	}
	Paragraph(Now.Text, X + 44.f, Y + (Now.Who.empty() ? 36.f : 66.f), W - 88.f, 38.f, Fade(Paper, A));
	DrawRows(Game, X + W - 190.f, Y + H - 66.f, 150.f);
}

void ACircuitHUD::DrawPaddock(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	DrawBand(Game, TEXT("Paddock"), FString::Printf(TEXT("%s class, round %d of %d"), *Bridge::ToFString(Mine.Class().Name), Mine.Round + 1, Mine.Rounds()));
	const std::vector<int> Table = Mine.Table();
	const int32 Place = static_cast<int32>(std::find(Table.begin(), Table.end(), 0) - Table.begin()) + 1;
	const auto Fact = [&](const TCHAR* Name, const FString& Value, float Up) {
		Write(Name, Edge, High - Up, 28.f, Quiet, EAlign::Left, false);
		Write(Value, Band - Edge, High - Up - 5.f, 36.f, Paper, EAlign::Right);
	};
	Fact(TEXT("Age"), FString::FromInt(Mine.Age()), 330.f);
	Fact(TEXT("Championship"), FString::Printf(TEXT("%s, %d points"), *Placed(Place), Mine.Points), 284.f);
	Fact(TEXT("Next race"), FString::Printf(TEXT("%d laps"), Mine.Laps()), 238.f);
	const std::vector<int> Start = Mine.Grid(0).Start;
	Fact(TEXT("Grid"), FString::Printf(TEXT("%s of %d"), *Placed(static_cast<int32>(std::find(Start.begin(), Start.end(), 0) - Start.begin()) + 1), static_cast<int32>(Start.size())), 192.f);
	DrawKartPanel(Game, -1, FString(), FString());
}

void ACircuitHUD::DrawWorkshop(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	DrawBand(Game, TEXT("Workshop"), ACircuitGameMode::Pounds(Mine.Money));
	const TArray<FCircuitRow> Menu = Game.GetRows();
	const FCircuitRow& On = Menu[FMath::Clamp(Game.GetSelected(), 0, Menu.Num() - 1)];
	if (On.Does != ECircuitRow::Part)
	{
		DrawKartPanel(Game, -1, FString(), FString());
		return;
	}
	const bool bMore = Mine.PartPrice(On.Index) > 0;
	DrawKartPanel(Game, On.Index, bMore ? Bridge::ToFString(Mine.Prices().Change(Mine.Fitted, On.Index)) : FString(TEXT("As good as this class allows")), Bridge::ToFString(Mine.Prices().Maker(On.Index, Mine.League)));
}

void ACircuitHUD::DrawDrivers(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	DrawBand(Game, TEXT("Drivers"), Bridge::ToFString(Mine.Class().Name) + TEXT(" class"));
	const TArray<FCircuitRow> Menu = Game.GetRows();
	const std::vector<int> Who = Mine.Field();
	const float X = Band + 40.f;
	const float W = Wide - X - Edge;
	Sheet(X, ListFrom - 70.f, W, 86.f + ListLine * static_cast<float>(Who.size()), Panel);
	const auto Head = [&](const TCHAR* Name, float At) { Write(Name, X + At, ListFrom - 50.f, 25.f, Quiet, EAlign::Left, false); };
	Head(TEXT("Kart"), 40.f);
	Head(TEXT("Ahead of them"), 150.f);
	Head(TEXT("Opinion of you"), 350.f);
	for (size_t I = 0; I < Who.size(); ++I)
	{
		// In line with the names in the list
		const circuit::Person& One = Mine.People[Who[I]];
		const float Top = ListFrom + ListLine * static_cast<float>(I);
		const bool bOn = static_cast<int32>(I) == Game.GetSelected();
		const FLinearColor Tint = bOn ? Paper : Quiet;
		Box(X + 16.f, Top + 12.f, 6.f, 30.f, Bridge::ToColour(One.Body));
		Write(FString::Printf(TEXT("%.2f"), One.Fitted.Overall()), X + 40.f, Top + 4.f, 38.f, Tint);
		Write(FString::Printf(TEXT("%d of %d"), One.YouAhead, One.YouAhead + One.TheyAhead), X + 150.f, Top + 8.f, 31.f, Tint, EAlign::Left, false);
		DrawOpinion(One.Opinion, X + 350.f, Top + 22.f, 260.f, 10.f);
		Write(Bridge::ToFString(Mine.Thinks(Who[I])), X + 640.f, Top + 8.f, 31.f, Tint, EAlign::Left, false);
		if (One.Between != circuit::Rivalry::None)
		{
			Write(TEXT("Rival"), X + W - 28.f, Top + 6.f, 34.f, Bright(Red, 1.6f), EAlign::Right);
		}
	}
	if (Game.GetSelected() < static_cast<int32>(Who.size()))
	{
		const circuit::Person& One = Mine.People[Who[Game.GetSelected()]];
		const float Top = ListFrom + 40.f + ListLine * static_cast<float>(Who.size());
		Sheet(X, Top, W, 130.f, Panel);
		Write(FString::Printf(TEXT("%s, %d"), *Bridge::ToFString(One.Name), One.Age + Mine.Season - 1), X + 28.f, Top + 14.f, 42.f, Paper);
		Write(Bridge::ToFString(One.About), X + 28.f, Top + 70.f, 31.f, Quiet, EAlign::Left, false);
		Write(One.Between == circuit::Rivalry::None ? TEXT("A  make a rival") : Mine.WillShake(Who[Game.GetSelected()]) ? TEXT("A  end the rivalry") : TEXT("Too angry to make peace"), X + W - 28.f, Top + 70.f, 31.f, Signal, EAlign::Right, false);
	}
}

void ACircuitHUD::DrawStandings(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	const circuit::Race& Race = *Game.GetRace();
	const std::vector<int> Table = Mine.Table();
	const std::vector<int> Who = Mine.Field();
	DrawBand(Game, TEXT("Championship"), FString::Printf(TEXT("%s class, year %d"), *Bridge::ToFString(Mine.Class().Name), Mine.Season));
	const float X = Band + 40.f;
	const float W = Wide - X - Edge;
	constexpr float Line = 54.f;
	const float Half = W * 0.56f;
	Sheet(X, 96.f, W, 96.f + Line * 8.f + 56.f, Panel);
	Write(TEXT("Kart"), X + Half - 160.f, 116.f, 25.f, Quiet, EAlign::Right, false);
	Write(TEXT("Points"), X + Half - 30.f, 116.f, 25.f, Quiet, EAlign::Right, false);
	Write(TEXT("Races"), X + Half + 40.f, 116.f, 25.f, Quiet, EAlign::Left, false);
	const bool bUp = Mine.League + 1 < circuit::League::Many;
	for (int32 I = 0; I < static_cast<int32>(Table.size()); ++I)
	{
		const int32 Kart = Table[I];
		const float Top = 156.f + Line * static_cast<float>(I);
		const FLinearColor Tint = Kart == 0 ? Signal : Paper;
		Write(FString::FromInt(I + 1), X + 62.f, Top, 38.f, Tint, EAlign::Right);
		Box(X + 82.f, Top + 9.f, 6.f, 28.f, Bridge::ToColour(Race.Cars[Kart].Body));
		Write(Bridge::ToFString(Race.Cars[Kart].Name), X + 106.f, Top + 4.f, 33.f, Tint, EAlign::Left, false);
		Write(FString::Printf(TEXT("%.2f"), Kart == 0 ? Mine.Fitted.Overall() : Mine.People[Who[Kart - 1]].Fitted.Overall()), X + Half - 160.f, Top + 4.f, 32.f, Quiet, EAlign::Right, false);
		Write(FString::FromInt(Mine.PointsOf(Kart)), X + Half - 30.f, Top, 38.f, Tint, EAlign::Right);
		if (bUp && I == 2)
		{
			Box(X + 30.f, Top + Line - 5.f, Half - 60.f, 2.f, Bright(Green, 1.2f));
		}
	}
	if (bUp)
	{
		Write(TEXT("The top three move up a class"), X + 30.f, 160.f + Line * 8.f, 27.f, Bright(Green, 1.5f), EAlign::Left, false);
	}
	for (int32 I = 0; I < Mine.Rounds(); ++I)
	{
		const float Top = 156.f + Line * static_cast<float>(I);
		const FLinearColor Tint = I == Mine.Round ? Signal : I < Mine.Round ? Bright(Grey, 0.9f) : Paper;
		Write(FString::FromInt(I + 1), X + Half + 66.f, Top, 38.f, Tint, EAlign::Right);
		Write(ACircuitGameMode::NameOfCircuit(Mine.WhereIs(I)), X + Half + 88.f, Top + 4.f, 33.f, Tint, EAlign::Left, false);
	}
}

void ACircuitHUD::DrawPrizes(const ACircuitGameMode& Game)
{
	const circuit::Career& Mine = *Game.GetCareer();
	const circuit::Report& Last = Mine.Last;
	DrawBand(Game, Placed(Last.Place) + TEXT(" place"), FString::Printf(TEXT("%d points"), Last.Points));
	const float X = Band + 40.f;
	const float W = Wide - X - Edge;
	const float Half = W * 0.44f;
	Sheet(X, 96.f, W, 520.f, Panel);
	Write(TEXT("Money"), X + 36.f, 118.f, 38.f, Paper);
	float Top = 180.f;
	for (const circuit::Report::Line& One : Last.Money)
	{
		Write(Bridge::ToFString(One.For), X + 36.f, Top + 4.f, 31.f, Quiet, EAlign::Left, false);
		Write(ACircuitGameMode::Pounds(One.Pounds), X + Half - 20.f, Top, 36.f, Paper, EAlign::Right);
		Top += 46.f;
	}
	Box(X + 36.f, Top + 6.f, Half - 56.f, 2.f, Grey);
	Write(TEXT("You have"), X + 36.f, Top + 26.f, 31.f, Quiet, EAlign::Left, false);
	Write(ACircuitGameMode::Pounds(Mine.Money), X + Half - 20.f, Top + 16.f, 48.f, Signal, EAlign::Right);

	Write(TEXT("Opinions of you"), X + Half + 40.f, 118.f, 38.f, Paper);
	Top = 180.f;
	for (const circuit::Report::Change& One : Last.Changes)
	{
		const circuit::Person& Who = Mine.People[One.Who];
		const int32 By = FMath::RoundToInt32(One.By);
		Box(X + Half + 40.f, Top + 8.f, 6.f, 28.f, Bridge::ToColour(Who.Body));
		Write(Bridge::ToFString(Who.Key), X + Half + 62.f, Top + 4.f, 31.f, Paper, EAlign::Left, false);
		Write(Bridge::ToFString(Mine.Thinks(One.Who)), X + W - 120.f, Top + 4.f, 31.f, Quiet, EAlign::Right, false);
		Write(FString::Printf(TEXT("%s%d"), By > 0 ? TEXT("+") : TEXT(""), By), X + W - 36.f, Top, 36.f, By < 0 ? Bright(Red, 1.6f) : By > 0 ? Bright(Green, 1.5f) : Quiet, EAlign::Right);
		Top += 54.f;
	}
}

// ---- With friends -------------------------------------------------------------------------------

void ACircuitHUD::DrawFriends(const ACircuitGameMode& Game)
{
	const FSteamLine* Steam = Game.GetSteam();
	const bool bOpen = Steam && Steam->IsOpen();
	const circuit::Together* Group = Game.GetGroup();
	DrawBand(Game, Group ? TEXT("Invite") : TEXT("Multiplayer"), bOpen ? TEXT("Friends on Steam now") : TEXT("Steam"));
	const float X = DrawSide(bOpen ? TEXT("How it works") : TEXT("Not connected"), bOpen ? 540.f : 230.f);
	constexpr float W = SideWide - 72.f;
	if (!bOpen)
	{
		Paragraph(Steam ? std::string(TCHAR_TO_UTF8(*Steam->Trouble)) : std::string(), X, 184.f, W, 32.f, Paper);
		return;
	}
	float Y = 184.f;
	for (const char* const Line : {"Up to eight of you can race. Everybody opens the game and comes to this page.", "One of you invites the others from the list. They pick Join.", "More can join later, and anybody in the room can invite.",
		"Whoever made the room chooses the class, the money and the circuit.", "Steam says you are playing Spacewar. That is only the number the game borrows."})
	{
		Y = Paragraph(Line, X, Y, W, 31.f, Paper) + 12.f;
	}
	const bool bAsked = Steam->IsInvited() && !Group;
	const FString Doing = bAsked ? Steam->InvitedBy() + TEXT(" wants to race")
		: Group ? FString::Printf(TEXT("%d in the room, and space for %d more"), static_cast<int32>(Group->Everybody().size()), circuit::Together::Most - static_cast<int32>(Group->Everybody().size()))
		: Steam->IsBusy() ? FString(TEXT("Connecting"))
		: Steam->IsInRoom() ? FString(TEXT("Waiting for somebody to join"))
		: Steam->GetFriends().IsEmpty() ? FString(TEXT("None of your friends are online")) : FString();
	Write(Doing, X, 576.f, 34.f, bAsked ? Signal : Quiet, EAlign::Left, false);
}

void ACircuitHUD::DrawGarage(const ACircuitGameMode& Game)
{
	const circuit::Together* Group = Game.GetGroup();
	if (!Group)
	{
		return;
	}
	const TArray<FCircuitRow> Menu = Game.GetRows();
	const FCircuitRow& On = Menu[FMath::Clamp(Game.GetSelected(), 0, Menu.Num() - 1)];
	DrawBand(Game, TEXT("Garage"), !Group->bMet ? FString(TEXT("Connecting")) : Group->IsHost() ? FString(TEXT("You choose the race")) : Bridge::ToFString(Group->HostName()).Left(20) + TEXT(" chooses the race"));

	const circuit::League In = circuit::League::Read(*Game.GetTuning(), Group->Rules().Class);
	const bool bPart = On.Does == ECircuitRow::Fit;
	const bool bMore = bPart && Group->Mine.Fitted[On.Index] < In.High;
	const float X = DrawSide(TEXT("Your kart"), 564.f);
	constexpr float W = SideWide - 72.f;
	Write(ACircuitGameMode::Pounds(Group->Left()), X + W, 116.f, 44.f, Signal, EAlign::Right);
	Write(TEXT("left"), X + W - WidthOf(ACircuitGameMode::Pounds(Group->Left()), 44.f, true) - 14.f, 126.f, 28.f, Quiet, EAlign::Right, false);
	DrawRatings(Group->Mine.Fitted, In, bPart ? On.Index : -1, X, 164.f, W);
	Write(TEXT("Top speed"), X, 536.f, 28.f, Quiet, EAlign::Left, false);
	Write(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt32(Game.GetRace()->Cars[0].Machine.Made.Top() * 3.6f)), X + W, 530.f, 40.f, Paper, EAlign::Right);
	if (bPart)
	{
		Write(bMore ? Bridge::ToFString(Game.Prices().Change(Group->Mine.Fitted, On.Index)) : FString(TEXT("As good as this class allows")), X, 580.f, 32.f, Signal, EAlign::Left, false);
		Write(bMore ? ACircuitGameMode::Pounds(Game.Prices().Price(On.Index, Group->Mine.Fitted[On.Index] + 1)) : FString(), X + W, 576.f, 38.f, Paper, EAlign::Right);
		Write(TEXT("Right to fit, left to take off for a full refund"), X, 620.f, 26.f, Quiet, EAlign::Left, false);
	}

	// ---- And everybody in the room
	const std::vector<circuit::Racer>& All = Group->Everybody();
	constexpr float Line = 39.f;
	constexpr float From = 676.f;
	Sheet(X - 36.f, From, SideWide, 56.f + Line * static_cast<float>(All.size()), Panel);
	Write(TEXT("Lag"), X + W - 142.f, From + 10.f, 23.f, Quiet, EAlign::Right, false);
	Write(TEXT("Wins"), X + W - 70.f, From + 10.f, 23.f, Quiet, EAlign::Right, false);
	Write(TEXT("Kart"), X + W, From + 10.f, 23.f, Quiet, EAlign::Right, false);
	for (int32 I = 0; I < static_cast<int32>(All.size()); ++I)
	{
		const circuit::Racer& One = All[I];
		const bool bYou = One.Id == Group->Mine.Id;
		const float Top = From + 42.f + Line * static_cast<float>(I);
		const std::vector<float> Paint = Game.GetTuning()->Numbers("Race", "Colours", "Body" + std::to_string(I + 1));
		Box(X, Top + 5.f, 6.f, 26.f, Paint.size() == 3 ? Bridge::ToColour({Paint[0] / 255.f, Paint[1] / 255.f, Paint[2] / 255.f}) : Paper);
		// As much of the name as there is room for
		FString Name = Bridge::ToFString(One.Name);
		while (Name.Len() > 1 && WidthOf(Name, 29.f, false) > 196.f)
		{
			Name = Name.Left(Name.Len() - 1);
		}
		Write(Name, X + 18.f, Top, 29.f, bYou ? Signal : Paper, EAlign::Left, false);
		Write(One.bReady ? TEXT("Ready") : One.bRacing ? TEXT("Racing") : TEXT("In the garage"), X + 224.f, Top + 2.f, 26.f, One.bReady ? Bright(Green, 1.7f) : Quiet, EAlign::Left, false);
		const int32 Lag = FMath::RoundToInt32(Group->LagTo(One.Id) * 1000.f);
		Write(Lag > 0 ? FString::FromInt(Lag) : FString(), X + W - 142.f, Top + 2.f, 26.f, Lag > 250 ? Bright(Red, 1.6f) : Quiet, EAlign::Right, false);
		Write(FString::FromInt(One.Won), X + W - 70.f, Top + 2.f, 26.f, Quiet, EAlign::Right, false);
		Write(FString::Printf(TEXT("%.1f"), One.Fitted.Overall()), X + W, Top, 30.f, Paper, EAlign::Right);
	}
}

void ACircuitHUD::DrawNotice(const ACircuitGameMode& Game)
{
	const float A = FMath::Clamp((5.f - Game.GetNoticeAge()) * 2.f, 0.f, 1.f);
	if (A <= 0.f || Game.GetNotice().IsEmpty())
	{
		return;
	}
	const float W = WidthOf(Game.GetNotice(), 32.f, false) + 56.f;
	// Clear of the band at the left
	const float Middle = Game.GetScreen() == ECircuitScreen::Racing ? Wide * 0.5f : Game.GetScreen() == ECircuitScreen::Garage ? (Band + Wide - SideWide - Edge) * 0.5f : (Band + Wide) * 0.5f;
	Sheet(Middle - W * 0.5f, High - 118.f, W, 54.f, Fade(Panel, A));
	Write(Game.GetNotice(), Middle, High - 110.f, 32.f, Fade(Signal, A), EAlign::Centre, false);
}

// ---- Everything ---------------------------------------------------------------------------------

void ACircuitHUD::DrawHUD()
{
	Super::DrawHUD();
	const ACircuitGameMode* Game = GetWorld()->GetAuthGameMode<ACircuitGameMode>();
	if (!Canvas || !Game || !Game->GetRace() || Game->GetRace()->Cars.empty())
	{
		return;
	}
	if (!Big)
	{
		Big = LoadFont(TEXT("SairaCondensed-ExtraBold.ttf"));
	}
	if (!Small)
	{
		Small = LoadFont(TEXT("SairaSemiCondensed-SemiBold.ttf"));
	}
	// The same share of the screen everywhere, so that it stays off the track. See Framing::InDisplay.
	U = FMath::Max(0.3f, FMath::Min(Canvas->ClipY / 1080.f, Canvas->ClipX / 1920.f));
	Wide = Canvas->ClipX / U;
	High = Canvas->ClipY / U;
	Rows.Reset();
	switch (Game->GetScreen())
	{
	case ECircuitScreen::Title: DrawTitle(*Game); break;
	case ECircuitScreen::Arrive: DrawArrival(*Game); break;
	case ECircuitScreen::Racing:
		DrawBox(*Game);
		DrawPlaces(*Game);
		DrawClock(*Game);
		DrawKart(*Game);
		if (Game->IsClose())
		{
			DrawMap(*Game);
		}
		DrawLabel(*Game);
		DrawLights(*Game->GetRace());
		DrawNews();
		if (Game->GetGroup() && Game->GetRace()->Now == circuit::Stage::Grid)
		{
			const std::vector<std::string> Late = Game->GetGroup()->LateForGrid();
			const FString Who = Late.empty() ? FString(TEXT("the lights")) : Bridge::ToFString(Late.front()) + (Late.size() > 1 ? FString::Printf(TEXT(" and %d more"), static_cast<int32>(Late.size()) - 1) : FString());
			Write(TEXT("Waiting for ") + Who, Wide * 0.5f, High * 0.20f, 52.f, Paper, EAlign::Centre, true, true);
		}
		break;
	case ECircuitScreen::Friends: DrawFriends(*Game); break;
	case ECircuitScreen::Garage: DrawGarage(*Game); break;
	case ECircuitScreen::Results: DrawResults(*Game); break;
	case ECircuitScreen::Story: DrawStory(*Game); break;
	case ECircuitScreen::Paddock: DrawPaddock(*Game); break;
	case ECircuitScreen::Workshop: DrawWorkshop(*Game); break;
	case ECircuitScreen::Drivers: DrawDrivers(*Game); break;
	case ECircuitScreen::Standings: DrawStandings(*Game); break;
	case ECircuitScreen::Prizes: DrawPrizes(*Game); break;
	default: DrawPlain(*Game); break;
	}
	DrawNotice(*Game);
}
