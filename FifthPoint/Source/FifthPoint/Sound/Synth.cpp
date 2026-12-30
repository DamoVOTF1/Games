#include "Sound/Synth.h"

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

namespace fp
{
	void Synth::SetVolumes(const Tuning& Tune)
	{
		const auto Of = [&Tune](const char* Key) { return Tune.Number("Sounds", "Mix", Key); };
		VolAll.store(Of("Everything"));
		VolEngine.store(Of("Engines"));
		VolMusic.store(Of("Music"));
		VolRadio.store(Of("Radio"));
		VolBangs.store(Of("Bangs"));
	}

	void Synth::SetShip(float InPower, float InBurner, float InBig, float Inside)
	{
		PowerTo.store(InPower);
		BurnTo.store(InBurner);
		BigTo.store(InBig);
		InTo.store(Inside);
	}

	void Synth::Play(Noise What, float Loud, float Pan)
	{
		const uint32_t At = Written.load();
		Note& N = Notes[At % Notes.size()];
		N.What.store(static_cast<int>(What));
		N.Loud.store(Loud);
		N.Pan.store(Pan);
		Written.store(At + 1);
	}

	void Synth::Speak(const std::vector<int16_t>* Samples, int PerSecond)
	{
		VoiceRate.store(PerSecond);
		Voice.store(Samples);
		VoiceNumber.store(VoiceNumber.load() + 1);
	}

	float Synth::Hiss()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(static_cast<int32_t>(Seed)) / 2147483648.f;
	}

	float Synth::Sound(Shot& S, float Dt)
	{
		const float T = S.Age;
		const float N = Hiss();
		const auto Tone = [&](float At) {
			S.Phase += At * Dt;
			S.Phase -= std::floor(S.Phase);
			return std::sin(2.f * Pi * S.Phase);
		};
		const auto Ends = [&](float After) { S.Age = T > After ? -1.f : T + Dt; };
		switch (S.What)
		{
		case Noise::Tick: Ends(0.06f); return 0.16f * Tone(1250.f) * std::exp(-T * 90.f);
		case Noise::Pick: Ends(0.35f); return 0.20f * Tone(T < 0.07f ? 520.f : 780.f) * std::exp(-T * 11.f);
		case Noise::Step: Ends(0.9f); return 0.17f * Tone(T < 0.12f ? 587.f : T < 0.24f ? 740.f : 880.f) * std::exp(-std::fmod(std::min(T, 0.24f), 0.12f) * 6.f) * std::exp(-std::max(0.f, T - 0.24f) * 6.f);
		case Noise::RadioOn: Ends(0.13f); S.Low += 0.45f * (N - S.Low); return 0.20f * (N - S.Low) * std::exp(-T * 24.f) + 0.09f * Tone(1720.f) * (T < 0.05f ? 1.f : 0.f);
		case Noise::RadioOff: Ends(0.20f); S.Low += 0.45f * (N - S.Low); return 0.24f * (N - S.Low) * std::exp(-T * 17.f);
		case Noise::Scrape:
			Ends(1.0f);
			S.Low += 0.16f * (N - S.Low);
			return 1.1f * Tone(52.f + 50.f * std::exp(-T * 26.f)) * std::exp(-T * 9.f) + 1.5f * S.Low * std::exp(-T * 6.f) * (0.6f + 0.4f * std::sin(T * 95.f)) + 0.10f * std::sin(T * 4100.f) * std::exp(-T * 11.f);
		case Noise::Cross:
		{
			// Everything rushes in, stops, and lets go
			Ends(5.0f);
			const float Up = std::min(T / 1.5f, 1.f);
			S.Low += (0.01f + 0.10f * Up * Up) * (N - S.Low);
			const float Rush = T < 1.5f ? 2.0f * S.Low * Up * Up : 0.f;
			const float After = T < 1.5f ? 0.f : T - 1.5f;
			const float Bang = T < 1.5f ? 0.f : 1.2f * Tone(34.f + 70.f * std::exp(-After * 7.f)) * std::exp(-After * 1.5f) + 1.2f * S.Low * std::exp(-After * 2.2f);
			return Rush + Bang;
		}
		case Noise::Clamp:
			Ends(0.9f);
			S.Low += 0.20f * (N - S.Low);
			return 0.9f * Tone(64.f + 46.f * std::exp(-T * 34.f)) * std::exp(-T * 10.f) + 1.1f * S.Low * std::exp(-T * 20.f) + 0.13f * std::sin(T * 2710.f) * std::exp(-T * 7.f) + 0.08f * std::sin(T * 6230.f) * std::exp(-T * 9.f);
		case Noise::Door:
			Ends(2.4f);
			S.Low += 0.05f * (N - S.Low);
			return (1.6f * S.Low + 0.20f * Tone(48.f + 7.f * T)) * std::min(1.f, T * 5.f) * Clamp((2.4f - T) * 2.f, 0.f, 1.f);
		default: S.Age = -1.f; return 0.f;
		}
	}

	void Synth::Music(float Dt, float& Left, float& Right)
	{
		// Four slow chords, each of which slides into the next
		static constexpr float Chords[4][4] = {{73.42f, 110.f, 174.61f, 329.63f}, {58.27f, 116.54f, 174.61f, 293.66f}, {87.31f, 130.81f, 220.f, 392.f}, {65.41f, 98.f, 164.81f, 293.66f}};
		static constexpr float Bells[8] = {587.33f, 880.f, 659.26f, 1174.66f, 698.46f, 880.f, 523.25f, 783.99f};
		const int Which = static_cast<int>(Clock / 11.f) % 4;
		float L = 0.f, R = 0.f;
		for (int I = 0; I < 8; ++I)
		{
			const size_t K = static_cast<size_t>(I);
			const float Want = Chords[Which][I / 2] * (I % 2 ? 1.0035f : 0.9970f);
			Pitch[K] = Pitch[K] <= 0.f ? Want : Pitch[K] + (Want - Pitch[K]) * std::min(1.f, Dt * 1.2f);
			Turn[K] += Pitch[K] * Dt;
			Turn[K] -= std::floor(Turn[K]);
			const float A = Turn[K] * 2.f * Pi;
			const float Swell = 0.55f + 0.45f * std::sin(Clock * (0.13f + 0.021f * static_cast<float>(I)) + static_cast<float>(I) * 1.7f);
			const float S = (std::sin(A) + 0.32f * std::sin(2.f * A) * Swell + 0.16f * std::sin(3.f * A) * Swell) * Swell * (I < 2 ? 0.34f : 0.17f);
			(I % 2 ? L : R) += S;
			(I % 2 ? R : L) += S * 0.35f;
		}
		SmoothLeft += (L - SmoothLeft) * std::min(1.f, Dt * 5200.f);
		SmoothRight += (R - SmoothRight) * std::min(1.f, Dt * 5200.f);
		// A bell now and then, a long way off
		const int Now = static_cast<int>(Clock / 2.75f);
		if (Now != Beat)
		{
			Beat = Now;
			if ((Now * 7 + Now / 5) % 5 < 2)
			{
				BellAge = 0.f;
				BellPitch = Bells[(Now * 5 + Now / 3) % 8];
			}
		}
		BellAge += Dt;
		Bell += BellPitch * Dt;
		Bell -= std::floor(Bell);
		const float Ding = 0.085f * std::sin(2.f * Pi * Bell + 0.8f * std::sin(4.f * Pi * Bell) * std::exp(-BellAge * 3.f)) * std::exp(-BellAge * 1.5f) * std::min(1.f, BellAge * 120.f);
		const uint32_t Size = static_cast<uint32_t>(Echo.size());
		const float Late = Echo[(EchoAt + Size - 21000u) % Size], Later = Echo[(EchoAt + Size - 33500u) % Size];
		Echo[EchoAt] = Ding + 0.10f * (SmoothLeft + SmoothRight) + 0.52f * Late;
		EchoAt = (EchoAt + 1) % Size;
		Left = SmoothLeft + 0.6f * Ding + 0.75f * Late;
		Right = SmoothRight + 0.6f * Ding + 0.75f * Later;
	}

	void Synth::Render(float* Out, int Frames)
	{
		const float Dt = 1.f / Rate;
		const uint32_t Newest = Written.load();
		for (; Taken != Newest; ++Taken)
		{
			if (Newest - Taken > Notes.size())
			{
				continue;
			}
			const Note& N = Notes[Taken % Notes.size()];
			Shot* To = &Shots[0];
			for (Shot& S : Shots)
			{
				if (S.Age < 0.f)
				{
					To = &S;
					break;
				}
				To = S.Age > To->Age ? &S : To;
			}
			*To = Shot();
			To->What = static_cast<Noise>(N.What.load());
			To->Loud = N.Loud.load();
			To->Pan = N.Pan.load();
			To->Age = 0.f;
		}
		if (VoiceTaken != VoiceNumber.load())
		{
			VoiceTaken = VoiceNumber.load();
			Talking = Voice.load();
			TalkAt = 0.0;
		}
		const float Step = static_cast<float>(VoiceRate.load()) / Rate;
		const float All = VolAll.load(), VEngine = VolEngine.load(), VMusic = VolMusic.load(), VRadio = VolRadio.load(), VBangs = VolBangs.load();
		const float ToPower = PowerTo.load(), ToBurn = BurnTo.load(), ToBig = BigTo.load(), ToIn = InTo.load(), ToMusic = MusicTo.load(), ToFade = Hush.load() > 0.5f ? 0.f : 1.f;
		const float Slow = std::min(1.f, Dt * 5.f), Slower = std::min(1.f, Dt * 1.2f);
		for (int I = 0; I < Frames; ++I)
		{
			Clock += Dt;
			Power += (ToPower - Power) * Slow;
			Burn += (ToBurn - Burn) * Slow * 1.6f;
			Big += (ToBig - Big) * Slow;
			In += (ToIn - In) * Slow;
			Tune_ += (ToMusic - Tune_) * Slower;
			Fade += (ToFade - Fade) * Slow * 2.f;

			// Your own engine, heard through the seat
			const float N = Hiss();
			Hum += (46.f + 30.f * Power + 12.f * Burn) * Dt;
			HumB += (69.4f + 45.5f * Power + 19.f * Burn) * Dt;
			Whine += (310.f + 420.f * Power + 160.f * Burn) * Dt;
			Hum -= std::floor(Hum);
			HumB -= std::floor(HumB);
			Whine -= std::floor(Whine);
			LowA += (0.010f + 0.022f * Power) * (N - LowA);
			LowB += 0.05f * (N - LowB);
			LowC += 0.05f * (LowB - LowC);
			const float Body = std::sin(2.f * Pi * Hum) + 0.5f * std::sin(4.f * Pi * Hum + 0.6f * std::sin(2.f * Pi * HumB)) + 0.35f * std::sin(2.f * Pi * HumB);
			float Mono = VEngine * ((0.05f + 0.11f * Power) * Body + (0.5f + 1.3f * Power) * LowA + 0.006f * Power * std::sin(2.f * Pi * Whine));
			Mono += VEngine * Burn * (2.1f * LowC * (1.f + 0.25f * std::sin(Clock * 61.f)) + 0.55f * LowB);
			// Hers, which are felt more than heard, and the air in the hangar
			LowD += 0.006f * (N - LowD);
			Rumble += 27.f * Dt;
			Rumble -= std::floor(Rumble);
			Mono += VEngine * Big * (2.4f * LowD + 0.16f * std::sin(2.f * Pi * Rumble) * (0.7f + 0.3f * std::sin(Clock * 1.9f)));
			Mono += In * (0.05f * LowB + 0.018f * std::sin(2.f * Pi * 100.f * Clock));
			float Left = Mono, Right = Mono;

			for (Shot& S : Shots)
			{
				if (S.Age >= 0.f)
				{
					const float A = Sound(S, Dt) * S.Loud * VBangs;
					Left += A * std::min(1.f, 1.f - S.Pan);
					Right += A * std::min(1.f, 1.f + S.Pan);
				}
			}

			// Everything else drops a little when somebody is talking
			float Said = 0.f;
			if (Talking)
			{
				const size_t At = static_cast<size_t>(TalkAt);
				if (At + 1 < Talking->size())
				{
					const float F = static_cast<float>(TalkAt - static_cast<double>(At));
					Said = Lerp(static_cast<float>((*Talking)[At]), static_cast<float>((*Talking)[At + 1]), F) / 32768.f * VRadio;
					TalkAt += static_cast<double>(Step * ToFade);
				}
				else
				{
					Talking = nullptr;
				}
			}
			Duck += ((Talking ? 1.f : 0.f) - Duck) * Slow * 1.5f;
			float MusicLeft = 0.f, MusicRight = 0.f;
			Music(Dt, MusicLeft, MusicRight);
			const float Under = 1.f - 0.45f * Duck;
			Left = Left * Under + MusicLeft * Tune_ * VMusic * Under + Said;
			Right = Right * Under + MusicRight * Tune_ * VMusic * Under + Said;
			// Loud things are squeezed, never clipped
			Out[I * 2] = std::tanh(Left * All * Fade);
			Out[I * 2 + 1] = std::tanh(Right * All * Fade);
		}
		if (Clock > 7000.f)
		{
			Clock = 0.f;
		}
	}
}
