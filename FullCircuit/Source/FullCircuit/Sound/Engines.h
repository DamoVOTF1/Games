// Makes every sound in the game as it is played: eight engines, tyres, wind, bumps and beeps. There are no recordings.
//
// Unreal asks for sound on a thread of its own, so what the race wants is handed over in simple numbers that can be
// read and written at the same time.
#pragma once

#include "Rules/Maths.h"
#include "Rules/Tuning.h"

#include <atomic>
#include <cstdint>

namespace circuit
{
	enum class Noise
	{
		Beep, // a red light coming on
		Go,
		Tick, // moving in a menu
		Pick,
		Hit,
		Wall,
		Shift,
		Chime, // a best lap
		Flag,
		Crunch, // something breaking
		Gun, // a crew's wheel gun
		Kinds
	};

	class Engines
	{
	public:
		static constexpr int Most = 8;

		void SetRate(int PerSecond) { Rate = static_cast<float>(PerSecond); }
		void SetVolumes(const Tuning& Tune, float Master);
		/** Loud from 0 to 1, Side from -1 on the left to 1 on the right, Revs a part of the redline. */
		void SetEngine(int Which, float Revs, float Gas, float Loud, float Side);
		/** One cylinder and an expansion pipe, for karts, or four cylinders for cars. */
		void SetKarts(bool bKarts) { Single = bKarts; }
		void SetTyres(float Squeal, float Rough, float Wind);
		void Play(Noise What, float Loud = 1.f, float Side = 0.f);
		void Pause(bool bPaused) { Held = bPaused; }

		/** Fills Frames pairs of left and right. */
		void Render(float* Out, int Frames);

	private:
		struct Motor
		{
			std::atomic<float> Revs{0.f}, Gas{0.f}, Loud{0.f}, Side{0.f};
			float RevsNow = 0.3f, GasNow = 0.f, LoudNow = 0.f, SideNow = 0.f;
			float Turn = 0.f;
			float Low = 0.f;
			float Lower = 0.f;
			float Fire = 1.f; // how well it caught this time round
			float Early = 1.f; // and whether it was a bit early or late
		};
		struct Shot
		{
			float Age = -1.f;
			Noise What = Noise::Tick;
			float Loud = 0.f;
			float Side = 0.f;
			float Phase = 0.f;
		};
		float Hiss();
		float Sound(Shot& One);

		Motor Motors[Most];
		std::atomic<float> Squeal{0.f}, Rough{0.f}, Wind{0.f};
		std::atomic<float> VolumeAll{0.8f}, VolumeEngines{1.f}, VolumeTyres{1.f}, VolumeEffects{1.f};
		std::atomic<float> KartRevs{8400.f}, KartRasp{0.2f};
		std::atomic<bool> Held{false};
		std::atomic<bool> Single{true};
		// Shots waiting to start: written by one thread, read by the other
		static constexpr uint32_t Queue = 32;
		Shot Waiting[Queue];
		std::atomic<uint32_t> Written{0};
		std::atomic<uint32_t> Read{0};

		Shot Playing[12];
		float Rate = 48000.f;
		float SquealNow = 0.f, RoughNow = 0.f, WindNow = 0.f, Hush = 1.f;
		float SquealTurn = 0.f, Wobble = 0.f;
		float Rumble = 0.f, Breeze = 0.f, HissLow = 0.f;
		uint32_t Seed = 12345;
	};
}
