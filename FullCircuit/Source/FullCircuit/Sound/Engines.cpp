#include "Sound/Engines.h"

namespace circuit
{
	void Engines::SetVolumes(const Tuning& Tune, float Master)
	{
		VolumeAll = Master * Tune.Number("Sounds", "Volume", "Everything");
		VolumeEngines = Tune.Number("Sounds", "Volume", "Engines");
		VolumeTyres = Tune.Number("Sounds", "Volume", "Tyres");
		VolumeEffects = Tune.Number("Sounds", "Volume", "Effects");
		KartRevs = Tune.Number("Sounds", "Kart", "Pitch");
		KartRasp = Clamp(Tune.Number("Sounds", "Kart", "Rasp"), 0.f, 1.f);
	}

	void Engines::SetEngine(int Which, float Revs, float Gas, float Loud, float Side)
	{
		if (Which >= 0 && Which < Most)
		{
			Motors[Which].Revs = Clamp(Revs, 0.f, 1.1f);
			Motors[Which].Gas = Clamp(Gas, 0.f, 1.f);
			Motors[Which].Loud = Clamp(Loud, 0.f, 1.f);
			Motors[Which].Side = Clamp(Side, -1.f, 1.f);
		}
	}

	void Engines::SetTyres(float Squeal_, float Rough_, float Wind_)
	{
		Squeal = Clamp(Squeal_, 0.f, 1.f);
		Rough = Clamp(Rough_, 0.f, 1.f);
		Wind = Clamp(Wind_, 0.f, 1.f);
	}

	void Engines::Play(Noise What, float Loud, float Side)
	{
		const uint32_t At = Written.load(std::memory_order_relaxed);
		if (At - Read.load(std::memory_order_acquire) >= Queue)
		{
			return;
		}
		Waiting[At % Queue] = Shot{0.f, What, Clamp(Loud, 0.f, 1.f), Clamp(Side, -1.f, 1.f), 0.f};
		Written.store(At + 1, std::memory_order_release);
	}

	float Engines::Hiss()
	{
		Seed = Seed * 1664525u + 1013904223u;
		return static_cast<float>(static_cast<int32_t>(Seed)) / 2147483648.f;
	}

	float Engines::Sound(Shot& One)
	{
		const float T = One.Age;
		const auto Tone = [&](float Hertz) {
			One.Phase += Hertz / Rate;
			One.Phase -= std::floor(One.Phase);
			return std::sin(One.Phase * 2.f * Pi);
		};
		float Out = 0.f;
		float Long = 0.3f;
		switch (One.What)
		{
		case Noise::Beep:
			Long = 0.20f;
			Out = Tone(660.f) * Clamp((Long - T) * 40.f, 0.f, 1.f) * 0.5f;
			break;
		case Noise::Go:
			Long = 0.65f;
			Out = Tone(1320.f) * Clamp((Long - T) * 5.f, 0.f, 1.f) * 0.55f;
			break;
		case Noise::Tick:
			Long = 0.05f;
			Out = Tone(900.f) * (1.f - T / Long) * 0.25f;
			break;
		case Noise::Pick:
			Long = 0.16f;
			Out = Tone(T < 0.06f ? 700.f : 1050.f) * (1.f - T / Long) * 0.35f;
			break;
		case Noise::Hit:
			Long = 0.28f;
			Out = (Tone(120.f - 160.f * T) * 0.8f + Hiss() * 0.6f * std::exp(-T * 40.f)) * std::exp(-T * 16.f);
			break;
		case Noise::Wall:
			Long = 0.40f;
			Out = (Tone(82.f - 60.f * T) + Hiss() * 0.7f * std::exp(-T * 22.f)) * std::exp(-T * 11.f);
			break;
		case Noise::Shift:
			Long = 0.09f;
			Out = (Hiss() * 0.7f + Tone(170.f) * 0.5f) * std::exp(-T * 55.f) * 0.7f;
			break;
		case Noise::Chime:
			Long = 0.7f;
			Out = Tone(T < 0.10f ? 784.f : T < 0.20f ? 988.f : 1175.f) * std::exp(-std::max(0.f, T - 0.2f) * 6.f) * 0.35f;
			break;
		case Noise::Flag:
			Long = 1.3f;
			Out = Tone(T < 0.14f ? 523.f : T < 0.28f ? 659.f : T < 0.42f ? 784.f : 1047.f) * std::exp(-std::max(0.f, T - 0.42f) * 3.5f) * 0.40f;
			break;
		case Noise::Crunch:
			// Cracks, a few at a time and then fewer
			Long = 0.75f;
			Out = Hiss() * (0.25f + 0.75f * static_cast<float>(std::fmod(T * T * 60.f + T * 34.f, 1.f) < 0.35f)) * std::exp(-T * 6.5f) * 0.9f + Tone(64.f) * std::exp(-T * 14.f) * 0.7f;
			break;
		case Noise::Gun:
			Long = 0.42f;
			Out = (Tone(330.f + 420.f * std::min(1.f, T * 9.f)) * 0.30f + Hiss() * 0.35f) * (0.6f + 0.4f * std::sin(T * 2.f * Pi * 38.f)) * Clamp((Long - T) * 12.f, 0.f, 1.f);
			break;
		default: break;
		}
		One.Age += 1.f / Rate;
		if (One.Age >= Long)
		{
			One.Age = -1.f;
		}
		return Out * std::min(1.f, T * 600.f) * One.Loud;
	}

	void Engines::Render(float* Out, int Frames)
	{
		uint32_t At = Read.load(std::memory_order_relaxed);
		while (At != Written.load(std::memory_order_acquire))
		{
			Shot* Free = &Playing[0];
			for (Shot& One : Playing)
			{
				if (One.Age < 0.f)
				{
					Free = &One;
					break;
				}
				Free = One.Age > Free->Age ? &One : Free;
			}
			*Free = Waiting[At % Queue];
			Read.store(++At, std::memory_order_release);
		}
		const float All = VolumeAll;
		const float Loud = VolumeEngines * 0.30f;
		const float Tyres = VolumeTyres;
		const float Bangs = VolumeEffects * 0.8f;
		const bool bHeld = Held;
		const bool bSingle = Single;
		const float Deepest = KartRevs / 60.f;
		const float Rasp = KartRasp;
		// Everything moves to where it is wanted a little at a time, or it would crackle.
		const float Glide = 1.f - std::exp(-1.f / (0.018f * Rate));
		const float Slow = 1.f - std::exp(-1.f / (0.06f * Rate));
		for (int I = 0; I < Frames; ++I)
		{
			float Left = 0.f;
			float Right = 0.f;
			Hush += ((bHeld ? 0.f : 1.f) - Hush) * Slow;
			int Which = 0;
			for (Motor& M : Motors)
			{
				++Which;
				M.RevsNow += (M.Revs - M.RevsNow) * Glide;
				M.GasNow += (M.Gas - M.GasNow) * Glide;
				M.LoudNow += (M.Loud - M.LoudNow) * Slow;
				M.SideNow += (M.Side - M.SideNow) * Slow;
				if (M.LoudNow < 0.002f)
				{
					continue;
				}
				if (bSingle)
				{
					// One cylinder, one bang at a time. Each thumps, and rings in a fat pipe, and off the gas it only catches now and then.
					// No two of them are quite in tune.
					const float Hertz = std::max(26.f, M.RevsNow * Deepest) * (1.f + 0.011f * static_cast<float>(Which * 5 % 8 - 3)) * M.Early;
					M.Turn += Hertz / Rate;
					if (M.Turn >= 1.f)
					{
						M.Turn -= std::floor(M.Turn);
						const float Luck = 0.5f + 0.5f * Hiss();
						M.Fire = 1.f - (1.f - M.GasNow) * (Luck < 0.45f ? 0.85f : 0.30f) - 0.24f * Luck;
						M.Early = 1.f + 0.022f * Hiss();
					}
					const float T = M.Turn / Hertz;
					const float Pipe = 235.f + 130.f * M.RevsNow;
					float Wave = std::sin(2.f * Pi * Pipe * T) * std::exp(-T * 170.f) + 0.70f * std::sin(2.f * Pi * Pipe * 2.37f * T + 0.4f) * std::exp(-T * 330.f);
					Wave = 1.10f * Wave * M.Fire + 0.50f * std::sin(2.f * Pi * M.Turn) + 0.30f * std::sin(4.f * Pi * M.Turn + 0.7f);
					Wave = std::tanh(Wave * (1.1f + 1.1f * M.GasNow) + 0.20f) - 0.19f;
					// The box round the engine keeps the edge off it. Rasp is how much gets out all the same.
					const float Open = Clamp((0.085f + 0.10f * M.GasNow + 0.04f * M.RevsNow) * 48000.f / Rate, 0.01f, 0.9f);
					M.Low += (Wave - M.Low) * Open;
					M.Lower += (M.Low - M.Lower) * Open;
					const float V = (M.Lower + (M.Low - M.Lower) * Rasp + Hiss() * 0.012f * M.GasNow) * M.LoudNow * (0.50f + 0.50f * M.GasNow) * (0.62f + 0.38f * M.RevsNow) * Loud * 1.35f;
					Left += V * (1.f - 0.75f * std::max(0.f, M.SideNow));
					Right += V * (1.f + 0.75f * std::min(0.f, M.SideNow));
					continue;
				}
				// Four cylinders fire twice in each turn. The second half of the turn is a little different from the
				// first, which is what makes it sound like an engine and not like a whistle.
				const float Hertz = std::max(18.f, M.RevsNow * 11500.f / 60.f);
				M.Turn += Hertz / Rate;
				M.Turn -= std::floor(M.Turn);
				const float P = M.Turn * 2.f * Pi;
				float Wave = std::sin(P * 2.f) + 0.55f * std::sin(P + 0.6f) + 0.42f * std::sin(P * 4.f + 1.1f) + 0.30f * std::sin(P * 3.f) + 0.22f * std::sin(P * 6.f + 0.4f);
				Wave = std::tanh(Wave * (0.9f + 1.9f * M.GasNow));
				// Opens up with the gas and the revs
				const float Open = Clamp((0.05f + 0.22f * M.GasNow + 0.20f * M.RevsNow) * 48000.f / Rate, 0.02f, 0.95f);
				M.Low += (Wave - M.Low) * Open;
				const float V = (M.Low + Hiss() * 0.045f * M.GasNow) * M.LoudNow * (0.42f + 0.58f * M.GasNow) * (0.55f + 0.45f * M.RevsNow) * Loud;
				Left += V * (1.f - 0.75f * std::max(0.f, M.SideNow));
				Right += V * (1.f + 0.75f * std::min(0.f, M.SideNow));
			}
			SquealNow += (Squeal - SquealNow) * Slow;
			RoughNow += (Rough - RoughNow) * Slow;
			WindNow += (Wind - WindNow) * Slow;
			const float White = Hiss();
			HissLow += (White - HissLow) * 0.25f;
			Rumble += (White - Rumble) * 0.018f;
			Breeze += (White - Breeze) * 0.05f;
			Wobble += 5.3f / Rate;
			Wobble -= std::floor(Wobble);
			SquealTurn += (760.f + 90.f * std::sin(Wobble * 2.f * Pi) + 260.f * SquealNow + 900.f * HissLow) / Rate;
			SquealTurn -= std::floor(SquealTurn);
			const float Squeak = (std::sin(SquealTurn * 2.f * Pi) * 0.35f + HissLow * 0.75f) * SquealNow * SquealNow * 0.20f;
			const float Low = (Squeak + Rumble * 2.6f * RoughNow + Breeze * 0.35f * WindNow) * Tyres;
			Left = (Left + Low) * Hush;
			Right = (Right + Low) * Hush;
			for (Shot& One : Playing)
			{
				if (One.Age >= 0.f)
				{
					const float V = Sound(One) * Bangs;
					Left += V * (1.f - 0.7f * std::max(0.f, One.Side));
					Right += V * (1.f + 0.7f * std::min(0.f, One.Side));
				}
			}
			// Loud things push against a ceiling instead of clipping.
			Out[I * 2] = std::tanh(Left * All);
			Out[I * 2 + 1] = std::tanh(Right * All);
		}
	}
}
