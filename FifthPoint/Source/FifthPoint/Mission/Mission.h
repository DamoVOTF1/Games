// A mission: who is there, what the player has been asked to do, and what is said on the radio. It is all written down in
// Content/Tuning/Mission01.ini, and this plays it.
#pragma once

#include "Flight/Craft.h"
#include "Flight/Gate.h"
#include "Flight/Walls.h"
#include "Mission/Track.h"

#include <memory>
#include <string>
#include <vector>

namespace fp
{
	/** Something in space besides the player. */
	struct Thing
	{
		std::string Name;   // what the display calls it
		std::string Id;     // its section in the file, without "Thing "
		std::string Model;
		Place Now;
		V3 Going;
		float Long = 10.f;  // metres
		float Plume = 0.f;  // how hard its engines are working, 0 to 1
		bool bShown = true; // whether it is on the display
		bool bHere = true;  // whether it has arrived yet

		enum class Ways { Still, Drift, Route, Lead, Wing, Round, Parked, Turning } Does = Ways::Still;
		std::vector<V3> Route;
		float Speed = 0.f;
		float Along = 0.f;
		V3 Slot;            // where in the formation, or in its parent
		float Wide = 0.f;
		int Parent = -1;
		float Age = 0.f;
		float Lean = 0.f;
		std::shared_ptr<Walls> Solid;
	};

	/** One thing said on the radio. */
	struct Line
	{
		std::string Id;
		std::string Who;
		std::string Text;
		float Seconds = 3.f;
	};

	struct Step
	{
		std::string Goal;   // as the player reads it. Nothing if they are only being talked to
		std::string Kind;   // Wait, Throttle, Reach, Near, Look, Form, Follow or Land
		std::vector<int> Say;
		std::vector<int> Then;       // for Land: said when deck control takes over
		std::vector<std::string> Cues;
		std::string On;     // which thing At is measured from, or nothing for the world
		V3 At;
		float Size = 60.f;
		float Speed = 0.f;
		float Seconds = 0.f;
		int Upto = 0;       // for Follow: which point of the path
	};

	enum class Happening { Crossed, Said, Quiet, StepDone, Scraped, Docking, Docked, Cue, Strayed, Formed };

	struct Event
	{
		Happening What;
		int Which = 0;      // the line, or the step
		float Hard = 0.f;
	};

	class Mission
	{
	public:
		Mission(const Tuning& Tune, const std::string& Area);
		/** Walls are shared between ships of the same kind. */
		void Harden(const std::string& Model, const std::shared_ptr<Walls>& Solid);
		/** How long a line lasts once somebody has recorded it. */
		void Time(int Line, float Seconds) { Lines[static_cast<size_t>(Line)].Seconds = Seconds; }

		void Advance(float Dt, Hands Do);

		// What everybody else needs to know
		std::string Title, System;
		std::vector<std::string> Brief;
		Craft Me;
		Handling Mine;
		std::vector<Thing> Things;
		std::vector<Line> Lines;
		std::vector<Step> Steps;
		std::vector<Event> Events;   // since the last Advance

		int Now = 0;                 // which step
		float Clock = 0.f;
		float InStep = 0.f;
		int Saying = -1;             // which line is on the radio
		float SaidFor = 0.f;
		bool bOver = false;
		int Scrapes = 0;
		float Fastest = 0.f;
		/** 0 until the way in begins, then to 1 as it comes down on the pad. */
		float Dock = 0.f;
		/** Deck control has the throttle. */
		bool bGuided = false;
		/** Close enough to the Warthog for her speed limit to count. */
		bool bHarbour = false;
		float HarbourSpeed = 0.f;

		const Step* Doing() const { return Now < static_cast<int>(Steps.size()) ? &Steps[static_cast<size_t>(Now)] : nullptr; }
		// ---- Flying with the wing. Somebody else leads, and the player has a place to keep
		Track Path;
		float Led = 0.f;             // how far along the leader is
		float LedSpeed = 0.f;
		bool bFormed = false;        // has been in position since the wing arrived
		bool bMatched = false;       // the ship is keeping to the leader's speed by itself
		float Off = 0.f;             // how far the player is from their place
		int Strayed = 0;             // 0 is in hand, 1 is too far, 2 is much too far
		int Warnings = 0;
		float InWing = 0.f, InPlace = 0.f;   // seconds with the wing, and seconds of those in position
		float Near = 0.f, Warn = 0.f, Far = 0.f, Behind = 0.f, Below = 0.f;
		/** Whether the player is meant to be in formation now. */
		bool WithWing() const;
		/** The way in, once the player has been told to land. */
		Track Down;
		/** What to light up: which line, from where to where along it, and how far below it the player flies. Null if there is none. */
		const Track* Lit(float& From, float& To, float& Under) const;
		/** Straight to where the player gets the ship. */
		void Skip();
		/** Where the player is meant to be. */
		Place Slot() const;
		/** Where anybody in the formation is meant to be. */
		Place Post(const V3& Slot) const;

		/** Where the player is being sent, if it is a place. */
		bool Target(V3& Out) const;
		int Find(const std::string& Id) const;
		/** How long the crossing takes, before the player has the ship. */
		static constexpr float Crossing = Gate::Crossing;
		bool HasStick() const { return Clock > Crossing && Dock <= 0.f; }
		/** The door of the launch bay: X points in, and it is at the middle of the opening. */
		Place Door() const;
		Place Pad() const;

	private:
		void Begin(int Which);
		void Move(Thing& T, float Dt);
		void Bump();
		bool Done(const Step& S, float Dt);
		void Land(float Dt);
		void Radio(float Dt);
		void Steer(Thing& T, const Place& To, const V3& Pace, float Dt);
		void Lead(float Dt);
		void Watch(float Dt, const Hands& Do);

		std::vector<int> Queue;
		std::vector<int> Mild, Firm, Missed;  // what is said when the player strays, and when they miss the way in
		int Told = 0;
		int Chief = -1;
		float WarnAfter = 0.f, FarAfter = 0.f, Astray = 0.f, Lost = 0.f, SinceTold = 99.f;
		float Gap = 0.f;
		float Held = 0.f;
		float SinceScrape = 9.f;
		Place From;                  // where the way in began
		V3 FromGoing;
		bool bHanded = false;
		float HarbourWithin = 0.f;
		float BayWithin = 0.f, BaySpeed = 0.f, BaySeconds = 1.f;
		int Home = -1;
	};
}
