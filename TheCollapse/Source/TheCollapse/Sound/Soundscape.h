// Decides what is heard: which sound goes with each thing that happens, and which music and background go with where you are.
// What they are and how loud is in Sounds.ini. No Unreal types in here, so Tests/ can listen in.
#pragma once

#include "Gameplay/Simulation.h"
#include "Sound/Mixer.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace collapse
{
	class Soundscape
	{
	public:
		/** Fetches a file from Content/Sounds by name, without its ending. Null if there is none. */
		using Finder = std::function<Mixer::Sound(const std::string&)>;

		/** Reads Sounds.ini and finds every sound it names. */
		void Read(const Tuning& Tune, const Finder& Find);
		/** Only how loud the player wants it: cheap enough to call while a slider moves. */
		void SetVolumes(const Tuning& Tune, Mixer& Out) const;

		/** Plays whatever goes with what just happened. */
		void Hear(const Simulation& Sim, const std::vector<Event>& Events, Mixer& Out);
		/** Keeps the right music and background going. Sim is null on the start screen. */
		void Surround(const Simulation* Sim, float Dt, Mixer& Out);
		/** One of the [Sound.*] sections by name, for menus. */
		void Play(const std::string& Name, Mixer& Out, float Volume = 1.f, float Side = 0.f);

		/** Names in Sounds.ini that no file goes with. */
		const std::vector<std::string>& Missing() const { return NotFound; }

	private:
		struct Entry
		{
			std::vector<Mixer::Sound> Takes; // one is picked each time
			float Volume = 1.f;
			float Vary = 0.f; // how much the speed changes from one time to the next
			float Gap = 0.f;  // seconds before it can be heard again
			double Last = -99.0;
			int Previous = -1;
		};

		/** Plays it as loud as it would be from where the player stands. */
		void PlayAt(const std::string& Name, const Simulation& Sim, Vec Where, Mixer& Out, float Volume = 1.f);
		/** What the weapon sounds like by itself, from [Weapon.*], or else the usual. */
		std::string OfWeapon(const WeaponDef& Weapon, bool Hit, const char* Otherwise) const;
		/** True if a potion of health has gone since last time. */
		bool Drank(const Simulation& Sim) const;
		void Loop(const std::string& Name, float Volume, float Fade, bool Music, Mixer& Out);

		/** Names of entries. Empty for the usual. */
		struct Material
		{
			std::string Swing;
			std::string Hit;
		};

		std::map<std::string, Entry> Entries;
		std::map<std::string, Material> ByWeapon;
		std::vector<std::string> NotFound;
		Random Rng{7};
		double Clock = 0.0;
		float Far = 12.f;
		float Fade = 1.5f;
		// What was true last time, to hear things start.
		int CardWas = -1;
		bool WasCharged = false;
		bool WasJumping = false;
		bool WasBurning = false;
		float DigWas = 0.f;
		std::vector<int> ScrollsWas;
		std::vector<int> PotionsWas;
		int CountWas = 0;
	};
}
