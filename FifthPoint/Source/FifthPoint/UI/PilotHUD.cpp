#include "UI/PilotHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/PointGameMode.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "World/PilotCamera.h"
#include "World/Style.h"

namespace
{
	// Warm white, the orange of the ships, the pale blue of her beam cannon, and ink
	const FLinearColor Paper(0.90f, 0.86f, 0.76f, 1.f);
	const FLinearColor Orange(1.0f, 0.34f, 0.06f, 1.f);
	const FLinearColor Ice(0.30f, 0.78f, 0.92f, 1.f);
	const FLinearColor Ink(0.004f, 0.007f, 0.011f, 1.f);
	const FLinearColor Alarm(1.0f, 0.10f, 0.05f, 1.f);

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
	else if (M.bHarbour)
	{
		const float Limit = FMath::Sqrt(M.HarbourSpeed / Most);
		Stroke(Left - 6.f, Top + Tall * (1.f - Limit), Left + 9.f, Top + Tall * (1.f - Limit), Orange, 2.f);
		Write(FString::Printf(TEXT("HARBOUR LIMIT %d"), FMath::RoundToInt32(M.HarbourSpeed)), Left - 20.f, Top - 26.f, 17.f, Orange, EAlign::Right);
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
		if (Far > 14000.f || Far < T.Long * 0.35f || !Spot(Style::ToWorld(T.Now.At), At))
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
	const float Dt = GetWorld()->GetDeltaSeconds();
	SeenFor = Best == Seen ? SeenFor + Dt : 0.f;
	Seen = Best;
}

void APilotHUD::DrawScale(const fp::Mission& M, const fp::Thing& T)
{
	// You and it, drawn to the same scale
	const float Light = fp::Smooth(0.25f, 0.8f, SeenFor);
	const float X = Wide - 470.f;
	constexpr float Y = 960.f;
	constexpr float W = 400.f;
	const float Mine = 14.f;
	const float Most = FMath::Max(T.Long, Mine);
	Write(Style::ToFString(T.Name), X, Y - 34.f, 24.f, Fade(Paper, Light));
	Write(FString::Printf(TEXT("%d m"), FMath::RoundToInt32(T.Long)), X + W, Y - 32.f, 20.f, Fade(Paper, 0.8f * Light), EAlign::Right);
	Box(X, Y, W * T.Long / Most, 7.f, Fade(Ice, 0.9f * Light));
	const float Small_ = FMath::Max(2.f, W * Mine / Most);
	Box(X, Y + 14.f, Small_, 7.f, Fade(Orange, Light));
	Write(TEXT("you, 14 m"), X + Small_ + 8.f, Y + 7.f, 17.f, Fade(Orange, Light));
}

void APilotHUD::DrawTarget(const fp::Mission& M)
{
	fp::V3 To;
	if (!M.Target(To))
	{
		return;
	}
	const float Far = (To - M.Me.Now.At).Length();
	FVector2D At;
	const bool bAhead = Spot(Style::ToWorld(To), At);
	const float Pulse = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f);
	float X = static_cast<float>(At.X);
	float Y = static_cast<float>(At.Y);
	const float Middle = Wide * 0.5f;
	if (bAhead && X > 60.f && X < Wide - 60.f && Y > 60.f && Y < 1000.f)
	{
		const float S = 15.f;
		const FLinearColor Tint = Fade(Orange, Pulse);
		Stroke(X - S, Y, X, Y - S, Tint, 2.5f);
		Stroke(X, Y - S, X + S, Y, Tint, 2.5f);
		Stroke(X + S, Y, X, Y + S, Tint, 2.5f);
		Stroke(X, Y + S, X - S, Y, Tint, 2.5f);
		Write(Metres(Far), X, Y - S - 27.f, 20.f, Orange, EAlign::Centre);
		return;
	}
	// Round the edge, on whichever side it is
	const fp::V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
	FVector2D Way(In.Y, -In.Z);
	Way = Way.IsNearlyZero() ? FVector2D(0.0, 1.0) : Way.GetSafeNormal();
	X = Middle + static_cast<float>(Way.X) * 400.f;
	Y = 540.f + static_cast<float>(Way.Y) * 330.f;
	const FVector2D Across(-Way.Y, Way.X);
	const FVector2D Tip = FVector2D(X, Y) + Way * 22.0;
	const FVector2D A = FVector2D(X, Y) + Across * 13.0;
	const FVector2D B = FVector2D(X, Y) - Across * 13.0;
	Stroke(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(Tip.X), static_cast<float>(Tip.Y), Orange, 3.5f);
	Stroke(static_cast<float>(B.X), static_cast<float>(B.Y), static_cast<float>(Tip.X), static_cast<float>(Tip.Y), Orange, 3.5f);
	Write(Metres(Far), X - static_cast<float>(Way.X) * 34.f, Y - static_cast<float>(Way.Y) * 28.f - 10.f, 20.f, Orange, EAlign::Centre);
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
	// What the keys are, for as long as somebody might need telling
	const FString Help = M.Now == 1 ? TEXT("W opens the throttle and S closes it. The mouse steers.")
		: M.Now == 2 ? TEXT("A and D roll. V changes the view. Hold Tab to look where you are going next.")
		: M.Now == 6 ? TEXT("Hold Shift for the burner") : FString();
	if (!Help.IsEmpty())
	{
		Write(Help, Middle, 114.f, 20.f, Fade(Paper, 0.85f * fp::Smooth(0.7f, 1.2f, GoalAge)), EAlign::Centre);
	}
	if (ScrapeAge < 1.6f)
	{
		Write(TEXT("Mind the paint"), Middle, 700.f, 30.f, Fade(Alarm, 1.f - ScrapeAge / 1.6f), EAlign::Centre);
	}
	ScrapeAge += Dt;
}

void APilotHUD::DrawFlying(const APointGameMode& Game)
{
	const fp::Mission& M = *Game.GetMission();
	// Out of the dark, and the flash as it lets go
	if (M.Clock < 1.4f)
	{
		Box(0.f, 0.f, Wide, 1080.f, Fade(FLinearColor::Black, 1.f - fp::Smooth(0.2f, 1.4f, M.Clock)));
	}
	const float Since = M.Clock - (fp::Mission::Crossing - 1.6f);
	if (Since > 0.f && Since < 0.7f)
	{
		Box(0.f, 0.f, Wide, 1080.f, Fade(FLinearColor(0.75f, 0.93f, 1.f), 0.75f * FMath::Square(1.f - Since / 0.7f)));
	}
	if (M.HasStick())
	{
		DrawThings(M);
		DrawTarget(M);
		DrawAim(Game, M);
		DrawGauges(M);
		if (Seen >= 0 && Seen < static_cast<int32>(M.Things.size()))
		{
			DrawScale(M, M.Things[Seen]);
		}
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
	Write(TEXT("The only place out here still enough to arrive."), 122.f, 506.f, 25.f, Fade(Paper, 0.8f));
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
	const float Trainer = Tune.Number("Ships", "Fledgling", "Long");
	const float Most = FMath::Max(Long, Trainer);
	constexpr float Bar = 540.f;
	Box(122.f, Y, Bar * Long / Most, 7.f, Fade(Ice, 0.9f));
	if (Ship != "Fledgling")
	{
		const float Tiny = FMath::Max(2.f, Bar * Trainer / Most);
		Box(122.f, Y + 15.f, Tiny, 7.f, Orange);
		Write(TEXT("your trainer"), 122.f + Tiny + 9.f, Y + 7.f, 18.f, Orange);
	}
	DrawRows(Game, 122.f, 840.f, 470.f);
}

void APilotHUD::DrawBriefing(const APointGameMode& Game)
{
	DrawShade(0.f, 1500.f, 0.93f);
	const fp::Mission& M = *Game.GetMission();
	Write(TEXT("Mission 1"), 120.f, 130.f, 26.f, Orange);
	Write(Style::ToFString(M.Title).ToUpper(), 116.f, 156.f, 104.f, Paper, EAlign::Left, true);
	float Y = 300.f;
	for (int32 I = 0; I < static_cast<int32>(M.Brief.size()); ++I)
	{
		// They come one at a time
		const float Light = fp::Smooth(0.f, 0.5f, Game.GetShown() - 0.25f - 0.55f * I);
		Y = WriteLong(Style::ToFString(M.Brief[I]), 122.f, Y, 760.f, 28.f, Fade(Paper, Light)) + 20.f;
	}
	DrawRows(Game, 122.f, 780.f, 470.f);
	const TCHAR* const Keys[] = {TEXT("Mouse  steer"), TEXT("W S  throttle"), TEXT("A D  roll"), TEXT("Shift  burner"), TEXT("Space  drift"), TEXT("Tab  look at the goal"), TEXT("V  view")};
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
		{TEXT("Scrapes"), M.Scrapes == 0 ? FString(TEXT("None")) : FString::FromInt(M.Scrapes)},
	};
	float Y = 370.f;
	for (const FString (&Line)[2] : Lines)
	{
		Write(Line[0], 122.f, Y, 28.f, Fade(Paper, 0.7f * Light));
		Write(Line[1], 480.f, Y, 28.f, Fade(Paper, Light), EAlign::Right);
		Y += 46.f;
	}
	WriteLong(M.Scrapes == 0 ? TEXT("Not a mark on her, or on you. The deck chief has written it down, because nobody will believe it.")
		: M.Scrapes < 3 ? TEXT("The deck chief has found the scratch. The deck chief always finds the scratch.")
		: TEXT("The deck chief would like a word, once he has finished counting."), 122.f, Y + 24.f, 560.f, 26.f, Fade(Paper, 0.85f * Light));
	DrawRows(Game, 122.f, 740.f, 470.f);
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
