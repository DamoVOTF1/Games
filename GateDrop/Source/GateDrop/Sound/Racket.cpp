#include "Sound/Racket.h"

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

namespace moto
{
	void Racket::SetVolumes(const Tuning& Tune)
	{
		const auto Of = [&Tune](const char* Key) { return Tune.Number("Sounds", "Mix", Key); };
		VolAll.store(Of("Everything"));
		VolMine.store(Of("Engine"));
		VolOthers.store(Of("Others"));
		VolCrowd.store(Of("Crowd"));
		VolWind.store(Of("Wind"));
		VolDirt.store(Of("Dirt"));
		VolBangs.store(Of("Bangs"));
	}

	void Racket::Set(int Which, const Motor& To)
	{
		Wire& W = Wires[static_cast<size_t>(Which)];
		W.Revs.store(To.Revs);
		W.Gas.store(To.Gas);
		W.Loud.store(To.Loud);
		W.Pan.store(To.Pan);
	}

	void Racket::SetAround(float InDirt, float InWind, float InCrowd)
	{
		DirtTo.store(InDirt);
		WindTo.store(InWind);
		CrowdTo.store(InCrowd);
	}

	void Racket::Play(Noise_ What, float Loud, float Pan)
	{
		const uint32_t At = Written.load();
		Note& N = Notes[At % Notes.size()];
		N.What.store(static_cast<int>(What));
		N.Loud.store(Loud);
		N.Pan.store(Pan);
		Written.store(At + 1);
	}

	float Racket::RevsAt(float Speed, float Gas, bool bInAir)
	{
		constexpr float Gears[] = {0.f, 9.f, 14.5f, 20.f, 25.5f, 40.f};
		int Gear = 0;
		while (Gear < 4 && Speed > Gears[Gear + 1])
		{
			++Gear;
		}
		const float From = Gear == 0 ? 0.12f : 0.50f;
		const float Turn = Lerp(From, 0.95f, (Speed - Gears[Gear]) / (Gears[Gear + 1] - Gears[Gear]));
		if (bInAir)
		{
			// Nothing to push against.
			return Gas > 0.3f ? 1.05f : 0.42f;
		}
		return Clamp(Turn * (0.88f + 0.12f * Gas) + (Speed < 3.f ? 0.55f * Gas : 0.f), 0.12f, 1.05f);
	}

	float Racket::Hiss()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(static_cast<int32_t>(Seed)) / 2147483648.f;
	}

	float Racket::Band::Pass(float In, float Pitch, float Sharp, float PerSecond)
	{
		// A filter that rings at one pitch.
		const float F = 2.f * std::sin(Pi * std::min(Pitch / PerSecond, 0.16f));
		B += F * (In - A - B / Sharp);
		A += F * B;
		return B;
	}

	float Racket::Sound(Shot& S, float Dt)
	{
		const float T = S.Age;
		const float N = Hiss();
		const auto Tone = [&](float Pitch) {
			S.Phase += Pitch * Dt;
			S.Phase -= std::floor(S.Phase);
			return std::sin(2.f * Pi * S.Phase);
		};
		S.Age += Dt;
		switch (S.What)
		{
		case Noise_::Gate:
			S.Low += 0.30f * (N - S.Low);
			S.Age = T > 0.5f ? -1.f : S.Age;
			return 0.8f * Tone(95.f + 60.f * std::exp(-T * 40.f)) * std::exp(-T * 14.f) + 0.7f * S.Low * std::exp(-T * 22.f) + 0.25f * std::sin(T * 7300.f) * std::exp(-T * 18.f);
		case Noise_::Land:
			S.Low += 0.12f * (N - S.Low);
			S.Age = T > 0.45f ? -1.f : S.Age;
			return 0.9f * Tone(48.f + 50.f * std::exp(-T * 30.f)) * std::exp(-T * 11.f) + 1.3f * S.Low * std::exp(-T * 13.f);
		case Noise_::Clean:
			S.Age = T > 0.5f ? -1.f : S.Age;
			return 0.22f * Tone(T < 0.08f ? 660.f : 990.f) * std::exp(-T * 7.f);
		case Noise_::Crash:
			S.Low += 0.22f * (N - S.Low);
			S.High = N - S.Low;
			S.Age = T > 1.1f ? -1.f : S.Age;
			return 1.1f * S.Low * std::exp(-T * 5.f) * (0.6f + 0.4f * std::sin(T * 47.f)) + 0.35f * S.High * std::exp(-T * 9.f) + 0.5f * Tone(70.f) * std::exp(-T * 10.f) + 0.12f * std::sin(T * 5200.f) * std::exp(-T * 12.f);
		case Noise_::Cheer:
			S.Low += 0.16f * (N - S.Low);
			S.High += 0.05f * (S.Low - S.High);
			S.Age = T > 3.2f ? -1.f : S.Age;
			return 1.5f * (S.Low - S.High) * std::min(1.f, T * 5.f) * std::exp(-std::max(0.f, T - 0.8f) * 1.5f) * (0.85f + 0.15f * std::sin(T * 19.f));
		case Noise_::Horn:
		{
			S.Age = T > 1.0f ? -1.f : S.Age;
			const float A = Tone(233.f);
			return 0.20f * std::tanh(4.f * (A + 0.7f * std::sin(T * 2.f * Pi * 294.f))) * std::min(1.f, T * 40.f) * std::min(1.f, (1.0f - T) * 12.f);
		}
		case Noise_::Bang:
			S.Low += (0.25f * std::exp(-T * 4.f) + 0.02f) * (N - S.Low);
			S.Age = T > 1.8f ? -1.f : S.Age;
			return 1.8f * S.Low * std::exp(-T * 3.2f) + 0.5f * Tone(38.f + 40.f * std::exp(-T * 20.f)) * std::exp(-T * 6.f) + (T > 0.35f ? 0.10f * N * (Hiss() > 0.94f ? 1.f : 0.f) * std::exp(-(T - 0.35f) * 3.f) : 0.f);
		case Noise_::Tick:
			S.Age = T > 0.05f ? -1.f : S.Age;
			return 0.20f * Tone(1250.f) * std::exp(-T * 90.f);
		case Noise_::Pick:
			S.Age = T > 0.25f ? -1.f : S.Age;
			return 0.30f * Tone(T < 0.05f ? 520.f : 780.f) * std::exp(-T * 16.f);
		case Noise_::Bump:
			S.Low += 0.28f * (N - S.Low);
			S.Age = T > 0.25f ? -1.f : S.Age;
			return 0.8f * S.Low * std::exp(-T * 26.f) + 0.35f * Tone(150.f) * std::exp(-T * 28.f);
		case Noise_::Beep:
			S.Age = T > 0.2f ? -1.f : S.Age;
			return 0.25f * Tone(880.f) * std::min(1.f, (0.2f - T) * 30.f);
		}
		S.Age = -1.f;
		return 0.f;
	}

	void Racket::Render(float* Out, int Frames)
	{
		// Whatever has happened since last time
		const uint32_t Now = Written.load();
		if (Now - Taken > Notes.size())
		{
			Taken = Now - static_cast<uint32_t>(Notes.size());
		}
		for (; Taken != Now; ++Taken)
		{
			const Note& N = Notes[Taken % Notes.size()];
			Shot* Room = &Shots[0];
			for (Shot& S : Shots)
			{
				if (S.Age < 0.f || (Room->Age >= 0.f && S.Age > Room->Age))
				{
					Room = &S;
				}
			}
			*Room = Shot{};
			Room->What = static_cast<Noise_>(N.What.load());
			Room->Age = 0.f;
			Room->Loud = N.Loud.load();
			Room->Pan = N.Pan.load();
		}

		const float Dt = 1.f / Rate;
		const float Slow = 1.f - std::exp(-Dt * 16.f);
		const float All = VolAll.load();
		const float Mine = VolMine.load();
		const float Others = VolOthers.load();
		const float Bangs = VolBangs.load();
		const float ToDirt = DirtTo.load() * VolDirt.load();
		const float ToWind = WindTo.load() * VolWind.load();
		const float ToCrowd = CrowdTo.load() * VolCrowd.load();
		const float ToFade = 1.f - Hush.load();
		for (int Frame = 0; Frame < Frames; ++Frame)
		{
			float Left = 0.f;
			float Right = 0.f;
			const auto Add = [&](float S, float Pan) {
				Left += S * std::sqrt(0.5f * (1.f - Pan));
				Right += S * std::sqrt(0.5f * (1.f + Pan));
			};
			for (size_t I = 0; I < Engines.size(); ++I)
			{
				Engine& E = Engines[I];
				const Wire& W = Wires[I];
				E.Revs += Slow * (I == 0 ? 0.7f : 0.5f) * (W.Revs.load(std::memory_order_relaxed) - E.Revs);
				E.Gas += Slow * (W.Gas.load(std::memory_order_relaxed) - E.Gas);
				E.Loud += Slow * 0.4f * (W.Loud.load(std::memory_order_relaxed) - E.Loud);
				E.Pan += Slow * 0.4f * (W.Pan.load(std::memory_order_relaxed) - E.Pan);
				if (E.Loud < 0.002f)
				{
					continue;
				}
				// One big cylinder: a bang every other turn.
				const float Fires = 14.f + 78.f * E.Revs * (1.f + 0.013f * static_cast<float>(I));
				E.Turn += Fires * Dt;
				if (E.Turn >= 1.f)
				{
					E.Turn -= std::floor(E.Turn);
					E.Kick = 0.86f + 0.28f * (0.5f + 0.5f * Hiss());
					// Off the gas it pops and misses.
					if (E.Gas < 0.2f && E.Revs > 0.35f && Hiss() > 0.72f)
					{
						E.Kick *= 1.5f;
					}
				}
				const float Bang = std::exp(-E.Turn * 10.f) - 0.42f * std::exp(-E.Turn * 3.2f);
				const float In = E.Kick * (Bang * (0.55f + 0.45f * E.Gas) + Hiss() * 0.30f * std::exp(-E.Turn * 8.f) * (0.3f + 0.7f * E.Gas));
				float S = In * 0.55f + 0.16f * E.Pipe.Pass(In, 150.f + 70.f * E.Revs, 2.4f, Rate) + 0.20f * E.Box.Pass(In, 390.f + 190.f * E.Revs, 2.8f, Rate) + 0.16f * E.Rasp.Pass(In, 1150.f + 500.f * E.Revs, 2.2f, Rate) * (0.35f + 0.65f * E.Gas);
				S = std::tanh(S * (1.7f + 2.2f * E.Gas));
				E.Low += (0.12f + 0.16f * E.Gas) * (S - E.Low);
				Add(E.Low * E.Loud * (0.55f + 0.45f * E.Gas) * (I == 0 ? Mine : Others), E.Pan);
			}
			Dirt += Slow * (ToDirt - Dirt);
			Wind += Slow * (ToWind - Wind);
			Crowd += Slow * 0.2f * (ToCrowd - Crowd);
			Clock += Dt;
			Clock -= Clock > 1000.f ? 1000.f : 0.f;
			const float N = Hiss();
			DirtLow += 0.22f * (N - DirtLow);
			WindLow += 0.035f * (N - WindLow);
			WindLower += 0.02f * (WindLow - WindLower);
			Add((N * 0.05f + DirtLow * 0.75f) * Dirt, 0.f);
			Add((WindLow - WindLower) * 2.6f * Wind, 0.2f * std::sin(Clock * 0.7f));
			CrowdLow += 0.18f * (Hiss() - CrowdLow);
			const float Murmur = Voices.Pass(CrowdLow, 620.f + 90.f * std::sin(Clock * 0.9f), 1.3f, Rate) + 0.4f * Whistles.Pass(CrowdLow, 1500.f, 1.6f, Rate);
			Add(Murmur * Crowd * (0.8f + 0.2f * std::sin(Clock * 2.3f) * std::sin(Clock * 0.37f)), 0.3f * std::sin(Clock * 0.21f));
			for (Shot& S : Shots)
			{
				if (S.Age >= 0.f)
				{
					const float Loud = S.Loud * Bangs;
					const float Pan = S.Pan;
					Add(Sound(S, Dt) * Loud, Pan);
				}
			}
			Fade += Slow * (ToFade - Fade);
			// Takes out anything too slow to hear, which would only use up the speakers' reach.
			SlowLeft += 0.002f * (Left - SlowLeft);
			SlowRight += 0.002f * (Right - SlowRight);
			Out[Frame * 2] = std::tanh((Left - SlowLeft) * All * Fade * 1.5f);
			Out[Frame * 2 + 1] = std::tanh((Right - SlowRight) * All * Fade * 1.5f);
		}
	}
}
