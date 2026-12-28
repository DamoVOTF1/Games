// Gives Unreal what Racket makes, as one steady stream, and tells Racket what is going on.
#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "GameFramework/Actor.h"
#include "Race/Race.h"
#include "Sound/Racket.h"
#include "MotoSpeaker.generated.h"

/** The stream itself. Unreal asks it for sound from the audio thread. */
UCLASS()
class UMotoStream : public USynthComponent
{
	GENERATED_BODY()

public:
	UMotoStream(const FObjectInitializer& Initializer);

	moto::Racket Out;

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;
};

UCLASS()
class AMotoSpeaker : public AActor
{
	GENERATED_BODY()

public:
	AMotoSpeaker();

	void Setup(const moto::Tuning& Tune);
	/** Who is whoever the camera is with. Right is the way the camera's right hand points. */
	void Hear(const moto::Race& Race, int32 Who, const std::vector<moto::Event>& Events, const FVector& Eye, const FVector& Right, float DeltaSeconds);
	void Play(moto::Noise_ What, float Loud = 1.f);
	void Quiet(bool bPaused);

private:
	UPROPERTY()
	TObjectPtr<UMotoStream> Stream;

	float NextHorn = 6.f;
};
