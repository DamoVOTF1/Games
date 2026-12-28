// A run with several players in it: a floor, the rest area under it, and who is where. Alone, a Simulation is enough.
#pragma once

#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	class Dungeon
	{
	public:
		explicit Dungeon(const Tuning& InTune) : Floor(InTune), Cave(InTune), Tune(InTune) {}

		enum class Where : uint8_t { Floor, Cave, Below, Dead, Out }; // Below has gone through and waits for the rest, and Out is home and dry

		void Start(uint32_t Seed, const std::vector<Simulation::Newcomer>& Who);
		/** Inputs has one for each player, in order. */
		void Step(float Dt, const PlayerInput* Inputs);

		int Players() const { return static_cast<int>(At.size()); }
		/** Where somebody is. */
		Where WhereIs(int Player) const { return At[Player]; }
		/** The place to look at to see what this player is up to. */
		Simulation& PlaceOf(int Player) { return At[Player] == Where::Cave ? Cave : Floor; }
		const Simulation& PlaceOf(int Player) const { return At[Player] == Where::Cave ? Cave : Floor; }
		/** Somebody to watch, for a player who has nothing to do: the next one after From who has. -1 when nobody has. */
		int NextToWatch(int From) const;
		bool IsPlaying(int Player) const { return At[Player] == Where::Floor || At[Player] == Where::Cave; }
		bool IsOver() const { return Over; }
		bool Won() const { return std::find(At.begin(), At.end(), Where::Out) != At.end(); }
		/** What a player has on them, wherever that is. */
		const HeroSheet& SheetOf(int Player) const { return At[Player] == Where::Below ? Down[Player].Sheet : PlaceOf(Player).Sheets[Player]; }
		const Unit& BodyOf(int Player) const { return At[Player] == Where::Below ? Down[Player].Body : PlaceOf(Player).Units[Player]; }
		const Personal& MindOf(int Player) const { return At[Player] == Where::Below ? Down[Player].Mine : PlaceOf(Player).Of(Player); }

		Simulation Floor;
		Simulation Cave;
		bool CaveOpen = false;
		float CaveFor = -1.f; // seconds before the rest area comes down as well, or below 0 while there is still somebody on the floor above

	private:
		friend struct Fields;
		const Tuning& Tune;
		std::vector<Where> At;
		std::vector<Simulation::Traveller> Down;
		bool Over = false;

		void OpenCave(int First);
		void GoOn();
		int Count(Where Place) const { return static_cast<int>(std::count(At.begin(), At.end(), Place)); }
	};
}
