// Gives the mixer to Unreal as one steady stream, and loads the files from Content/Sounds.
// What is heard, and when, is decided in Soundscape.cpp.
#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "GameFramework/Actor.h"
#include "Sound/Soundscape.h"
#include "CollapseSpeaker.generated.h"

/** The stream itself. Unreal asks it for sound from the audio thread. */
UCLASS()
class UCollapseStream : public USynthComponent
{
	GENERATED_BODY()

public:
	UCollapseStream(const FObjectInitializer& Initializer);

	collapse::Mixer Out;

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;
};

UCLASS()
class ACollapseSpeaker : public AActor
{
	GENERATED_BODY()

public:
	ACollapseSpeaker();

	/** Reads Sounds.ini and loads whatever it needs. */
	void Setup(const collapse::Tuning& Tune);
	/** Only the volumes, for while a slider moves. */
	void SetVolumes(const collapse::Tuning& Tune);
	void Hear(const collapse::Simulation& Sim, const std::vector<collapse::Event>& Events);
	/** Sim is null on the start screen. */
	void Surround(const collapse::Simulation* Sim, float DeltaSeconds);
	/** One of the sounds in Sounds.ini, for menus. */
	void Click(const char* Name);

private:
	collapse::Mixer::Sound Find(const std::string& Name);

	UPROPERTY()
	TObjectPtr<UCollapseStream> Stream;

	collapse::Soundscape Ears;
	TMap<FString, collapse::Mixer::Sound> Loaded;
};
