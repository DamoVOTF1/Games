#include "UI/MotoHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MotoGameMode.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "Riders/MotoPack.h"
#include "World/MotoStyle.h"

namespace
{
	const FLinearColor Ink(0.007f, 0.009f, 0.012f, 1.f);
	const FLinearColor Coral(0.807f, 0.080f, 0.042f, 1.f);
	const FLinearColor Yellow(0.913f, 0.539f, 0.016f, 1.f);
	const FLinearColor Paper(0.888f, 0.871f, 0.815f, 1.f);
	const FLinearColor Teal(0.008f, 0.309f, 0.376f, 1.f);

	FLinearColor Fade(const FLinearColor& C, float A)
	{
		return FLinearColor(C.R, C.G, C.B, C.A * A);
	}

	const TCHAR* TrickName(moto::Trick Which)
	{
		switch (Which)
		{
		case moto::Trick::Superman: return TEXT("Superman");
		case moto::Trick::LegOver: return TEXT("Can-can");
		case moto::Trick::NoHander: return TEXT("No hands");
		case moto::Trick::Backflip: return TEXT("Backflip");
		default: return TEXT("Trick");
		}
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

UFont* AMotoHUD::LoadFont(const TCHAR* File)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts") / File;
	if (!FPaths::FileExists(Path) || !FSlateApplication::IsInitialized())
	{
		UE_LOG(LogGateDrop, Error, TEXT("Could not read font %s"), *Path);
		return nullptr;
	}
	UFont* Font = NewObject<UFont>(this);
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->LegacyFontSize = 24;
	Font->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Default"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	return Font;
}

float AMotoHUD::WidthOf(const FString& Text, float Tall, bool bBig) const
{
	const UFont* Font = bBig ? Big : Small;
	if (!Font)
	{
		return static_cast<float>(Text.Len()) * Tall * 0.5f;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const float Per100 = static_cast<float>(Measure->GetMaxCharacterHeight(FSlateFontInfo(Font, 100.f)));
	const FSlateFontInfo Info(Font, FMath::Max(1.f, FMath::RoundToFloat(Tall * U * 100.f / FMath::Max(Per100, 1.f))));
	return static_cast<float>(Measure->Measure(Text, Info).X) / U;
}

void AMotoHUD::Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align, bool bBig, bool bShadow)
{
	const UFont* Font = bBig ? Big : Small;
	if (!Font || Text.IsEmpty())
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
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.55f * Tint.A), FVector2D(FMath::Max(1.f, Tall * U * 0.035f)));
	}
	Canvas->DrawItem(Item);
}

void AMotoHUD::Box(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	DrawRect(Tint, X * U, Y * U, W * U, H * U);
}

void AMotoHUD::Slant(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	UTexture2D* End = MotoStyle::Picture(TEXT("UI_Slant"));
	const float Lean = FMath::RoundToFloat(H * U * 0.22f);
	const float Left = FMath::RoundToFloat(X * U);
	const float Right = FMath::RoundToFloat((X + W) * U);
	const float Top = FMath::RoundToFloat(Y * U);
	const float Tall = FMath::RoundToFloat(H * U);
	if (!End || Right - Left < Lean * 2.f)
	{
		DrawRect(Tint, Left, Top, Right - Left, Tall);
		return;
	}
	DrawTexture(End, Left, Top, Lean, Tall, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
	DrawRect(Tint, Left + Lean, Top, Right - Left - Lean * 2.f, Tall);
	// The same corner turned round, which a negative size in the picture does.
	DrawTexture(End, Right - Lean, Top, Lean, Tall, 1.f, 1.f, -1.f, -1.f, Tint, BLEND_Translucent);
}

void AMotoHUD::Dot(float X, float Y, float Size, const FLinearColor& Tint)
{
	if (UTexture2D* Round = MotoStyle::Picture(TEXT("UI_Dot")))
	{
		DrawTexture(Round, (X - Size * 0.5f) * U, (Y - Size * 0.5f) * U, Size * U, Size * U, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent);
	}
}

FString AMotoHUD::Clock(float Seconds, bool bHundredths)
{
	Seconds = FMath::Max(0.f, Seconds);
	const int32 Whole = FMath::FloorToInt32(Seconds);
	const FString Out = FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	return bHundredths ? Out + FString::Printf(TEXT(".%02d"), FMath::FloorToInt32((Seconds - Whole) * 100.f)) : Out;
}

int32 AMotoHUD::RowAt(const FVector2D& Cursor) const
{
	return Rows.IndexOfByPredicate([&Cursor](const FBox2D& Area) { return Area.IsInside(Cursor); });
}

// ---- News -----------------------------------------------------------------------------------

void AMotoHUD::AddEvents(const std::vector<moto::Event>& Events)
{
	const AMotoGameMode* Game = GetWorld()->GetAuthGameMode<AMotoGameMode>();
	if (!Game || Game->GetScreen() != EMotoScreen::Racing || !Game->GetRace())
	{
		News.Reset();
		return;
	}
	const auto Say = [this](const FString& Text, const FString& More, const FLinearColor& Tint) {
		News.Insert(FNews{Text, More, Tint, 0.f}, 0);
		if (News.Num() > 3)
		{
			News.SetNum(3);
		}
	};
	for (const moto::Event& Event : Events)
	{
		if (Event.What == moto::Happening::Holeshot)
		{
			const FString Who = Event.Who == 0 ? FString(TEXT("It's yours")) : MotoStyle::ToFString(Game->GetRace()->Riders[Event.Who].Name);
			Say(TEXT("Holeshot"), Who, Event.Who == 0 ? Yellow : Paper);
		}
		if (Event.Who != 0)
		{
			continue;
		}
		switch (Event.What)
		{
		case moto::Happening::CleanLanding:
			if (Event.Amount > 0.7f)
			{
				Say(TEXT("Clean"), FString::Printf(TEXT("%.1f seconds in the air"), Event.Amount), Teal * 1.8f);
			}
			break;
		case moto::Happening::TrickDone: Say(TrickName(Event.Which), TEXT("More boost"), Yellow); break;
		case moto::Happening::HardLanding: Say(TEXT("Heavy"), TEXT("Match the slope with your nose"), Paper); break;
		case moto::Happening::Crashed: Say(TEXT("Down"), FString(), Coral); break;
		case moto::Happening::Lap: Say(FString::Printf(TEXT("Lap %d"), Game->GetRace()->Riders[0].Lap), Clock(Event.Amount), Paper); break;
		case moto::Happening::LastLap: Say(TEXT("Last lap"), Clock(Event.Amount), Yellow); break;
		default: break;
		}
	}
}

void AMotoHUD::DrawNews()
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	float Y = 236.f;
	for (int32 I = 0; I < News.Num(); ++I)
	{
		FNews& One = News[I];
		One.Age += Dt;
		const float In = FMath::Clamp(One.Age * 9.f, 0.f, 1.f);
		const float A = In * FMath::Clamp((2.3f - One.Age) * 3.f, 0.f, 1.f) * (I == 0 ? 1.f : 0.45f);
		const float Tall = I == 0 ? 74.f : 42.f;
		Write(One.Text, Wide * 0.5f, Y - (1.f - In) * 26.f, Tall, Fade(One.Tint, A), EAlign::Centre);
		if (I == 0)
		{
			Write(One.More, Wide * 0.5f, Y + Tall * 0.92f, 30.f, Fade(Paper, A), EAlign::Centre, false);
		}
		Y += I == 0 ? 112.f : 40.f;
	}
	News.RemoveAll([](const FNews& One) { return One.Age > 2.3f; });
}

// ---- While racing ------------------------------------------------------------------------------

void AMotoHUD::DrawStandings(const AMotoGameMode& Game, float X, float Y)
{
	const moto::Race& Race = *Game.GetRace();
	const int32 Mine = Race.Riders[0].Place - 1;
	const int32 Many = static_cast<int32>(Race.Order.size());
	TArray<int32> Shown = {0, 1, 2};
	for (int32 I = Mine - 2; I <= Mine + 2; ++I)
	{
		if (I > 2 && I < Many)
		{
			Shown.Add(I);
		}
	}
	for (int32 I = 3; Shown.Num() < 6 && I < Many; ++I)
	{
		Shown.AddUnique(I);
	}
	int32 Last = -1;
	for (const int32 Place : Shown)
	{
		const moto::Rider& R = Race.Riders[Race.Order[Place]];
		if (Place != Last + 1)
		{
			Y += 9.f;
		}
		Last = Place;
		const bool bMe = R.Id == 0;
		Slant(X, Y, 322.f, 31.f, bMe ? Yellow : FLinearColor(Ink.R, Ink.G, Ink.B, 0.62f));
		const FLinearColor Tint = bMe ? Ink : Paper;
		Write(FString::FromInt(Place + 1), X + 46.f, Y + 1.f, 28.f, Tint, EAlign::Right, true, false);
		const moto::V3& C = Game.GetPack()->MainOf(R.Id);
		Box(X + 55.f, Y + 7.f, 7.f, 17.f, FLinearColor(C.X, C.Y, C.Z, 1.f));
		Write(MotoStyle::ToFString(R.Name), X + 71.f, Y + 2.f, 27.f, Tint, EAlign::Left, false, false);
		// How far apart you are, in seconds, near enough.
		if (!bMe)
		{
			const float Gap = (R.S - Race.Riders[0].S) / FMath::Max(12.f, 0.5f * (R.Speed + Race.Riders[0].Speed));
			Write(FString::Printf(TEXT("%s%.1f"), Gap > 0.f ? TEXT("-") : TEXT("+"), FMath::Abs(Gap)), X + 308.f, Y + 2.f, 26.f, Fade(Tint, 0.75f), EAlign::Right, false, false);
		}
		Y += 34.f;
	}
}

void AMotoHUD::DrawMap(const AMotoGameMode& Game, float X, float Y, float Size)
{
	const moto::Race& Race = *Game.GetRace();
	const moto::Track& On = Race.On();
	constexpr float LowX = -170.f;
	constexpr float LowY = -300.f;
	constexpr float Across = 430.f;
	const auto At = [&](const moto::V3& P) { return FVector2D(X + (P.X - LowX) / Across * Size, Y + (P.Y - LowY) / Across * Size); };
	FVector2D Last = At(On.Middle(-On.Chute()).At);
	for (float S = -On.Chute() + 15.f; S <= On.Lap() + 1.f; S += 11.f)
	{
		const FVector2D Next = At(On.Middle(FMath::Min(S, On.Lap() - 0.1f)).At);
		DrawLine(Last.X * U, Last.Y * U, Next.X * U, Next.Y * U, FLinearColor(Ink.R, Ink.G, Ink.B, 0.55f), 9.f * U);
		Last = Next;
	}
	Last = At(On.Middle(0.f).At);
	for (float S = 11.f; S <= On.Lap() + 10.f; S += 11.f)
	{
		const FVector2D Next = At(On.Middle(FMath::Min(S, On.Lap() - 0.1f)).At);
		DrawLine(Last.X * U, Last.Y * U, Next.X * U, Next.Y * U, Fade(Paper, 0.85f), 3.f * U);
		Last = Next;
	}
	const moto::Place Finish = On.Middle(On.Finish());
	const FVector2D A = At(Finish.At + Finish.Y * 14.f);
	const FVector2D B = At(Finish.At - Finish.Y * 14.f);
	DrawLine(A.X * U, A.Y * U, B.X * U, B.Y * U, Yellow, 4.f * U);
	for (int32 I = static_cast<int32>(Race.Order.size()) - 1; I >= 0; --I)
	{
		const moto::Rider& R = Race.Riders[Race.Order[I]];
		if (R.Id == 0)
		{
			continue;
		}
		const FVector2D P = At(On.At(R.S, R.D, 0.f));
		const moto::V3& C = Game.GetPack()->MainOf(R.Id);
		Dot(P.X, P.Y, 9.f, Ink);
		Dot(P.X, P.Y, 6.5f, FLinearColor(C.X, C.Y, C.Z, 1.f));
	}
	const moto::Rider& Me = Race.Riders[0];
	const FVector2D P = At(On.At(Me.S, Me.D, 0.f));
	Dot(P.X, P.Y, 20.f, Ink);
	Dot(P.X, P.Y, 15.f, Yellow);
}

void AMotoHUD::DrawSpeed(const moto::Rider& Me)
{
	const float Right = Wide - 56.f;
	const FString Speed = FString::FromInt(FMath::RoundToInt32(Me.Speed * 3.6f));
	Write(Speed, Right - 92.f, 888.f, 132.f, Paper, EAlign::Right);
	Write(TEXT("km/h"), Right, 962.f, 38.f, Paper, EAlign::Right, false);
	ShownBoost = FMath::FInterpTo(ShownBoost, Me.Boost, GetWorld()->GetDeltaSeconds(), 9.f);
	constexpr int32 Blocks = 12;
	const float Each = 28.f;
	const float Left = Right - Blocks * Each;
	Write(TEXT("Boost"), Left - 14.f, 1012.f, 34.f, Me.Boosting ? Yellow : Paper, EAlign::Right, false);
	for (int32 I = 0; I < Blocks; ++I)
	{
		const float Full = FMath::Clamp(ShownBoost * Blocks - I, 0.f, 1.f);
		Slant(Left + I * Each, 1018.f, 26.f, 24.f, FLinearColor(Ink.R, Ink.G, Ink.B, 0.6f));
		if (Full > 0.05f)
		{
			Slant(Left + I * Each, 1018.f, 26.f, 24.f, Fade(Me.Boosting ? Paper : Yellow, Full));
		}
	}
}

void AMotoHUD::DrawStart(const moto::Race& Race)
{
	if (Race.Clock > 1.1f)
	{
		return;
	}
	if (Race.Clock >= 0.f)
	{
		Write(TEXT("Go"), Wide * 0.5f, 300.f, 220.f, Fade(Yellow, FMath::Clamp((1.1f - Race.Clock) * 2.f, 0.f, 1.f)), EAlign::Centre);
		return;
	}
	Write(TEXT("Watch the gate"), Wide * 0.5f, 250.f, 84.f, Paper, EAlign::Centre);
	Write(TEXT("Hold the gas. It drops when it feels like it."), Wide * 0.5f, 342.f, 36.f, Paper, EAlign::Centre, false);
}

void AMotoHUD::DrawRace(const AMotoGameMode& Game)
{
	const moto::Race& Race = *Game.GetRace();
	const moto::Rider& Me = Race.Riders[0];
	const int32 Many = static_cast<int32>(Race.Riders.size());

	// Your place, big
	if (Me.Place != PlaceWas)
	{
		PlaceFlash = Me.Place < PlaceWas ? 1.f : 0.f;
		PlaceWas = Me.Place;
	}
	PlaceFlash = FMath::Max(0.f, PlaceFlash - GetWorld()->GetDeltaSeconds() * 2.5f);
	const FString Place = FString::FromInt(Me.Place);
	const float Tall = 150.f;
	const float W = WidthOf(Place, Tall);
	Write(Place, 52.f, 14.f, Tall, FMath::Lerp(Paper, Yellow, PlaceFlash));
	Write(Ending(Me.Place), 60.f + W, 36.f, 52.f, Paper);
	Write(FString::Printf(TEXT("of %d"), Many), 60.f + W, 92.f, 40.f, Paper, EAlign::Left, false);
	DrawStandings(Game, 46.f, 182.f);

	// Laps and time, in the middle
	const float Mid = Wide * 0.5f;
	Slant(Mid - 190.f, 28.f, 380.f, 62.f, FLinearColor(Ink.R, Ink.G, Ink.B, 0.72f));
	Slant(Mid - 190.f, 28.f, 172.f, 62.f, Coral);
	Write(FString::Printf(TEXT("Lap %d/%d"), Me.Lap, Race.Laps), Mid - 104.f, 36.f, 46.f, Paper, EAlign::Centre);
	Write(Clock(Me.HasFinished() ? Me.FinishTime : Race.Clock), Mid + 82.f, 37.f, 45.f, Paper, EAlign::Centre, false);
	if (Me.LastLap > 0.f)
	{
		const FString Best = Me.BestLap > 0.f ? FString::Printf(TEXT("Last %s   Best %s"), *Clock(Me.LastLap), *Clock(Me.BestLap)) : FString::Printf(TEXT("Last %s"), *Clock(Me.LastLap));
		Write(Best, Mid, 96.f, 30.f, Paper, EAlign::Centre, false);
	}

	DrawMap(Game, Wide - 300.f, 40.f, 260.f);
	DrawSpeed(Me);
	DrawNews();
	DrawStart(Race);
	if (Race.Clock > 0.f && Race.Clock < 16.f && !Me.HasFinished())
	{
		// The things worth knowing, for as long as it takes to need them.
		const float A = FMath::Clamp(16.f - Race.Clock, 0.f, 1.f);
		Write(TEXT("Crouch before a jump with Space, and let the nose drop to land clean."), Mid, 972.f, 34.f, Fade(Paper, A), EAlign::Centre, false);
		Write(TEXT("Shift to boost.  Space in the air for a trick."), Mid, 1010.f, 34.f, Fade(Paper, A), EAlign::Centre, false);
	}
	if (Me.IsDown())
	{
		Write(TEXT("Getting back on"), Mid, 600.f, 48.f, Paper, EAlign::Centre);
	}
	if (Me.HasFinished())
	{
		Write(FString::Printf(TEXT("%d%s"), Me.Place, Ending(Me.Place)), Mid, 380.f, 230.f, Yellow, EAlign::Centre);
	}
}

// ---- Menus ---------------------------------------------------------------------------------------

void AMotoHUD::DrawRows(const AMotoGameMode& Game, float X, float Y, float W)
{
	const TArray<FMotoRow> Lines = Game.GetRows();
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		const bool bPicked = I == Game.GetSelected();
		const float H = 62.f;
		Slant(X, Y, W, H - 6.f, bPicked ? Coral : FLinearColor(Ink.R, Ink.G, Ink.B, 0.66f));
		Write(Lines[I].Text, X + 34.f, Y + 7.f, 42.f, Paper);
		if (!Lines[I].Value.IsEmpty())
		{
			const float Middle = X + W - 150.f;
			Write(Lines[I].Value, Middle, Y + 9.f, 38.f, bPicked ? Paper : Yellow, EAlign::Centre, false);
			if (bPicked)
			{
				Write(TEXT("<"), Middle - 118.f, Y + 9.f, 38.f, Paper, EAlign::Centre, false);
				Write(TEXT(">"), Middle + 118.f, Y + 9.f, 38.f, Paper, EAlign::Centre, false);
			}
		}
		Rows.Add(FBox2D(FVector2D(X, Y) * U, FVector2D(X + W, Y + H - 6.f) * U));
		Y += H;
	}
}

void AMotoHUD::DrawTitle(const AMotoGameMode& Game)
{
	if (UTexture2D* Shade = MotoStyle::Picture(TEXT("UI_Shade")))
	{
		DrawTexture(Shade, 0.f, 420.f * U, Wide * U, 660.f * U, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.f, 0.f, 0.f, 0.62f), BLEND_Translucent);
	}
	const float X = 92.f;
	Slant(X - 22.f, 116.f, WidthOf(TEXT("GATE DROP"), 206.f) + 74.f, 196.f, Coral);
	Write(TEXT("GATE DROP"), X + 14.f, 106.f, 206.f, Paper);
	Write(TEXT("Forty bikes, one gate, and a sunset to finish before."), X, 326.f, 44.f, Paper, EAlign::Left, false);
	DrawRows(Game, X, 420.f, 620.f);

	const float Right = Wide - 92.f;
	const TCHAR* const Help[][2] = {{TEXT("Gas and brake"), TEXT("Up, Down  or  W, S")}, {TEXT("Steer"), TEXT("Left, Right  or  A, D")}, {TEXT("Crouch before a jump"), TEXT("Space")},
		{TEXT("Nose up, nose down"), TEXT("Gas, brake in the air")}, {TEXT("Tricks"), TEXT("Space in the air")}, {TEXT("Backflip"), TEXT("Brake + Space in the air")}, {TEXT("Boost"), TEXT("Shift")}, {TEXT("Camera"), TEXT("C")}};
	float Y = 1010.f - 40.f * UE_ARRAY_COUNT(Help);
	for (const TCHAR* const* Line : Help)
	{
		Write(Line[0], Right - 330.f, Y, 33.f, Paper, EAlign::Right, false);
		Write(Line[1], Right - 306.f, Y, 33.f, Yellow, EAlign::Left, false);
		Y += 40.f;
	}
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	Write(TEXT("v") + Version, X, 1018.f, 28.f, Fade(Paper, 0.7f), EAlign::Left, false);
}

void AMotoHUD::DrawResults(const AMotoGameMode& Game)
{
	const moto::Race& Race = *Game.GetRace();
	const moto::Rider& Me = Race.Riders[0];
	const float X = 92.f;
	Box(0.f, 0.f, Wide, 1080.f, FLinearColor(Ink.R, Ink.G, Ink.B, 0.40f));
	Write(FString::Printf(TEXT("%d%s"), Me.Place, Ending(Me.Place)), X, 60.f, 230.f, Me.Place <= 3 ? Yellow : Paper);
	const TCHAR* Verdict = Me.Place == 1 ? TEXT("Nobody saw which way you went.") : Me.Place <= 3 ? TEXT("On the box.") : Me.Place <= 10 ? TEXT("Top ten. Respectable mud.") : Me.Place <= 25 ? TEXT("Solidly in everybody else's dust.") : TEXT("The view was nice, though.");
	Write(Verdict, X, 296.f, 48.f, Paper, EAlign::Left, false);
	Write(TEXT("Your time"), X, 392.f, 36.f, Fade(Paper, 0.8f), EAlign::Left, false);
	Write(Clock(Me.FinishTime), X + 250.f, 384.f, 48.f, Paper);
	Write(TEXT("Best lap"), X, 448.f, 36.f, Fade(Paper, 0.8f), EAlign::Left, false);
	Write(Me.BestLap > 0.f ? Clock(Me.BestLap) : Clock(Me.LastLap), X + 250.f, 440.f, 48.f, Paper);
	Write(TEXT("Record"), X, 504.f, 36.f, Fade(Paper, 0.8f), EAlign::Left, false);
	Write(Clock(Game.GetRecord()), X + 250.f, 496.f, 48.f, Game.IsRecord() ? Yellow : Paper);
	if (Game.IsRecord())
	{
		Write(TEXT("New"), X + 470.f, 496.f, 48.f, Yellow);
	}
	DrawRows(Game, X, 640.f, 520.f);

	const float Left = Wide - 780.f;
	float Y = 62.f;
	const auto Line = [&](int32 Place) {
		const moto::Rider& R = Race.Riders[Race.Order[Place]];
		const bool bMe = R.Id == 0;
		Slant(Left, Y, 690.f, 50.f, bMe ? Yellow : FLinearColor(Ink.R, Ink.G, Ink.B, 0.66f));
		const FLinearColor Tint = bMe ? Ink : Paper;
		Write(FString::FromInt(Place + 1), Left + 82.f, Y + 4.f, 42.f, Tint, EAlign::Right, true, false);
		const moto::V3& C = Game.GetPack()->MainOf(R.Id);
		Box(Left + 98.f, Y + 12.f, 10.f, 26.f, FLinearColor(C.X, C.Y, C.Z, 1.f));
		Write(FString::FromInt(R.Number), Left + 178.f, Y + 6.f, 38.f, Fade(Tint, 0.7f), EAlign::Right, false, false);
		Write(MotoStyle::ToFString(R.Name), Left + 200.f, Y + 6.f, 40.f, Tint, EAlign::Left, false, false);
		const float First = Race.Riders[Race.Order[0]].FinishTime;
		const FString Time = !R.HasFinished() ? FString(TEXT("Still out there")) : Place == 0 ? Clock(R.FinishTime) : FString::Printf(TEXT("+%.2f"), R.FinishTime - First);
		Write(Time, Left + 662.f, Y + 6.f, 38.f, Tint, EAlign::Right, false, false);
		Y += 56.f;
	};
	const int32 Mine = Me.Place - 1;
	const int32 Many = static_cast<int32>(Race.Order.size());
	for (int32 I = 0; I < FMath::Min(12, Many); ++I)
	{
		Line(I);
	}
	if (Mine >= 12)
	{
		Y += 14.f;
		for (int32 I = FMath::Max(12, Mine - 1); I <= FMath::Min(Many - 1, Mine + 1); ++I)
		{
			Line(I);
		}
	}
}

void AMotoHUD::DrawHUD()
{
	Super::DrawHUD();
	const AMotoGameMode* Game = GetWorld()->GetAuthGameMode<AMotoGameMode>();
	if (!Canvas || !Game || !Game->GetRace() || !Game->GetPack())
	{
		return;
	}
	if (!Big)
	{
		Big = LoadFont(TEXT("Kanit-ExtraBoldItalic.ttf"));
		Small = LoadFont(TEXT("BarlowSemiCondensed-SemiBold.ttf"));
	}
	// Narrow windows get a smaller display rather than one that runs into itself.
	U = FMath::Min(static_cast<float>(Canvas->SizeY) / 1080.f, static_cast<float>(Canvas->SizeX) / 1560.f);
	Wide = static_cast<float>(Canvas->SizeX) / U;
	Rows.Reset();
	switch (Game->GetScreen())
	{
	case EMotoScreen::Title: DrawTitle(*Game); break;
	case EMotoScreen::Parade:
		Write(TEXT("Riders to the gate"), Wide * 0.5f, 880.f, 86.f, Paper, EAlign::Centre);
		Write(FString::Printf(TEXT("%d laps"), Game->GetRace()->Laps), Wide * 0.5f, 972.f, 42.f, Yellow, EAlign::Centre, false);
		break;
	case EMotoScreen::Racing: DrawRace(*Game); break;
	case EMotoScreen::Results: DrawResults(*Game); break;
	case EMotoScreen::Paused:
		DrawRace(*Game);
		Box(0.f, 0.f, Wide, 1080.f, FLinearColor(Ink.R, Ink.G, Ink.B, 0.62f));
		Write(TEXT("Paused"), Wide * 0.5f, 270.f, 130.f, Paper, EAlign::Centre);
		DrawRows(*Game, Wide * 0.5f - 250.f, 450.f, 500.f);
		break;
	default: break;
	}
}
