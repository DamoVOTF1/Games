// Two people on two computers in the same race.
//
// Each computer drives its own player's kart and nobody else's, so that yours answers at once however slow the line is. The host's also drives the
// computer drivers and works the lights. Everybody tells the other side where the karts they drive are, thirty times a second, and in between each side
// carries on from the last it heard. On your own screen you are always kart 0 and your friend is always kart 1.
//
// Everything that has to arrive is simply said again until it has: what the host has picked, who is ready, and which race this is.
#pragma once

#include "Race/Race.h"

#include <cstdint>
#include <string>
#include <vector>

namespace circuit
{
	using Bytes = std::vector<uint8_t>;

	/** Whatever carries messages to the other computer. */
	class Wire
	{
	public:
		virtual ~Wire() = default;
		/** Sure ones arrive, in order. The others may not, but do not wait for each other. */
		virtual void Send(const Bytes& What, bool bSure) = 0;
		/** The next one that has come, if there is one. */
		virtual bool Next(Bytes& What) = 0;
	};

	/** What the host picks for both. */
	struct RoomRules
	{
		static constexpr int Budgets = 5;

		int Class = 0;
		int Budget = 2; // which of the amounts
		int Circuit = 0;
		int Laps = 5;
		int Level = 1;
		int Rivals = 6; // driven by the computer

		bool operator==(const RoomRules& O) const = default;
	};

	/** Somebody in the room. */
	struct Racer
	{
		std::string Name;
		Parts Fitted;
		bool bReady = false;
		int On = 0; // the last race they have loaded and are on the grid for
		int Won = 0;
	};

	class Together
	{
	public:
		Together(const Tuning& Tune, Wire& Line, bool bHost, const std::string& Name);

		/** Call this every frame, in or out of a race. Seconds is how long the last one took. */
		void Tick(float Seconds);
		/** The same, for the karts in a race. Before and after Race::Advance. */
		void Hear(Race& In);
		void Tell(Race& In, float Seconds);

		/** Lines up the race that is on. The same on both sides but for who is first. */
		LineUp Grid() const;
		uint32_t Seed() const { return static_cast<uint32_t>(Number) * 7919u + 17u; }
		/** You have loaded it and are ready for the lights. */
		void OnGrid() { Mine.On = Number; Due = 0.f; }
		bool AreBothOnGrid() const { return Mine.On == Number && Theirs.On == Number; }
		/** Says goodbye. */
		void Leave();

		// ---- The room. Only the host's changes count.
		void Pick(const RoomRules& New);
		const RoomRules& Rules() const { return Now; }
		/** Pounds for the parts, for this class and the amount that was picked. */
		int Money(int Class, int Budget) const;
		int Money() const { return Money(Now.Class, Now.Budget); }
		/** What the parts on a kart come to, from the lowest there is in this class. */
		int Spent(const Parts& On) const;
		int Left() const { return Money() - Spent(Mine.Fitted); }
		/** One tenth more or less of something. False if there is no money or no more to have. */
		bool Fit(int Part, int By);
		/** Ready for the next race, or not after all. */
		void SayReady(bool bReady);

		const bool bHost;
		Racer Mine;
		Racer Theirs;
		/** Counts up by one for each race that starts. */
		int Number = 0;
		/** They have said something, and it is a game we understand. */
		bool bMet = false;
		bool bOtherVersion = false;
		bool bGone = false;
		/** There and back, in seconds. */
		float Lag = 0.f;
		/** Since anything was heard. */
		float Silence = 0.f;

		static constexpr int Version = 10; // both sides need the same
		static constexpr float GivesUp = 12.f; // seconds of silence

	private:
		void SendState();
		void Read(const Bytes& What);
		void Refit();
		int Swap(int Who) const { return Who == 0 ? 1 : Who == 1 ? 0 : Who; }
		bool IsMine(int Who) const { return Who == 0 || (bHost && Who > 1); }

		const Tuning& Tune;
		Wire& Line;
		RoomRules Now;
		float Due = 0.f; // until the state is said again
		float PingDue = 0.f;
		float KartsDue = 0.f;
		float Time = 0.f;
		float LastKarts = -1.f;
		std::vector<Bytes> Waiting; // about karts, for the race
	};
}
