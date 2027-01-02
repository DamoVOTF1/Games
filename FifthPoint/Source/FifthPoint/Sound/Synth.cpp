#include "Sound/Synth.h"

#include "Flight/Gate.h"
#include "Rules/Basics.h"
#include "Rules/Tuning.h"

namespace fp
{
	void Synth::SetVolumes(const Tuning& Tune)
	{
		const auto Of = [&Tune](const char* Key) { return Tune.Number("Sounds", "Mix", Key); };
		VolAll.store(Of("Everything"));
		VolEngine.store(Of("Engines"));
		VolJets.store(Of("Jets"));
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
		case Noise::RadioOn: Ends(0.13f); S.Low += 0.45f * (N - S.Low); return 0.020f * (N - S.Low) * std::exp(-T * 30.f) + 0.030f * Tone(1720.f) * (T < 0.04f ? 1.f : 0.f);
		case Noise::RadioOff: Ends(0.20f); S.Low += 0.45f * (N - S.Low); return 0.022f * (N - S.Low) * std::exp(-T * 24.f);
		case Noise::Scrape:
			Ends(1.0f);
			S.Low += 0.16f * (N - S.Low);
			return 1.1f * Tone(52.f + 50.f * std::exp(-T * 26.f)) * std::exp(-T * 9.f) + 1.5f * S.Low * std::exp(-T * 6.f) * (0.6f + 0.4f * std::sin(T * 95.f)) + 0.10f * std::sin(T * 4100.f) * std::exp(-T * 11.f);
		case Noise::Cross:
		{
			// The same clock as the picture: a dead place that groans, thunder, light coming, and then being let out of it
			const float Real = S.Age;
			const float Way = Real * Gate::Rate;
			S.Age = Way > 16.4f ? -1.f : Real + Dt;
			const float Coming = Clamp(1.f - (Gate::Mouth - Way) / 4.f, 0.f, 1.f);
			const bool bDark = Way < Gate::Mouth;
			const float Flash = bDark ? Gate::Thunder(Way) : 0.f;
			S.Low += (bDark ? 0.010f + 0.05f * Flash + 0.16f * Coming * Coming * Coming : 0.05f) * (N - S.Low);
			if (bDark)
			{
				const float Begin = std::min(1.f, Way * 1.5f);
				const float Groan = std::sin(2.f * Pi * 31.f * Way + 2.2f * std::sin(Way * 1.3f)) * (0.55f + 0.45f * std::sin(Way * 0.8f)) + 0.45f * std::sin(2.f * Pi * 46.6f * Way + 1.7f * std::sin(Way * 2.1f + 1.f));
				const float Rise = 0.16f * std::sin(2.f * Pi * (90.f * Way + 14.f * Way * Way)) * Coming * Coming;
				return Begin * (0.30f * Groan + 3.0f * S.Low * (0.5f + 0.5f * std::sin(Way * 0.7f + 2.f)) + 3.4f * S.Low * Flash + 2.6f * S.Low * Coming * Coming + Rise);
			}
			const float Torn = Way - Gate::Mouth - 0.34f, Through = Way - Gate::Out, Ended = Way - (Gate::Shut - 0.55f);
			float Out = 0.f;
			const auto Boom = [&](float After, float Low, float High, float Fade_) { return After < 0.f ? 0.f : std::sin(2.f * Pi * (Low * After + High / 8.f * (1.f - std::exp(-8.f * After)))) * std::exp(-After * Fade_); };
			Out += 1.5f * Boom(Torn, 33.f, 90.f, 1.3f) + (Torn > 0.f ? 2.6f * S.Low * std::exp(-Torn * 1.5f) : 0.f);
			Out += 1.3f * Boom(Through, 41.f, 130.f, 2.0f) + (Through > 0.f ? 2.6f * S.Low * std::exp(-Through * 1.9f) : 0.f);
			// It sings while it is open
			const float Open = Smooth(0.f, 0.6f, Torn) * (1.f - Smooth(Gate::Crossing - 0.6f, Gate::Shut - 0.5f, Way)) * (0.45f + 0.55f * std::exp(-std::max(0.f, Through) * 0.8f));
			Out += Open * (0.10f * std::sin(2.f * Pi * 392.f * Way + 3.f * std::sin(Way * 5.3f)) + 0.08f * std::sin(2.f * Pi * 587.f * Way + 2.f * std::sin(Way * 7.1f)) + 0.22f * std::sin(2.f * Pi * 65.f * Way + 1.5f * std::sin(Way * 3.f)));
			Out += Ended < 0.f ? 1.4f * S.Low * Smooth(-0.9f, 0.f, Ended) : 0.9f * Boom(Ended, 38.f, 60.f, 2.6f);
			return Out;
		}
		case Noise::Warn: Ends(0.55f); return 0.30f * Tone(std::fmod(T, 0.27f) < 0.13f ? 880.f : 660.f) * (std::fmod(T, 0.27f) < 0.24f ? 1.f : 0.f) * std::min(1.f, T * 200.f);
		case Noise::Lock: Ends(0.45f); return 0.20f * Tone(T < 0.09f ? 660.f : T < 0.18f ? 880.f : 1320.f) * std::exp(-std::max(0.f, T - 0.18f) * 12.f);
		case Noise::Open:
		{
			// Somewhere ahead, something tears, and then it sings
			Ends(5.5f);
			S.Low += 0.045f * (N - S.Low);
			const float Torn = std::max(0.f, T - 0.34f);
			const float Boom = T < 0.34f ? 0.f : std::sin(2.f * Pi * (31.f * Torn + 11.f * (1.f - std::exp(-8.f * Torn)))) * std::exp(-Torn * 1.2f);
			const float Sing = Smooth(0.f, 0.6f, Torn) * std::exp(-Torn * 0.55f) * (0.07f * std::sin(2.f * Pi * 392.f * T + 3.f * std::sin(T * 5.3f)) + 0.05f * std::sin(2.f * Pi * 587.f * T + 2.f * std::sin(T * 7.1f)) + 0.16f * std::sin(2.f * Pi * 65.f * T + 1.5f * std::sin(T * 3.f)));
			return 1.1f * Boom + 2.2f * S.Low * (Torn > 0.f ? std::exp(-Torn * 1.3f) : 0.f) + Sing;
		}
		case Noise::Through:
			Ends(1.6f);
			S.Low += (0.02f + 0.16f * std::exp(-T * 3.f)) * (N - S.Low);
			return 0.9f * Tone(38.f + 90.f * std::exp(-T * 7.f)) * std::exp(-T * 2.8f) + 1.7f * S.Low * std::exp(-T * 3.f);
		case Noise::Shot:
			Ends(0.16f);
			S.Low += 0.35f * (N - S.Low);
			return 0.52f * Tone(74.f + 260.f * std::exp(-T * 60.f)) * std::exp(-T * 30.f) + 0.42f * S.Low * std::exp(-T * 46.f);
		case Noise::Launch:
			Ends(1.5f);
			S.Low += (T < 0.14f ? 0.10f : 0.05f + 0.10f * std::exp(-(T - 0.14f) * 2.f)) * (N - S.Low);
			return (T < 0.14f ? 0.5f * Tone(58.f) * std::exp(-T * 18.f) : 1.5f * S.Low * std::min(1.f, (T - 0.14f) * 30.f) * std::exp(-(T - 0.14f) * 2.4f)) + 0.2f * S.Low;
		case Noise::Hit: Ends(0.22f); return 0.17f * Tone(1480.f) * std::exp(-T * 24.f) + 0.06f * std::sin(T * 14100.f) * std::exp(-T * 40.f);
		case Noise::Blast:
			Ends(1.8f);
			S.Low += (0.03f + 0.2f * std::exp(-T * 6.f)) * (N - S.Low);
			return 0.85f * Tone(36.f + 70.f * std::exp(-T * 9.f)) * std::exp(-T * 3.4f) + 1.4f * S.Low * std::exp(-T * 3.2f);
		case Noise::Tag: Ends(0.7f); return 0.19f * Tone(T < 0.10f ? 988.f : 1319.f) * std::exp(-std::max(0.f, T - 0.10f) * 7.f);
		case Noise::Empty: Ends(0.12f); return 0.20f * Tone(190.f) * std::exp(-T * 30.f);
		case Noise::Clamp:
			Ends(0.9f);
			S.Low += 0.20f * (N - S.Low);
			return 0.9f * Tone(64.f + 46.f * std::exp(-T * 34.f)) * std::exp(-T * 10.f) + 1.1f * S.Low * std::exp(-T * 20.f) + 0.13f * std::sin(T * 2710.f) * std::exp(-T * 7.f) + 0.08f * std::sin(T * 6230.f) * std::exp(-T * 9.f);
		case Noise::Door:
			Ends(2.4f);
			S.Low += 0.05f * (N - S.Low);
			return (1.6f * S.Low + 0.20f * Tone(48.f + 7.f * T)) * std::min(1.f, T * 5.f) * Clamp((2.4f - T) * 2.f, 0.f, 1.f);
		case Noise::Servo:
		{
			// The legs. A latch, two motors that are not quite the same, and the whole thing comes through the floor
			Ends(2.3f);
			S.Low += 0.12f * (N - S.Low);
			const float Turning = std::min(1.f, T * 6.f) * Clamp((2.3f - T) * 5.f, 0.f, 1.f);
			const auto Motor_ = [T](float At) { return std::sin(2.f * Pi * At * (T + 0.03f * std::exp(-T * 3.f))); };
			const float Both = 0.5f * Motor_(118.f) + 0.35f * Motor_(173.f) + 0.18f * Motor_(354.f);
			return 0.9f * S.Low * std::exp(-T * 26.f) + Turning * (0.30f * Both * (0.8f + 0.2f * Motor_(11.f)) + 0.20f * S.Low);
		}
		case Noise::Crash:
		{
			// Two hulls meeting, from inside one of them: the blow, the frame ringing, and metal giving way after it
			Ends(2.2f);
			S.Low += (0.03f + 0.35f * std::exp(-T * 9.f)) * (N - S.Low);
			const float Ring = 0.16f * std::sin(T * 1130.f) * std::exp(-T * 5.f) + 0.11f * std::sin(T * 2477.f) * std::exp(-T * 7.f) + 0.07f * std::sin(T * 4013.f) * std::exp(-T * 11.f);
			const float Groan = 0.20f * std::sin(2.f * Pi * (71.f * T + 1.6f * std::sin(T * 9.f))) * Smooth(0.15f, 0.5f, T) * std::exp(-T * 1.6f);
			return 1.5f * Tone(38.f + 80.f * std::exp(-T * 22.f)) * std::exp(-T * 5.f) + 2.0f * S.Low * std::exp(-T * 3.2f) + Ring + Groan;
		}
		case Noise::Siren:
		{
			// Something does not work any more
			Ends(1.1f);
			const float On = std::fmod(T, 0.36f);
			return 0.24f * (Tone(740.f) + 0.35f * std::sin(2.f * Pi * 1480.f * T)) * (On < 0.20f ? std::min(1.f, On * 90.f) * std::min(1.f, (0.20f - On) * 60.f) : 0.f);
		}
		case Noise::Boom:
			// The player's own ship. All of it at once, and then there is no air left to hear the rest through
			Ends(1.4f);
			S.Low += (0.02f + 0.5f * std::exp(-T * 7.f)) * (N - S.Low);
			return (2.0f * Tone(28.f + 95.f * std::exp(-T * 10.f)) * std::exp(-T * 2.2f) + 2.8f * S.Low * std::exp(-T * 2.0f)) * Clamp((1.25f - T) * 3.f, 0.f, 1.f);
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
		if (Cutting.exchange(false))
		{
			for (Shot& S : Shots)
			{
				S.Age = S.What == Noise::Cross ? -1.f : S.Age;
			}
		}
		if (VoiceTaken != VoiceNumber.load())
		{
			VoiceTaken = VoiceNumber.load();
			Talking = Voice.load();
			TalkAt = 0.0;
		}
		const float Step = static_cast<float>(VoiceRate.load()) / Rate;
		const float All = VolAll.load(), VEngine = VolEngine.load(), VJets = VolJets.load(), VMusic = VolMusic.load(), VRadio = VolRadio.load(), VBangs = VolBangs.load();
		const float ToPower = PowerTo.load(), ToBurn = BurnTo.load(), ToBig = BigTo.load(), ToIn = InTo.load(), ToJet = JetTo.load(), ToMusic = MusicTo.load(), ToFade = Hush.load() > 0.5f ? 0.f : 1.f;
		const float Slow = std::min(1.f, Dt * 5.f), Slower = std::min(1.f, Dt * 1.2f);
		for (int I = 0; I < Frames; ++I)
		{
			Clock += Dt;
			Power += (ToPower - Power) * Slow;
			Burn += (ToBurn - Burn) * Slow * 1.6f;
			Big += (ToBig - Big) * Slow;
			In += (ToIn - In) * Slow;
			Jet += (ToJet - Jet) * std::min(1.f, Dt * 38.f);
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
			float Mono = VEngine * ((0.05f + 0.11f * Power) * Body + (0.3f + 0.7f * Power) * LowA + 0.006f * Power * std::sin(2.f * Pi * Whine));
			Mono += VEngine * Burn * (1.7f * LowC * (1.f + 0.25f * std::sin(Clock * 61.f)) + 0.10f * LowB);
			// Hers, which are felt more than heard, and the air in the hangar
			LowD += 0.006f * (N - LowD);
			Rumble += 27.f * Dt;
			Rumble -= std::floor(Rumble);
			Mono += VEngine * Big * (2.4f * LowD + 0.16f * std::sin(2.f * Pi * Rumble) * (0.7f + 0.3f * std::sin(Clock * 1.9f)));
			Mono += In * (0.05f * LowB + 0.018f * std::sin(2.f * Pi * 100.f * Clock));
			// The small jets. There is nothing outside to carry a hiss, so all that gets in is a dull rush through the frame
			JetA += 0.045f * (N - JetA);
			JetB += 0.004f * (JetA - JetB);
			Mono += VJets * Jet * 2.2f * (JetA - JetB);
			float Left = Mono, Right = Mono;

			for (Shot& S : Shots)
			{
				if (S.Age >= 0.f)
				{
					const float A = Sound(S, Dt * ToFade) * S.Loud * VBangs;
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
