#include "Sound/CollapseSpeaker.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"

UCollapseStream::UCollapseStream(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	NumChannels = 2;
	bIsUISound = true; // comes from nowhere in particular
}

bool UCollapseStream::Init(int32& SampleRate)
{
	NumChannels = 2;
	Out.SetRate(SampleRate);
	return true;
}

int32 UCollapseStream::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	Out.Render(OutAudio, NumSamples / 2);
	return NumSamples;
}

ACollapseSpeaker::ACollapseSpeaker()
{
	PrimaryActorTick.bCanEverTick = false;
	Stream = CreateDefaultSubobject<UCollapseStream>(TEXT("Stream"));
	RootComponent = Stream;
}

collapse::Mixer::Sound ACollapseSpeaker::Find(const std::string& Name)
{
	const FString Key = CollapseStyle::ToFString(Name);
	if (const collapse::Mixer::Sound* Known = Loaded.Find(Key))
	{
		return *Known;
	}
	const FString Path = FPaths::ProjectContentDir() / TEXT("Sounds") / Key + TEXT(".snd");
	TArray<uint8> Bytes;
	collapse::Mixer::Sound Made;
	if (FPaths::FileExists(Path) && FFileHelper::LoadFileToArray(Bytes, *Path))
	{
		const std::shared_ptr<collapse::Clip> Clip = std::make_shared<collapse::Clip>();
		if (Clip->Unpack(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			Made = Clip;
		}
	}
	Loaded.Add(Key, Made);
	return Made;
}

void ACollapseSpeaker::Setup(const collapse::Tuning& Tune)
{
	Ears.Read(Tune, [this](const std::string& Name) { return Find(Name); });
	for (const std::string& Name : Ears.Missing())
	{
		UE_LOG(LogCollapse, Warning, TEXT("No sound file called %s"), *CollapseStyle::ToFString(Name));
	}
	SetVolumes(Tune);
	if (!Stream->IsPlaying())
	{
		Stream->Start();
	}
}

void ACollapseSpeaker::SetVolumes(const collapse::Tuning& Tune)
{
	Ears.SetVolumes(Tune, Stream->Out);
}

void ACollapseSpeaker::Hear(const collapse::Simulation& Sim, const std::vector<collapse::Event>& Events)
{
	Ears.Hear(Sim, Events, Stream->Out);
}

void ACollapseSpeaker::Surround(const collapse::Simulation* Sim, float DeltaSeconds)
{
	Ears.Surround(Sim, DeltaSeconds, Stream->Out);
}

void ACollapseSpeaker::Click(const char* Name)
{
	Ears.Play(Name, Stream->Out);
}
