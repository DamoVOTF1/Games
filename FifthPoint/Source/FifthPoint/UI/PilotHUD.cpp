#include "UI/PilotHUD.h"

#include "CanvasItem.h"
#include "Controls/PilotController.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/PointGameMode.h"
#include "Map/Chart.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "World/PilotCamera.h"
#include "World/Style.h"

#include <initializer_list>

#include <algorithm>

namespace
{
	// Warm white, the orange of the ships, the pale blue of her beam cannon, and ink
	const FLinearColor Paper(0.90f, 0.86f, 0.76f, 1.f);
	const FLinearColor Orange(1.0f, 0.34f, 0.06f, 1.f);
	const FLinearColor Ice(0.30f, 0.78f, 0.92f, 1.f);
	const FLinearColor Ink(0.004f, 0.007f, 0.011f, 1.f);
	const FLinearColor Alarm(1.0f, 0.10f, 0.05f, 1.f);
	const FLinearColor Mint(0.30f, 0.95f, 0.52f, 1.f); // our own side

	FLinearColor Fade(const FLinearColor& C, float A)
	{
		return FLinearColor(C.R, C.G, C.B, C.A * A);
	}
}

// ---- Drawing helpers ------------------------------------------------------------------------

UFont* APilotHUD::LoadFont(const TCHAR* File)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Fonts") / File;
	if (!FPaths::FileExists(Path) || !FSlateApplication::IsInitialized())
	{
		UE_LOG(LogFifthPoint, Error, TEXT("Could not read font %s"), *Path);
		return nullptr;
	}
	UFont* Font = NewObject<UFont>(this);
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->LegacyFontSize = 24;
	Font->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(TEXT("Default"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	return Font;
}

float APilotHUD::WidthOf(const FString& Text, float Tall, bool bBig) const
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

void APilotHUD::Write(const FString& Text, float X, float Y, float Tall, const FLinearColor& Tint, EAlign Align, bool bBig)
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
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.7f * Tint.A), FVector2D(FMath::Max(1.f, Tall * U * 0.05f)));
	Canvas->DrawItem(Item);
}

float APilotHUD::WriteLong(const FString& Text, float X, float Y, float W, float Tall, const FLinearColor& Tint)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		if (!Line.IsEmpty() && WidthOf(Longer, Tall) > W)
		{
			Write(Line, X, Y, Tall, Tint);
			Y += Tall * 1.18f;
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	Write(Line, X, Y, Tall, Tint);
	return Y + Tall * 1.18f;
}

void APilotHUD::Box(float X, float Y, float W, float H, const FLinearColor& Tint)
{
	DrawRect(Tint, X * U, Y * U, W * U, H * U);
}

void APilotHUD::Stroke(float X0, float Y0, float X1, float Y1, const FLinearColor& Tint, float Thick)
{
	DrawLine(X0 * U, Y0 * U, X1 * U, Y1 * U, Tint, FMath::Max(1.f, Thick * U));
}

bool APilotHUD::Spot(const FVector& World, FVector2D& Out) const
{
	const FVector Seen3 = Canvas->Project(World);
	Out = FVector2D(Seen3.X / U, Seen3.Y / U);
	return Seen3.Z > 0.0;
}

FString APilotHUD::Metres(float Far)
{
	return Far >= 1000.f ? FString::Printf(TEXT("%.1f km"), Far * 0.001f) : FString::Printf(TEXT("%d m"), FMath::RoundToInt32(Far));
}

int32 APilotHUD::MatchAt(const FVector2D& Cursor) const
{
	return Found.IndexOfByPredicate([&Cursor](const FBox2D& Area) { return Area.IsInside(Cursor); });
}

int32 APilotHUD::RowAt(const FVector2D& Cursor) const
{
	return Rows.IndexOfByPredicate([&Cursor](const FBox2D& Area) { return Area.IsInside(Cursor); });
}

void APilotHUD::DrawShade(float From, float To, float Dark)
{
	// Darker on the left, so that words can be read on top of anything. Whole pixels, and each strip ends exactly where the next begins, or
	// the places where two of them meet would show as lines
	constexpr int32 Steps = 96;
	const float Left = FMath::RoundToFloat(From * U);
	const float Long = (To - From) * U;
	for (int32 I = 0; I < Steps; ++I)
	{
		const float A = 1.f - (static_cast<float>(I) + 0.5f) / Steps;
		const float X0 = Left + FMath::RoundToFloat(Long * I / Steps);
		const float X1 = Left + FMath::RoundToFloat(Long * (I + 1) / Steps);
		DrawRect(Fade(Ink, Dark * A * A * (3.f - 2.f * A)), X0, 0.f, X1 - X0, 1080.f * U);
	}
}

// ---- Flying ---------------------------------------------------------------------------------

const TCHAR* APilotHUD::NameOf(int32 Which)
{
	static const TCHAR* const Names[] = {TEXT("Life support"), TEXT("Engines"), TEXT("Radar"), TEXT("Primary weapons"), TEXT("Secondary weapons")};
	return Names[FMath::Clamp(Which, 0, 4)];
}

void APilotHUD::AddEvents(const fp::Mission& M)
{
	FString Down;
	for (const fp::Event& Event : M.Events)
	{
		if (Event.What == fp::Happening::Scraped)
		{
			ScrapeAge = 0.f;
		}
		else if (Event.What == fp::Happening::Struck || Event.What == fp::Happening::Blast)
		{
			HitAge = 0.f;
		}
		else if (Event.What == fp::Happening::Tagged)
		{
			// Only the player's own
			if (Event.Hard < 0.f)
			{
				Tag = Style::ToFString(M.Things[Event.Which].Name).ToUpper();
				TagAge = 0.f;
			}
		}
		else if (Event.What == fp::Happening::Damaged)
		{
			CrashAge = 0.f;
			CrashHard = Event.Hard;
		}
		else if (Event.What == fp::Happening::DeviceDown)
		{
			Down += (Down.IsEmpty() ? TEXT("") : TEXT(".  ")) + FString(NameOf(Event.Which));
		}
		else if (Event.What == fp::Happening::DeviceUp)
		{
			Notice = FString(NameOf(Event.Which)).ToUpper() + TEXT(" ONLINE");
			NoticeUnder = TEXT("Repairs continuing");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::AllWhole)
		{
			Notice = TEXT("SYSTEMS RESTORED");
			NoticeUnder = TEXT("Armour and hull damage remains");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::Failed)
		{
			Notice = TEXT("MISSION ABORTED");
			NoticeUnder = Style::ToFString(M.LostName) + TEXT(" destroyed");
			NoticeAge = 0.f;
			bNoticeBad = true;
		}
		else if (Event.What == fp::Happening::Hurt)
		{
			HurtAge = 0.f;
		}
		else if (Event.What == fp::Happening::Held)
		{
			Notice = TEXT("FORMATION HOLD ON");
			NoticeUnder = TEXT("The computer keeps you there.  N to let go");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::LetGo && Event.Which == 2)
		{
			if (NoticeAge > 1.5f)
			{
				Notice = TEXT("FORMATION HOLD LOST");
				NoticeUnder = TEXT("You have control");
				NoticeAge = 0.f;
				bNoticeBad = true;
			}
		}
		else if (Event.What == fp::Happening::LetGo)
		{
			Notice = TEXT("YOU HAVE CONTROL");
			NoticeUnder = Event.Which == 1 ? TEXT("Formation hold is off.  This part is yours") : TEXT("Formation hold is off.  N to turn it back on");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::Go)
		{
			Notice = TEXT("BURNERS");
			NoticeUnder = M.bHeld || M.bMatched ? TEXT("Matching the wing") : TEXT("Hold Shift.  Everybody goes at the same speed");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::Popped)
		{
			Notice = TEXT("CONTACT");
			NoticeUnder = TEXT("Jump signature.  Somebody has just come in");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::Impact)
		{
			Notice = TEXT("TORPEDO IMPACT");
			NoticeUnder = TEXT("One got through to the Warthog");
			NoticeAge = 0.f;
			bNoticeBad = false;
		}
		else if (Event.What == fp::Happening::Waypoint)
		{
			WayAge = 0.f;
		}
		else if (Event.What == fp::Happening::StepDone && !M.Steps[Event.Which].Goal.empty())
		{
			Done = Style::ToFString(M.Steps[Event.Which].Goal);
			DoneAge = 0.f;
		}
	}
	if (!Down.IsEmpty())
	{
		Notice = TEXT("SYSTEMS OFFLINE");
		NoticeUnder = Down;
		NoticeAge = 0.f;
		bNoticeBad = true;
	}
}

void APilotHUD::DrawAim(const APointGameMode& Game, const fp::Mission& M)
{
	const FVector At = Style::ToWorld(M.Me.Now.At);
	FVector2D Nose;
	if (Spot(At + Style::ToWay(M.Me.Now.X) * 200000.0, Nose))
	{
		const float X = static_cast<float>(Nose.X);
		const float Y = static_cast<float>(Nose.Y);
		// Two arms that open as the burner lights
		const float Gap = 13.f + 16.f * FMath::Clamp(M.Me.Speed() / M.Mine.Burn, 0.f, 1.f);
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Stroke(X + Side * Gap, Y, X + Side * (Gap + 9.f), Y - 7.f, Fade(Paper, 0.9f));
			Stroke(X + Side * Gap, Y, X + Side * (Gap + 9.f), Y + 7.f, Fade(Paper, 0.9f));
		}
		Box(X - 1.f, Y - 1.f, 2.f, 2.f, Paper);
		// Where the mouse has the stick
		const FVector2D Stick = Game.GetStick();
		if (Stick.SizeSquared() > 0.0004)
		{
			const float Sx = X + static_cast<float>(Stick.X) * 120.f;
			const float Sy = Y - static_cast<float>(Stick.Y) * 120.f;
			Stroke(X, Y, Sx, Sy, Fade(Ice, 0.28f), 1.5f);
			Stroke(Sx - 5.f, Sy, Sx, Sy - 5.f, Fade(Ice, 0.9f));
			Stroke(Sx, Sy - 5.f, Sx + 5.f, Sy, Fade(Ice, 0.9f));
			Stroke(Sx + 5.f, Sy, Sx, Sy + 5.f, Fade(Ice, 0.9f));
			Stroke(Sx, Sy + 5.f, Sx - 5.f, Sy, Fade(Ice, 0.9f));
		}
	}
	// Which way the ship is really going, when that is not where it points
	FVector2D Going;
	if (M.Me.Speed() > 8.f && fp::Dot(M.Me.Going.Unit(), M.Me.Now.X) < 0.9994f && Spot(At + Style::ToWay(M.Me.Going.Unit()) * 200000.0, Going))
	{
		const float X = static_cast<float>(Going.X);
		const float Y = static_cast<float>(Going.Y);
		Stroke(X - 12.f, Y, X - 5.f, Y, Fade(Ice, 0.75f));
		Stroke(X + 5.f, Y, X + 12.f, Y, Fade(Ice, 0.75f));
		Stroke(X, Y - 12.f, X, Y - 5.f, Fade(Ice, 0.75f));
	}
}

void APilotHUD::DrawGauges(const fp::Mission& M)
{
	const float Middle = Wide * 0.5f;
	constexpr float Top = 430.f;
	constexpr float Tall = 220.f;
	// Speed, on the left
	const float Left = Middle - 300.f;
	const float Most = M.Mine.Burn;
	const float Speed = M.Me.Speed();
	Box(Left, Top, 3.f, Tall, Fade(Paper, 0.25f));
	const float Full = FMath::Clamp(FMath::Sqrt(Speed / Most), 0.f, 1.f); // not even, so that slow speeds have some room
	Box(Left, Top + Tall * (1.f - Full), 3.f, Tall * Full, M.Me.bBurning ? Orange : Paper);
	const float Set = FMath::Sqrt(M.Me.Throttle * M.Mine.Cruise / Most);
	Stroke(Left - 12.f, Top + Tall * (1.f - Set), Left - 2.f, Top + Tall * (1.f - Set), Paper, 2.5f);
	Write(FString::FromInt(FMath::RoundToInt32(Speed)), Left - 20.f, Top + Tall - 34.f, 40.f, Paper, EAlign::Right, true);
	Write(TEXT("m/s"), Left - 20.f, Top + Tall + 8.f, 17.f, Fade(Paper, 0.7f), EAlign::Right);
	if (M.bGuided || M.Dock > 0.f)
	{
		Write(TEXT("DECK CONTROL HAS YOUR THROTTLE"), Left - 20.f, Top - 26.f, 17.f, Ice, EAlign::Right);
	}
	else if (M.WithWing())
	{
		// How fast the leader is going, on the same scale
		const float His = FMath::Sqrt(FMath::Clamp(M.LedSpeed / Most, 0.f, 1.f));
		Stroke(Left - 6.f, Top + Tall * (1.f - His), Left + 11.f, Top + Tall * (1.f - His), Mint, 2.5f);
		Write(M.bHeld ? FString(TEXT("N  FORMATION HOLD")) : M.bMatched ? TEXT("MATCHING ") + Style::ToFString(M.Leader).ToUpper() : FString(TEXT("M  MATCH SPEED")), Left - 20.f, Top - 26.f, 17.f, M.bMatched ? Mint : Fade(Paper, 0.85f), EAlign::Right);
	}
	if (M.bHarbour && !M.bGuided && M.Dock <= 0.f)
	{
		const float Limit = FMath::Sqrt(M.HarbourSpeed / Most);
		Stroke(Left - 6.f, Top + Tall * (1.f - Limit), Left + 9.f, Top + Tall * (1.f - Limit), Orange, 2.f);
		Write(FString::Printf(TEXT("HARBOUR LIMIT %d"), FMath::RoundToInt32(M.HarbourSpeed)), Left - 20.f, Top - 50.f, 17.f, Orange, EAlign::Right);
	}
	// Burner, on the right
	const float Right = Middle + 300.f;
	Box(Right - 3.f, Top, 3.f, Tall, Fade(Paper, 0.25f));
	const FLinearColor Heat = M.Me.bDry ? Alarm : M.Me.bBurning ? Orange : Fade(Paper, 0.9f);
	Box(Right - 3.f, Top + Tall * (1.f - M.Me.Fuel), 3.f, Tall * M.Me.Fuel, Heat);
	Write(TEXT("Burner"), Right + 14.f, Top + Tall - 18.f, 17.f, Fade(Paper, 0.7f));
	if (M.Me.bDry)
	{
		Write(TEXT("Cooling"), Right + 14.f, Top + Tall - 42.f, 17.f, Alarm);
	}
}

void APilotHUD::DrawThings(const fp::Mission& M)
{
	const FVector Eye = GetOwningPlayerController()->PlayerCameraManager ? GetOwningPlayerController()->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const fp::V3 Me = M.Me.Now.At;
	int32 Best = -1;
	float Closest = 1e9f;
	for (int32 I = 0; I < static_cast<int32>(M.Things.size()); ++I)
	{
		const fp::Thing& T = M.Things[I];
		if (!T.bShown || !T.bHere)
		{
			continue;
		}
		FVector2D At;
		const float Far = (T.Now.At - Me).Length();
		if (T.bMark)
		{
			continue; // it has a box of its own
		}
		// Whoever the wing is looking after counts as well
		const bool bWith = T.Does == fp::Thing::Ways::Ferry && T.Stage != fp::Thing::Trip::Aboard && T.Stage != fp::Thing::Trip::There;
		const bool bOurs = T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing || bWith;
		if (T.Does == fp::Thing::Ways::Bomber)
		{
			// Somebody who is not supposed to be here, and a long way off
			if (Spot(Style::ToWorld(T.Now.At), At))
			{
				const float Bx = static_cast<float>(At.X);
				const float By = static_cast<float>(At.Y);
				const float S = 17.f + 4.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
				Stroke(Bx - S, By, Bx, By - S, Alarm, 2.5f);
				Stroke(Bx, By - S, Bx + S, By, Alarm, 2.5f);
				Stroke(Bx + S, By, Bx, By + S, Alarm, 2.5f);
				Stroke(Bx, By + S, Bx - S, By, Alarm, 2.5f);
				Write(TEXT("UNKNOWN"), Bx, By - S - 26.f, 20.f, Alarm, EAlign::Centre);
				Write(Metres(Far), Bx, By + S + 4.f, 18.f, Alarm, EAlign::Centre);
			}
			else
			{
				DrawArrow(M, T.Now.At, Alarm);
			}
			continue;
		}
		if (Far > 30000.f || (!bOurs && Far < T.Long * 0.35f) || !Spot(Style::ToWorld(T.Now.At), At))
		{
			continue;
		}
		const float X = static_cast<float>(At.X);
		const float Y = static_cast<float>(At.Y);
		// How big it looks: half of its length across the screen, allowing for which way it faces
		const FVector Eyes = (Style::ToWorld(T.Now.At) - Eye).GetSafeNormal();
		const float Side = FMath::Sqrt(FMath::Max(0.05f, 1.f - FMath::Square(static_cast<float>(FVector::DotProduct(Eyes, Style::ToWay(T.Now.X))))));
		const float Half = FMath::Clamp(T.Long * 0.5f * Side / FMath::Max(Far, 1.f) * 1180.f, 9.f, 520.f);
		const float Off = FMath::Sqrt(FMath::Square(X - Wide * 0.5f) + FMath::Square(Y - 540.f));
		if (bOurs)
		{
			// Alpha wing is always marked, wherever it is
			const float Mark = FMath::Max(Half * 1.15f, 15.f);
			for (int32 Edge = -1; Edge <= 1; Edge += 2)
			{
				Stroke(X + Edge * Mark, Y - Mark * 0.62f, X + Edge * Mark, Y + Mark * 0.62f, Mint, 2.f);
				Stroke(X + Edge * Mark, Y - Mark * 0.62f, X + Edge * Mark * 0.62f, Y - Mark * 0.62f, Mint, 2.f);
				Stroke(X + Edge * Mark, Y + Mark * 0.62f, X + Edge * Mark * 0.62f, Y + Mark * 0.62f, Mint, 2.f);
			}
			Write(Style::ToFString(T.Name).ToUpper(), X, Y - Mark * 0.62f - 25.f, 20.f, Mint, EAlign::Centre);
			if (Far > 150.f)
			{
				Write(Metres(Far), X, Y + Mark * 0.62f + 3.f, 16.f, Fade(Mint, 0.8f), EAlign::Centre);
			}
			continue;
		}
		if (Off < Half + 90.f && Off / Half < Closest)
		{
			Closest = Off / Half;
			Best = I;
		}
		if (Far < 5000.f || T.Long > 200.f)
		{
			// Corners round it, fainter once it fills the view
			const float Light = FMath::Clamp((560.f - Half) / 300.f, 0.f, 1.f) * (I == Seen ? 0.95f : 0.45f);
			const float H = Half * 0.6f + 5.f;
			const float C = FMath::Clamp(Half * 0.3f, 5.f, 22.f);
			const FLinearColor Tint = Fade(Ice, Light);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					Stroke(X + Sx * Half, Y + Sy * H, X + Sx * (Half - C), Y + Sy * H, Tint, 1.6f);
					Stroke(X + Sx * Half, Y + Sy * H, X + Sx * Half, Y + Sy * (H - C), Tint, 1.6f);
				}
			}
			if (I != Seen && Half < 260.f)
			{
				Write(Style::ToFString(T.Name), X, Y + H + 4.f, 15.f, Fade(Ice, 0.6f), EAlign::Centre);
			}
			else if (I == Seen && (Half < 400.f || T.Long > 400.f))
			{
				// What it is, and what kind. One that fills the view has it written across the middle
				const float Down = Half < 400.f ? FMath::Min(Y + H + 4.f, 860.f) : FMath::Clamp(Y + 60.f, 300.f, 800.f);
				const float Across = FMath::Clamp(X, 420.f, Wide - 420.f);
				Write(Style::ToFString(T.Name), Across, Down, 21.f, Paper, EAlign::Centre, true);
				if (!T.Kind.empty())
				{
					Write(Style::ToFString(T.Kind), Across, Down + 25.f, 17.f, Fade(Ice, 0.9f), EAlign::Centre);
				}
				Write(Metres(Far), Across, Down + 47.f, 17.f, Fade(Paper, 0.75f), EAlign::Centre);
			}
		}
	}
	Seen = Best;
}

void APilotHUD::DrawWaypoints(const fp::Mission& M)
{
	WayAge += GetWorld()->GetDeltaSeconds();
	fp::V3 To;
	const int32 Which = M.Waypoint(To);
	if (Which == 0)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const auto Mark = [&](const fp::V3& Where, int32 Number, bool bNext) {
		FVector2D At;
		const bool bSeen = Spot(Style::ToWorld(Where), At) && At.X > 70.0 && At.X < Wide - 70.f && At.Y > 130.0 && At.Y < 960.0;
		const FLinearColor Tint = bNext ? Paper : Fade(Paper, 0.38f);
		if (!bSeen)
		{
			// The arrow is for the place in the formation, unless there is nothing wrong with that
			if (bNext && M.Off < M.Near)
			{
				DrawArrow(M, Where, Tint);
			}
			return;
		}
		const float X = static_cast<float>(At.X);
		const float Y = static_cast<float>(At.Y);
		const float R = bNext ? 19.f + 2.f * FMath::Sin(Now * 3.f) : 11.f;
		const float Thick = bNext ? 2.5f : 1.5f;
		// A six-sided ring, with its number in it
		for (int32 I = 0; I < 6; ++I)
		{
			const float A = UE_PI * (I / 3.f + 1.f / 6.f);
			const float B = A + UE_PI / 3.f;
			Stroke(X + R * FMath::Cos(A), Y + R * FMath::Sin(A), X + R * FMath::Cos(B), Y + R * FMath::Sin(B), Tint, Thick);
		}
		Write(FString::FromInt(Number), X, Y - (bNext ? 13.f : 10.f), bNext ? 22.f : 16.f, Tint, EAlign::Centre, true);
		if (bNext)
		{
			Write(Metres((Where - M.Me.Now.At).Length()), X, Y + R + 5.f, 18.f, Tint, EAlign::Centre);
		}
	};
	Mark(To, Which, true);
	if (Which < M.WaypointCount())
	{
		Mark(M.WaypointAt(Which), Which + 1, false);
	}
	if (WayAge < 2.f && Which > 1)
	{
		Write(FString::Printf(TEXT("WAYPOINT %d"), Which - 1), Wide * 0.5f, 700.f, 28.f, Fade(Mint, 1.f - fp::Smooth(1.2f, 2.f, WayAge)), EAlign::Centre, true);
	}
}

void APilotHUD::DrawArrow(const fp::Mission& M, const fp::V3& To, const FLinearColor& Tint)
{
	// Round the edge, on whichever side it is
	const fp::V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
	FVector2D Way(In.Y, -In.Z);
	Way = Way.IsNearlyZero() ? FVector2D(0.0, 1.0) : Way.GetSafeNormal();
	const float X = Wide * 0.5f + static_cast<float>(Way.X) * 400.f;
	const float Y = 540.f + static_cast<float>(Way.Y) * 330.f;
	const FVector2D Across(-Way.Y, Way.X);
	const FVector2D Tip = FVector2D(X, Y) + Way * 22.0;
	const FVector2D A = FVector2D(X, Y) + Across * 13.0;
	const FVector2D B = FVector2D(X, Y) - Across * 13.0;
	Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(Tip.X), static_cast<float>(Tip.Y), Tint, 3.5f);
	Stroke(static_cast<float>(B.X), static_cast<float>(B.Y), static_cast<float>(Tip.X), static_cast<float>(Tip.Y), Tint, 3.5f);
	Write(Metres(In.Length()), X - static_cast<float>(Way.X) * 34.f, Y - static_cast<float>(Way.Y) * 28.f - 10.f, 20.f, Tint, EAlign::Centre);
}

void APilotHUD::DrawSlot(const fp::Mission& M)
{
	const fp::Place Slot = M.Slot();
	const bool bIn = M.Off < M.Near;
	const FLinearColor Tint = M.Strayed == 2 ? Alarm : bIn ? Mint : Orange;
	const float Far = (Slot.At - M.Me.Now.At).Length();
	FVector2D At;
	const bool bAhead = Spot(Style::ToWorld(Slot.At), At) && At.X > 60.0 && At.X < Wide - 60.f && At.Y > 60.0 && At.Y < 1000.0;
	if (bAhead && Far > 24.f)
	{
		// The outline of a ship, where the ship should be
		const fp::V3 Shape[] = {{8.f, 0.f, 0.f}, {-3.f, 7.f, 0.f}, {-7.f, 3.f, 0.f}, {-7.f, -3.f, 0.f}, {-3.f, -7.f, 0.f}};
		const float Grow = FMath::Max(1.f, Far / 190.f);
		FVector2D C[5];
		bool bAll = true;
		for (int32 I = 0; I < 5; ++I)
		{
			bAll = Spot(Style::ToWorld(Slot.Point(Shape[I] * Grow)), C[I]) && bAll;
		}
		for (int32 I = 0; I < 5 && bAll; ++I)
		{
			const FVector2D& N = C[(I + 1) % 5];
			Stroke(static_cast<float>(C[I].X), static_cast<float>(C[I].Y), static_cast<float>(N.X), static_cast<float>(N.Y), Tint, 2.5f);
		}
		if (!bIn)
		{
			const float X = static_cast<float>(At.X);
			const float Y = static_cast<float>(At.Y);
			const float S = 24.f + 5.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f);
			Stroke(X - S, Y, X, Y - S, Tint, 2.5f);
			Stroke(X, Y - S, X + S, Y, Tint, 2.5f);
			Stroke(X + S, Y, X, Y + S, Tint, 2.5f);
			Stroke(X, Y + S, X - S, Y, Tint, 2.5f);
			Write(TEXT("YOUR POSITION"), X, Y + S + 4.f, 18.f, Tint, EAlign::Centre);
			Write(Metres(Far), X, Y + S + 23.f, 18.f, Tint, EAlign::Centre);
		}
	}
	else if (!bIn)
	{
		DrawArrow(M, Slot.At, Tint);
	}
}

void APilotHUD::DrawWing(const fp::Mission& M)
{
	constexpr float X = 62.f;
	constexpr float Y = 150.f;
	constexpr float W = 268.f;
	if (!M.Works(fp::Device::Radar))
	{
		Box(X - 14.f, Y - 10.f, W + 28.f, 74.f, Fade(Ink, 0.62f));
		Box(X - 14.f, Y - 10.f, 3.f, 74.f, Alarm);
		Write(TEXT("RADAR OFFLINE"), X, Y - 6.f, 26.f, Alarm, EAlign::Left, true);
		Write(TEXT("No contacts.  Fly by eye"), X, Y + 28.f, 20.f, Fade(Paper, 0.8f));
		return;
	}
	const bool bWing = M.WithWing();
	const FLinearColor Mine = !bWing ? Paper : M.Strayed == 2 ? Alarm : M.Strayed == 1 || M.Off > M.Near ? Orange : Mint;
	int32 Count = 0;
	for (const fp::Thing& T : M.Things)
	{
		Count += T.bHere && (T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing) ? 1 : 0;
	}
	if (Count == 0)
	{
		return;
	}
	const float Tall = bWing ? 330.f : 168.f;
	Box(X - 14.f, Y - 10.f, W + 28.f, Tall, Fade(Ink, 0.50f));
	Box(X - 14.f, Y - 10.f, 3.f, Tall, Mint);
	Write(M.Flown == "Ulysses" ? TEXT("53RD CROWS") : TEXT("ALPHA WING"), X, Y - 6.f, 26.f, Paper, EAlign::Left, true);
	float Row = Y + 32.f;
	for (const fp::Thing& T : M.Things)
	{
		if (!T.bHere || (T.Does != fp::Thing::Ways::Lead && T.Does != fp::Thing::Ways::Wing))
		{
			continue;
		}
		Box(X + 1.f, Row + 9.f, 8.f, 8.f, T.State.Frame < 0.5f ? Alarm : T.State.bHurt() ? Orange : Mint);
		Write(Style::ToFString(T.Name) + (T.Does == fp::Thing::Ways::Lead ? TEXT("  lead") : TEXT("")), X + 18.f, Row, 20.f, Paper);
		if (M.Fighting() && !M.Striking())
		{
			Write(T.bOut ? FString(TEXT("Destroyed")) : FString::Printf(TEXT("%d%% damage"), 100 * T.Hits / FMath::Max(1, T.Need)), X + W, Row, 20.f, T.bOut ? Alarm : Fade(Paper, 0.8f), EAlign::Right);
		}
		else
		{
			Write(Metres((T.Now.At - M.Me.Now.At).Length()), X + W, Row, 20.f, Fade(Paper, 0.8f), EAlign::Right);
		}
		Row += 27.f;
	}
	Box(X + 1.f, Row + 9.f, 8.f, 8.f, Mine);
	Write(TEXT("Alpha Four  you"), X + 18.f, Row, 20.f, Mine);
	// Somebody to look after, at the bottom of the same box
	for (const fp::Thing& T : M.Things)
	{
		if (T.Does == fp::Thing::Ways::Ferry && T.Stage != fp::Thing::Trip::Aboard && T.Stage != fp::Thing::Trip::There)
		{
			Box(X - 14.f, Y - 10.f + Tall + 8.f, W + 28.f, 40.f, Fade(Ink, 0.50f));
			Box(X - 14.f, Y - 10.f + Tall + 8.f, 3.f, 40.f, Orange);
			Write(Style::ToFString(T.Name) + TEXT("  escort"), X + 18.f, Y + Tall + 4.f, 20.f, Orange);
			Write(Metres((T.Now.At - M.Me.Now.At).Length()), X + W, Y + Tall + 4.f, 20.f, Fade(Paper, 0.8f), EAlign::Right);
		}
	}
	if (bWing)
	{
		Write(M.Off < M.Near ? FString(TEXT("In position")) : Metres(M.Off) + TEXT(" off"), X + W, Row, 20.f, Mine, EAlign::Right);
		// Everybody from above, with the way they are going at the top
		const fp::Place Slot = M.Slot();
		const float Cx = X + W * 0.5f;
		const float Cy = Row + 124.f;
		constexpr float Scale = 1.05f;
		const auto Put = [&](const fp::V3& At, FVector2D& Out) {
			const fp::V3 In = Slot.InsideWay(At - Slot.At);
			Out = FVector2D(FMath::Clamp(In.Y * Scale, -W * 0.46f, W * 0.46f), FMath::Clamp(-In.X * Scale, -86.f, 34.f));
			return FMath::Abs(In.Y * Scale) < W * 0.46f && In.X * Scale < 86.f && In.X * Scale > -34.f;
		};
		const auto Dart = [&](const FVector2D& At, const FLinearColor& Tint, float Size) {
			const float Dx = Cx + static_cast<float>(At.X);
			const float Dy = Cy + static_cast<float>(At.Y);
			Stroke(Dx, Dy - Size, Dx + Size * 0.8f, Dy + Size, Tint, 2.f);
			Stroke(Dx + Size * 0.8f, Dy + Size, Dx - Size * 0.8f, Dy + Size, Tint, 2.f);
			Stroke(Dx - Size * 0.8f, Dy + Size, Dx, Dy - Size, Tint, 2.f);
		};
		FVector2D At;
		for (const fp::Thing& T : M.Things)
		{
			if (T.bHere && (T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing))
			{
				Put(T.Now.At, At);
				Dart(At, Mint, 7.f);
			}
		}
		// The place that is kept for you, and you
		constexpr float S = 13.f;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Stroke(Cx + Side * S, Cy - S, Cx + Side * S, Cy + S, Fade(Mine, 0.7f), 1.5f);
			Stroke(Cx - S, Cy + Side * S, Cx + S, Cy + Side * S, Fade(Mine, 0.7f), 1.5f);
		}
		const bool bOn = Put(M.Me.Now.At, At);
		if (bOn || FMath::Frac(static_cast<float>(GetWorld()->GetTimeSeconds()) * 2.f) < 0.6f)
		{
			Dart(At, Mine, 7.f);
		}
	}
}

void APilotHUD::DrawWarning(const fp::Mission& M)
{
	if (M.Strayed == 0)
	{
		return;
	}
	const float Middle = Wide * 0.5f;
	const bool bFar = M.Strayed == 2;
	const bool bWing = M.WithWing();
	const FLinearColor Tint = bFar ? Alarm : Orange;
	const float Beat = 0.62f + 0.38f * FMath::Sin(GetWorld()->GetTimeSeconds() * (bFar ? 11.f : 6.f));
	const FString What = M.Fighting() ? TEXT("LEAVING THE AREA") : !bWing ? TEXT("OFF THE APPROACH") : bFar ? TEXT("OUT OF FORMATION") : TEXT("CLOSE UP");
	const float W = WidthOf(What, 54.f, true) + 90.f;
	Box(Middle - W * 0.5f, 196.f, W, 98.f, Fade(Ink, 0.62f));
	Box(Middle - W * 0.5f, 196.f, W, 4.f, Fade(Tint, Beat));
	Box(Middle - W * 0.5f, 290.f, W, 4.f, Fade(Tint, Beat));
	Write(What, Middle, 200.f, 54.f, Fade(Tint, Beat), EAlign::Centre, true);
	Write((bFar ? FString(TEXT("Return to your position. ")) : FString()) + Metres(M.Off) + (M.Fighting() ? (M.Striking() ? TEXT(" from the Warthog") : TEXT(" from the middle of it")) : bWing ? TEXT(" out") : TEXT(" from the line in")), Middle, 260.f, 22.f, Paper, EAlign::Centre);
	if (bFar)
	{
		for (int32 I = 0; I < 12; ++I)
		{
			const float A = 0.30f * Beat * FMath::Square(1.f - I / 12.f);
			Box(I * 14.f, 0.f, 14.f, 1080.f, Fade(Alarm, A));
			Box(Wide - (I + 1) * 14.f, 0.f, 14.f, 1080.f, Fade(Alarm, A));
		}
	}
}

void APilotHUD::DrawTarget(const fp::Mission& M)
{
	if (M.WithWing())
	{
		DrawSlot(M);
		return;
	}
	fp::V3 To;
	if (M.Fighting() || !M.Target(To))
	{
		return;
	}
	// Otherwise the only place left to be sent is the door
	const fp::Step* S = M.Doing();
	To = S && S->Kind == "Land" ? M.Door().At : To;
	const float Far = (To - M.Me.Now.At).Length();
	FVector2D At;
	if (!Spot(Style::ToWorld(To), At) || At.X < 60.0 || At.X > Wide - 60.f || At.Y < 60.0 || At.Y > 1000.0)
	{
		DrawArrow(M, To, Orange);
		return;
	}
	const float X = static_cast<float>(At.X);
	const float Y = static_cast<float>(At.Y);
	const float Half = FMath::Clamp(26.f / FMath::Max(Far, 1.f) * 1180.f, 14.f, 300.f);
	const FLinearColor Tint = Fade(Orange, (0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f)) * (1.f - fp::Smooth(180.f, 300.f, Half)));
	for (int32 Sx = -1; Sx <= 1; Sx += 2)
	{
		for (int32 Sy = -1; Sy <= 1; Sy += 2)
		{
			Stroke(X + Sx * Half, Y + Sy * Half * 0.6f, X + Sx * Half * 0.6f, Y + Sy * Half * 0.6f, Tint, 2.5f);
			Stroke(X + Sx * Half, Y + Sy * Half * 0.6f, X + Sx * Half, Y + Sy * Half * 0.25f, Tint, 2.5f);
		}
	}
	Write(TEXT("LAUNCH BAY"), X, Y - Half * 0.6f - 46.f, 18.f, Tint, EAlign::Centre);
	Write(Metres(Far), X, Y - Half * 0.6f - 27.f, 20.f, Tint, EAlign::Centre);
}

void APilotHUD::DrawTalking(float X, float Y, float Light)
{
	// Somebody's voice, near enough
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 I = 0; I < 14; ++I)
	{
		const float H = 3.f + 13.f * FMath::Abs(FMath::Sin(Now * (7.f + I * 1.3f) + I * 2.1f)) * (0.5f + 0.5f * FMath::Sin(Now * 5.f + I));
		Box(X + I * 6.5f, Y - H * 0.5f, 3.f, H, Fade(Ice, 0.8f * Light));
	}
}

void APilotHUD::DrawRing(float X, float Y, float R, const FLinearColor& Tint, float Thick, float Share, int32 Bits)
{
	const int32 Count = FMath::RoundToInt32(Bits * FMath::Clamp(Share, 0.f, 1.f));
	for (int32 I = 0; I < Count; ++I)
	{
		const float A = 2.f * UE_PI * I / Bits - 0.5f * UE_PI;
		const float B = 2.f * UE_PI * (I + 1) / Bits - 0.5f * UE_PI;
		Stroke(X + R * FMath::Cos(A), Y + R * FMath::Sin(A), X + R * FMath::Cos(B), Y + R * FMath::Sin(B), Tint, Thick);
	}
}

void APilotHUD::DrawArms(const fp::Mission& M)
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	HitAge += Dt;
	TagAge += Dt;
	const fp::Step* S = M.Doing();
	if (!S || M.Flown != "Ulysses")
	{
		return;
	}
	const bool bFree = M.Shooting();
	const FVector At = Style::ToWorld(M.Me.Now.At);
	FVector2D Nose;
	const bool bNose = Spot(At + Style::ToWay(M.Me.Now.X) * 200000.0, Nose);
	const float Nx = static_cast<float>(Nose.X);
	const float Ny = static_cast<float>(Nose.Y);

	// ---- What is on board, at the bottom right
	const float X = Wide - 330.f;
	constexpr float Y = 868.f;
	Box(X - 16.f, Y - 14.f, 306.f, 150.f, Fade(Ink, 0.62f));
	Box(X + 287.f, Y - 14.f, 3.f, 150.f, bFree ? Orange : Fade(Paper, 0.4f));
	Write(bFree ? TEXT("WEAPONS FREE") : TEXT("WEAPONS SAFE"), X, Y - 8.f, 26.f, bFree ? Orange : Fade(Paper, 0.7f), EAlign::Left, true);
	const auto Row = [&](float Top, const TCHAR* Name, const FString& State, const FLinearColor& Tint) {
		Write(Name, X, Top, 22.f, Fade(Paper, bFree ? 1.f : 0.55f));
		Write(State, X + 272.f, Top, 22.f, Tint, EAlign::Right);
	};
	const bool bGuns = M.Works(fp::Device::Primary);
	const bool bRack = M.Works(fp::Device::Secondary);
	Row(Y + 28.f, TEXT("Lasers"), !bGuns ? FString(TEXT("Offline")) : bFree ? FString::Printf(TEXT("%d hits"), M.Guns.Struck) : FString(TEXT("Safe")), !bGuns ? Alarm : bFree ? Mint : Fade(Paper, 0.55f));
	Row(Y + 56.f, TEXT("Missiles"), !bRack ? FString(TEXT("Offline")) : FString::Printf(TEXT("%d of %d"), M.Guns.Rack, M.Guns.Bank), !bRack || M.Guns.Rack == 0 ? Alarm : bFree ? Mint : Fade(Paper, 0.55f));
	// One mark for each of them
	for (int32 I = 0; I < M.Guns.Bank; ++I)
	{
		const float One = 272.f / FMath::Max(1, M.Guns.Bank);
		const bool bLoading = I == M.Guns.Rack - 1 && M.Guns.Reload > 0.f;
		Box(X + I * One, Y + 85.f, One - 3.f, 6.f, I >= M.Guns.Rack ? Fade(Paper, 0.18f) : bLoading ? Orange : Fade(Mint, bFree ? 0.95f : 0.45f));
	}
	if (M.bHarmless())
	{
		Write(TEXT("DAMAGE OFF.  DUMBFIRE"), X, Y + 100.f, 19.f, Fade(Ice, 0.9f));
	}

	// ---- A cross where something has just been hit
	if (HitAge < 0.18f && bNose)
	{
		const FLinearColor Tint = Fade(Mint, 1.f - HitAge / 0.18f);
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				Stroke(Nx + Sx * 9.f, Ny + Sy * 9.f, Nx + Sx * 19.f, Ny + Sy * 19.f, Tint, 2.5f);
			}
		}
	}
	if (TagAge < 1.8f)
	{
		Write(Tag + TEXT("  DESTROYED"), Wide * 0.5f, 700.f, 32.f, Fade(Mint, 1.f - fp::Smooth(1.1f, 1.8f, TagAge)), EAlign::Centre, true);
	}
	if (!bFree)
	{
		return;
	}

	// ---- Everything there is to hit, and the one that has been picked
	for (int32 I = 0; I < static_cast<int32>(M.Things.size()); ++I)
	{
		const fp::Thing& T = M.Things[I];
		if (!T.bMark || !T.bHere)
		{
			continue;
		}
		const bool bThis = I == M.Guns.Target;
		const float Far = (T.Now.At - M.Me.Now.At).Length();
		FVector2D On;
		const bool bSeen = Spot(Style::ToWorld(T.Now.At), On) && On.X > 40.0 && On.X < Wide - 40.f && On.Y > 40.0 && On.Y < 1040.0;
		if (!bSeen)
		{
			if (bThis)
			{
				DrawArrow(M, T.Now.At, Orange);
			}
			continue;
		}
		const bool bTorpedo = T.Does == fp::Thing::Ways::Torpedo;
		const float Tx = static_cast<float>(On.X);
		const float Ty = static_cast<float>(On.Y);
		const float Half = FMath::Clamp(T.Long * 0.72f / FMath::Max(Far, 1.f) * 1180.f, bThis ? 17.f : 8.f, 220.f);
		const FLinearColor Tint = bThis ? Orange : Fade(Orange, 0.5f);
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				Stroke(Tx + Sx * Half, Ty + Sy * Half, Tx + Sx * Half * 0.55f, Ty + Sy * Half, Tint, bThis ? 2.5f : 1.5f);
				Stroke(Tx + Sx * Half, Ty + Sy * Half, Tx + Sx * Half, Ty + Sy * Half * 0.55f, Tint, bThis ? 2.5f : 1.5f);
			}
		}
		if (!bThis)
		{
			continue;
		}
		Write(Style::ToFString(T.Name).ToUpper(), Tx, Ty - Half - 25.f, 20.f, Tint, EAlign::Centre);
		Write(bTorpedo ? FString::Printf(TEXT("%s   impact in %d s"), *Metres(Far), FMath::RoundToInt32(M.Until(T))) : Metres(Far), Tx, Ty + Half + 3.f, 18.f, bTorpedo && M.Until(T) < 15.f ? Alarm : Tint, EAlign::Centre);
		// How many more it needs, a mark for each
		const int32 Cells = FMath::Min(T.Need, 24);
		if (Cells > 1)
		{
			const float W = FMath::Max(70.f, Cells * 6.f);
			const float One = W / Cells;
			for (int32 K = 0; K < Cells; ++K)
			{
				Box(Tx - W * 0.5f + K * One, Ty + Half + 26.f, One - 2.f, 6.f, K < T.Hits ? Mint : Fade(Paper, 0.28f));
			}
		}
		// Where to aim, so that the rounds and the target get there together
		fp::V3 Lead;
		FVector2D L;
		const float Near = M.Guns.Speed * M.Guns.Lasts;
		if (Far < Near * 2.f)
		{
			// Whether the lasers get that far yet
			Write(Far < Near ? FString(TEXT("IN LASER RANGE")) : TEXT("Lasers in ") + Metres(Far - Near), Tx, Ty + Half + (Cells > 1 ? 36.f : 23.f), 18.f, Far < Near ? Mint : Fade(Paper, 0.75f), EAlign::Centre, Far < Near);
		}
		if (Far < Near && M.Guns.Lead(M.Me, T, Lead) && Spot(Style::ToWorld(Lead), L))
		{
			const float Lx = static_cast<float>(L.X);
			const float Ly = static_cast<float>(L.Y);
			const bool bOn = bNose && FMath::Square(Lx - Nx) + FMath::Square(Ly - Ny) < FMath::Square(26.f);
			DrawRing(Lx, Ly, 13.f, bOn ? Mint : Paper, 2.5f, 1.f, 20);
			Box(Lx - 1.5f, Ly - 1.5f, 3.f, 3.f, bOn ? Mint : Paper);
			if ((L - On).Size() > Half + 14.f)
			{
				const FVector2D Way = (L - On).GetSafeNormal();
				Stroke(Tx + static_cast<float>(Way.X) * Half, Ty + static_cast<float>(Way.Y) * Half, Lx - static_cast<float>(Way.X) * 13.f, Ly - static_cast<float>(Way.Y) * 13.f, Fade(Paper, 0.4f), 1.5f);
			}
		}
		// And where to aim for a missile, which nobody is going to steer. It is slower, so it is further on
		if (M.Guns.Rack > 0 && !bTorpedo && Far < 900.f && M.Guns.Lead(M.Me, T, Lead, true) && Spot(Style::ToWorld(Lead), L))
		{
			const float Lx = static_cast<float>(L.X);
			const float Ly = static_cast<float>(L.Y);
			const bool bOn = bNose && FMath::Square(Lx - Nx) + FMath::Square(Ly - Ny) < FMath::Square(18.f);
			const FLinearColor Mine = bOn ? Mint : Fade(Orange, 0.8f);
			constexpr float R = 9.f;
			Stroke(Lx - R, Ly, Lx, Ly - R, Mine, 2.f);
			Stroke(Lx, Ly - R, Lx + R, Ly, Mine, 2.f);
			Stroke(Lx + R, Ly, Lx, Ly + R, Mine, 2.f);
			Stroke(Lx, Ly + R, Lx - R, Ly, Mine, 2.f);
		}
	}
}

void APilotHUD::DrawPlan(float X, float Y, float Size, const int (&Parts)[static_cast<int>(fp::Part::Count)], int32 Last, float Flash, int32 Need)
{
	// The nose at the top. Each piece is a few lines, and goes from pale to red as it is hit
	const auto Shade = [&](fp::Part Which) {
		const int32 I = static_cast<int32>(Which);
		if (I == Last && Flash < 0.35f)
		{
			return FLinearColor::White;
		}
		const float Much = FMath::Clamp(static_cast<float>(Parts[I]) / FMath::Max(1.f, Need * 0.4f), 0.f, 1.f);
		return Much <= 0.f ? Fade(Mint, 0.75f) : FMath::Lerp(Orange, Alarm, Much);
	};
	const auto Draw = [&](fp::Part Which, std::initializer_list<FVector2D> Points) {
		const FLinearColor Tint = Shade(Which);
		const FVector2D* Was = nullptr;
		for (const FVector2D& P : Points)
		{
			if (Was)
			{
				Stroke(X + static_cast<float>(Was->X) * Size, Y + static_cast<float>(Was->Y) * Size, X + static_cast<float>(P.X) * Size, Y + static_cast<float>(P.Y) * Size, Tint, 3.f);
			}
			Was = &P;
		}
	};
	using D = FVector2D;
	Draw(fp::Part::Nose, {D(-0.15, -0.42), D(-0.09, -0.86), D(0.0, -1.0), D(0.09, -0.86), D(0.15, -0.42)});
	Draw(fp::Part::Left, {D(-0.15, -0.38), D(-0.20, -0.18), D(-0.62, -0.02), D(-0.62, 0.20), D(-0.20, 0.26), D(-0.18, 0.44)});
	Draw(fp::Part::Right, {D(0.15, -0.38), D(0.20, -0.18), D(0.62, -0.02), D(0.62, 0.20), D(0.20, 0.26), D(0.18, 0.44)});
	Draw(fp::Part::Tail, {D(-0.18, 0.48), D(-0.22, 0.86), D(-0.06, 0.92), D(0.0, 0.80), D(0.06, 0.92), D(0.22, 0.86), D(0.18, 0.48)});
	Draw(fp::Part::Middle, {D(0.0, -0.22), D(0.10, 0.04), D(0.0, 0.32), D(-0.10, 0.04), D(0.0, -0.22)});
	const auto Count = [&](fp::Part Which, float Dx, float Dy) {
		if (const int32 Many = Parts[static_cast<int32>(Which)]; Many > 0)
		{
			Write(FString::FromInt(Many), X + Dx * Size, Y + Dy * Size - 10.f, 18.f, Shade(Which), EAlign::Centre, true);
		}
	};
	Count(fp::Part::Nose, 0.32f, -0.80f);
	Count(fp::Part::Tail, 0.42f, 0.78f);
	Count(fp::Part::Left, -0.80f, 0.10f);
	Count(fp::Part::Right, 0.80f, 0.10f);
	Count(fp::Part::Middle, 0.24f, 0.12f);
}

void APilotHUD::DrawTargeting(const APointGameMode& Game, const fp::Mission& M)
{
	if (!M.Shooting())
	{
		return;
	}
	const float X = Wide - 350.f;
	constexpr float Y = 232.f;
	constexpr float H = 612.f;
	Box(X - 16.f, Y - 12.f, 326.f, H, Fade(Ink, 0.62f));
	Box(X + 307.f, Y - 12.f, 3.f, H, Orange);
	const bool bAny = M.Guns.Target >= 0;
	Write(TEXT("TARGET"), X, Y - 8.f, 19.f, Fade(Paper, 0.6f));
	Write(bAny ? Style::ToFString(M.Things[M.Guns.Target].Name).ToUpper() : M.Works(fp::Device::Radar) ? FString(TEXT("NONE")) : FString(TEXT("NO RADAR")), X, Y + 8.f, 36.f, bAny ? Orange : Fade(Paper, 0.6f), EAlign::Left, true);
	constexpr float Top = Y + 52.f;
	constexpr float Tall = 196.f;
	Box(X, Top, 292.f, Tall, FLinearColor(0.012f, 0.008f, 0.004f, 0.55f));
	for (int32 I = 1; I < 7; ++I)
	{
		Box(X, Top + I * Tall / 7.f, 292.f, 1.f, Fade(Orange, 0.05f));
	}
	if (bAny)
	{
		static const TCHAR* const Names[] = {TEXT("Nose"), TEXT("Tail"), TEXT("Port side"), TEXT("Starboard side"), TEXT("Middle")};
		const fp::Thing& T = M.Things[M.Guns.Target];
		const bool bTorpedo = T.Does == fp::Thing::Ways::Torpedo;
		const fp::V3 Gone = T.Now.At - M.Me.Now.At;
		const float Far = Gone.Length();
		const float Closing = -fp::Dot(T.Going - M.Me.Going, Gone.Unit());
		// The ship itself, the way it is turned at this moment
		if (UTextureRenderTarget2D* Seen3 = Game.GetScope(1))
		{
			DrawTexture(Seen3, (X + (bTorpedo ? 46.f : 2.f)) * U, (Top - 2.f) * U, 200.f * U, 200.f * U, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Additive);
		}
		if (!bTorpedo)
		{
			DrawPlan(X + 244.f, Top + 92.f, 46.f, T.Parts, T.Last, T.Struck, T.Need);
		}
		Write(Style::ToFString(Game.GetTuning()->Text("Ships", T.Model, "Class")), X + 8.f, Top + Tall - 25.f, 19.f, Fade(Paper, 0.85f));
		// How much more it can take
		Box(X, Top + Tall + 6.f, 292.f, 6.f, Fade(Paper, 0.22f));
		Box(X, Top + Tall + 6.f, 292.f * (1.f - static_cast<float>(T.Hits) / FMath::Max(1, T.Need)), 6.f, Orange);
		const auto Row = [&](int32 I, const TCHAR* Name, const FString& What, const FLinearColor& Tint) {
			Write(Name, X, Top + Tall + 20.f + 24.f * I, 19.f, Fade(Paper, 0.6f));
			Write(What, X + 292.f, Top + Tall + 20.f + 24.f * I, 20.f, Tint, EAlign::Right);
		};
		const float Near = M.Guns.Speed * M.Guns.Lasts;
		Row(0, TEXT("Range"), Metres(Far) + (Far < Near ? TEXT("   LASERS") : TEXT("")), Far < Near ? Mint : Paper);
		Row(1, TEXT("Speed"), FString::Printf(TEXT("%d m/s"), FMath::RoundToInt32(T.Going.Length())), Paper);
		Row(2, Closing >= 0.f ? TEXT("Closing") : TEXT("Opening"), FString::Printf(TEXT("%d m/s"), FMath::RoundToInt32(FMath::Abs(Closing))), Closing >= 0.f ? Paper : Orange);
		if (bTorpedo)
		{
			const float Left = M.Until(T);
			Row(3, TEXT("Impact in"), FString::Printf(TEXT("%d s"), FMath::RoundToInt32(Left)), Left < 15.f ? Alarm : Paper);
		}
		else
		{
			Row(3, TEXT("After"), T.Foe == -1 ? FString(TEXT("YOU")) : T.Foe >= 0 ? Style::ToFString(M.Things[T.Foe].Name) : FString(TEXT("Nobody")), T.Foe == -1 ? Alarm : Paper);
		}
		Row(4, TEXT("Damage"), FString::Printf(TEXT("%d%%"), 100 * T.Hits / FMath::Max(1, T.Need)) + (T.Last >= 0 && !bTorpedo ? FString(TEXT(".  ")) + Names[T.Last] : FString()), T.Struck < 0.35f ? FLinearColor::White : T.Hits > 0 ? Orange : Paper);
	}
	const TCHAR* const Keys[][2] = {{TEXT("T"), TEXT("Nearest target")}, {TEXT("Y"), TEXT("Next target")}, {TEXT("G"), TEXT("Whoever is on you")}, {TEXT("Left mouse"), TEXT("Lasers, 2 km.  Aim at the circle")}, {TEXT("Right mouse"), TEXT("Missile.  Aim at the diamond")}, {TEXT("Tab"), TEXT("Look at the target")}, {TEXT("Ctrl"), TEXT("Look round")}};
	float At = Top + Tall + 150.f;
	for (const TCHAR* const (&Key)[2] : Keys)
	{
		if (M.Striking() && (Key[0][0] == TEXT('G') || Key[0][0] == TEXT('R')))
		{
			continue; // nobody is after anybody but the Warthog, and a missile is no good against a torpedo
		}
		const float W = WidthOf(Key[0], 18.f) + 14.f;
		Box(X, At + 2.f, W, 23.f, Fade(Paper, 0.16f));
		Write(Key[0], X + 7.f, At + 2.f, 18.f, Paper);
		Write(Key[1], X + W + 9.f, At + 2.f, 18.f, Fade(Paper, 0.85f));
		At += 27.f;
	}
}

void APilotHUD::DrawOwn(const APointGameMode& Game, const fp::Mission& M)
{
	const bool bCounted = M.Fighting() && !M.Striking();
	const float X = Wide - 608.f;
	constexpr float Y = 854.f;
	constexpr float W = 246.f;
	const int32 Much = FMath::Max(bCounted ? 100 * M.MyHits / FMath::Max(1, M.MyNeed) : 0, 100 - FMath::CeilToInt32(100.f * M.MyState.Frame));
	const FLinearColor Tint = Much >= 66 ? Alarm : Much > 0 ? Orange : Mint;
	Box(X, Y, W, 150.f, Fade(Ink, 0.62f));
	Box(X, Y, 3.f, 150.f, Tint);
	if (UTextureRenderTarget2D* Seen3 = Game.GetScope(0))
	{
		DrawTexture(Seen3, (X + 78.f) * U, (Y - 8.f) * U, 168.f * U, 168.f * U, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Additive);
	}
	Write(Style::ToFString(Game.GetTuning()->Text("Ships", M.Flown, "Title")).ToUpper(), X + 14.f, Y + 6.f, 24.f, Paper, EAlign::Left, true);
	Write(TEXT("Alpha Four"), X + 14.f, Y + 33.f, 18.f, Fade(Paper, 0.7f));
	Write(TEXT("Hull"), X + 14.f, Y + 92.f, 18.f, Fade(Paper, 0.6f));
	Write(FString::Printf(TEXT("%d%%"), 100 - Much), X + 14.f, Y + 106.f, 34.f, Tint, EAlign::Left, true);
	// The landing gear: a lamp for each leg, laid out the way they are
	if (M.Gear > 0.f)
	{
		const bool bLocked = M.Gear >= 1.f;
		const FLinearColor Lamp = bLocked ? Mint : Fade(Orange, FMath::Frac(GetWorld()->GetTimeSeconds() * 3.f) < 0.5f ? 1.f : 0.35f);
		Write(bLocked ? TEXT("GEAR DOWN") : M.bGearDown ? TEXT("GEAR") : TEXT("GEAR UP"), X + 232.f, Y + 6.f, 17.f, bLocked ? Mint : Orange, EAlign::Right, true);
		Box(X + 205.f, Y + 29.f, 9.f, 9.f, Lamp);
		Box(X + 193.f, Y + 43.f, 9.f, 9.f, Lamp);
		Box(X + 217.f, Y + 43.f, 9.f, 9.f, Lamp);
	}
}

void APilotHUD::DrawFace(const FString& Who, const FString& Said, float For, float X, float Y, float Size, float Light)
{
	const FString Name = Who.Replace(TEXT(" "), TEXT(""));
	UTexture2D* const Face = Style::Picture(TEXT("Face_") + Name);
	const float Now = GetWorld()->GetTimeSeconds();
	Box(X, Y, Size, Size, FLinearColor(0.004f, 0.022f, 0.030f, 0.90f * Light));
	if (Face)
	{
		// Four pictures side by side: mouth shut, half open, open, and eyes shut. How loud they are at this moment says which.
		// And three rows of them: looking at us, beginning to look away, and looking at something off the screen
		float Loud = 0.f;
		int32 PerSecond = 24000;
		if (const std::vector<int16_t>* Voice = Style::Voice(Said, PerSecond))
		{
			const int64 Middle = static_cast<int64>(For * PerSecond);
			const int64 Half = PerSecond / 32;
			int32 Count = 0;
			for (int64 I = Middle - Half; I < Middle + Half; I += 8)
			{
				if (I >= 0 && I < static_cast<int64>(Voice->size()))
				{
					Loud += FMath::Abs(static_cast<float>((*Voice)[static_cast<size_t>(I)])) / 32768.f;
					++Count;
				}
			}
			Loud = Count > 0 ? Loud / Count : 0.f;
		}
		const float Blink = FMath::Fmod(Now + Name.Len() * 1.7f, 3.9f);
		const int32 Which = Blink < 0.13f ? 3 : Loud > 0.105f ? 2 : Loud > 0.030f ? 1 : 0;
		// Never quite still, as nobody is
		const float Nod = 0.006f * FMath::Sin(Now * 1.9f) + 0.05f * FMath::Min(0.12f, Loud);
		const float Sway = 0.005f * FMath::Sin(Now * 1.3f + 1.f);
		int32 Seed = 0;
		for (int32 I = 0; I < Name.Len(); ++I)
		{
			Seed = (Seed * 31 + static_cast<int32>(Name[I])) % 9973;
		}
		const float Away = fp::Glance(Now, Seed) * fp::Smooth(0.5f, 0.8f, For);
		const int32 Row = FMath::Min(1, FMath::FloorToInt32(Away));
		for (int32 K = 0; K < 2; ++K)
		{
			const float Much = K == 0 ? 1.f - (Away - Row) : Away - Row;
			if (Much > 0.01f)
			{
				DrawTexture(Face, X * U, Y * U, Size * U, Size * U, 0.25f * Which + 0.25f * (0.02f + Sway), (Row + K + 0.02f + Nod) / 3.f, 0.25f * 0.96f, 0.95f / 3.f, FLinearColor(Light * Much, Light * Much, Light * Much, 1.f), BLEND_Additive);
			}
		}
	}
	// It comes in over a link, in lines, with a brighter one wandering down it
	const int32 Lines = FMath::RoundToInt32(Size / 4.f);
	for (int32 I = 0; I < Lines; ++I)
	{
		Box(X, Y + I * 4.f, Size, 1.3f, Fade(Ink, 0.30f * Light));
	}
	const float Down = FMath::Frac(Now * 0.23f);
	Box(X, Y + Down * (Size - 6.f), Size, 6.f, Fade(Ice, 0.07f * Light));
	if (For < 0.22f)
	{
		Box(X, Y, Size, Size, Fade(Ice, 0.5f * (1.f - For / 0.22f)));
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Box(X, Y + (Size - 2.f) * Side, Size, 2.f, Fade(Ice, 0.6f * Light));
		Box(X + (Size - 2.f) * Side, Y, 2.f, Size, Fade(Ice, 0.6f * Light));
	}
}

void APilotHUD::DrawSpeaker(const fp::Mission& M)
{
	if (M.Saying < 0)
	{
		return;
	}
	const fp::Line& L = M.Lines[M.Saying];
	const float Light = fp::Smooth(0.f, 0.15f, M.SaidFor);
	const float X = Wide - 350.f;
	constexpr float Y = 34.f;
	constexpr float Size = 168.f;
	Box(X - 16.f, Y - 12.f, 326.f, Size + 24.f, Fade(Ink, 0.66f * Light));
	Box(X + 307.f, Y - 12.f, 3.f, Size + 24.f, Fade(Ice, Light));
	DrawFace(Style::ToFString(L.Who), Style::ToFString(L.Id), M.SaidFor, X, Y, Size, Light);
	// The name, on two lines if that is what it takes
	TArray<FString> Words;
	Style::ToFString(L.Who).ToUpper().ParseIntoArray(Words, TEXT(" "));
	float At = Y + 2.f;
	FString Line;
	for (int32 I = 0; I < Words.Num(); ++I)
	{
		const FString Longer = Line.IsEmpty() ? Words[I] : Line + TEXT(" ") + Words[I];
		if (!Line.IsEmpty() && WidthOf(Longer, 27.f, true) > 118.f)
		{
			Write(Line, X + Size + 12.f, At, 27.f, Fade(Paper, Light), EAlign::Left, true);
			At += 27.f;
			Line = Words[I];
		}
		else
		{
			Line = Longer;
		}
	}
	Write(Line, X + Size + 12.f, At, 27.f, Fade(Paper, Light), EAlign::Left, true);
	Write(TEXT("Speaking"), X + Size + 12.f, At + 32.f, 18.f, Fade(Ice, 0.85f * Light));
	DrawTalking(X + Size + 12.f, Y + Size - 18.f, Light);
}

void APilotHUD::DrawStrike(const fp::Mission& M)
{
	if (!M.Striking() || M.Waves() == 0)
	{
		return;
	}
	const float Middle = Wide * 0.5f;
	Box(Middle - 268.f, 112.f, 536.f, 66.f, Fade(Ink, 0.5f));
	const auto Cell = [&](float X, const TCHAR* Name, int32 Many, const FLinearColor& Tint) {
		Write(FString::FromInt(Many), X, 110.f, 40.f, Tint, EAlign::Centre, true);
		Write(Name, X, 152.f, 18.f, Fade(Paper, 0.7f), EAlign::Centre);
	};
	Cell(Middle - 214.f, TEXT("Inbound"), M.Coming, M.Coming > 0 ? Orange : Fade(Paper, 0.6f));
	Cell(Middle - 107.f, TEXT("You"), M.MyKills, Mint);
	Cell(Middle, TEXT("Alpha wing"), M.StoppedByWing, Mint);
	Cell(Middle + 107.f, TEXT("Her guns"), M.StoppedByGuns, Mint);
	Cell(Middle + 214.f, TEXT("Got through"), M.Through, M.Through > 0 ? Alarm : Fade(Paper, 0.6f));
}

void APilotHUD::DrawNotice(const fp::Mission& M)
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	NoticeAge += Dt;
	const float Middle = Wide * 0.5f;
	if (NoticeAge < 4.f)
	{
		const float Light = fp::Smooth(0.f, 0.15f, NoticeAge) * (1.f - fp::Smooth(3.2f, 4.f, NoticeAge));
		const float W = FMath::Max(WidthOf(Notice, 46.f, true), WidthOf(NoticeUnder, 24.f)) + 80.f;
		Box(Middle - W * 0.5f, 306.f, W, 96.f, Fade(Ink, 0.6f * Light));
		const FLinearColor Tint = bNoticeBad ? Alarm : Mint;
		Box(Middle - W * 0.5f, 306.f, W, 3.f, Fade(Tint, Light));
		Write(Notice, Middle, 308.f, 46.f, Fade(Tint, Light), EAlign::Centre, true);
		Write(NoticeUnder, Middle, 362.f, 24.f, Fade(Paper, Light), EAlign::Centre);
		return;
	}
	// Somebody who is not where they should be is told that there is a way to get there
	const bool bLost = M.WithWing() && !M.bHeld && M.Off > M.Near && M.Works(fp::Device::Engines) && M.Works(fp::Device::Radar) && !M.bFailed;
	Lagging = bLost ? Lagging + Dt : 0.f;
	if (bLost && (M.Doing()->Kind == "Form" || Lagging > 1.5f))
	{
		const float Beat = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.f);
		Box(Middle - 215.f, 306.f, 430.f, 46.f, Fade(Ink, 0.6f));
		Box(Middle - 200.f, 312.f, 34.f, 34.f, Fade(Orange, Beat));
		Write(TEXT("N"), Middle - 183.f, 311.f, 30.f, Ink, EAlign::Centre, true);
		Write(TEXT("Join the formation and hold it"), Middle + 20.f, 313.f, 27.f, Paper, EAlign::Centre);
	}
}

void APilotHUD::DrawScore(const fp::Mission& M)
{
	HurtAge += GetWorld()->GetDeltaSeconds();
	if (!M.Fighting() || M.Striking())
	{
		return;
	}
	const float Middle = Wide * 0.5f;
	// ---- What the Warthog has on her board: a ship for everybody still in it
	const auto Team = [&](int32 Which, float X, int32 Way, const FLinearColor& Tint) {
		int32 Count = 0;
		const auto Ship = [&](int32 Hits, int32 Need, bool bOut) {
			const float At = X + Way * (22.f + 34.f * Count);
			const FLinearColor One = bOut ? Fade(Paper, 0.22f) : Tint;
			Stroke(At, 124.f, At + 10.f, 146.f, One, 2.f);
			Stroke(At + 10.f, 146.f, At - 10.f, 146.f, One, 2.f);
			Stroke(At - 10.f, 146.f, At, 124.f, One, 2.f);
			if (bOut)
			{
				Stroke(At - 11.f, 123.f, At + 11.f, 147.f, Alarm, 2.f);
			}
			else
			{
				Box(At - 11.f, 151.f, 22.f, 3.f, Fade(Paper, 0.25f));
				Box(At - 11.f, 151.f, 22.f * (1.f - static_cast<float>(Hits) / FMath::Max(1, Need)), 3.f, One);
			}
			++Count;
		};
		for (const fp::Thing& T : M.Things)
		{
			if (T.Team == Which)
			{
				Ship(T.Hits, T.Need, T.bOut);
			}
		}
		if (Which == 1)
		{
			Ship(M.MyHits, M.MyNeed, M.bOut);
		}
	};
	Box(Middle - 268.f, 112.f, 536.f, 50.f, Fade(Ink, 0.5f));
	Write(FString::Printf(TEXT("%d"), M.Left(1)), Middle - 24.f, 112.f, 40.f, Mint, EAlign::Centre, true);
	Write(FString::Printf(TEXT("%d"), M.Left(2)), Middle + 24.f, 112.f, 40.f, Orange, EAlign::Centre, true);
	Box(Middle - 1.f, 120.f, 2.f, 34.f, Fade(Paper, 0.4f));
	Team(1, Middle - 40.f, -1, Mint);
	Team(2, Middle + 40.f, 1, Orange);
	Write(TEXT("ALPHA"), Middle - 258.f, 124.f, 22.f, Mint, EAlign::Left, true);
	Write(TEXT("BETA"), Middle + 258.f, 124.f, 22.f, Orange, EAlign::Right, true);

	// ---- How much of it the player has had, under the nose
	const FLinearColor Mine = M.MyHits * 3 >= M.MyNeed * 2 ? Alarm : M.MyHits > 0 ? Orange : Mint;
	const float One = 220.f / FMath::Max(1, M.MyNeed);
	for (int32 I = 0; I < M.MyNeed; ++I)
	{
		Box(Middle - 110.f + I * One, 800.f, One - 3.f, 8.f, I < M.MyNeed - M.MyHits ? Mine : Fade(Paper, 0.2f));
	}
	Write(FString::Printf(TEXT("ESTIMATED DAMAGE %d%%"), 100 * M.MyHits / FMath::Max(1, M.MyNeed)), Middle, 812.f, 18.f, Mine, EAlign::Centre);
	DrawPlan(Middle - 176.f, 806.f, 44.f, M.MyParts, M.MyLast, HurtAge, M.MyNeed);
	if (HurtAge < 0.5f)
	{
		const float Light = 0.32f * FMath::Square(1.f - HurtAge / 0.5f);
		for (int32 I = 0; I < 10; ++I)
		{
			const float A = Light * FMath::Square(1.f - I / 10.f);
			Box(I * 16.f, 0.f, 16.f, 1080.f, Fade(Orange, A));
			Box(Wide - (I + 1) * 16.f, 0.f, 16.f, 1080.f, Fade(Orange, A));
		}
	}
	if (M.bOut)
	{
		Write(TEXT("DESTROYED"), Middle, 300.f, 84.f, Alarm, EAlign::Centre, true);
		Write(TEXT("On paper. Weapons safe. Clear the area and watch the rest."), Middle, 388.f, 25.f, Paper, EAlign::Centre);
	}
}

void APilotHUD::DrawRadio(const fp::Mission& M)
{
	if (M.Saying < 0)
	{
		return;
	}
	const fp::Line& L = M.Lines[M.Saying];
	const float Light = fp::Smooth(0.f, 0.15f, M.SaidFor);
	constexpr float X = 70.f;
	constexpr float Y = 868.f;
	constexpr float W = 620.f;
	Box(X - 20.f, Y - 14.f, W + 40.f, 150.f, Fade(Ink, 0.62f * Light));
	Box(X - 20.f, Y - 14.f, 3.f, 150.f, Fade(Orange, Light));
	Write(Style::ToFString(L.Who), X, Y - 6.f, 24.f, Fade(Orange, Light), EAlign::Left, true);
	DrawTalking(X + W - 90.f, Y + 8.f, Light);
	WriteLong(Style::ToFString(L.Text), X, Y + 30.f, W, 24.f, Fade(Paper, Light));
}

void APilotHUD::DrawDamage(const fp::Mission& M)
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	CrashAge += Dt;
	if (CrashAge < 0.7f)
	{
		const float Light = FMath::Clamp(0.25f + CrashHard, 0.3f, 0.8f) * FMath::Square(1.f - CrashAge / 0.7f);
		for (int32 I = 0; I < 14; ++I)
		{
			const float A = Light * FMath::Square(1.f - I / 14.f);
			Box(I * 18.f, 0.f, 18.f, 1080.f, Fade(Alarm, A));
			Box(Wide - (I + 1) * 18.f, 0.f, 18.f, 1080.f, Fade(Alarm, A));
		}
	}
	const fp::Damage& State = M.MyState;
	if (!State.bHurt())
	{
		return;
	}
	constexpr float X = 62.f;
	constexpr float Y = 546.f;
	constexpr float W = 268.f;
	int32 Broken = 0;
	for (const float One : State.Works)
	{
		Broken += One < 1.f ? 1 : 0;
	}
	const bool bAir = M.Works(fp::Device::Life);
	const float Tall = 42.f + (Broken > 0 ? 38.f * Broken : 28.f) + (bAir ? 0.f : 40.f) + 74.f;
	const float Now_ = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float Beat = 0.6f + 0.4f * FMath::Sin(Now_ * 9.f);
	Box(X - 14.f, Y - 10.f, W + 28.f, Tall, Fade(Ink, 0.62f));
	Box(X - 14.f, Y - 10.f, 3.f, Tall, Broken > 0 ? Alarm : Orange);
	Write(TEXT("DAMAGE CONTROL"), X, Y - 6.f, 26.f, Paper, EAlign::Left, true);
	float Row = Y + 28.f;
	if (!bAir)
	{
		Write(TEXT("AIR REMAINING"), X, Row + 5.f, 20.f, Fade(Alarm, Beat));
		Write(FString::Printf(TEXT("%d s"), FMath::Max(0, FMath::CeilToInt32(State.Air))), X + W, Row - 4.f, 34.f, Fade(Alarm, Beat), EAlign::Right, true);
		Row += 40.f;
	}
	if (Broken == 0)
	{
		Write(TEXT("All systems working"), X, Row, 20.f, Mint);
		Row += 28.f;
	}
	// In the order in which they are seen to. The first one is being worked on, and the rest wait
	int32 Waiting = 0;
	for (int32 I = 0; I < fp::DeviceCount; ++I)
	{
		const float Is = State.Works[I];
		if (Is >= 1.f)
		{
			continue;
		}
		const bool bWorks = Is >= M.Rules_.Dead;
		const bool bNow = State.Mending == I;
		const FLinearColor Tint = !bWorks ? Alarm : Is < 0.75f ? Orange : Mint;
		Write(NameOf(I), X, Row, 20.f, bNow ? Paper : Fade(Paper, 0.75f));
		const FString How = bNow ? FString::Printf(TEXT("Repairing %d s"), FMath::CeilToInt32((1.f - Is) * M.Rules_.Takes[I])) : Waiting == 0 ? FString(TEXT("Assessing")) : FString::Printf(TEXT("Queue %d"), Waiting);
		Write(bWorks ? How : bNow ? How : TEXT("OFFLINE  ") + How, X + W, Row, 18.f, bNow ? Ice : bWorks ? Fade(Paper, 0.6f) : Alarm, EAlign::Right);
		Box(X, Row + 25.f, W, 5.f, Fade(Paper, 0.18f));
		Box(X, Row + 25.f, W * Is, 5.f, bNow ? Fade(Tint, 0.7f + 0.3f * Beat) : Tint);
		// Where it begins to work again
		Box(X + W * M.Rules_.Dead, Row + 23.f, 2.f, 9.f, Fade(Paper, 0.55f));
		++Waiting;
		Row += 38.f;
	}
	// ---- The armour, side by side, and it stays like that
	Write(TEXT("ARMOUR"), X, Row + 2.f, 18.f, Fade(Paper, 0.8f));
	Write(TEXT("No repair in flight"), X + W, Row + 2.f, 17.f, Fade(Paper, 0.5f), EAlign::Right);
	static const TCHAR* const Sides[] = {TEXT("Nose"), TEXT("Tail"), TEXT("Port"), TEXT("Stbd"), TEXT("Belly")};
	constexpr float Cell = W / 5.f;
	for (int32 I = 0; I < fp::PartCount; ++I)
	{
		const float Left = State.Armour[I];
		const FLinearColor Tint = Left < 0.05f ? Alarm : Left < 0.6f ? Orange : Mint;
		Box(X + I * Cell, Row + 27.f, Cell - 5.f, 7.f, Fade(Paper, 0.18f));
		Box(X + I * Cell, Row + 27.f, (Cell - 5.f) * Left, 7.f, Tint);
		Write(Sides[I], X + I * Cell, Row + 36.f, 16.f, Left < 0.05f ? Alarm : Fade(Paper, 0.7f));
	}
}

void APilotHUD::DrawLost(const fp::Mission& M)
{
	const float Middle = Wide * 0.5f;
	if (M.Dead < 0.35f)
	{
		Box(0.f, 0.f, Wide, 1080.f, FLinearColor(1.f, 0.86f, 0.70f, FMath::Square(1.f - M.Dead / 0.35f)));
	}
	const float Light = fp::Smooth(0.9f, 1.6f, M.Dead);
	Write(TEXT("SHIP DESTROYED"), Middle, 150.f, 84.f, Fade(Alarm, Light), EAlign::Centre, true);
	Write(M.bNoAir ? FString(TEXT("Life support failed")) : M.DeadBy.empty() ? FString(TEXT("Alpha Four is down")) : FString::Printf(TEXT("Collision.  %s.  %d m/s"), *Style::ToFString(M.DeadBy), FMath::RoundToInt32(M.DeadSpeed)), Middle, 240.f, 28.f, Fade(Paper, Light), EAlign::Centre);
	Box(0.f, 0.f, Wide, 1080.f, Fade(FLinearColor::Black, fp::Smooth(6.0f, 7.0f, M.Dead)));
}

void APilotHUD::DrawGoal(const fp::Mission& M)
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	if (M.Now != GoalWas)
	{
		GoalWas = M.Now;
		GoalAge = 0.f;
	}
	GoalAge += Dt;
	DoneAge += Dt;
	const float Middle = Wide * 0.5f;
	if (const fp::Step* S = M.Doing(); S && !S->Goal.empty() && !M.bFailed)
	{
		const float Light = fp::Smooth(0.5f, 1.f, GoalAge);
		const FString Text = Style::ToFString(S->Goal);
		const float W = WidthOf(Text, 30.f) + 56.f;
		Box(Middle - W * 0.5f, 56.f, W, 48.f, Fade(Ink, 0.55f * Light));
		Box(Middle - W * 0.5f, 56.f, 3.f, 48.f, Fade(Orange, Light));
		Write(Text, Middle + 4.f, 62.f, 30.f, Fade(Paper, Light), EAlign::Centre);
	}
	// Only the keys, and only while somebody is new to them
	const fp::Step* Now = M.Doing();
	const TCHAR* const Keys = !Now ? TEXT("") : Now->Kind == "Form" ? TEXT("Mouse steers.  W and S throttle.  Q and E roll.  A and D sideways.  Shift burner.")
		: TEXT("");
	if (*Keys)
	{
		Write(Keys, Middle, 112.f, 25.f, Fade(Paper, 0.9f * fp::Smooth(0.7f, 1.2f, GoalAge)), EAlign::Centre);
	}
	if (ScrapeAge < 1.6f)
	{
		Write(TEXT("HULL CONTACT"), Middle, 700.f, 30.f, Fade(Alarm, 1.f - ScrapeAge / 1.6f), EAlign::Centre);
	}
	ScrapeAge += Dt;
}

void APilotHUD::DrawFlying(const APointGameMode& Game)
{
	const fp::Mission& M = *Game.GetMission();
	// Out of the dark, and the light as it goes through
	const float Began = FMath::Min(M.Clock, M.Cross);
	if (Began < 2.2f)
	{
		Box(0.f, 0.f, Wide, 1080.f, Fade(FLinearColor::Black, 1.f - fp::Smooth(0.3f, 2.2f, Began)));
	}
	if (const float White = fp::Gate::Blank(M.Cross); White > 0.003f)
	{
		Box(0.f, 0.f, Wide, 1080.f, FLinearColor(0.55f, 0.80f, 1.f, White));
	}
	// Where this is
	const float Named = M.Cross < 900.f ? fp::Smooth(10.6f, 11.3f, M.Cross) * (1.f - fp::Smooth(16.2f, 17.4f, M.Cross)) : fp::Smooth(1.6f, 2.4f, M.Clock) * (1.f - fp::Smooth(6.0f, 7.0f, M.Clock));
	if (Named > 0.f)
	{
		Box(64.f, 700.f, 3.f, 122.f, Fade(Orange, Named));
		Write(Style::ToFString(M.System).ToUpper() + TEXT(" SYSTEM"), 84.f, 690.f, 84.f, Fade(Paper, Named), EAlign::Left, true);
		Write(Style::ToFString(M.Arrived), 86.f, 782.f, 28.f, Fade(Paper, 0.85f * Named));
	}
	if ((M.Cross > 1.5f && M.Cross < fp::Mission::Crossing - 1.f) || (M.Watching() && M.Clock > 1.5f))
	{
		Write(TEXT("Space  skip"), Wide - 40.f, 1036.f, 19.f, Fade(Paper, 0.45f), EAlign::Right);
	}
	if (M.Dead >= 0.f)
	{
		DrawLost(M);
	}
	else if (M.HasStick())
	{
		// Nothing outside has a name without the radar
		if (M.Works(fp::Device::Radar))
		{
			DrawWaypoints(M);
			DrawThings(M);
			DrawTarget(M);
		}
		DrawArms(M);
		DrawTargeting(Game, M);
		DrawOwn(Game, M);
		DrawAim(Game, M);
		DrawGauges(M);
		DrawWing(M);
		DrawDamage(M);
		DrawWarning(M);
		DrawGoal(M);
		DrawScore(M);
		DrawStrike(M);
		DrawNotice(M);
	}
	else if (M.bAboard && !M.Watching())
	{
		const float Middle = Wide * 0.5f;
		Write(M.Thrown >= 0.f ? FString(TEXT("LAUNCHING")) : FString::Printf(TEXT("BAY %02d.  STAND BY"), M.MyBay), Middle, 150.f, 40.f, M.Thrown >= 0.f ? Mint : Orange, EAlign::Centre, true);
		Write(M.Thrown >= 0.f ? TEXT("Deck control is flying you out.  You get the ship outside the door") : TEXT("Deck control has your ship.   Ctrl  look round"), Middle, 198.f, 22.f, Fade(Paper, 0.8f), EAlign::Centre);
	}
	DrawRadio(M);
	DrawSpeaker(M);
}

// ---- Menus ----------------------------------------------------------------------------------

void APilotHUD::DrawRows(const APointGameMode& Game, float X, float Y, float W)
{
	const TArray<FPointRow> All = Game.GetRows();
	for (int32 I = 0; I < All.Num(); ++I)
	{
		const float Top = Y + I * 50.f;
		const bool bOn = I == Game.GetSelected();
		Rows.Add(FBox2D(FVector2D(X * U, Top * U), FVector2D((X + W) * U, (Top + 46.f) * U)));
		if (bOn)
		{
			Box(X - 18.f, Top, W + 18.f, 46.f, Fade(Ink, 0.55f));
			Box(X - 18.f, Top, 4.f, 46.f, Orange);
		}
		Write(All[I].Text, X, Top + 6.f, 30.f, bOn ? Paper : Fade(Paper, 0.66f));
		if (!All[I].Value.IsEmpty())
		{
			Write(bOn ? TEXT("<  ") + All[I].Value + TEXT("  >") : All[I].Value, X + W - 16.f, Top + 9.f, 25.f, bOn ? Orange : Fade(Paper, 0.66f), EAlign::Right);
		}
	}
}

void APilotHUD::DrawTitle(const APointGameMode& Game)
{
	DrawShade(0.f, 1100.f, 0.88f);
	Write(TEXT("FIFTH"), 116.f, 96.f, 190.f, Paper, EAlign::Left, true);
	Write(TEXT("POINT"), 116.f, 246.f, 190.f, Orange, EAlign::Left, true);
	Write(TEXT("Sol system. Saturn."), 122.f, 452.f, 25.f, Fade(Paper, 0.8f));
	DrawRows(Game, 122.f, 512.f, 470.f);
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	Write(TEXT("v") + Version, Wide - 40.f, 1036.f, 19.f, Fade(Paper, 0.6f), EAlign::Right);
}

void APilotHUD::DrawShips(const APointGameMode& Game)
{
	DrawShade(0.f, 1000.f, 0.85f);
	const fp::Tuning& Tune = *Game.GetTuning();
	const std::string Ship(TCHAR_TO_UTF8(*Game.GetShip()));
	const auto Text = [&](const char* Key) { return Style::ToFString(Tune.Text("Ships", Ship, Key)); };
	Write(Text("Class"), 120.f, 190.f, 26.f, Orange);
	Write(Text("Title").ToUpper(), 116.f, 216.f, 104.f, Paper, EAlign::Left, true);
	TArray<FString> Facts;
	Text("Facts").ParseIntoArray(Facts, TEXT("|"));
	float Y = 356.f;
	for (const FString& Fact : Facts)
	{
		Box(121.f, Y + 13.f, 10.f, 3.f, Orange);
		Write(Fact.TrimStartAndEnd(), 146.f, Y, 25.f, Paper);
		Y += 38.f;
	}
	Y = WriteLong(Text("About"), 120.f, Y + 20.f, 540.f, 25.f, Fade(Paper, 0.8f)) + 26.f;
	// Beside the trainer, to the same scale
	const float Long = Tune.Number("Ships", Ship, "Long");
	const float Trainer = Tune.Number("Ships", "Chiron", "Long");
	const float Most = FMath::Max(Long, Trainer);
	constexpr float Bar = 540.f;
	Box(122.f, Y, Bar * Long / Most, 7.f, Fade(Ice, 0.9f));
	if (Ship != "Chiron")
	{
		const float Tiny = FMath::Max(2.f, Bar * Trainer / Most);
		Box(122.f, Y + 15.f, Tiny, 7.f, Orange);
		Write(TEXT("your trainer"), 122.f + Tiny + 9.f, Y + 7.f, 18.f, Orange);
	}
	DrawRows(Game, 122.f, 840.f, 470.f);
}

void APilotHUD::DrawMap(const APointGameMode& Game)
{
	Star = -1;
	Box(0.f, 0.f, Wide, 1080.f, FLinearColor(0.002f, 0.003f, 0.006f, 0.965f));
	const fp::Chart& Chart = Game.GetChart();
	const fp::Watcher& Eye = Game.GetWatcher();
	const int32 Count = static_cast<int32>(Chart.All.size());
	if (Count == 0)
	{
		DrawRows(Game, 122.f, 900.f, 470.f);
		return;
	}
	const int32 Picked = FMath::Clamp(Game.GetPicked(), 0, Count - 1);
	// The words are on the left, so the middle of the map is a little to the right
	const float Cx = Wide * 0.5f + 190.f;
	constexpr float Cy = 540.f;
	const auto On = [&](const fp::V3& P, FVector2D& Out, float& Deep) {
		float Right = 0.f;
		float Up = 0.f;
		const bool bSeen = Eye.Sees(P, Right, Up, Deep);
		Out = FVector2D(Cx + Right * 540.f, Cy - Up * 540.f);
		return bSeen;
	};
	const auto Join = [&](const fp::V3& A, const fp::V3& B, const FLinearColor& Tint, float Thick) {
		FVector2D P;
		FVector2D Q;
		float D = 0.f;
		if (On(A, P, D) && On(B, Q, D))
		{
			Stroke(static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(Q.X), static_cast<float>(Q.Y), Tint, Thick);
		}
	};
	// Rings in the plane of the galaxy, every ten light years from the Sun
	for (int32 Ring = 1; Ring <= 5; ++Ring)
	{
		constexpr int32 Bits = 72;
		for (int32 I = 0; I < Bits; ++I)
		{
			const float A = 2.f * UE_PI * I / Bits;
			const float B = 2.f * UE_PI * (I + 1) / Bits;
			const float R = 10.f * Ring;
			Join({R * FMath::Cos(A), R * FMath::Sin(A), 0.f}, {R * FMath::Cos(B), R * FMath::Sin(B), 0.f}, Fade(Ice, Ring == 5 ? 0.20f : 0.10f), 1.f);
		}
		FVector2D At;
		float Deep = 0.f;
		if (On({0.f, 10.f * Ring, 0.f}, At, Deep))
		{
			Write(FString::Printf(TEXT("%d ly"), 10 * Ring), static_cast<float>(At.X), static_cast<float>(At.Y), 14.f, Fade(Ice, 0.45f), EAlign::Centre);
		}
	}
	// Whose space it is, as far as anybody knows by this mission: light round each system, and along what joins two of the same side
	const int32 Mission = Game.GetFleet() + 1;
	using ESide = fp::System::Sides;
	TArray<ESide> Whose;
	for (int32 I = 0; I < Count; ++I)
	{
		Whose.Add(Chart.Known(I, Mission));
	}
	const FLinearColor Green(0.10f, 0.85f, 0.32f, 1.f);
	UTexture2D* const Cloud = Style::Picture(TEXT("Glow"));
	const auto Claim = [&](const fp::V3& Where, float Years, const FLinearColor& Tint, float Much) {
		FVector2D At;
		float Deep = 0.f;
		if (Cloud && On(Where, At, Deep) && Deep > 1.f)
		{
			const float R = FMath::Clamp(Years / Deep * 2.1f * 540.f, 6.f, 900.f);
			DrawTexture(Cloud, (static_cast<float>(At.X) - R) * U, (static_cast<float>(At.Y) - R) * U, 2.f * R * U, 2.f * R * U, 0.f, 0.f, 1.f, 1.f, Tint * Much, BLEND_Additive);
		}
	};
	for (int32 I = 0; I < Count; ++I)
	{
		if (Whose[I] == ESide::UTA)
		{
			Claim(Chart.All[I].At, 9.5f, Green, 0.16f);
		}
		else if (Whose[I] == ESide::Kral)
		{
			Claim(Chart.All[I].At, 8.f, Alarm, 0.30f + 0.06f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.7f));
		}
	}
	// What can be crossed between, and on top of that the way to whatever is picked
	const std::vector<int> Way = Chart.Route(0, Picked);
	for (const fp::Link& L : Chart.Lines)
	{
		const bool bHere = L.A == Picked || L.B == Picked;
		const bool bOurs = Whose[L.A] == ESide::UTA && Whose[L.B] == ESide::UTA;
		const bool bFront = (Whose[L.A] == ESide::Kral && Whose[L.B] == ESide::UTA) || (Whose[L.B] == ESide::Kral && Whose[L.A] == ESide::UTA);
		if (bOurs)
		{
			Claim((Chart.All[L.A].At + Chart.All[L.B].At) * 0.5f, 6.5f, Green, 0.08f);
		}
		Join(Chart.All[L.A].At, Chart.All[L.B].At, bHere ? Fade(Paper, 0.8f) : bFront ? Fade(Alarm, 0.8f) : bOurs ? Fade(Green, 0.6f) : Fade(Ice, 0.16f), bHere || bFront || bOurs ? 2.f : 1.2f);
	}
	// ---- The fleet: where it has been, which is solid, and where it is going, which is not
	int32 FleetAt = -1;
	int32 FleetTo = -1;
	Game.GetFleetAt(FleetAt, FleetTo);
	const std::vector<int> Been = Chart.Route(0, FleetAt);
	const std::vector<int> Ahead = Chart.Route(FleetAt, FleetTo);
	const float Clock = GetWorld()->GetTimeSeconds();
	for (size_t I = 1; I < Been.size(); ++I)
	{
		Join(Chart.All[Been[I - 1]].At, Chart.All[Been[I]].At, Orange, 4.f);
	}
	for (size_t I = 1; I < Ahead.size(); ++I)
	{
		const fp::V3 A = Chart.All[Ahead[I - 1]].At;
		const fp::V3 B = Chart.All[Ahead[I]].At;
		constexpr int32 Dashes = 14;
		for (int32 K = 0; K < Dashes; ++K)
		{
			const float From = (K + FMath::Frac(Clock * 0.6f)) / Dashes;
			Join(fp::Lerp(A, B, FMath::Min(1.f, From)), fp::Lerp(A, B, FMath::Min(1.f, From + 0.5f / Dashes)), Orange, 2.5f);
		}
	}
	// The way to whatever has been picked, if that is not the fleet's own
	if (Picked != FleetAt && Picked != FleetTo)
	{
		for (size_t I = 1; I < Way.size(); ++I)
		{
			Join(Chart.All[Way[I - 1]].At, Chart.All[Way[I]].At, Fade(Paper, 0.85f), 2.5f);
		}
	}
	// The stars
	FVector2D Cursor(-1.0, -1.0);
	if (const APilotController* Player = Cast<APilotController>(GetOwningPlayerController()))
	{
		Cursor = Player->Cursor() / U;
	}
	struct FSeen
	{
		int32 Which;
		FVector2D At;
		float Deep;
	};
	TArray<FSeen> Shown;
	UTexture2D* const Soft = Style::Picture(TEXT("Glow"));
	double Nearest = 16.0;
	for (int32 I = 0; I < Count; ++I)
	{
		const fp::System& S = Chart.All[I];
		FSeen One{I, FVector2D::ZeroVector, 0.f};
		if (!On(S.At, One.At, One.Deep) || One.At.X < -50.0 || One.At.X > Wide + 50.f || One.At.Y < -50.0 || One.At.Y > 1130.0)
		{
			continue;
		}
		const bool bGate = S.Gate != fp::System::Gates::None;
		const fp::V3 C = fp::StarColour(S.Colour);
		const float Close = FMath::Clamp(70.f / One.Deep, 0.4f, 4.f);
		const float Size = FMath::Clamp(26.f - 1.25f * S.Bright, 7.f, 30.f) * FMath::Sqrt(Close) * (bGate ? 1.5f : 0.85f);
		const float Light = (bGate ? 1.f : 0.42f) * FMath::Clamp(Close, 0.5f, 1.2f);
		const float X = static_cast<float>(One.At.X);
		const float Y = static_cast<float>(One.At.Y);
		if (Soft)
		{
			DrawTexture(Soft, (X - Size) * U, (Y - Size) * U, Size * 2.f * U, Size * 2.f * U, 0.f, 0.f, 1.f, 1.f, FLinearColor(C.X * Light, C.Y * Light, C.Z * Light, 1.f), BLEND_Additive);
		}
		const float Dot = bGate ? 3.f : 1.6f;
		Box(X - Dot * 0.5f, Y - Dot * 0.5f, Dot, Dot, FLinearColor(C.X, C.Y, C.Z, bGate ? 1.f : 0.7f));
		if (S.Gate == fp::System::Gates::Giant)
		{
			// A planet with a ring
			Stroke(X - 11.f, Y + 4.f, X + 11.f, Y - 4.f, Fade(Orange, 0.9f), 1.6f);
		}
		if (bGate || I == Picked)
		{
			Shown.Add(One);
		}
		if (const double Off = FVector2D::Distance(One.At, Cursor); Off < Nearest && RowAt(Cursor * U) < 0 && Cursor.X > 640.0)
		{
			Nearest = Off;
			Star = I;
		}
	}
	// Names, for as many as there is room for: what matters most first
	const auto Matters = [&](int32 I) {
		const fp::System& S = Chart.All[I];
		const bool bNext = std::find(S.Links.begin(), S.Links.end(), Picked) != S.Links.end();
		const bool bOnWay = std::find(Way.begin(), Way.end(), I) != Way.end();
		return I == Picked || I == Star ? 0 : I == 0 || I == FleetAt || I == FleetTo ? 1 : bOnWay || Whose[I] != ESide::Nobody ? 2 : bNext ? 3 : S.bNamed ? 4 : 5;
	};
	Shown.Sort([&](const FSeen& A, const FSeen& B) {
		const int32 Ma = Matters(A.Which);
		const int32 Mb = Matters(B.Which);
		return Ma != Mb ? Ma < Mb : A.Deep < B.Deep;
	});
	TArray<FBox2D> Taken;
	for (const FSeen& One : Shown)
	{
		const int32 How = Matters(One.Which);
		if (How == 5 && One.Deep > 42.f)
		{
			continue;
		}
		const FString Name = Style::ToFString(Chart.All[One.Which].Name);
		const float Tall = How <= 1 ? 23.f : How <= 3 ? 19.f : 16.f;
		const FVector2D Low(One.At.X + 12.0, One.At.Y - Tall * 0.5);
		const FBox2D Room(Low, Low + FVector2D(WidthOf(Name, Tall), Tall));
		if (How > 1 && Taken.ContainsByPredicate([&Room](const FBox2D& Other) { return Other.Intersect(Room); }))
		{
			continue;
		}
		Taken.Add(Room);
		Write(Name, static_cast<float>(Low.X), static_cast<float>(Low.Y), Tall, How == 0 ? Paper : Whose[One.Which] == ESide::Kral ? Alarm : How == 2 ? FLinearColor(0.55f, 0.95f, 0.66f, 0.95f) : Fade(Paper, How == 1 ? 0.95f : How == 3 ? 0.85f : 0.5f));
	}
	FVector2D Mark;
	float Deep = 0.f;
	if (FleetAt >= 0 && On(Chart.All[FleetAt].At, Mark, Deep))
	{
		// The Warthog, where she is
		const float X = static_cast<float>(Mark.X);
		const float Y = static_cast<float>(Mark.Y);
		const float R = 24.f + FMath::Frac(Clock * 0.5f) * 26.f;
		DrawRing(X, Y, R, Fade(Orange, 1.f - (R - 24.f) / 26.f), 2.f, 1.f, 30);
		Stroke(X, Y - 46.f, X - 10.f, Y - 62.f, Orange, 3.f);
		Stroke(X, Y - 46.f, X + 10.f, Y - 62.f, Orange, 3.f);
		Write(TEXT("UTA WARTHOG"), X, Y - 88.f, 21.f, Orange, EAlign::Centre, true);
	}
	if (On(Chart.All[Picked].At, Mark, Deep))
	{
		const float X = static_cast<float>(Mark.X);
		const float Y = static_cast<float>(Mark.Y);
		for (int32 I = 0; I < 24; ++I)
		{
			const float A = 2.f * UE_PI * I / 24;
			const float B = 2.f * UE_PI * (I + 1) / 24;
			Stroke(X + 18.f * FMath::Cos(A), Y + 18.f * FMath::Sin(A), X + 18.f * FMath::Cos(B), Y + 18.f * FMath::Sin(B), Orange, 2.f);
		}
	}
	// ---- The words
	DrawShade(0.f, 760.f, 0.92f);
	const fp::System& S = Chart.All[Picked];
	Write(TEXT("Star map   50 light years from the Sun"), 120.f, 62.f, 24.f, Orange);
	WriteLong(Style::ToFString(S.Name).ToUpper(), 118.f, 90.f, 560.f, 60.f, Paper);
	const ESide Held = Whose[Picked];
	Box(122.f, 161.f, 10.f, 18.f, Held == ESide::UTA ? Green : Held == ESide::Kral ? Alarm : Fade(Paper, 0.4f));
	Write(Held == ESide::UTA ? TEXT("United Terran Alliance") : Held == ESide::Kral ? TEXT("Kral contact") : TEXT("Nobody's"), 142.f, 157.f, 23.f, Held == ESide::UTA ? Green : Held == ESide::Kral ? Alarm : Fade(Paper, 0.7f));
	float Y = 190.f;
	Write(Picked == 0 ? FString(TEXT("Home. Earth is the third planet")) : FString::Printf(TEXT("%.1f light years from the Sun"), S.Far), 122.f, Y, 25.f, Paper);
	Write(FString::Printf(TEXT("%s   type %s"), S.Stars > 2 ? *FString::Printf(TEXT("%d stars"), S.Stars) : S.Stars == 2 ? TEXT("Two stars") : TEXT("One star"), *Style::ToFString(S.Kind)), 122.f, Y + 30.f, 21.f, Fade(Paper, 0.75f));
	Y += 66.f;
	if (Held != ESide::Nobody)
	{
		if (!S.About.empty())
		{
			Y = WriteLong(Style::ToFString(S.About), 122.f, Y, 510.f, 22.f, Fade(Paper, 0.9f)) + 8.f;
		}
		for (const std::string& Place : S.Places)
		{
			Box(123.f, Y + 11.f, 8.f, 3.f, Green);
			Y = WriteLong(Style::ToFString(Place), 142.f, Y, 490.f, 21.f, Fade(Paper, 0.85f)) + 2.f;
		}
		Y += 12.f;
	}
	const FString Between = Style::ToFString(S.Between);
	const FString Point = Picked == 0 ? FString(TEXT("Jump point: the Lagrange point between the Sun and Saturn."))
		: S.Gate == fp::System::Gates::Pair ? FString(TEXT("Jump point: the Lagrange point between ")) + Between + TEXT(".")
		: S.Gate == fp::System::Gates::Giant ? FString(TEXT("Jump point: the Lagrange point between the star and its giant planet, ")) + Between + TEXT(".")
		: FString(TEXT("No jump point. One star, and no giant planet that anybody knows of."));
	Y = WriteLong(Point, 122.f, Y, 510.f, 24.f, Fade(Paper, 0.9f)) + 20.f;
	if (!S.Links.empty())
	{
		Write(TEXT("Lagrange point connections"), 122.f, Y, 22.f, Orange);
		Y += 29.f;
		for (const int32 To : S.Links)
		{
			Write(Style::ToFString(Chart.All[To].Name), 122.f, Y, 21.f, Whose[To] == ESide::UTA ? Green : Whose[To] == ESide::Kral ? Alarm : Paper);
			Write(FString::Printf(TEXT("%.1f ly"), (Chart.All[To].At - S.At).Length()), 560.f, Y, 21.f, Fade(Paper, 0.75f), EAlign::Right);
			Y += 25.f;
		}
		Y += 12.f;
	}
	if (Way.size() > 1)
	{
		const int32 Jumps = static_cast<int32>(Way.size()) - 1;
		Write(Jumps == 1 ? FString(TEXT("One jump from Sol")) : FString::Printf(TEXT("%d jumps from Sol"), Jumps), 122.f, Y, 22.f, Orange);
		FString Names;
		for (size_t I = 0; I < Way.size(); ++I)
		{
			Names += (I > 0 ? TEXT(",  ") : TEXT("")) + Style::ToFString(Chart.All[Way[I]].Name);
		}
		WriteLong(Names, 122.f, Y + 27.f, 510.f, 19.f, Fade(Paper, 0.8f));
	}
	else if (Picked != 0 && S.Gate != fp::System::Gates::None)
	{
		Write(TEXT("Nobody has found a way there from Sol"), 122.f, Y, 22.f, Orange);
	}
	DrawRows(Game, 122.f, 890.f, 470.f);
	DrawSearch(Game);
	// What the colours mean
	float Key = Wide - 40.f;
	for (const TPair<FString, FLinearColor>& One : {TPair<FString, FLinearColor>(TEXT("Kral contact"), Alarm), TPair<FString, FLinearColor>(TEXT("UTA space"), Green), TPair<FString, FLinearColor>(TEXT("The fleet's route"), Orange)})
	{
		Write(One.Key, Key, 1000.f, 20.f, Fade(Paper, 0.85f), EAlign::Right);
		Key -= WidthOf(One.Key, 20.f) + 24.f;
		Box(Key, 1004.f, 14.f, 14.f, One.Value);
		Key -= 28.f;
	}
	Write(TEXT("Type to search    Drag to turn    Wheel to zoom    Click a star"), Wide - 40.f, 1036.f, 19.f, Fade(Paper, 0.6f), EAlign::Right);
}

void APilotHUD::DrawSearch(const APointGameMode& Game)
{
	const fp::Chart& Chart = Game.GetChart();
	const FString& For = Game.GetSearch();
	constexpr float W = 460.f;
	const float X = Wide - W - 40.f;
	constexpr float Y = 40.f;
	const bool bCaret = FMath::Frac(GetWorld()->GetTimeSeconds() * 1.4f) < 0.55f;
	Box(X, Y, W, 46.f, FLinearColor(0.01f, 0.02f, 0.03f, 0.95f));
	Box(X, Y + 44.f, W, 2.f, For.IsEmpty() ? Fade(Ice, 0.5f) : Orange);
	DrawRing(X + 23.f, Y + 20.f, 8.f, Fade(Paper, 0.8f), 2.f, 1.f, 18);
	Stroke(X + 29.f, Y + 26.f, X + 36.f, Y + 33.f, Fade(Paper, 0.8f), 2.5f);
	if (For.IsEmpty())
	{
		Write(TEXT("Search: type the name of a system or a planet"), X + 48.f, Y + 11.f, 22.f, Fade(Paper, 0.55f));
		return;
	}
	Write(For + (bCaret ? TEXT("_") : TEXT("")), X + 48.f, Y + 7.f, 28.f, Paper);
	const TArray<int32>& Matches = Game.GetMatches();
	float At = Y + 52.f;
	if (Matches.IsEmpty())
	{
		Box(X, At, W, 38.f, Fade(Ink, 0.9f));
		Write(TEXT("Nothing by that name within 50 light years"), X + 16.f, At + 7.f, 21.f, Fade(Paper, 0.7f));
		return;
	}
	for (int32 I = 0; I < Matches.Num(); ++I)
	{
		const fp::System& S = Chart.All[Matches[I]];
		const fp::System::Sides Side = Chart.Known(Matches[I], Game.GetFleet() + 1);
		const bool bOn = I == Game.GetMatch();
		Found.Add(FBox2D(FVector2D(X * U, At * U), FVector2D((X + W) * U, (At + 36.f) * U)));
		Box(X, At, W, 35.f, bOn ? FLinearColor(0.06f, 0.05f, 0.03f, 0.96f) : Fade(Ink, 0.9f));
		Box(X, At, 4.f, 35.f, Side == fp::System::Sides::UTA ? Mint : Side == fp::System::Sides::Kral ? Alarm : Fade(Paper, 0.3f));
		Write(Style::ToFString(S.Name), X + 16.f, At + 5.f, 23.f, bOn ? Paper : Fade(Paper, 0.75f));
		Write(S.Gate == fp::System::Gates::None ? FString(TEXT("no jump point")) : S.Jumps == 0 ? FString(TEXT("home")) : S.Jumps < 0 ? FString(TEXT("no way there")) : FString::Printf(TEXT("%d jump%s"), S.Jumps, S.Jumps == 1 ? TEXT("") : TEXT("s")), X + W - 14.f, At + 7.f, 20.f, Fade(Paper, 0.6f), EAlign::Right);
		At += 36.f;
	}
	Write(TEXT("Enter or click to go there    Esc to clear"), X + W, At + 6.f, 18.f, Fade(Paper, 0.6f), EAlign::Right);
}

void APilotHUD::DrawBriefing(const APointGameMode& Game)
{
	const fp::Mission& M = *Game.GetMission();
	const float Shown = Game.GetShown();
	const float Age = Game.GetPageAge();
	constexpr float Left = 90.f;
	constexpr float Reads = 660.f;
	const float X = 860.f;
	constexpr float Y = 118.f;
	const float W = Wide - X - 70.f;
	constexpr float H = 800.f;
	const fp::Page* P = Game.GetPage() < static_cast<int32>(M.Pages.size()) ? &M.Pages[Game.GetPage()] : nullptr;
	const FString Show = P ? Style::ToFString(P->Show) : FString();
	const bool bShip = Show.StartsWith(TEXT("Ship "));

	// ---- The board itself. A ship is really there, behind it, so that part of it is left open
	Box(0.f, 0.f, X, 1080.f, Fade(Ink, 0.93f));
	if (bShip)
	{
		Box(X, 0.f, Wide - X, Y, Fade(Ink, 0.93f));
		Box(X, Y + H, Wide - X, 1080.f - Y - H, Fade(Ink, 0.93f));
		Box(X + W, Y, 70.f, H, Fade(Ink, 0.93f));
	}
	else
	{
		Box(X, 0.f, Wide - X, 1080.f, Fade(Ink, 0.93f));
		Box(X, Y, W, H, FLinearColor(0.006f, 0.018f, 0.028f, 0.9f));
		for (float A = X + 50.f; A < X + W; A += 50.f)
		{
			Box(A, Y, 1.f, H, Fade(Ice, 0.05f));
		}
		for (float A = Y + 50.f; A < Y + H; A += 50.f)
		{
			Box(X, A, W, 1.f, Fade(Ice, 0.05f));
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Box(X, Y + (H - 2.f) * Side, W, 2.f, Fade(Ice, 0.45f));
		Box(X + (W - 2.f) * Side, Y, 2.f, H, Fade(Ice, 0.45f));
		Box(X - 4.f + (W - 26.f) * Side, Y - 4.f, 34.f, 5.f, Orange);
		Box(X - 4.f + (W - 26.f) * Side, Y + H - 1.f, 34.f, 5.f, Orange);
	}

	// ---- Who is talking
	Write(TEXT("MISSION BOARD"), Left, 72.f, 24.f, Fade(Paper, 0.6f));
	Write(FString::Printf(TEXT("Mission %d"), Game.GetNumber() + 1) + TEXT("   ") + Style::ToFString(M.System) + TEXT(" system"), Left, 118.f, 26.f, Orange);
	Write(Style::ToFString(M.Title).ToUpper(), Left - 4.f, 142.f, 96.f, Paper, EAlign::Left, true);
	if (P)
	{
		const float Light = fp::Smooth(0.f, 0.25f, Age);
		Box(Left, 296.f, 4.f, 66.f, Orange);
		Write(Style::ToFString(P->Said.Who), Left + 20.f, 288.f, 42.f, Paper, EAlign::Left, true);
		Write(Style::ToFString(P->Rank), Left + 20.f, 334.f, 23.f, Fade(Paper, 0.7f));
		DrawFace(Style::ToFString(P->Said.Who), Style::ToFString(P->Said.Id), Age, Left + Reads - 150.f, 238.f, 150.f, FMath::Max(0.35f, Light));
		WriteLong(Style::ToFString(P->Said.Text), Left, 396.f, Reads, 32.f, Fade(Paper, Light));
	}
	DrawRows(Game, Left + 6.f, 760.f, 470.f);

	// ---- What they are pointing at
	if (bShip)
	{
		const fp::Tuning& Tune = *Game.GetTuning();
		const std::string Ship(TCHAR_TO_UTF8(*Show.RightChop(5)));
		Write(Style::ToFString(Tune.Text("Ships", Ship, "Title")).ToUpper(), X + 28.f, Y + H - 118.f, 62.f, Paper, EAlign::Left, true);
		Write(Style::ToFString(Tune.Text("Ships", Ship, "Class")), X + 30.f, Y + H - 56.f, 25.f, Orange);
		TArray<FString> Facts;
		Style::ToFString(Tune.Text("Ships", Ship, "Facts")).ParseIntoArray(Facts, TEXT("|"));
		float At = Y + H - 40.f - 30.f * Facts.Num();
		for (const FString& Fact : Facts)
		{
			Write(Fact.TrimStartAndEnd(), X + W - 28.f, At, 23.f, Fade(Paper, 0.9f), EAlign::Right);
			At += 30.f;
		}
	}
	else if (Show == TEXT("Wing"))
	{
		DrawBoardWing(M, X, Y, W, H, Age);
	}
	else if (Show == TEXT("Stars"))
	{
		DrawBoardStars(Game, X, Y, W, H, Age);
	}
	else if (Show == TEXT("Path") || Show == TEXT("Fight"))
	{
		DrawBoardPath(M, Show == TEXT("Fight"), X, Y, W, H, Age);
	}
	const FLinearColor Dim = Fade(Paper, 0.7f * fp::Smooth(0.3f, 1.f, Shown));
	const TCHAR* const Keys[] = {TEXT("Mouse  steer"), TEXT("W S  throttle"), TEXT("Q E  roll"), TEXT("A D  sideways"), TEXT("Shift  burner"), TEXT("N  hold formation"), TEXT("Left mouse  lasers"), TEXT("Right mouse  missiles"), TEXT("T  nearest target"), TEXT("Y  next"), TEXT("Ctrl  look round"), TEXT("V  view")};
	float At = Left;
	for (const TCHAR* Key : Keys)
	{
		Write(Key, At, 1006.f, 23.f, Dim);
		At += WidthOf(Key, 23.f) + 28.f;
	}
}

void APilotHUD::DrawBoardWing(const fp::Mission& M, float X, float Y, float W, float H, float Age)
{
	Write(TEXT("FORMATION, FROM ABOVE"), X + 28.f, Y + 22.f, 24.f, Fade(Paper, 0.7f));
	const float Cx = X + W * 0.5f;
	const float Top = Y + 250.f;
	constexpr float Scale = 5.4f;
	const float Drift = 5.f * FMath::Sin(Age * 0.9f);
	const auto Dart = [&](float At, float Down, float Size, const FLinearColor& Tint) {
		Stroke(At, Down - Size * 1.4f, At + Size * 0.8f, Down + Size, Tint, 3.f);
		Stroke(At + Size * 0.8f, Down + Size, At, Down + Size * 0.5f, Tint, 3.f);
		Stroke(At, Down + Size * 0.5f, At - Size * 0.8f, Down + Size, Tint, 3.f);
		Stroke(At - Size * 0.8f, Down + Size, At, Down - Size * 1.4f, Tint, 3.f);
	};
	int32 Order = 0;
	for (const fp::Thing& T : M.Things)
	{
		if (T.Does != fp::Thing::Ways::Lead && T.Does != fp::Thing::Ways::Wing)
		{
			continue;
		}
		const float Light = fp::Smooth(0.2f + 0.35f * Order, 0.7f + 0.35f * Order, Age);
		const float At = Cx + T.Slot.Y * Scale;
		const float Down = Top - T.Slot.X * Scale + Drift;
		Dart(At, Down, 24.f, Fade(Mint, Light));
		Write(Style::ToFString(T.Name), At, Down + 32.f, 25.f, Fade(Paper, Light), EAlign::Centre);
		if (T.Does == fp::Thing::Ways::Lead)
		{
			Write(TEXT("Leads"), At, Down - 70.f, 23.f, Fade(Mint, Light), EAlign::Centre);
		}
		++Order;
	}
	const float Light = fp::Smooth(1.4f, 1.9f, Age);
	const float Down = Top + M.Behind * Scale + Drift;
	const float Beat = 0.7f + 0.3f * FMath::Sin(Age * 5.f);
	Dart(Cx, Down, 28.f, Fade(Orange, Light));
	DrawRing(Cx, Down, 62.f, Fade(Orange, Light * Beat), 2.f, fp::Smooth(1.5f, 2.6f, Age));
	Write(TEXT("Alpha Four"), Cx, Down + 72.f, 27.f, Fade(Paper, Light), EAlign::Centre);
	Write(TEXT("You"), Cx, Down + 100.f, 25.f, Fade(Orange, Light), EAlign::Centre);
	// How far back
	const float Side = Cx + 210.f;
	Stroke(Side, Top + Drift, Side, Down, Fade(Ice, 0.7f * Light), 2.f);
	Stroke(Side - 10.f, Top + Drift, Side + 10.f, Top + Drift, Fade(Ice, 0.7f * Light), 2.f);
	Stroke(Side - 10.f, Down, Side + 10.f, Down, Fade(Ice, 0.7f * Light), 2.f);
	Write(Metres(M.Behind), Side + 18.f, (Top + Down) * 0.5f - 12.f, 25.f, Fade(Ice, Light));
}

void APilotHUD::DrawBoardPath(const fp::Mission& M, bool bFight, float X, float Y, float W, float H, float Age)
{
	const fp::Track& Out = M.Path;
	if (Out.IsEmpty())
	{
		return;
	}
	const bool bLand = !bFight && !M.Down.IsEmpty();
	const int32 Beta = bFight ? M.Find("BetaOne") : -1;
	// Everything worth showing has to fit: the path, the ship, and the range
	FVector2D Low(1e9, 1e9);
	FVector2D High(-1e9, -1e9);
	const auto Take = [&](const fp::V3& P) {
		const FVector2D At(P.Y, P.X);
		Low = FVector2D(FMath::Min(Low.X, At.X), FMath::Min(Low.Y, At.Y));
		High = FVector2D(FMath::Max(High.X, At.X), FMath::Max(High.Y, At.Y));
	};
	for (float A = 0.f; A < Out.Length(); A += 60.f)
	{
		Take(Out.At(A).At);
	}
	const int32 Home = M.Find("Warthog");
	if (Home >= 0)
	{
		Take(M.Things[Home].Rest.At);
	}
	if (Beta >= 0)
	{
		Take(M.Things[Beta].Rest.At + fp::V3{0.f, 500.f, 0.f});
	}
	// Turned on its side when it is longer than it is wide, to fill the board
	const bool bTurn = ((High.Y - Low.Y) > (High.X - Low.X)) == (W > H);
	const FVector2D Size = bTurn ? FVector2D(High.Y - Low.Y, High.X - Low.X) : High - Low;
	const float Scale = FMath::Min((W - 170.f) / static_cast<float>(FMath::Max(1.0, Size.X)), (H - 240.f) / static_cast<float>(FMath::Max(1.0, Size.Y)));
	const FVector2D Middle = (Low + High) * 0.5;
	const auto On = [&](const fp::V3& P) {
		const float Across = static_cast<float>(P.Y - Middle.X) * Scale;
		const float Ahead = static_cast<float>(P.X - Middle.Y) * Scale;
		return bTurn ? FVector2D(X + W * 0.5f + Ahead, Y + H * 0.5f + 20.f + Across) : FVector2D(X + W * 0.5f + Across, Y + H * 0.5f + 20.f - Ahead);
	};
	const auto Line = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& Tint, float Thick) {
		Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(B.X), static_cast<float>(B.Y), Tint, Thick);
	};
	Write(Style::ToFString(M.System).ToUpper() + (bFight ? TEXT(".  ALPHA AGAINST BETA") : TEXT("")), X + 28.f, Y + 22.f, 24.f, Fade(Paper, 0.7f));

	// ---- Things that are there
	for (const fp::Thing& T : M.Things)
	{
		if (T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing || T.Does == fp::Thing::Ways::Parked)
		{
			continue;
		}
		const fp::Place P = T.Does == fp::Thing::Ways::Emerge ? T.Rest : T.Now;
		const FVector2D At = On(P.At);
		if (At.X < X + 30.f || At.X > X + W - 30.f || At.Y < Y + 50.f || At.Y > Y + H - 30.f)
		{
			continue;
		}
		if (T.Model == "Warthog")
		{
			// To the right shape, and a good deal larger than it really is
			const float Long = FMath::Max(34.f, T.Long * Scale * 0.5f) / Scale;
			const FVector2D Bow = On(P.Point({Long, 0.f, 0.f}));
			const FVector2D Stern[] = {On(P.Point({Long * 0.55f, Long * 0.26f, 0.f})), On(P.Point({-Long, Long * 0.24f, 0.f})), On(P.Point({-Long, -Long * 0.24f, 0.f})), On(P.Point({Long * 0.55f, -Long * 0.26f, 0.f}))};
			Line(Bow, Stern[0], Paper, 2.5f);
			Line(Stern[0], Stern[1], Paper, 2.5f);
			Line(Stern[1], Stern[2], Paper, 2.5f);
			Line(Stern[2], Stern[3], Paper, 2.5f);
			Line(Stern[3], Bow, Paper, 2.5f);
			Write(TEXT("UTA WARTHOG"), static_cast<float>(At.X), static_cast<float>(At.Y) + 36.f, 22.f, Paper, EAlign::Centre);
		}
		else if (T.Model == "Station")
		{
			DrawRing(static_cast<float>(At.X), static_cast<float>(At.Y), 9.f, Fade(Paper, 0.7f), 2.f, 1.f, 12);
			Write(Style::ToFString(T.Name), static_cast<float>(At.X) + 18.f, static_cast<float>(At.Y) - 46.f, 20.f, Fade(Paper, 0.7f), EAlign::Centre);
		}
		else if (T.Model.compare(0, 4, "Rock") == 0)
		{
			DrawRing(static_cast<float>(At.X), static_cast<float>(At.Y), FMath::Max(4.f, T.Long * 0.45f * Scale), Fade(Paper, 0.38f), 2.f, 1.f, 9);
		}
	}
	if (Beta >= 0)
	{
		// The two start lines, and how far apart they are
		const fp::Place Ours = Out.At(Out.Length());
		const fp::Place Theirs = M.Things[Beta].Rest;
		const float Light = fp::Smooth(2.2f, 3.2f, Age);
		const auto Line4 = [&](const fp::Place& P, const FLinearColor& Tint) {
			for (int32 I = 0; I < 4; ++I)
			{
				const float Off = (I - 1.5f) * 34.f / Scale;
				const FVector2D C = On(P.Point({0.f, Off, 0.f}));
				const FVector2D Way = (On(P.Point({100.f, Off, 0.f})) - C).GetSafeNormal();
				const FVector2D Across(-Way.Y, Way.X);
				Line(C + Way * 15.0, C - Way * 10.0 + Across * 9.0, Fade(Tint, Light), 2.5f);
				Line(C + Way * 15.0, C - Way * 10.0 - Across * 9.0, Fade(Tint, Light), 2.5f);
			}
		};
		Line4(Ours, Mint);
		Line4(Theirs, Orange);
		const FVector2D A = On(Ours.At);
		const FVector2D B = On(Theirs.At);
		const FVector2D Way = (B - A).GetSafeNormal();
		Line(A + Way * 40.0, B - Way * 40.0, Fade(Paper, 0.35f * Light), 1.5f);
		const FVector2D Mid = (A + B) * 0.5;
		Write(FString::Printf(TEXT("%.0f km"), (Theirs.At - Ours.At).Length() / 1000.f), static_cast<float>(Mid.X), static_cast<float>(Mid.Y) - 46.f, 34.f, Fade(Paper, Light), EAlign::Centre, true);
		Write(TEXT("ALPHA"), static_cast<float>(A.X), static_cast<float>(A.Y) + 84.f, 28.f, Fade(Mint, Light), EAlign::Centre, true);
		Write(TEXT("BETA"), static_cast<float>(B.X), static_cast<float>(B.Y) + 84.f, 28.f, Fade(Orange, Light), EAlign::Centre, true);
	}
	// ---- Where they come in
	if (!bFight)
	{
		const FVector2D At = On({});
		for (int32 I = 0; I < 3; ++I)
		{
			const float R = 10.f + FMath::Fmod(Age * 16.f + I * 14.f, 42.f);
			DrawRing(static_cast<float>(At.X), static_cast<float>(At.Y), R, Fade(Ice, 0.8f * (1.f - (R - 10.f) / 42.f)), 2.f, 1.f, 28);
		}
		Box(static_cast<float>(At.X) - 3.f, static_cast<float>(At.Y) - 3.f, 6.f, 6.f, Ice);
		Write(TEXT("YOU ARE HERE"), static_cast<float>(At.X), static_cast<float>(At.Y) + 34.f, 21.f, Ice, EAlign::Centre);
	}
	// ---- The path is drawn as they talk, and then somebody flies along it
	const float Total = Out.Length() + (bLand ? M.Down.Length() : 0.f);
	const float Drawn = Total * fp::Smooth(0.2f, 3.0f, Age);
	const float Run = FMath::Fmod(FMath::Max(0.f, Age - 2.6f) * 0.13f, 1.f) * Total;
	const auto Where = [&](float A) { return A < Out.Length() || !bLand ? Out.At(A).At : M.Down.At(A - Out.Length()).At; };
	const float Step = FMath::Max(40.f, Total / 190.f);
	bool bOn = true;
	for (float A = 0.f; A + Step < Drawn; A += Step)
	{
		const fp::V3 P = Where(A);
		if (bOn)
		{
			Line(On(P), On(Where(A + Step)), A > Out.Length() ? Orange : Ice, 3.f);
		}
		bOn = !bOn;
	}
	if (Age > 2.6f)
	{
		const fp::V3 P = Where(Run);
		{
			const FVector2D At = On(P);
			FVector2D Way = On(Where(Run + 40.f)) - At;
			Way = Way.IsNearlyZero() ? FVector2D(1.0, 0.0) : Way.GetSafeNormal();
			const FVector2D Across(-Way.Y, Way.X);
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector2D Off[] = {FVector2D(26.0, 0.0), FVector2D(4.0, 11.0), FVector2D(4.0, -11.0), FVector2D(-20.0, 0.0)};
				const FVector2D C = At + Way * Off[I].X + Across * Off[I].Y;
				const FLinearColor Tint = I == 3 ? Orange : Mint;
				Line(C + Way * 9.0, C - Way * 6.0 + Across * 5.0, Tint, 2.5f);
				Line(C + Way * 9.0, C - Way * 6.0 - Across * 5.0, Tint, 2.5f);
			}
		}
	}
	for (int32 I = 0; I < M.WaypointCount(); ++I)
	{
		const FVector2D At = On(M.WaypointAt(I));
		const float Light = fp::Smooth(0.6f + 0.5f * I, 1.0f + 0.5f * I, Age);
		DrawRing(static_cast<float>(At.X), static_cast<float>(At.Y), 17.f, Fade(Paper, Light), 2.5f, 1.f, 6);
		Write(FString::FromInt(I + 1), static_cast<float>(At.X), static_cast<float>(At.Y) - 13.f, 22.f, Fade(Paper, Light), EAlign::Centre, true);
	}
	// ---- How big all this is
	const float Long = Scale * 2000.f > 60.f ? 2000.f : 5000.f;
	const float Bar = Long * Scale;
	Stroke(X + 30.f, Y + H - 40.f, X + 30.f + Bar, Y + H - 40.f, Fade(Paper, 0.7f), 2.f);
	Stroke(X + 30.f, Y + H - 46.f, X + 30.f, Y + H - 34.f, Fade(Paper, 0.7f), 2.f);
	Stroke(X + 30.f + Bar, Y + H - 46.f, X + 30.f + Bar, Y + H - 34.f, Fade(Paper, 0.7f), 2.f);
	Write(Metres(Long), X + 40.f + Bar, Y + H - 52.f, 20.f, Fade(Paper, 0.7f));
}

void APilotHUD::DrawBoardStars(const APointGameMode& Game, float X, float Y, float W, float H, float Age)
{
	const fp::Chart& Chart = Game.GetChart();
	const int32 There = Chart.Find(Game.GetMission()->Bound);
	const std::vector<int> Way = There >= 0 ? Chart.Route(0, There) : std::vector<int>();
	if (Way.size() < 2)
	{
		return;
	}
	Write(TEXT("ROUTE TO ") + Style::ToFString(Chart.All[There].Name).ToUpper(), X + 28.f, Y + 22.f, 24.f, Fade(Paper, 0.7f));
	// Seen from where the route is spread out most: its own long way across the board, and whatever is left up it
	const fp::V3 End = Chart.All[There].At;
	const fp::V3 Long = End.Unit();
	fp::V3 Most;
	for (const int I : Way)
	{
		const fp::V3 At = Chart.All[I].At;
		const fp::V3 Off = At - Long * fp::Dot(At, Long);
		Most = Off.Length() > Most.Length() ? Off : Most;
	}
	const fp::V3 Tall = Most.Unit();
	const float Scale = FMath::Min((W - 260.f) / End.Length(), (H - 330.f) / FMath::Max(4.f, Most.Length() * 1.6f));
	const auto On = [&](const fp::V3& At) { return FVector2D(X + 120.f + fp::Dot(At, Long) * Scale, Y + H * 0.60f - fp::Dot(At, Tall) * Scale); };
	const auto Inside = [&](const FVector2D& A) { return A.X > X + 12.f && A.X < X + W - 12.f && A.Y > Y + 60.f && A.Y < Y + H - 12.f; };
	const auto Deep = [&](const fp::V3& At) { return FMath::Abs(fp::Dot(At, fp::Cross(Long, Tall))); };
	const auto Tint = [&](const fp::System& S) {
		const fp::V3 C = fp::StarColour(S.Colour);
		return FLinearColor(C.X, C.Y, C.Z);
	};
	// Everything else near by, and how it is linked, faint
	for (const fp::Link& L : Chart.Lines)
	{
		const FVector2D A = On(Chart.All[L.A].At);
		const FVector2D B = On(Chart.All[L.B].At);
		if (Inside(A) && Inside(B) && Deep(Chart.All[L.A].At) < 14.f && Deep(Chart.All[L.B].At) < 14.f)
		{
			Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(B.X), static_cast<float>(B.Y), Fade(Ice, 0.10f), 1.5f);
		}
	}
	for (const fp::System& S : Chart.All)
	{
		const FVector2D A = On(S.At);
		if (Inside(A) && Deep(S.At) < 14.f)
		{
			const bool bHeld = Chart.Known(static_cast<int>(&S - Chart.All.data()), Game.GetNumber() + 1) == fp::System::Sides::UTA;
			const float R = bHeld ? 3.f : 1.8f;
			Box(static_cast<float>(A.X) - R, static_cast<float>(A.Y) - R, 2.f * R, 2.f * R, bHeld ? Fade(Mint, 0.75f) : Chart.Known(static_cast<int>(&S - Chart.All.data()), Game.GetNumber() + 1) == fp::System::Sides::Kral ? Alarm : Fade(Tint(S), 0.25f));
		}
	}
	// ---- The way there, one jump after another
	for (int32 I = 0; I < static_cast<int32>(Way.size()); ++I)
	{
		const fp::System& S = Chart.All[Way[I]];
		const FVector2D A = On(S.At);
		const float Light = fp::Smooth(0.2f + 1.1f * I, 0.7f + 1.1f * I, Age);
		if (I > 0)
		{
			const FVector2D Was = On(Chart.All[Way[I - 1]].At);
			const FVector2D To = Was + (A - Was) * static_cast<double>(fp::Smooth(1.1f * I - 0.7f, 1.1f * I + 0.3f, Age));
			Stroke(static_cast<float>(Was.X), static_cast<float>(Was.Y), static_cast<float>(To.X), static_cast<float>(To.Y), Ice, 3.f);
			const float Far = (S.At - Chart.All[Way[I - 1]].At).Length();
			const FVector2D Mid = (Was + A) * 0.5;
			Write(FString::Printf(TEXT("%.1f light years"), Far), static_cast<float>(Mid.X) + 14.f, static_cast<float>(Mid.Y) + 8.f, 20.f, Fade(Ice, Light));
		}
		const float Px = static_cast<float>(A.X);
		const float Py = static_cast<float>(A.Y);
		DrawRing(Px, Py, 16.f, Fade(I + 1 == static_cast<int32>(Way.size()) ? Orange : Ice, Light), 2.5f, 1.f, 28);
		Box(Px - 5.f, Py - 5.f, 10.f, 10.f, Fade(Tint(S), Light));
		Write(Style::ToFString(S.Name), Px, Py - 56.f, 29.f, Fade(Paper, Light), EAlign::Centre, true);
		if (I > 0)
		{
			Write(FString::Printf(TEXT("Jump %d"), I), Px, Py + 20.f, 20.f, Fade(Paper, 0.7f * Light), EAlign::Centre);
		}
	}
	Write(TEXT("Green systems are held by the UTA.  Red is Kral contact"), X + 28.f, Y + H - 50.f, 21.f, Fade(Paper, 0.6f));
}

void APilotHUD::DrawDebrief(const APointGameMode& Game)
{
	const fp::Mission& M = *Game.GetMission();
	const float Light = fp::Smooth(0.f, 0.8f, Game.GetShown());
	DrawShade(0.f, 1300.f, 0.9f * Light);
	const bool bBad = M.Dead >= 0.f || M.bFailed;
	Write(bBad ? TEXT("Mission failed") : TEXT("Mission complete"), 120.f, 190.f, 26.f, Fade(bBad ? Alarm : Orange, Light));
	Write(M.Dead >= 0.f ? TEXT("SHIP DESTROYED") : M.bFailed ? TEXT("MISSION ABORTED") : M.bStruck ? (M.bWon ? TEXT("SHE SURVIVES") : TEXT("SHIP LOST")) : M.bFought ? TEXT("ONE OF US") : TEXT("WELCOME ABOARD"), 116.f, 216.f, 104.f, Fade(Paper, Light), EAlign::Left, true);
	const int32 Took = FMath::RoundToInt32(M.Clock);
	const FString Lines[][2] = {
		{TEXT("Time"), FString::Printf(TEXT("%d:%02d"), Took / 60, Took % 60)},
		{TEXT("Fastest"), FString::Printf(TEXT("%d m/s"), FMath::RoundToInt32(M.Fastest))},
		{TEXT("In position"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(100.f * M.InPlace / FMath::Max(1.f, M.InWing)))},
		{TEXT("Warnings"), M.Warnings == 0 ? FString(TEXT("None")) : FString::FromInt(M.Warnings)},
		{TEXT("Hull contacts"), M.Scrapes == 0 ? FString(TEXT("None")) : FString::FromInt(M.Scrapes)},
		{TEXT("Exercise"), FString::Printf(TEXT("%s, %d to %d"), M.bWon ? TEXT("Won") : TEXT("Lost"), M.Left(1), M.Left(2))},
		{TEXT("You destroyed"), FString::FromInt(M.MyKills)},
		{TEXT("Damage taken"), FString::Printf(TEXT("%d%%"), 100 * M.MyHits / FMath::Max(1, M.MyNeed))},
		{TEXT("Lasers on target"), FString::Printf(TEXT("%d of %d"), M.Guns.Struck, M.Guns.Shots)},
		{TEXT("Missiles on target"), FString::Printf(TEXT("%d of %d"), M.Guns.Landed, M.Guns.Launched)},
	};
	const FString Struck[][2] = {
		{TEXT("Time"), Lines[0][1]},
		{TEXT("In position"), Lines[2][1]},
		{TEXT("Warnings"), Lines[3][1]},
		{TEXT("Torpedoes fired"), FString::FromInt(M.Fired)},
		{TEXT("Stopped by you"), FString::FromInt(M.MyKills)},
		{TEXT("Stopped by the wing"), FString::FromInt(M.StoppedByWing)},
		{TEXT("Stopped by her guns"), FString::FromInt(M.StoppedByGuns)},
		{TEXT("Got through"), M.Through == 0 ? FString(TEXT("None")) : FString::FromInt(M.Through)},
		{TEXT("Lasers on target"), Lines[8][1]},
		{TEXT("Missiles on target"), Lines[9][1]},
	};
	const int32 Count = M.bFought ? 10 : 5;
	float Y = 356.f;
	for (int32 I = 0; I < Count; ++I)
	{
		const FString (&Line)[2] = M.bStruck ? Struck[I] : Lines[I];
		Write(Line[0], 122.f, Y, 28.f, Fade(Paper, 0.7f * Light));
		Write(Line[1], 480.f, Y, 28.f, Fade(Paper, Light), EAlign::Right);
		Y += M.bFought ? 31.f : 46.f;
	}
	const float Kept = M.InPlace / FMath::Max(1.f, M.InWing);
	if (bBad)
	{
		const FString Other = Style::ToFString(M.Dead >= 0.f ? M.DeadBy : M.LostName);
		WriteLong(M.Dead >= 0.f ? M.bNoAir ? FString(TEXT("Alpha Four lost. Life support failure.")) : Other.IsEmpty() ? FString(TEXT("Alpha Four lost.")) : FString::Printf(TEXT("Alpha Four lost. Collision with %s at %d m/s."), *Other, FMath::RoundToInt32(M.DeadSpeed))
			: M.bMine_ ? Other + TEXT(" lost. Collision with Alpha Four. Grounded pending inquiry.") : Other + TEXT(" lost."), 122.f, Y + 18.f, 560.f, 26.f, Fade(Paper, 0.85f * Light));
		DrawRows(Game, 122.f, 800.f, 470.f);
		return;
	}
	// He remembers how often he had to say it
	const FString Who = Style::ToFString(M.Leader) + TEXT("'s report: ");
	WriteLong(Who + (M.Temper == 0 && M.Scrapes == 0 && Kept > 0.8f ? TEXT("held position throughout. Fit for duty.")
		: M.Temper <= 2 ? TEXT("needs work on formation. Fit for duty.")
		: M.Temper <= 5 ? TEXT("had to be told, again and again. Fit for duty, just about.")
		: TEXT("does not listen. I have run out of ways to say it. Scrub the launch bay, then try again.")), 122.f, Y + 18.f, 560.f, 26.f, Fade(Paper, 0.85f * Light));
	DrawRows(Game, 122.f, 800.f, 470.f);
}

void APilotHUD::DrawHUD()
{
	Super::DrawHUD();
	const APointGameMode* Game = GetWorld()->GetAuthGameMode<APointGameMode>();
	if (!Canvas || !Game || !Game->GetMission() || !Game->GetTuning())
	{
		return;
	}
	if (!Big)
	{
		Big = LoadFont(TEXT("BigShoulders-Bold.ttf"));
		Small = LoadFont(TEXT("SmoochSans-Medium.ttf"));
	}
	U = FMath::Min(static_cast<float>(Canvas->SizeY) / 1080.f, static_cast<float>(Canvas->SizeX) / 1560.f);
	Wide = static_cast<float>(Canvas->SizeX) / U;
	Rows.Reset();
	Found.Reset();
	switch (Game->GetScreen())
	{
	case EPointScreen::Title: DrawTitle(*Game); break;
	case EPointScreen::Ships: DrawShips(*Game); break;
	case EPointScreen::Map: DrawMap(*Game); break;
	case EPointScreen::Briefing: DrawBriefing(*Game); break;
	case EPointScreen::Flying: DrawFlying(*Game); break;
	case EPointScreen::Paused:
		Box(0.f, 0.f, Wide, 1080.f, Fade(Ink, 0.6f));
		Write(TEXT("PAUSED"), 116.f, 260.f, 104.f, Paper, EAlign::Left, true);
		DrawRows(*Game, 122.f, 420.f, 470.f);
		break;
	case EPointScreen::Debrief: DrawDebrief(*Game); break;
	default: break;
	}
}
