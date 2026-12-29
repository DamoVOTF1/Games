// Up to eight people on as many computers in the same race.
//
// Each computer drives its own player's kart and nobody else's, so that yours answers at once however slow the line is. Everybody tells everybody else
// where the karts they drive are, thirty times a second, and in between each carries on from the last it heard. Nothing goes by way of the host.
//
// The host picks what is raced, keeps the list of who is here, drives the computer's karts and works the lights. When somebody goes, the host drives their
// kart as well. When the host goes, the next on the list is the host.
//
// Karts have the same numbers for everybody when they are talked about: the people in the order they are in on the host's list, and then the computer's.
// On your own screen you are always kart 0, so you and whoever has that number change places.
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

	/** Whatever carries messages to the other computers. Everybody has a number of their own, which is never 0. */
	class Wire
	{
	public:
		virtual ~Wire() = default;
		virtual uint64_t Me() const = 0;
		/** Whoever made the room. Only matters until somebody has said who the host is. */
		virtual uint64_t Maker() const = 0;
		/** Everybody else in the room. */
		virtual std::vector<uint64_t> Others() const = 0;
		/** Sure ones arrive, in order. The others may not, but do not wait for each other. */
		virtual void Send(uint64_t To, const Bytes& What, bool bSure) = 0;
		/** The next one that has come, if there is one, and who it is from. */
		virtual bool Next(uint64_t& From, Bytes& What) = 0;
	};

	/** What the host picks for everybody. */
	struct RoomRules
	{
		static constexpr int Budgets = 5;

		int Class = 0;
		int Budget = 2; // which of the amounts
		int Circuit = 0;
		int Laps = 5;
		int Level = 1;
		int Rivals = 6; // driven by the computer, if there is room for that many

		bool operator==(const RoomRules& O) const = default;
	};

	/** Somebody in the room. */
	struct Racer
	{
		uint64_t Id = 0;
		std::string Name;
		Parts Fitted;
		bool bReady = false;
		bool bRacing = false; // and not in the garage
		bool bLost = false; // was in the race and has gone, so that the host drives their kart
		int On = 0; // the last race they have loaded and are on the grid for
		int Won = 0;
	};

	class Together
	{
	public:
		static constexpr int Most = 8; // people, and karts as well
		static constexpr int Version = 11; // everybody needs the same
		static constexpr float GivesUp = 12.f; // seconds of silence

		Together(const Tuning& Tune, Wire& Line, const std::string& Name);

		/** Call this every frame, in or out of a race. Seconds is how long the last one took. */
		void Tick(float Seconds);
		/** The same, for the karts in a race. Before and after Race::Advance. */
		void Hear(Race& In);
		void Tell(Race& In, float Seconds);

		// ---- Who is here
		bool IsHost() const { return Host == Mine.Id; }
		std::string HostName() const;
		/** Everybody in the room, the host first, and you among them. */
		const std::vector<Racer>& Everybody() const { return People; }
		/** Where you are in that list. */
		int Seat() const { return IndexOf(People, Mine.Id); }
		/** There and back, in seconds, or 0 before it is known. */
		float LagTo(uint64_t Who) const;
		/** Says goodbye. */
		void Leave();

		// ---- The race that is on
		/** Lines it up. The same for everybody but for who is first. */
		LineUp Grid() const { return Grid(Field); }
		/** The same for the next one, as things are now. */
		LineUp NextGrid() const { return Grid(People); }
		uint32_t Seed() const { return static_cast<uint32_t>(Number) * 7919u + 17u; }
		/** You are in it. Not if you came in the middle of it, or the others lost you. */
		bool AmIRacing() const;
		/** Whether this kart in your race is somebody's. Not if they have gone. */
		bool IsSomebody(int Kart) const;
		/** You have loaded it and are ready for the lights. */
		void OnGrid();
		bool IsEverybodyOnGrid() const { return LateForGrid().empty(); }
		/** The names of the ones who are not there yet. */
		std::vector<std::string> LateForGrid() const;
		/** On the track, and not in the garage. */
		void SayRacing(bool bRacing);

		// ---- The room. Only the host's changes count.
		void Pick(const RoomRules& New);
		const RoomRules& Rules() const { return Now; }
		/** How many karts the computer gets, with this many people. */
		int Rivals() const { return RivalsWith(static_cast<int>(People.size())); }
		/** Pounds for the parts, for this class and the amount that was picked. */
		int Money(int Class, int Budget) const;
		int Money() const { return Money(Now.Class, Now.Budget); }
		/** What the parts on a kart come to, from the lowest there is in this class. */
		int Spent(const Parts& On) const;
		int Left() const { return Money() - Spent(Mine.Fitted); }
		/** One tenth more or less of something. False if there is no money or no more to have. */
		bool Fit(int Part, int By);
		/** Ready for the next race, or not after all. It starts when everybody is. */
		void SayReady(bool bReady);
		/** How many are still not. */
		int NotReady() const;
		/** The host can start without them. They race what they have. */
		void StartNow();

		Racer Mine;
		/** Counts up by one for each race that starts. */
		int Number = 0;
		/** Somebody has said something, and it is a game we understand. */
		bool bMet = false;
		bool bOtherVersion = false;
		/** There is nobody else left. */
		bool bGone = false;

	private:
		/** The line to one of the others. */
		struct Peer
		{
			uint64_t Id = 0;
			float Silence = 0.f; // since anything was heard
			float Lag = 0.f;
			float LastKarts = -1.f;
			bool bOut = false; // nothing for a long time, or they have said goodbye
			bool bBye = false;
		};
		struct Letter
		{
			uint64_t From;
			Bytes What;
		};

		static int IndexOf(const std::vector<Racer>& In, uint64_t Who);
		LineUp Grid(const std::vector<Racer>& In) const;
		int RivalsWith(int People_) const;
		Peer* Find(uint64_t Who);
		/** Who comes and who goes. */
		void Attend(float Seconds);
		void Lost(uint64_t Who);
		void Mirror();
		void Start();
		void SendState();
		void SendAll(const Bytes& What, bool bSure);
		void SendField(const Bytes& What, bool bSure);
		void Read(Peer& From, const Bytes& What);
		void Refit();
		bool Suits(const Parts& Has) const;
		/** From the number everybody uses to the one on your screen, or the other way. */
		int Swap(int Who) const;
		/** Whose computer drives it, by the number everybody uses. */
		uint64_t Owner(int Kart) const;
		bool IsMine(int Who) const { return Owner(Swap(Who)) == Mine.Id; }

		const Tuning& Tune;
		Wire& Line;
		uint64_t Host = 0;
		int Term = 0; // goes up when somebody else becomes the host
		int Revision = 0; // and this when the host changes something, so that nobody can be ready for what it was before
		std::vector<Racer> People;
		std::vector<Racer> Field; // as they were when the race started
		std::vector<Peer> Peers;
		RoomRules Now;
		float Due = 0.f; // until the state is said again
		float PingDue = 0.f;
		float KartsDue = 0.f;
		float Time = 0.f;
		float HostQuiet = 0.f; // since the host said how things are
		std::vector<Letter> Waiting; // about karts, for the race
	};
}
