// Adds up everything that is playing into one stream of stereo sound. No Unreal types in here.
// The game plays things from its own thread while the sound card asks for more from another, so every call takes a lock.
#pragma once

#include "Sound/Clip.h"

#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace collapse
{
	class Mixer
	{
	public:
		using Sound = std::shared_ptr<const Clip>;

		/** Samples a second going out. */
		void SetRate(int Samples);
		/** How loud the player likes sounds and music, from 0 to 1. */
		void SetVolumes(float Sounds, float Music);

		/** Once through. Side is -1 for left and 1 for right. Speed 2 is an octave up and twice as fast. */
		void Play(const Sound& What, float Volume, float Speed = 1.f, float Side = 0.f);
		/** Round and round, for as long as it is asked for: call it again to change how loud it is. It fades to that over Fade
		    seconds, and once it has faded to nothing it stops. Music has its own volume, and only one piece plays at a time. */
		void Keep(const std::string& Name, const Sound& What, float Volume, float Fade, bool Music);
		void StopAll();

		/** The next Frames of sound, left and right woven together. */
		void Render(float* Out, int Frames);
		int Playing() const;

	private:
		struct Voice
		{
			Sound What;
			std::string Name; // empty for something played once
			double At = 0.0;
			float Speed = 1.f;
			float Left = 1.f;
			float Right = 1.f;
			float Volume = 1.f;
			float Goal = 1.f;
			float Slide = 0.f; // change in volume for each frame
			bool Music = false;
		};

		mutable std::mutex Lock;
		std::vector<Voice> Voices;
		float Rate = 48000.f;
		float SoundVolume = 1.f;
		float MusicVolume = 1.f;
		float Squeeze = 1.f; // turned down when everything goes off at once
	};
}
