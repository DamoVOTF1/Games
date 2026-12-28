// Every sound in the game, worked out as it is played: engines, dirt, wind, the crowd and the bangs. No files, and no
// Unreal types in here. Set is called by the game, Render by whatever plays the sound, which may be on another thread.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace moto
{
	class Tuning;

	enum class Noise_ { Gate, Land, Clean, Crash, Cheer, Horn, Bang, Tick, Pick, Bump, Beep };

	/** One engine to listen to. */
	struct Motor
	{
		float Revs = 0.f; // 0 to 1
		float Gas = 0.f;
		float Loud = 0.f;
		float Pan = 0.f; // -1 left to 1 right
	};

	class Racket
	{
	public:
		static constexpr int Motors = 6; // yours, then the nearest of the others

		void SetVolumes(const Tuning& Tune);
		void Set(int Which, const Motor& To);
		void SetAround(float Dirt, float Wind, float Crowd);
		void Play(Noise_ What, float Loud = 1.f, float Pan = 0.f);
		void Quiet(bool bPaused) { Hush.store(bPaused ? 1.f : 0.f); }

		void SetRate(int Samples) { Rate = static_cast<float>(Samples); }
		/** Left and right in turn, Frames of each. */
		void Render(float* Out, int Frames);

		/** How fast an engine turns at a speed, going up through its gears. */
		static float RevsAt(float Speed, float Gas, bool bInAir);

	private:
		struct Wire
		{
			std::atomic<float> Revs{0.f}, Gas{0.f}, Loud{0.f}, Pan{0.f};
		};
		struct Band
		{
			float A = 0.f, B = 0.f;
			float Pass(float In, float Pitch, float Sharp, float PerSecond);
		};
		struct Engine
		{
			float Turn = 0.f, Revs = 0.1f, Gas = 0.f, Loud = 0.f, Pan = 0.f, Kick = 1.f, Low = 0.f;
			Band Pipe, Box, Rasp;
		};
		struct Shot
		{
			Noise_ What = Noise_::Tick;
			float Age = -1.f, Loud = 0.f, Pan = 0.f, Phase = 0.f, Low = 0.f, High = 0.f;
		};
		float Hiss();
		float Sound(Shot& S, float Dt);

		std::array<Wire, Motors> Wires;
		std::array<Engine, Motors> Engines;
		std::atomic<float> DirtTo{0.f}, WindTo{0.f}, CrowdTo{0.f}, Hush{0.f};
		std::atomic<float> VolAll{0.8f}, VolMine{0.5f}, VolOthers{0.4f}, VolCrowd{0.3f}, VolWind{0.3f}, VolDirt{0.3f}, VolBangs{0.7f};
		// Bangs on their way from one thread to the other
		struct Note
		{
			std::atomic<int> What{0};
			std::atomic<float> Loud{0.f}, Pan{0.f};
		};
		std::array<Note, 32> Notes;
		std::atomic<uint32_t> Written{0};
		uint32_t Taken = 0;
		std::array<Shot, 20> Shots;

		float Rate = 48000.f;
		uint32_t Seed = 1234567u;
		float Dirt = 0.f, Wind = 0.f, Crowd = 0.f, Fade = 1.f, Clock = 0.f;
		float DirtLow = 0.f, WindLow = 0.f, WindLower = 0.f, CrowdLow = 0.f, SlowLeft = 0.f, SlowRight = 0.f;
		Band Voices, Whistles;
	};
}
