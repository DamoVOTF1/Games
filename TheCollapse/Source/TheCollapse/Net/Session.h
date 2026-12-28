// Several PCs in one dungeon. Everybody works out the same dungeon from the same inputs: whoever hosts decides what everybody pressed at each tick
// and tells the others. A guest's PC does not wait for that before showing anything. It works ahead from what it knows with what its own player has
// pressed since, and does that part again whenever it hears more.
#pragma once

#include "Gameplay/Dungeon.h"
#include "Net/Wire.h"

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace collapse
{
	struct BytesOut;
	struct BytesIn;

	class Session
	{
	public:
		static constexpr float TickTime = 1.f / 60.f;

		enum class Stage : uint8_t { Joining, Lobby, Playing, Lost }; // Lost is when there is nobody at the other end, or they said no

		struct Guest
		{
			std::string Name;
			int Start = 0;
			bool Ready = false;
			bool Here = true;
			int Ping = 0; // in ms
		};
		/** What whoever hosts has chosen. */
		struct House
		{
			bool Fighting = false; // each other. Not yet
		};
		struct Line
		{
			int From = -1; // a player, or -1 for the game itself
			std::string Text;
		};

		/** Playing host. */
		Session(const Tuning& InTune, std::unique_ptr<Wire> InWire, const std::string& Version, const std::string& Name, int Start, int InMost);
		/** Joining somebody. Key is a number that is likely to be nobody else's, so that they know you again. */
		Session(const Tuning& InTune, std::unique_ptr<Wire> InWire, const std::string& Version, const std::string& Name, int Start, uint32_t Key);

		// ---- In the lobby
		void SetHero(int Start);
		void SetReady(bool Ready);
		void SetHouse(const House& Now) { Chosen = Now; }
		/** For the host, once everybody is ready. */
		bool CanBegin() const;
		void Begin(uint32_t Seed);
		/** For the host: back to the lobby once it is over. */
		void Again();

		// ---- All the time
		/** Reads what has come in and answers it. Now is any clock, in seconds. Call it once a frame. */
		void Poll(double Now);
		/** One tick of play with what this player is pressing. As many a second as Speed says. */
		void Tick(const PlayerInput& Mine);
		/** Ticks a second for this PC: 60, or very nearly, so that a guest stays just the right bit ahead. */
		float Speed() const { return IsHost() ? 60.f : 60.f * Hurry; }
		void Say(const std::string& Text);
		void Leave();

		bool IsHost() const { return Hosting; }
		Stage Now() const { return Where; }
		const std::string& Why() const { return Reason; }
		int Me() const { return Mine; }
		const std::vector<Guest>& Guests() const { return Everybody; }
		const House& Rules() const { return Chosen; }
		/** What to show. */
		Dungeon& Shown() { return Hosting ? *Real : *Ahead; }
		const Dungeon& Shown() const { return Hosting ? *Real : *Ahead; }
		/** What happened since the last time this was asked, in the place that is being watched. */
		std::vector<Event> TakeEvents(bool InCave);
		std::vector<Line> TakeLines();
		/** Goes up with every new dungeon. */
		int Game() const { return Round; }
		/** Seconds since anything came from the other end. */
		float Quiet() const { return static_cast<float>(Clock - HeardAt); }
		/** How far ahead of what is certain a guest is, in ticks. */
		int Lead() const { return static_cast<int>(Pending.size()); }
		uint32_t TickNow() const { return RealTick; }
		int Repairs() const { return Mended; } // how often a guest's dungeon has had to be sent again

	private:
		friend struct Peek;
		struct Note { uint16_t Number = 0; Line What; };
		/** Lines on their way to one person. They are sent until they are known to have got there. */
		struct Post
		{
			std::deque<Note> Out;
			uint16_t Next = 1;
			uint16_t In = 0; // the last one that has come
			void Add(const Line& What) { Out.push_back({Next++, What}); }
		};
		struct Peer
		{
			int Address = 0;
			uint32_t Key = 0;
			int Player = 0;
			double Heard = 0.0;
			Post Mail;
			std::deque<PlayerInput> Queue;
			uint32_t Used = 0;   // the last of theirs that has been played
			uint32_t Newest = 0; // and that has come
			uint32_t Has = 0;    // the ticks they have
			PlayerInput Last;
			double Echo = 0.0;   // their clock, to send back
			// A whole dungeon on its way to them, in pieces.
			std::vector<uint8_t> Whole;
			std::vector<bool> Got;
			uint32_t WholeTick = 0;
			uint32_t WholeUsed = 0;
			uint8_t WholeId = 0;
			size_t Turn = 0;     // which piece goes next
			size_t Lately = 0;    // and which went last
			bool Playing = false; // they know that it has started
			bool Gone = false;
			double Until = 0.0;   // and when their hero gives up on them
		};
		struct Frame
		{
			std::vector<PlayerInput> Inputs;
			std::vector<uint32_t> Used; // how many of everybody's own that makes
		};
		struct Seen
		{
			Event What;
			bool Cave = false;
			uint32_t Tick = 0;
		};

		const Tuning& Tune;
		std::unique_ptr<Wire> Net;
		std::string Version;
		uint32_t MyKey = 0;
		bool Hosting = false;
		Stage Where = Stage::Joining;
		std::string Reason;
		int Mine = 0;
		int MostPlayers = 4;
		std::vector<Guest> Everybody;
		House Chosen;
		int Round = 0;
		uint32_t Seed = 1;
		double Clock = 0.0;
		double HeardAt = 0.0;
		double SentAt = -1.0;

		// The dungeon as it certainly is, and how far that goes.
		std::unique_ptr<Dungeon> Real;
		uint32_t RealTick = 0;

		// A host's.
		std::vector<Peer> Peers;
		std::deque<Frame> Past; // what everybody pressed, up to RealTick
		uint32_t SumTick = 0;
		uint32_t SumThen = 0;

		// A guest's.
		std::unique_ptr<Dungeon> Ahead;
		std::deque<PlayerInput> Pending; // pressed, and not in Real yet
		uint32_t Pressed = 0;            // the number of the last of them
		std::vector<PlayerInput> Lately; // what everybody pressed last
		Post Mail;
		float Hurry = 1.f;
		int Waiting = 0;                 // how many of ours the host had in hand
		bool Behind = false;             // Ahead has to be worked out again
		bool Astray = false;             // ours is not the same dungeon as theirs any more
		std::map<uint32_t, uint32_t> Sums;
		std::vector<uint8_t> Coming;
		std::vector<bool> Came;
		int CameCount = 0;
		uint32_t ComingTick = 0;
		uint8_t ComingId = 0;
		int Mended = 0;
		double Lag = 0.0;

		std::deque<Seen> Shows;    // events that have been shown before they were certain
		std::vector<Seen> ToShow;
		std::vector<Line> Lines;

		void Start(const std::vector<Simulation::Newcomer>& Who);
		std::vector<Simulation::Newcomer> Newcomers() const;
		void Gather(Dungeon& From, uint32_t Tick, bool Certain);
		void ServeTick(const PlayerInput& In);
		void GuestTick(const PlayerInput& In);
		void WorkAhead();
		void FromGuest(int Address, const std::vector<uint8_t>& Bytes);
		void FromHost(const std::vector<uint8_t>& Bytes);
		void SendAll();
		void SendTo(Peer& One);
		void SendWhole(Peer& One);
		void TellEverybody(const Line& What, int But = -1);
		void Drop(Peer& One, const std::string& Why, double Wait);
		void Certain(uint32_t Used);
		static BytesOut Farewell();
		static void PutMail(BytesOut& Out, const Post& Mail);
		/** Takes whatever is new in it. */
		static std::vector<Line> GetMail(BytesIn& In, Post& Mail);
	};
}
