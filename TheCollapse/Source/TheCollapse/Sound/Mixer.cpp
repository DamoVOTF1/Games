#include "Sound/Mixer.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	namespace
	{
		constexpr size_t MostOnce = 28; // sounds played once that can overlap
	}

	void Mixer::SetRate(int Samples)
	{
		const std::lock_guard<std::mutex> Hold(Lock);
		Rate = static_cast<float>(std::max(8000, Samples));
	}

	void Mixer::SetVolumes(float Sounds, float Music)
	{
		const std::lock_guard<std::mutex> Hold(Lock);
		SoundVolume = Sounds;
		MusicVolume = Music;
	}

	void Mixer::Play(const Sound& What, float Volume, float Speed, float Side)
	{
		if (!What || What->Length() < 2 || Volume <= 0.001f)
		{
			return;
		}
		Voice V;
		V.What = What;
		V.Speed = std::max(0.1f, Speed);
		V.Volume = V.Goal = Volume;
		// Evenly loud all the way across.
		const float Turn = (std::max(-1.f, std::min(1.f, Side)) + 1.f) * 0.785398f;
		V.Left = std::cos(Turn) * 1.41421f;
		V.Right = std::sin(Turn) * 1.41421f;
		const std::lock_guard<std::mutex> Hold(Lock);
		const size_t Once = static_cast<size_t>(std::count_if(Voices.begin(), Voices.end(), [](const Voice& Other) { return Other.Name.empty(); }));
		if (Once >= MostOnce)
		{
			// The quietest makes way.
			const auto Least = std::min_element(Voices.begin(), Voices.end(), [](const Voice& A, const Voice& B)
				{ return (A.Name.empty() ? A.Volume : 9.f) < (B.Name.empty() ? B.Volume : 9.f); });
			Voices.erase(Least);
		}
		Voices.push_back(V);
	}

	void Mixer::Keep(const std::string& Name, const Sound& What, float Volume, float Fade, bool Music)
	{
		const std::lock_guard<std::mutex> Hold(Lock);
		const float Frames = std::max(1.f, Fade * Rate);
		if (Music && Volume > 0.f)
		{
			for (Voice& V : Voices)
			{
				if (V.Music && V.Name != Name && V.Goal > 0.f)
				{
					V.Goal = 0.f;
					V.Slide = V.Volume / Frames;
				}
			}
		}
		const auto Known = std::find_if(Voices.begin(), Voices.end(), [&Name](const Voice& V) { return V.Name == Name; });
		if (Known != Voices.end())
		{
			if (std::fabs(Known->Goal - Volume) > 0.001f)
			{
				Known->Goal = Volume;
				Known->Slide = std::fabs(Volume - Known->Volume) / Frames;
			}
			return;
		}
		if (!What || What->Length() < 2 || Volume <= 0.f || Name.empty())
		{
			return;
		}
		Voice V;
		V.What = What;
		V.Name = Name;
		V.Volume = 0.f;
		V.Goal = Volume;
		V.Slide = Volume / Frames;
		V.Music = Music;
		Voices.push_back(V);
	}

	void Mixer::StopAll()
	{
		const std::lock_guard<std::mutex> Hold(Lock);
		Voices.clear();
	}

	int Mixer::Playing() const
	{
		const std::lock_guard<std::mutex> Hold(Lock);
		return static_cast<int>(Voices.size());
	}

	void Mixer::Render(float* Out, int Frames)
	{
		std::fill(Out, Out + static_cast<size_t>(Frames) * 2, 0.f);
		const std::lock_guard<std::mutex> Hold(Lock);
		for (Voice& V : Voices)
		{
			const Clip& C = *V.What;
			const int Long = C.Length();
			const int16_t* Left = C.Samples.data();
			const int16_t* Right = C.Channels > 1 ? Left + Long : Left;
			const double Step = static_cast<double>(V.Speed) * C.Rate / Rate;
			const bool Loops = !V.Name.empty();
			const float Player = (V.Music ? MusicVolume : SoundVolume) / 32768.f;
			for (int I = 0; I < Frames; ++I)
			{
				const int Here = static_cast<int>(V.At);
				if (Here >= (Loops ? Long : Long - 1))
				{
					if (!Loops)
					{
						break;
					}
					V.At -= Long;
					--I;
					continue;
				}
				const int Next = Here + 1 < Long ? Here + 1 : 0;
				const float Part = static_cast<float>(V.At - Here);
				const float Loud = V.Volume * Player;
				Out[I * 2] += (static_cast<float>(Left[Here]) * (1.f - Part) + static_cast<float>(Left[Next]) * Part) * Loud * V.Left;
				Out[I * 2 + 1] += (static_cast<float>(Right[Here]) * (1.f - Part) + static_cast<float>(Right[Next]) * Part) * Loud * V.Right;
				V.At += Step;
				if (V.Volume != V.Goal)
				{
					V.Volume = V.Volume < V.Goal ? std::min(V.Goal, V.Volume + V.Slide) : std::max(V.Goal, V.Volume - V.Slide);
				}
			}
		}
		Voices.erase(std::remove_if(Voices.begin(), Voices.end(), [](const Voice& V)
			{ return V.Name.empty() ? static_cast<int>(V.At) >= V.What->Length() - 1 : V.Goal <= 0.f && V.Volume <= 0.f; }), Voices.end());

		// Turns itself down at once when it gets too loud, and slowly comes back up, so nothing ever crackles.
		const float Recover = 1.f / (0.35f * Rate);
		for (int I = 0; I < Frames; ++I)
		{
			const float Peak = std::max(std::fabs(Out[I * 2]), std::fabs(Out[I * 2 + 1]));
			const float Wanted = Peak > 0.95f ? 0.95f / Peak : 1.f;
			Squeeze = Wanted < Squeeze ? Wanted : std::min(Wanted, Squeeze + Recover);
			Out[I * 2] *= Squeeze;
			Out[I * 2 + 1] *= Squeeze;
		}
	}
}
