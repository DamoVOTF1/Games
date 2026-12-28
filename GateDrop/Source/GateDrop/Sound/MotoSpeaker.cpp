#include "Sound/MotoSpeaker.h"

#include "World/MotoStyle.h"

UMotoStream::UMotoStream(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	NumChannels = 2;
	bIsUISound = true; // comes from nowhere in particular
}

bool UMotoStream::Init(int32& SampleRate)
{
	NumChannels = 2;
	Out.SetRate(SampleRate);
	return true;
}

int32 UMotoStream::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	Out.Render(OutAudio, NumSamples / 2);
	return NumSamples;
}

AMotoSpeaker::AMotoSpeaker()
{
	PrimaryActorTick.bCanEverTick = false;
	Stream = CreateDefaultSubobject<UMotoStream>(TEXT("Stream"));
	RootComponent = Stream;
}

void AMotoSpeaker::Setup(const moto::Tuning& Tune)
{
	Stream->Out.SetVolumes(Tune);
	if (!Stream->IsPlaying())
	{
		Stream->Start();
	}
}

void AMotoSpeaker::Play(moto::Noise_ What, float Loud)
{
	Stream->Out.Play(What, Loud);
}

void AMotoSpeaker::Quiet(bool bPaused)
{
	Stream->Out.Quiet(bPaused);
}

void AMotoSpeaker::Hear(const moto::Race& Race, int32 Who, const std::vector<moto::Event>& Events, const FVector& Eye, const FVector& Right, float DeltaSeconds)
{
	moto::Racket& Out = Stream->Out;
	const moto::Track& On = Race.On();
	const moto::Rider& Me = Race.Riders[Who];
	struct FHeard
	{
		int32 Who;
		float Away;
		float Pan;
	};
	const auto Heard = [&](int32 Which) {
		const moto::Rider& R = Race.Riders[Which];
		const FVector At = MotoStyle::ToWorld(On.At(R.S, R.D, R.Z)) - Eye;
		const float Away = static_cast<float>(At.Size()) / MotoStyle::Metre;
		return FHeard{Which, Away, FMath::Clamp(static_cast<float>(FVector::DotProduct(At.GetSafeNormal(), Right)), -1.f, 1.f) * 0.85f};
	};
	TArray<FHeard> Near;
	for (int32 I = 0; I < static_cast<int32>(Race.Riders.size()); ++I)
	{
		if (I != Who)
		{
			const FHeard One = Heard(I);
			if (One.Away < 70.f)
			{
				Near.Add(One);
			}
		}
	}
	Near.Sort([](const FHeard& A, const FHeard& B) { return A.Away < B.Away; });
	const auto Of = [&Race](const moto::Rider& R) {
		// Behind the gate everybody is holding theirs flat out, near enough.
		const float Gas = Race.Clock < 0.f ? (R.Id == 0 ? R.Doing_.Gas : Race.Now == moto::Stage::Gate ? 0.1f : 0.55f + 0.45f * FMath::Sin(Race.Clock * (5.f + R.Id % 4) + R.Id)) : R.Doing_.Gas;
		moto::Motor M;
		M.Gas = R.IsDown() ? 0.f : FMath::Clamp(Gas, 0.f, 1.f);
		M.Revs = R.IsDown() ? 0.14f : moto::Racket::RevsAt(R.Speed, M.Gas, R.InAir) * (R.Boosting ? 1.08f : 1.f);
		return M;
	};
	moto::Motor Mine = Of(Me);
	const FHeard Own = Heard(Who);
	Mine.Loud = 1.f / (1.f + FMath::Square(FMath::Max(0.f, Own.Away - 7.f) / 12.f));
	Mine.Pan = Own.Away > 9.f ? Own.Pan : 0.f;
	Out.Set(0, Mine);
	for (int32 I = 0; I < moto::Racket::Motors - 1; ++I)
	{
		moto::Motor Other;
		if (I < Near.Num())
		{
			Other = Of(Race.Riders[Near[I].Who]);
			Other.Loud = 1.f / (1.f + FMath::Square(Near[I].Away / 9.f)) * (Race.Clock < 0.f ? 0.6f : 1.f);
			Other.Pan = Near[I].Pan;
		}
		Out.Set(I + 1, Other);
	}

	// How many people there are to hear, going by where the stands are.
	const float Lap = On.Lap();
	const float S = Me.S < 0.f ? Me.S : Me.S - Lap * FMath::FloorToFloat(Me.S / Lap);
	const float Stands = S < 0.f ? 1.f : FMath::Max3(1.f - moto::Smooth(110.f, 190.f, S), moto::Smooth(960.f, 1040.f, S) * (1.f - moto::Smooth(1110.f, 1190.f, S)), moto::Smooth(1380.f, 1450.f, S));
	const float Slide = Me.InAir || Me.IsDown() ? 0.f : FMath::Clamp(Me.Speed / 24.f, 0.f, 1.f) * (0.35f + 1.3f * FMath::Abs(Me.Yaw) + 0.25f * Me.Spin);
	Out.SetAround(Me.IsDown() ? 0.7f * FMath::Clamp(Me.Speed / 10.f, 0.f, 1.f) : Slide, FMath::Square(FMath::Clamp(Me.Speed / 30.f, 0.f, 1.2f)), 0.25f + 0.75f * Stands);
	NextHorn -= DeltaSeconds;
	if (NextHorn <= 0.f && Stands > 0.4f && Race.Clock > -1.f)
	{
		NextHorn = FMath::FRandRange(4.f, 13.f);
		Out.Play(moto::Noise_::Horn, 0.22f, FMath::FRandRange(-0.8f, 0.8f));
	}

	for (const moto::Event& Event : Events)
	{
		const bool bMine = Event.Who == Who;
		const FHeard From = Heard(Event.Who);
		const float Loud = bMine ? 1.f : 0.6f / (1.f + FMath::Square(From.Away / 8.f));
		if (Loud < 0.03f && Event.What != moto::Happening::GateDrop)
		{
			continue;
		}
		const float Pan = bMine ? 0.f : From.Pan;
		switch (Event.What)
		{
		case moto::Happening::GateDrop:
			Out.Play(moto::Noise_::Gate, 1.f);
			Out.Play(moto::Noise_::Cheer, 0.7f);
			break;
		case moto::Happening::Landed: Out.Play(moto::Noise_::Land, Loud * FMath::Clamp(Event.Amount * 0.07f, 0.1f, 1.f), Pan); break;
		case moto::Happening::CleanLanding:
			if (bMine)
			{
				Out.Play(moto::Noise_::Clean, 0.45f);
			}
			break;
		case moto::Happening::Crashed: Out.Play(moto::Noise_::Crash, Loud, Pan); break;
		case moto::Happening::Bumped: Out.Play(moto::Noise_::Bump, Loud * 0.7f, Pan); break;
		case moto::Happening::TrickDone:
		case moto::Happening::Holeshot:
		case moto::Happening::LastLap:
		case moto::Happening::Finished:
			if (bMine)
			{
				Out.Play(moto::Noise_::Cheer, 0.8f);
			}
			break;
		default: break;
		}
	}
}
