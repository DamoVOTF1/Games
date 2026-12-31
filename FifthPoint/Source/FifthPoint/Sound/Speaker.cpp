#include "Sound/Speaker.h"

#include "World/Style.h"

USpaceStream::USpaceStream(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	NumChannels = 2;
	bIsUISound = true; // comes from nowhere in particular
}

bool USpaceStream::Init(int32& SampleRate)
{
	NumChannels = 2;
	Out.SetRate(SampleRate);
	return true;
}

int32 USpaceStream::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	Out.Render(OutAudio, NumSamples / 2);
	return NumSamples;
}

ASpeaker::ASpeaker()
{
	PrimaryActorTick.bCanEverTick = false;
	Stream = CreateDefaultSubobject<USpaceStream>(TEXT("Stream"));
	RootComponent = Stream;
}

void ASpeaker::Setup(const fp::Tuning& Tune)
{
	Stream->Out.SetVolumes(Tune);
	if (!Stream->IsPlaying())
	{
		Stream->Start();
	}
}

void ASpeaker::Play(fp::Noise What, float Loud)
{
	Stream->Out.Play(What, Loud);
}

void ASpeaker::Read(const FString& Page)
{
	int32 PerSecond = 24000;
	const std::vector<int16_t>* Said = Style::Voice(Page, PerSecond);
	Stream->Out.Speak(Said, PerSecond);
}

void ASpeaker::Rest()
{
	Stream->Out.SetJets(0.f);
	Stream->Out.SetShip(0.f, 0.f, 0.f, 0.f);
	Stream->Out.SetMusic(1.f);
}

void ASpeaker::Hear(const fp::Mission& M)
{
	fp::Synth& Out = Stream->Out;
	const bool bThrough = M.Cross > fp::Gate::Out;
	const float Work = M.bAboard ? (M.Thrown > 0.9f ? 1.f : 0.05f) : M.Dock > 0.f ? 0.3f * (1.f - M.Dock) : M.Me.bBurning ? 1.f : 0.15f + 0.65f * M.Me.Throttle;
	// Her engines are at the back, and there is a lot of them.
	float Big = 0.f;
	if (const int32 Ship = M.Find("Warthog"); Ship >= 0)
	{
		const fp::V3 In = M.Things[Ship].Now.Inside(M.Me.Now.At);
		const float Away = (In - fp::V3{-390.f, fp::Clamp(In.Y, -66.f, 66.f), -4.f}).Length();
		const float Side = (In - fp::V3{fp::Clamp(In.X, -380.f, 380.f), 0.f, 0.f}).Length();
		Big = 1.f / (1.f + FMath::Square(Away / 170.f)) + 0.25f / (1.f + FMath::Square(FMath::Max(0.f, Side - 100.f) / 90.f));
	}
	Out.SetShip(bThrough ? Work : M.Cross < fp::Gate::Mouth ? 0.10f : 0.f, M.Me.bBurning ? 1.f : 0.f, FMath::Min(Big, 1.f), M.bAboard ? 1.f : fp::Smooth(0.f, 0.3f, M.Dock));
	Out.SetMusic(bThrough ? 0.72f : 0.f);
	const float Jets = FMath::Max(M.Me.Twist.Length() / 3.2f, fp::V3{FMath::Min(0.f, M.Me.Push.X), M.Me.Push.Y, M.Me.Push.Z}.Length() / 70.f);
	Out.SetJets(bThrough && M.Dock <= 0.f && !M.bAboard ? FMath::Clamp(Jets - 0.05f, 0.f, 1.f) : 0.f);

	// How loud somebody else's shooting is from here
	const auto Near = [&M](int32 Who) { return Who < 0 ? 0.f : 1.f / (1.f + FMath::Square((M.Things[Who].Now.At - M.Me.Now.At).Length() / 220.f)); };
	for (const fp::Event& Event : M.Events)
	{
		switch (Event.What)
		{
		case fp::Happening::Said:
		{
			int32 PerSecond = 24000;
			Out.Play(fp::Noise::RadioOn, 0.8f);
			Out.Speak(Style::Voice(Style::ToFString(M.Lines[Event.Which].Id), PerSecond), PerSecond);
			break;
		}
		case fp::Happening::Quiet: Out.Play(fp::Noise::RadioOff, 0.6f); break;
		case fp::Happening::StepDone:
			if (!M.Steps[Event.Which].Goal.empty())
			{
				Out.Play(fp::Noise::Step, 0.8f);
			}
			break;
		case fp::Happening::Scraped: Out.Play(fp::Noise::Scrape, FMath::Clamp(Event.Hard / 40.f, 0.25f, 1.f)); break;
		case fp::Happening::Strayed: Out.Play(fp::Noise::Warn, 1.f); break;
		case fp::Happening::Formed: Out.Play(fp::Noise::Lock, 0.9f); break;
		case fp::Happening::Waypoint: Out.Play(fp::Noise::Tag, 0.45f); break;
		case fp::Happening::Thrown: Out.Play(fp::Noise::Clamp, 0.9f); Out.Play(fp::Noise::Launch, 1.f); break;
		case fp::Happening::Hurt: Out.Play(fp::Noise::Scrape, Event.Hard > 1.f ? 1.f : 0.45f); Out.Play(fp::Noise::Hit, 1.f); break;
		case fp::Happening::Lost: Out.Play(fp::Noise::Warn, 1.f); break;
		case fp::Happening::TheirShot: if (const float Loud = Near(Event.Which); Loud > 0.04f) { Out.Play(fp::Noise::Shot, 0.5f * Loud); } break;
		case fp::Happening::TheirMissile: if (const float Loud = Near(Event.Which); Loud > 0.04f) { Out.Play(fp::Noise::Launch, 0.9f * Loud); } break;
		case fp::Happening::Opened: Out.Play(fp::Noise::Open, FMath::Clamp(0.7f + Event.Hard * 0.1f, 0.f, 1.f)); break;
		case fp::Happening::Through: Out.Play(fp::Noise::Through, Event.Hard > 1.f ? 1.f : 0.55f); break;
		case fp::Happening::Shot: Out.Play(fp::Noise::Shot, 0.55f); break;
		case fp::Happening::Launched: Out.Play(fp::Noise::Launch, 0.9f); break;
		case fp::Happening::Struck: Out.Play(fp::Noise::Hit, 0.8f); break;
		case fp::Happening::Blast: Out.Play(fp::Noise::Blast, 0.55f); Out.Play(fp::Noise::Hit, 0.9f); break;
		case fp::Happening::Tagged: Out.Play(fp::Noise::Tag, 1.f); break;
		case fp::Happening::Empty: Out.Play(fp::Noise::Empty, 0.8f); break;
		case fp::Happening::Docking: Out.Play(fp::Noise::Door, 0.9f); break;
		case fp::Happening::Docked: Out.Play(fp::Noise::Clamp, 1.f); break;
		default: break;
		}
	}
}
