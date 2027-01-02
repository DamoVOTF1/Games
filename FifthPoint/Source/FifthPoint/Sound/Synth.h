// Every sound but the voices, worked out as it is played: engines, the burner, the radio, bumps, the hangar, and the music.
// No Unreal types in here. Set and Play are called by the game, Render by whatever plays the sound, which may be another thread.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace fp
{
	class Tuning;

	enum class Noise { Tick, Pick, Step, RadioOn, RadioOff, Scrape, Cross, Clamp, Door, Warn, Lock, Open, Through, Shot, Launch, Hit, Blast, Tag, Empty, Servo, Crash, Siren, Boom, Count };

	class Synth
	{
	public:
		void SetVolumes(const Tuning& Tune);
		/** All from 0 to 1. Big is how much of a large ship's engines can be heard; Inside is 1 in the hangar. */
		void SetShip(float Power, float Burner, float Big, float Inside);
		/** How hard the small jets are working, from 0 to 1. */
		void SetJets(float Much) { JetTo.store(Much); }
		/** How much music, from 0 to 1. */
		void SetMusic(float Much) { MusicTo.store(Much); }
		void Play(Noise What, float Loud = 1.f, float Pan = 0.f);
		/** Starts somebody talking. The samples must stay where they are until the game closes. Null stops them. */
		void Speak(const std::vector<int16_t>* Samples, int PerSecond);
		/** Stops the crossing, for whoever does not want to hear it all again. */
		void Cut() { Cutting.store(true); }
		void Quiet(bool bPaused) { Hush.store(bPaused ? 1.f : 0.f); }

		void SetRate(int Samples) { Rate = static_cast<float>(Samples); }
		/** Left and right in turn, Frames of each. */
		void Render(float* Out, int Frames);

	private:
		struct Shot
		{
			Noise What = Noise::Tick;
			float Age = -1.f, Loud = 0.f, Pan = 0.f, Phase = 0.f, Low = 0.f;
		};
		struct Note
		{
			std::atomic<int> What{0};
			std::atomic<float> Loud{0.f}, Pan{0.f};
		};
		float Hiss();
		float Sound(Shot& S, float Dt);
		void Music(float Dt, float& Left, float& Right);

		std::atomic<float> PowerTo{0.f}, BurnTo{0.f}, BigTo{0.f}, InTo{0.f}, JetTo{0.f}, MusicTo{0.f}, Hush{0.f};
		std::atomic<float> VolAll{0.8f}, VolEngine{0.5f}, VolJets{0.1f}, VolMusic{0.4f}, VolRadio{0.9f}, VolBangs{0.7f};
		std::array<Note, 32> Notes;
		std::atomic<uint32_t> Written{0};
		std::atomic<bool> Cutting{false};
		uint32_t Taken = 0;
		std::array<Shot, 16> Shots;
		std::atomic<const std::vector<int16_t>*> Voice{nullptr};
		std::atomic<int> VoiceRate{24000};
		std::atomic<uint32_t> VoiceNumber{0};
		uint32_t VoiceTaken = 0;
		const std::vector<int16_t>* Talking = nullptr;
		double TalkAt = 0.0;

		float Rate = 48000.f;
		uint32_t Seed = 7654321u;
		float Power = 0.f, Burn = 0.f, Big = 0.f, In = 0.f, Tune_ = 0.f, Fade = 0.f, Clock = 0.f, Duck = 0.f;
		float Hum = 0.f, HumB = 0.f, Whine = 0.f, LowA = 0.f, LowB = 0.f, LowC = 0.f, LowD = 0.f, Rumble = 0.f, Jet = 0.f, JetA = 0.f, JetB = 0.f;
		// Music: eight voices, two for each note of the chord, and an echo
		std::array<float, 8> Turn{}, Pitch{};
		float SmoothLeft = 0.f, SmoothRight = 0.f, Bell = 0.f, BellAge = 9.f, BellPitch = 440.f;
		int Beat = -1;
		std::array<float, 65536> Echo{};
		uint32_t EchoAt = 0;
	};
}
