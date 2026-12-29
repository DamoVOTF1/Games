#include "Sound/Speaker.h"

UCircuitStream::UCircuitStream(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	NumChannels = 2;
	bIsUISound = true; // comes from nowhere in particular
}

bool UCircuitStream::Init(int32& SampleRate)
{
	NumChannels = 2;
	Out.SetRate(SampleRate);
	return true;
}

int32 UCircuitStream::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	Out.Render(OutAudio, NumSamples / 2);
	return NumSamples;
}

ASpeaker::ASpeaker()
{
	PrimaryActorTick.bCanEverTick = false;
	Stream = CreateDefaultSubobject<UCircuitStream>(TEXT("Stream"));
	RootComponent = Stream;
}

void ASpeaker::Setup(const circuit::Tuning& Tune, float Master)
{
	Stream->Out.SetVolumes(Tune, Master);
	if (!Stream->IsPlaying())
	{
		Stream->Start();
	}
}

void ASpeaker::Play(circuit::Noise What, float Loud)
{
	Stream->Out.Play(What, Loud);
}

void ASpeaker::Pause(bool bPaused)
{
	Stream->Out.Pause(bPaused);
}

void ASpeaker::Hear(const circuit::Race& Race, bool bRacing, bool bStanding)
{
	circuit::Engines& Out = Stream->Out;
	Out.SetKarts(!Race.Cars.empty() && Race.Cars[0].Machine.Made.ClutchBite > 0.f);
	// Left and right of your kart, or of the middle when nobody is driving
	const circuit::V2 Ear = bRacing && !Race.Cars.empty() ? Race.Cars[0].Machine.Where : circuit::V2{};
	const auto Side = [Ear](const circuit::V2& At) { return FMath::Clamp((At.X - Ear.X) / 60.f, -1.f, 1.f) * 0.75f; };
	for (int32 I = 0; I < circuit::Engines::Most; ++I)
	{
		if (I >= static_cast<int32>(Race.Cars.size()))
		{
			Out.SetEngine(I, 0.f, 0.f, 0.f, 0.f);
			continue;
		}
		const circuit::Car& Car = Race.Cars[I].Machine;
		// Yours is the one you need to hear. The others are louder when they are close to you.
		float Loud = 0.16f;
		if (bRacing)
		{
			const float Away = (Car.Where - Race.Cars[0].Machine.Where).Length();
			Loud = I == 0 ? 0.85f : 0.05f + 0.22f / (1.f + FMath::Square(Away / 22.f));
		}
		if (bStanding)
		{
			// In the pits yours is off, and the others are warming up somewhere behind you.
			Loud = I == 0 ? 0.f : 0.035f;
		}
		const float Gas = Car.ShiftLeft > 0.f ? 0.f : Race.Now == circuit::Stage::Racing ? Car.Gas : FMath::Clamp(Car.Revs / Car.Made.Redline, 0.f, 1.f);
		Out.SetEngine(I, Car.Revs / Car.Made.Redline, Gas, Loud, Side(Car.Where));
	}
	float Squeal = 0.f;
	float Rough = 0.f;
	float Wind = 0.f;
	if (bRacing && !Race.Cars.empty())
	{
		const circuit::Car& Mine = Race.Cars[0].Machine;
		const float Fast = FMath::Clamp(Mine.Speed() / 40.f, 0.f, 1.f);
		for (const circuit::Wheel& W : Mine.Wheels)
		{
			const bool bRoad = W.On == circuit::Ground::Tarmac || W.On == circuit::Ground::Paved;
			Squeal = FMath::Max(Squeal, bRoad ? circuit::Smooth(1.05f, 2.0f, W.Slip) * FMath::Clamp(W.Load / (Mine.Made.UsualLoad * 1.4f), 0.f, 1.f) * FMath::Min(1.f, Fast * 5.f) : 0.f);
			Rough += (W.On == circuit::Ground::Kerb ? 0.30f : bRoad ? 0.02f : 0.25f) * Fast;
		}
		Wind = Fast * Fast * 0.6f;
	}
	Out.SetTyres(Squeal, Rough, Wind);
	if (bRacing && !Race.Cars.empty() && Race.Cars[0].PitLeft > 0.f && Race.Cars[0].PitLeft < GunDue - 0.25f)
	{
		Out.Play(circuit::Noise::Gun, 0.6f);
		GunDue = Race.Cars[0].PitLeft - 0.32f;
	}

	for (const circuit::Event& Event : Race.Events)
	{
		const bool bMine = Event.Who == 0 && bRacing;
		const float Near = bMine ? 1.f : bRacing ? 0.35f : 0.2f;
		switch (Event.What)
		{
		case circuit::Happening::Light: Out.Play(circuit::Noise::Beep, bRacing ? 0.8f : 0.f); break;
		case circuit::Happening::Go: Out.Play(circuit::Noise::Go, bRacing ? 0.9f : 0.f); break;
		case circuit::Happening::Hit: Out.Play(circuit::Noise::Hit, Near * FMath::Clamp(Event.Amount * 0.16f, 0.15f, 1.f), Side(Event.At)); break;
		case circuit::Happening::Fell: Out.Play(circuit::Noise::Crunch, Near * (Event.Amount > 0.5f ? 0.6f : 0.3f), Side(Event.At)); break;
		case circuit::Happening::RanOver: Out.Play(circuit::Noise::Hit, Near * 0.5f * Event.Amount, Side(Event.At)); break;
		case circuit::Happening::Wall:
			Out.Play(circuit::Noise::Wall, Near * FMath::Clamp(Event.Amount * 0.13f, 0.15f, 1.f), Side(Event.At));
			if (Event.More > 0.08f || Event.Amount > 8.f)
			{
				Out.Play(circuit::Noise::Crunch, Near * FMath::Clamp(0.3f + Event.More, 0.f, 1.f), Side(Event.At));
			}
			break;
		case circuit::Happening::PitStop: GunDue = bMine ? Event.Amount : GunDue; break;
		case circuit::Happening::PitDone:
			if (bMine)
			{
				Out.Play(circuit::Noise::Go, 0.45f);
			}
			break;
		case circuit::Happening::ShiftUp:
			if (bMine)
			{
				Out.Play(circuit::Noise::Shift, 0.6f);
			}
			break;
		case circuit::Happening::BestLap:
			if (bMine && Race.Cars[0].Lap > 1)
			{
				Out.Play(circuit::Noise::Chime, 0.8f);
			}
			break;
		case circuit::Happening::Finished:
			if (bMine)
			{
				Out.Play(circuit::Noise::Flag, 1.f);
			}
			break;
		default: break;
		}
	}
}
