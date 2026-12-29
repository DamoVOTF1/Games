// Gives Unreal what Engines makes, as one steady stream, and tells Engines what is going on in the race.
#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "Sound/Engines.h"
#include "Speaker.generated.h"

/** The stream itself. Unreal asks it for sound from the audio thread. */
UCLASS()
class UCircuitStream : public USynthComponent
{
	GENERATED_BODY()

public:
	UCircuitStream(const FObjectInitializer& Initializer);

	circuit::Engines Out;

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

	void Setup(const circuit::Tuning& Tune, float Master);
	void Hear(const circuit::Race& Race, bool bRacing, bool bStanding = false);
	void Play(circuit::Noise What, float Loud = 1.f);
	void Pause(bool bPaused);

private:
	UPROPERTY()
	TObjectPtr<UCircuitStream> Stream;
	float GunDue = 0.f; // seconds of pit stop until the next wheel
};
