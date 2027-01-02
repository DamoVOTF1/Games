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
	const bool bDead = M.Dead >= 0.f;
	const float Engine = M.Works(fp::Device::Engines) ? 1.f : 0.04f;
	const float Work = bDead ? 0.f : Engine * (M.bAboard ? (M.Me.Speed() > 24.f ? 0.9f : M.Thrown > 1.4f ? 0.22f : 0.05f) : M.Dock > 0.f ? 0.3f * (1.f - M.Dock) : M.Me.bBurning ? 1.f : 0.15f + 0.65f * M.Me.Throttle);
	// There is no sound in space. Nothing of hers can be heard but from inside her, through the deck
	const float Big = M.bAboard || M.Dock > 0.f ? 0.35f : 0.f;
	Out.SetShip(bThrough ? Work : M.Cross < fp::Gate::Mouth ? 0.10f : 0.f, M.Me.bBurning && !bDead ? 1.f : 0.f, Big, M.bAboard ? 1.f : fp::Smooth(0.f, 0.3f, M.Dock));
	Out.SetMusic(bThrough ? 0.72f : 0.f);
	const float Jets = FMath::Max(M.Me.Twist.Length() / 3.2f, fp::V3{FMath::Min(0.f, M.Me.Push.X), M.Me.Push.Y, M.Me.Push.Z}.Length() / 70.f);
	// Every couple of seconds for as long as there is no air coming
	const int32 Beat = FMath::FloorToInt32(M.Clock / 2.4f);
	if (!bDead && M.Dock <= 0.f && !M.Works(fp::Device::Life) && Beat != Beats)
	{
		Out.Play(fp::Noise::Siren, 0.7f);
	}
	Beats = Beat;
	Out.SetJets(bThrough && !bDead && M.Dock <= 0.f && (!M.bAboard || M.Thrown > 0.f) ? FMath::Clamp(Jets - 0.05f, 0.f, 1.f) : 0.f);

	for (const fp::Event& Event : M.Events)
	{
		switch (Event.What)
		{
		case fp::Happening::Said:
		{
			int32 PerSecond = 24000;
			Out.Play(fp::Noise::RadioOn, 0.8f);
			// On a line of its own: how fast it was recorded is only known once it has been read
			const std::vector<int16_t>* const Said = Style::Voice(Style::ToFString(M.Lines[Event.Which].Id), PerSecond);
			Out.Speak(Said, PerSecond);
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
		case fp::Happening::Held: Out.Play(fp::Noise::Lock, 0.8f); break;
		case fp::Happening::LetGo: Out.Play(fp::Noise::Pick, 0.8f); break;
		case fp::Happening::Go: Out.Play(fp::Noise::Tag, 0.6f); break;
		case fp::Happening::Waypoint: Out.Play(fp::Noise::Tag, 0.45f); break;
		case fp::Happening::Thrown: Out.Play(fp::Noise::Clamp, 0.9f); break;
		case fp::Happening::Popped: Out.Play(fp::Noise::Warn, 0.8f); break;
		case fp::Happening::Impact: Out.Play(fp::Noise::Warn, 1.f); break;
		case fp::Happening::Hurt: Out.Play(fp::Noise::Scrape, Event.Hard > 1.f ? 1.f : 0.45f); Out.Play(fp::Noise::Hit, 1.f); break;
		case fp::Happening::Lost: Out.Play(fp::Noise::Warn, 1.f); break;
		case fp::Happening::Shot: Out.Play(fp::Noise::Shot, 0.55f); break;
		case fp::Happening::Launched: Out.Play(fp::Noise::Launch, 0.9f); break;
		case fp::Happening::Struck: Out.Play(fp::Noise::Hit, 0.8f); break;
		case fp::Happening::Blast: Out.Play(fp::Noise::Hit, 0.9f); break; // the display says so. The bang does not get here
		case fp::Happening::Tagged: Out.Play(fp::Noise::Tag, 1.f); break;
		case fp::Happening::Empty: Out.Play(fp::Noise::Empty, 0.8f); break;
		case fp::Happening::Gear: Out.Play(fp::Noise::Servo, 0.55f); break;
		case fp::Happening::GearLocked: Out.Play(fp::Noise::Clamp, 0.45f); break;
		case fp::Happening::Docking: Out.Play(fp::Noise::Door, 0.9f); break;
		case fp::Happening::Damaged: Out.Play(fp::Noise::Crash, FMath::Clamp(0.25f + 1.1f * Event.Hard, 0.3f, 1.f)); break;
		case fp::Happening::DeviceDown: Out.Play(fp::Noise::Siren, 0.9f); break;
		case fp::Happening::DeviceUp: Out.Play(fp::Noise::Pick, 0.8f); break;
		case fp::Happening::AllWhole: Out.Play(fp::Noise::Lock, 0.9f); break;
		case fp::Happening::Failed: Out.Play(fp::Noise::Warn, 1.f); break;
		case fp::Happening::Destroyed:
			// Anybody else goes without a sound
			if (Event.Which == -1)
			{
				Out.Play(fp::Noise::Boom, 1.f);
			}
			break;
		case fp::Happening::Docked: Out.Play(fp::Noise::Clamp, 1.f); break;
		default: break;
		}
	}
}
