#include "UI/PilotHUD.h"

#include "CanvasItem.h"
#include "Controls/PilotController.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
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

int32 APilotHUD::RowAt(const FVector2D& Cursor) const
{
	return Rows.IndexOfByPredicate([&Cursor](const FBox2D& Area) { return Area.IsInside(Cursor); });
}

void APilotHUD::DrawShade(float From, float To, float Dark)
{
	// Darker on the left, so that words can be read on top of anything
	constexpr int32 Steps = 40;
	const float Step = (To - From) / Steps;
	for (int32 I = 0; I < Steps; ++I)
	{
		const float A = 1.f - static_cast<float>(I) / Steps;
		Box(From + Step * I, 0.f, Step + 1.f, 1080.f, Fade(Ink, Dark * A * A * (3.f - 2.f * A)));
	}
}

// ---- Flying ---------------------------------------------------------------------------------

void APilotHUD::AddEvents(const fp::Mission& M)
{
	for (const fp::Event& Event : M.Events)
	{
		if (Event.What == fp::Happening::Scraped)
		{
			ScrapeAge = 0.f;
		}
		else if (Event.What == fp::Happening::StepDone && !M.Steps[Event.Which].Goal.empty())
		{
			Done = Style::ToFString(M.Steps[Event.Which].Goal);
			DoneAge = 0.f;
		}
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
		Write(M.bMatched ? TEXT("MATCHING ALPHA ONE") : TEXT("M  MATCH SPEED"), Left - 20.f, Top - 26.f, 17.f, M.bMatched ? Mint : Fade(Paper, 0.85f), EAlign::Right);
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
		const bool bOurs = T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing;
		if (Far > 14000.f || (!bOurs && Far < T.Long * 0.35f) || !Spot(Style::ToWorld(T.Now.At), At))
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
			Write(Style::ToFString(T.Name).ToUpper(), X, Y - Mark * 0.62f - 23.f, 18.f, Mint, EAlign::Centre);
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
			else if (I == Seen && Half < 400.f)
			{
				Write(Style::ToFString(T.Name), X, Y + H + 4.f, 19.f, Paper, EAlign::Centre);
				Write(Metres(Far), X, Y + H + 27.f, 17.f, Fade(Paper, 0.75f), EAlign::Centre);
			}
		}
	}
	Seen = Best;
}

void APilotHUD::DrawPath(const fp::Mission& M)
{
	float From = 0.f;
	float To = 0.f;
	float Under = 0.f;
	const fp::Track* Line = M.Lit(From, To, Under);
	if (!Line)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Tint = M.Strayed == 2 ? Alarm : M.Strayed == 1 ? Orange : Ice;
	// Further apart at speed, but always in the same places, so that they stand still while the ship goes by
	const float Fast = M.Me.Speed();
	const float Gap = Fast > 190.f ? 160.f : Fast > 80.f ? 80.f : 40.f;
	const float Reach = FMath::Min(To - From, 28.f * Gap);
	constexpr float HalfWide = 15.f;
	constexpr float HalfHigh = 9.f;
	FVector2D Was[4];
	bool bWas = false;
	for (float Along = (FMath::FloorToFloat(From / Gap) + 1.f) * Gap; Along < From + Reach; Along += Gap)
	{
		const fp::Place P = Line->At(Along);
		const float Ahead = Along - From;
		// Light runs along it, the way to go
		const float Run = FMath::Pow(0.5f + 0.5f * FMath::Cos((Along / 520.f - Now * 0.9f) * 2.f * UE_PI), 6.f);
		const float Light = fp::Smooth(14.f, 60.f, Ahead) * (1.f - fp::Smooth(Reach * 0.45f, Reach, Ahead)) * (0.34f + 0.66f * Run);
		FVector2D C[4];
		bool bAll = true;
		for (int32 I = 0; I < 4; ++I)
		{
			const float Y = I == 0 || I == 3 ? -HalfWide : HalfWide;
			const float Z = I < 2 ? HalfHigh : -HalfHigh;
			bAll = Spot(Style::ToWorld(P.Point({0.f, Y, Z - Under})), C[I]) && bAll;
		}
		if (bAll && Light > 0.01f)
		{
			// Only the corners, so that there is something to see through
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector2D& A = C[I];
				const FVector2D Next = A + (C[(I + 1) % 4] - A) * 0.24;
				const FVector2D Last = A + (C[(I + 3) % 4] - A) * 0.24;
				Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(Next.X), static_cast<float>(Next.Y), Fade(Tint, Light), 2.2f);
				Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(Last.X), static_cast<float>(Last.Y), Fade(Tint, Light), 2.2f);
			}
			if (bWas)
			{
				for (int32 I = 2; I < 4; ++I)
				{
					Stroke(static_cast<float>(Was[I].X), static_cast<float>(Was[I].Y), static_cast<float>(C[I].X), static_cast<float>(C[I].Y), Fade(Tint, Light * 0.8f), 1.8f);
				}
			}
		}
		bWas = bAll;
		for (int32 I = 0; I < 4; ++I)
		{
			Was[I] = C[I];
		}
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
	Write(TEXT("ALPHA WING"), X, Y - 6.f, 26.f, Paper, EAlign::Left, true);
	float Row = Y + 32.f;
	for (const fp::Thing& T : M.Things)
	{
		if (!T.bHere || (T.Does != fp::Thing::Ways::Lead && T.Does != fp::Thing::Ways::Wing))
		{
			continue;
		}
		Box(X + 1.f, Row + 9.f, 8.f, 8.f, Mint);
		Write(Style::ToFString(T.Name) + (T.Does == fp::Thing::Ways::Lead ? TEXT("  lead") : TEXT("")), X + 18.f, Row, 20.f, Paper);
		Write(Metres((T.Now.At - M.Me.Now.At).Length()), X + W, Row, 20.f, Fade(Paper, 0.8f), EAlign::Right);
		Row += 27.f;
	}
	Box(X + 1.f, Row + 9.f, 8.f, 8.f, Mine);
	Write(TEXT("Alpha Four  you"), X + 18.f, Row, 20.f, Mine);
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
	const FString What = !bWing ? TEXT("OFF THE PATH") : bFar ? TEXT("OUT OF FORMATION") : TEXT("CLOSE UP");
	const float W = WidthOf(What, 54.f, true) + 90.f;
	Box(Middle - W * 0.5f, 196.f, W, 98.f, Fade(Ink, 0.62f));
	Box(Middle - W * 0.5f, 196.f, W, 4.f, Fade(Tint, Beat));
	Box(Middle - W * 0.5f, 290.f, W, 4.f, Fade(Tint, Beat));
	Write(What, Middle, 200.f, 54.f, Fade(Tint, Beat), EAlign::Centre, true);
	Write((bFar ? FString(TEXT("Return to your position. ")) : FString()) + Metres(M.Off) + (bWing ? TEXT(" out") : TEXT(" from the path")), Middle, 260.f, 22.f, Paper, EAlign::Centre);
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
	if (!M.Target(To))
	{
		return;
	}
	// The only place left to be sent is the door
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
	// Somebody's voice, near enough
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 I = 0; I < 14; ++I)
	{
		const float H = 3.f + 13.f * FMath::Abs(FMath::Sin(Now * (7.f + I * 1.3f) + I * 2.1f)) * (0.5f + 0.5f * FMath::Sin(Now * 5.f + I));
		Box(X + W - 90.f + I * 6.5f, Y + 8.f - H * 0.5f, 3.f, H, Fade(Ice, 0.8f * Light));
	}
	WriteLong(Style::ToFString(L.Text), X, Y + 30.f, W, 24.f, Fade(Paper, Light));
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
	if (const fp::Step* S = M.Doing(); S && !S->Goal.empty())
	{
		const float Light = fp::Smooth(0.5f, 1.f, GoalAge);
		const FString Text = Style::ToFString(S->Goal);
		const float W = WidthOf(Text, 30.f) + 56.f;
		Box(Middle - W * 0.5f, 56.f, W, 48.f, Fade(Ink, 0.55f * Light));
		Box(Middle - W * 0.5f, 56.f, 3.f, 48.f, Fade(Orange, Light));
		Write(Text, Middle + 4.f, 62.f, 30.f, Fade(Paper, Light), EAlign::Centre);
	}
	// Only the keys, and only while somebody is new to them
	if (const fp::Step* S = M.Doing(); S && S->Kind == "Form")
	{
		Write(TEXT("Mouse steers.  W and S throttle.  A and D roll.  Shift burner."), Middle, 114.f, 20.f, Fade(Paper, 0.85f * fp::Smooth(0.7f, 1.2f, GoalAge)), EAlign::Centre);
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
	if (M.Clock < 2.2f)
	{
		Box(0.f, 0.f, Wide, 1080.f, Fade(FLinearColor::Black, 1.f - fp::Smooth(0.3f, 2.2f, M.Clock)));
	}
	if (const float White = fp::Gate::Blank(M.Clock); White > 0.003f)
	{
		Box(0.f, 0.f, Wide, 1080.f, FLinearColor(0.55f, 0.80f, 1.f, White));
	}
	// Where this is
	const float Named = fp::Smooth(10.6f, 11.3f, M.Clock) * (1.f - fp::Smooth(15.2f, 16.2f, M.Clock));
	if (Named > 0.f)
	{
		Box(64.f, 772.f, 3.f, 116.f, Fade(Orange, Named));
		Write(Style::ToFString(M.System).ToUpper() + TEXT(" SYSTEM"), 84.f, 762.f, 84.f, Fade(Paper, Named), EAlign::Left, true);
		Write(TEXT("Saturn crossing"), 86.f, 850.f, 28.f, Fade(Paper, 0.85f * Named));
	}
	if (M.Clock > 1.5f && M.Clock < fp::Mission::Crossing - 1.f)
	{
		Write(TEXT("Space  skip"), Wide - 40.f, 1036.f, 19.f, Fade(Paper, 0.45f), EAlign::Right);
	}
	if (M.HasStick())
	{
		DrawPath(M);
		DrawThings(M);
		DrawTarget(M);
		DrawAim(Game, M);
		DrawGauges(M);
		DrawWing(M);
		DrawWarning(M);
		DrawGoal(M);
	}
	DrawRadio(M);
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
	Write(TEXT("FIFTH"), 116.f, 150.f, 190.f, Paper, EAlign::Left, true);
	Write(TEXT("POINT"), 116.f, 300.f, 190.f, Orange, EAlign::Left, true);
	Write(TEXT("Sol system. Saturn."), 122.f, 506.f, 25.f, Fade(Paper, 0.8f));
	DrawRows(Game, 122.f, 600.f, 470.f);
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
	// The crossings, and on top of them the way to whatever is picked
	const std::vector<int> Way = Chart.Route(0, Picked);
	for (const fp::Link& L : Chart.Lines)
	{
		const bool bHere = L.A == Picked || L.B == Picked;
		Join(Chart.All[L.A].At, Chart.All[L.B].At, bHere ? Fade(Paper, 0.75f) : Fade(Ice, 0.26f), bHere ? 2.f : 1.3f);
	}
	for (size_t I = 1; I < Way.size(); ++I)
	{
		Join(Chart.All[Way[I - 1]].At, Chart.All[Way[I]].At, Orange, 3.5f);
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
		return I == Picked || I == Star ? 0 : I == 0 ? 1 : bOnWay ? 2 : bNext ? 3 : S.bNamed ? 4 : 5;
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
		Write(Name, static_cast<float>(Low.X), static_cast<float>(Low.Y), Tall, How == 0 ? Paper : How == 2 ? Orange : Fade(Paper, How == 1 ? 0.95f : How == 3 ? 0.85f : 0.5f));
	}
	FVector2D Mark;
	float Deep = 0.f;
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
	Write(TEXT("Star map   50 light years from the Sun"), 120.f, 92.f, 24.f, Orange);
	WriteLong(Style::ToFString(S.Name).ToUpper(), 118.f, 122.f, 560.f, 62.f, Paper);
	float Y = 200.f;
	Write(Picked == 0 ? FString(TEXT("Home. Earth is the third planet")) : FString::Printf(TEXT("%.1f light years from the Sun"), S.Far), 122.f, Y, 25.f, Paper);
	Write(FString::Printf(TEXT("%s   type %s"), S.Stars > 2 ? *FString::Printf(TEXT("%d stars"), S.Stars) : S.Stars == 2 ? TEXT("Two stars") : TEXT("One star"), *Style::ToFString(S.Kind)), 122.f, Y + 32.f, 22.f, Fade(Paper, 0.75f));
	Y += 82.f;
	const FString Between = Style::ToFString(S.Between);
	const FString Point = Picked == 0 ? FString(TEXT("Jump point: the Lagrange point between the Sun and Saturn."))
		: S.Gate == fp::System::Gates::Pair ? FString(TEXT("Jump point: the Lagrange point between ")) + Between + TEXT(".")
		: S.Gate == fp::System::Gates::Giant ? FString(TEXT("Jump point: the Lagrange point between the star and its giant planet, ")) + Between + TEXT(".")
		: FString(TEXT("No jump point. One star, and no giant planet that anybody knows of."));
	Y = WriteLong(Point, 122.f, Y, 510.f, 24.f, Fade(Paper, 0.9f)) + 20.f;
	if (!S.Links.empty())
	{
		Write(TEXT("Line of sight to"), 122.f, Y, 22.f, Orange);
		Y += 32.f;
		for (const int32 To : S.Links)
		{
			Write(Style::ToFString(Chart.All[To].Name), 122.f, Y, 23.f, Paper);
			Write(FString::Printf(TEXT("%.1f ly"), (Chart.All[To].At - S.At).Length()), 560.f, Y, 23.f, Fade(Paper, 0.75f), EAlign::Right);
			Y += 29.f;
		}
		Y += 16.f;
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
		WriteLong(Names, 122.f, Y + 30.f, 510.f, 20.f, Fade(Paper, 0.8f));
	}
	else if (Picked != 0 && S.Gate != fp::System::Gates::None)
	{
		Write(TEXT("Nobody has found a way there from Sol"), 122.f, Y, 22.f, Orange);
	}
	DrawRows(Game, 122.f, 930.f, 470.f);
	Write(TEXT("Drag to turn    Wheel to zoom    Click a star"), Wide - 40.f, 1036.f, 19.f, Fade(Paper, 0.6f), EAlign::Right);
}

void APilotHUD::DrawBriefing(const APointGameMode& Game)
{
	DrawShade(0.f, 1500.f, 0.93f);
	const fp::Mission& M = *Game.GetMission();
	Write(Style::ToFString(M.System) + TEXT(" system   Mission 1"), 120.f, 130.f, 26.f, Orange);
	Write(Style::ToFString(M.Title).ToUpper(), 116.f, 156.f, 104.f, Paper, EAlign::Left, true);
	float Y = 300.f;
	for (int32 I = 0; I < static_cast<int32>(M.Brief.size()); ++I)
	{
		// They come one at a time
		const float Light = fp::Smooth(0.f, 0.5f, Game.GetShown() - 0.25f - 0.55f * I);
		Y = WriteLong(Style::ToFString(M.Brief[I]), 122.f, Y, 760.f, 28.f, Fade(Paper, Light)) + 20.f;
	}
	DrawRows(Game, 122.f, 780.f, 470.f);
	const TCHAR* const Keys[] = {TEXT("Mouse  steer"), TEXT("W S  throttle"), TEXT("A D  roll"), TEXT("Shift  burner"), TEXT("M  match speed"), TEXT("Tab  look at your position"), TEXT("V  view")};
	float X = 122.f;
	for (const TCHAR* Key : Keys)
	{
		Write(Key, X, 1000.f, 19.f, Fade(Paper, 0.7f));
		X += WidthOf(Key, 19.f) + 34.f;
	}
}

void APilotHUD::DrawDebrief(const APointGameMode& Game)
{
	const fp::Mission& M = *Game.GetMission();
	const float Light = fp::Smooth(0.f, 0.8f, Game.GetShown());
	DrawShade(0.f, 1300.f, 0.9f * Light);
	Write(TEXT("Mission complete"), 120.f, 190.f, 26.f, Fade(Orange, Light));
	Write(TEXT("WELCOME ABOARD"), 116.f, 216.f, 104.f, Fade(Paper, Light), EAlign::Left, true);
	const int32 Took = FMath::RoundToInt32(M.Clock);
	const FString Lines[][2] = {
		{TEXT("Time"), FString::Printf(TEXT("%d:%02d"), Took / 60, Took % 60)},
		{TEXT("Fastest"), FString::Printf(TEXT("%d m/s"), FMath::RoundToInt32(M.Fastest))},
		{TEXT("In position"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(100.f * M.InPlace / FMath::Max(1.f, M.InWing)))},
		{TEXT("Warnings"), M.Warnings == 0 ? FString(TEXT("None")) : FString::FromInt(M.Warnings)},
		{TEXT("Hull contacts"), M.Scrapes == 0 ? FString(TEXT("None")) : FString::FromInt(M.Scrapes)},
	};
	float Y = 370.f;
	for (const FString (&Line)[2] : Lines)
	{
		Write(Line[0], 122.f, Y, 28.f, Fade(Paper, 0.7f * Light));
		Write(Line[1], 480.f, Y, 28.f, Fade(Paper, Light), EAlign::Right);
		Y += 46.f;
	}
	const float Kept = M.InPlace / FMath::Max(1.f, M.InWing);
	WriteLong(M.Warnings == 0 && M.Scrapes == 0 && Kept > 0.8f ? TEXT("Alpha One's report: held position throughout. Fit for duty.")
		: M.Warnings < 3 && M.Scrapes < 3 ? TEXT("Alpha One's report: needs work on formation. Fit for duty.")
		: TEXT("Alpha One's report: would not hold position. Back in the trainer tomorrow."), 122.f, Y + 24.f, 560.f, 26.f, Fade(Paper, 0.85f * Light));
	DrawRows(Game, 122.f, 790.f, 470.f);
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
