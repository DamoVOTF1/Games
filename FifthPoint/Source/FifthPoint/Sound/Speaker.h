// Gives Unreal what Synth makes, as one steady stream, and tells Synth what is going on.
#pragma once

#include "Components/SynthComponent.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Mission/Mission.h"
#include "Sound/Synth.h"
#include "Speaker.generated.h"

/** The stream itself. Unreal asks it for sound from the audio thread. */
UCLASS()
class USpaceStream : public USynthComponent
{
	GENERATED_BODY()

public:
	USpaceStream(const FObjectInitializer& Initializer);

	fp::Synth Out;

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;
};

UCLASS()
class ASpeaker : public AActor
{
	GENERATED_BODY()

public:
	ASpeaker();

	void Setup(const fp::Tuning& Tune);
	/** What the pilot hears, with whatever has just happened. */
	void Hear(const fp::Mission& M);
	/** In the menus there is only music. */
	void Rest();
	/** Somebody on the mission board, who is in the room and not on the radio. */
	void Read(const FString& Page);
	void Play(fp::Noise What, float Loud = 1.f);
	void Hush() { Stream->Out.Speak(nullptr, 24000); }
	void Cut() { Stream->Out.Cut(); }
	void Quiet(bool bPaused) { Stream->Out.Quiet(bPaused); }

private:
	UPROPERTY()
	TObjectPtr<USpaceStream> Stream;

	int32 Beats = 0;
};
