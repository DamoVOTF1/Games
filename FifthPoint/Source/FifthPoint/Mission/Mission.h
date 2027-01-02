// A mission: who is there, what the player has been asked to do, and what is said on the radio. It is all written down in
// Content/Tuning/Mission01.ini and the others like it, and this plays them.
#pragma once

#include "Flight/Craft.h"
#include "Flight/Gate.h"
#include "Mission/Arms.h"
#include "Mission/Thing.h"
#include "Mission/Track.h"

#include <memory>
#include <string>
#include <vector>

namespace fp
{
	/** One thing said on the radio. */
	struct Line
	{
		std::string Id;
		std::string Who;
		std::string Text;
		float Seconds = 3.f;
	};

	/** One page of the mission board: who is talking, what they say, and what is up on the board while they do. */
	struct Page
	{
		Line Said;
		std::string Rank;
		std::string Show;   // Ship and which one, Wing, Path, Fight, or Stars
	};

	/** A way through, seen from outside, that somebody else is coming out of. */
	struct Mouth
	{
		Place Now;           // X is the way out of it
		float Size = 1.f;
		float Clock = 1000.f;  // the same clock as in Gate
		float Held = 0.f;    // seconds it has been kept open
		bool bHold = false;
		bool bOpen() const { return Clock < Gate::Shut; }
	};

	struct Step
	{
		std::string Goal;   // as the player reads it. Nothing if they are only being talked to
		std::string Kind;   // Wait, Throttle, Reach, Near, Look, Launch, Form, Follow, Hold, Deliver, Fight, Strike or Land
		std::vector<int> Say;
		std::vector<int> Then;       // for Land: said when deck control takes over. For Launch: said just before. For Deliver: when it is in
		std::vector<std::string> Cues;
		std::string On;     // which thing At is measured from, or nothing for the world
		V3 At;
		float Size = 60.f;
		float Speed = 0.f;
		float Seconds = 0.f;
		int Upto = 0;       // for Follow: which point of the path. For Deliver: where the wing stops and waits
		int Send = -1;      // a transport that sets off when the step begins
		std::vector<int> Marks;      // for Fight: the other side
		int Hits = 1;       // how many each of them can take, and how many of those a missile is worth
		int Worth = 1;
		float Most = 0.f, After = 0.f;     // seconds: the longest it can last, and how much longer once the player is out
		std::vector<int> Won, Lost;
		std::vector<int> Appraise;   // for Wait: what is made of the player after a fight, by how many they destroyed. The last one is for that many or more
		// ---- For Strike: who jumps in to fire torpedoes at the ship everybody belongs to. Marks says who, and Hits and Worth are about the torpedoes
		int Torpedoes = 2;  // each
		float Away = 10000.f, First = 6.f, Between = 30.f, Stay = 9.f;     // metres and seconds
		int Allowed = 0;    // this many may get through before it counts as lost
		int Test = -1;      // the line after which she tries out her guns
		std::vector<float> Times;    // for Launch: seconds into the line in Then when each of them goes, in order. None for the ones in Flight.ini
		int Mark = -1;      // for Follow: the line that says go. Nobody speeds up before it has been said
	};

	enum class Happening { Crossed, Said, Quiet, StepDone, Scraped, Docking, Docked, Cue, Strayed, Formed, Through, Opened, Shot, Launched, Struck, Blast, Empty, Tagged,
		Waypoint, Held, LetGo, Go, Thrown, Hurt, Lost, TheirShot, TheirMissile,
		Popped, Loosed, Impact, Shell,
		Gear, GearLocked,
		Damaged, DeviceDown, DeviceUp, DeviceWhole, AllWhole, Destroyed, Failed };

	struct Event
	{
		Happening What;
		int Which = 0;      // the line, or the step
		float Hard = 0.f;
	};

	/** A piece of something that used to be a ship. */
	struct Scrap
	{
		Place Now;
		V3 Going, Spin;
		float Size = 1.f;
		float Age = 0.f;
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
		/** So that what is up to chance is not the same every time. */
		void Shuffle(uint32_t Seed) { Dice = Random(Seed); }

		// What everybody else needs to know
		std::string Title, System;
		std::string Arrived;         // where in it, under its name
		std::string Sky;             // which lights and sky, or nothing for the first
		std::string Flown;           // what the player flies
		std::string Leader;          // what the display calls whoever leads
		std::string Bound;           // the system everybody is on the way to, for the star map on the board
		std::vector<Page> Pages;
		Craft Me;
		Handling Mine;
		std::vector<Thing> Things;
		std::vector<Line> Lines;
		std::vector<Step> Steps;
		std::vector<Event> Events;   // since the last Advance

		int Now = 0;                 // which step
		float Clock = 0.f;
		/** Seconds since the last crossing began, on the clock that Gate uses. Huge if there has not been one. */
		float Cross = 1000.f;
		Mouth Portal;
		Arms Guns;
		float InStep = 0.f;
		int Saying = -1;             // which line is on the radio
		float SaidFor = 0.f;
		bool bOver = false;
		int Scrapes = 0;
		float Fastest = 0.f;
		// ---- Damage. What runs into what is in Crash.cpp
		DamageRules Rules_;
		Damage MyState;
		std::vector<Ball> MyBalls;
		float MyMass = 14.f, MyAround = 7.f;
		bool Works(Device Which) const { return MyState.Works_(Which, Rules_); }
		/** Seconds since the player was destroyed, or less than 0. Who it was that they ran into, and how fast. */
		float Dead = -1.f, DeadSpeed = 0.f;
		std::string DeadBy;
		bool bNoAir = false;
		/** Somebody else was lost who should not have been, and whether that was the player's doing. */
		bool bFailed = false, bMine_ = false;
		std::string LostName;
		std::vector<Scrap> Scraps;
		/** Whether anybody is flying it, and free to go where they like, and whether it can be run into at all. */
		static bool Flying(const Thing& T);
		static bool CanTouch(const Thing& T);
		/** How a ship handles in the state that it is in. */
		static Handling Limp(const Handling& Is, const Damage& State);

		/** 0 until the way in begins, then to 1 as it comes down on the pad. */
		float Dock = 0.f;
		/** Deck control has the throttle. */
		bool bGuided = false;
		/** Close enough to the Warthog for her speed limit to count. */
		bool bHarbour = false;
		float HarbourSpeed = 0.f;
		/** The player's landing gear: 0 is folded away, and 1 is down and locked. */
		float Gear = 0.f;
		bool bGearDown = false;      // which way it is going, or has gone

		const Step* Doing() const { return Now < static_cast<int>(Steps.size()) ? &Steps[static_cast<size_t>(Now)] : nullptr; }
		// ---- Flying with the wing. Somebody else leads, and the player has a place to keep
		Track Path;
		float Led = 0.f;             // how far along the leader is
		float LedSpeed = 0.f;
		bool bFormed = false;        // has been in position since the wing arrived
		bool bMatched = false;       // the ship is keeping to the leader's speed by itself
		bool bHeld = false;          // the computer is flying, and keeps the player in their place
		/** Waiting for somebody to say go. */
		bool bWaitsForGo() const { return Doing() && Doing()->Mark >= 0 && !bGone; }
		/** The leader is going faster than anybody can without the burner. */
		bool bFast() const { return WithWing() && LedSpeed > Mine.Cruise * 1.03f; }
		float Off = 0.f;             // how far the player is from their place
		int Strayed = 0;             // 0 is in hand, 1 is too far, 2 is much too far
		int Warnings = 0;
		float InWing = 0.f, InPlace = 0.f;   // seconds with the wing, and seconds of those in position
		float Near = 0.f, Warn = 0.f, Far = 0.f, Behind = 0.f, Below = 0.f;
		/** How often the leader has had to say something, which is how annoyed he is. It never goes down. */
		int Temper = 0;
		// ---- The fight. Nothing in it does any harm: the hits are only counted
		/** Whether there is one going on, and whether the player is allowed to shoot. */
		bool Fighting() const;
		bool Shooting() const { return Fighting() && !bOut && (!Striking() || Fired > 0); }
		/** Whether it is torpedoes, and what has become of them. */
		bool Striking() const;
		bool bStruck = false;        // there has been a strike in this mission
		/** How many bombers have come. */
		int Waves() const { return Wave; }
		int Fired = 0, Coming = 0;   // torpedoes so far, and those still on their way
		int StoppedByWing = 0, StoppedByGuns = 0, Through = 0;
		/** Seconds until a torpedo gets there. */
		float Until(const Thing& T) const;
		int MyHits = 0, MyNeed = 10, MyKills = 0;
		int MyParts[static_cast<int>(Part::Count)] = {};
		int MyLast = -1;
		bool bOut = false;           // the player would have been destroyed
		bool bFought = false, bWon = false;
		float FightFor = 0.f, OutFor = 0.f;
		/** How many are left on a side. 1 has the player in it. */
		int Left(int Team) const;
		// ---- In the bay of a ship that is coming in from subspace
		bool bAboard = false;
		/** Seconds since the push out of the door began, or less than 0. */
		float Thrown = -1.f;
		/** Whether she is still being watched from outside. */
		bool Watching() const;
		/** Where the player has to go next, counting from 1, and how many there are. 0 when there are none left. */
		int Waypoint(V3& Out) const;
		int WaypointCount() const { return static_cast<int>(Ways.size()); }
		V3 WaypointAt(int Which) const { return Path.At(Ways[static_cast<size_t>(Which)]).At; }
		const std::vector<float>& Waypoints() const { return Ways; }
		/** Whether what is fired does any harm. */
		bool bHarmless() const { return Guns.Damage <= 0.f && Guns.MissileDamage <= 0.f; }
		/** Which thing is the middle of the range, or -1, and how far from it the player may go. */
		int Range = -1;
		float RangeWithin = 0.f;
		/** Whether the player is meant to be in formation now. */
		bool WithWing() const;
		/** The way in, once the player has been told to land. */
		Track Down;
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
		bool HasStick() const { return Cross > Crossing && Dock <= 0.f && !bAboard; }
		/** The door of the launch bay: X points in, and it is at the middle of the opening. */
		Place Door() const;
		Place Pad() const;
		/** On the way out of one of the stalls in the bay: how far up off the floor, and how far along. */
		Place Berth(int Bay, float Up = 0.f, float Along = 0.f) const;
		/** The stall the player starts in. */
		int MyBay = 4;

	private:
		void Begin(int Which);
		void Move(Thing& T, float Dt);
		void Touching(float Dt);
		void Shift(Thing& T, float Dt);
		void Knock(int One, int Other, const V3& Out, const V3& Where);
		void Harm(int Who, float Much, const V3& Where, int By, float Speed);
		void Kill(int Who, int By, float Speed);
		void Fail(const std::string& Who, bool bMyFault);
		void StandDown();
		bool Silent(const std::string& Who) const;
		void Remark(const std::vector<int>& Which);
		void Repair(float Dt);
		/** Another way than Want, if somebody is in it. */
		V3 Avoid(const Thing& T, const V3& Want) const;
		/** Thrown about by a knock, and not in charge of the ship again yet. */
		float Reeling = 0.f;
		float SinceRemark = 99.f, SinceSpark = 9.f, FailFor = 0.f;
		int Remarks = 0;
		std::vector<int> SayHit, SayFriend, SayFixed, SayDown, SayFail;
		bool Done(const Step& S, float Dt);
		void Land(float Dt);
		void Radio(float Dt);
		void Steer(Thing& T, const Place& To, const V3& Pace, float Dt);
		void Lead(float Dt);
		void Watch(float Dt, const Hands& Do);
		void Emerge(float Dt);
		void Throw(float Dt);
		void Carry(Thing& T, float Dt);
		void Legs(float Dt);
		void Hold(float Dt);
		void Fly(Thing& T, const V3& Want, float Dt, float Hard = 1.f);
		/** To a place and stop there, the way somebody would fly it: turn towards it, push, and ease off. Never faster than Top. */
		void Go(Thing& T, const Place& To, float Top, float Dt);
		/** Another way than Way, if there is something solid in it. */
		V3 Around(const Thing& T, const V3& Way, float Room) const;
		/** How fast anybody may go here. */
		float TopAt(const V3& At, float Top) const;
		bool Taxi(float& Lift, float& Gone, float& Pace, float Dt) const;
		void Strike(float Dt);
		void Bomb(Thing& T, float Dt);
		void Run(Thing& T, float Dt);
		void Chase(Thing& T, int Self, float Dt);
		void Defend(float Dt);
		void Intercept(const Arms::Report& R, const Step& S);
		void Dog(Thing& T, int Self, float Dt);
		void Score(const Arms::Report& R, const Step& S);
		void Judge(const Step& S, float Dt);
		void Fire(float Dt, const Hands& Do);
		void Swing(Thing& T, const Place& To, float Dt);
		static void Feel(Thing& T, const Place& Was, float Dt);

		std::vector<int> Queue;
		// What is said when the player strays, when they come back, when they miss the way in, leave the range, or shoot at a friend.
		// The first three are in order, from patient to not
		std::vector<int> Mild, Firm, Returned, Missed, Leaving, Careful, Six, Cheers, Obituary;
		// And in a strike: where they came from (forward, aft, starboard, port, high, low), torpedoes, her guns, and one of them getting through
		std::vector<int> Bearing, Loosed_, Engaging, Impacts, Released;
		std::vector<int> Epitaphs;   // for each thing, what the Warthog says when it is out, or -1
		int Told = 0;
		bool bScolded = false;
		std::vector<float> Ways;     // how far along the path each of the waypoints is
		int WayNow = 0;
		bool bOver_ = false;         // the fight has been decided
		float SinceSix = 0.f, Chased = 0.f;
		bool bFlewOut = false;       // launched from her, so her speed limit is only for coming back
		bool bJoined = false;        // has been on the way in to land, so that it means something to be off it
		bool bShifted = false;       // holding the burner key while the whole wing is on theirs
		bool bGone = false;          // go has been said
		float PaceWas = 0.f;
		float GearFor = 2.4f;
		float LiftFor = 1.5f, TaxiAt = 20.f, TaxiPush = 9.f, LaunchClear = 200.f, LaunchGap = 1.2f, LaunchCall = 2.7f, Counting = -1.f;
		float MyLift = 0.f, MyPace = 0.f, MyGone = 0.f;
		// ---- The strike
		int Wave = 0;                // how many have come
		float NextWave = 0.f, Last_ = 0.f;
		V3 CameFrom;
		bool bEngaged = false;
		float TestFor = 0.f;
		float TorpedoSpeed = 140.f, Guard = 3000.f;
		struct Gun
		{
			float Wait = 0.f, Burst = 0.f, Pause = 0.f;
			int On = -1;
		};
		std::vector<Gun> Battery;
		float GunReach = 2000.f, GunWild = 0.05f, GunEvery = 0.1f;
		bool bCounted = false;       // the countdown has been asked for
		Random Dice{2296};
		V3 Stand;                    // where the wing waits while the player shoots, from the middle of the range
		float Ahead = -1.f;
		Handling Theirs;
		int Chief = -1;
		float WarnAfter = 0.f, FarAfter = 0.f, Astray = 0.f, Lost = 0.f, SinceTold = 99.f;
		float Gap = 0.f;
		float Held = 0.f;
		float SinceScrape = 9.f;
		Place From;                  // where the way in began
		V3 FromGoing;
		bool bHanded = false;
		bool bBrought = false;       // what was being taken somewhere has got there
		float HarbourWithin = 0.f;
		float BayWithin = 0.f, BaySpeed = 0.f, BaySeconds = 1.f;
		int Home = -1;
	};
}
