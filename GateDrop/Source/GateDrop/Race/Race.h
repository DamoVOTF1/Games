// The race itself: how every bike rides, the riders on 39 of them, and who is where. The player's bike follows
// the same rules as the rest. No Unreal types in here.
#pragma once

#include "Track/Track.h"

#include <string>
#include <vector>

namespace moto
{
	/** What a rider is doing with the controls. */
	struct Controls
	{
		float Gas = 0.f;
		float Brake = 0.f;
		float Steer = 0.f; // right is more than 0
		bool Crouch = false; // on the ground, squash the suspension; in the air, do a trick
		bool Boost = false;
	};

	enum class Trick { None, Superman, LegOver, NoHander, Backflip };

	struct Rider
	{
		int Id = 0;
		int Number = 0;
		std::string Name;
		float Skill = 0.5f; // 0 to 1
		float Lane = 0.f;   // where across the track they like to be, -1 to 1

		// Where they are.
		float S = 0.f; // counts up from below 0 at the gate, and keeps on counting lap after lap
		float D = 0.f;
		float Z = 0.f;
		// How they are moving.
		float Speed = 0.f;  // along the ground
		float Rising = 0.f; // up and down
		float Heading = 0.f; // which way they are going, to the right of straight on
		float Yaw = 0.f;    // how much further round the bike points than it is going
		float Pitch = 0.f;  // nose up
		float Lean = 0.f;
		bool InAir = false;
		float AirTime = 0.f;
		// For drawing.
		float Squash = 0.f; // suspension, 0 to 1
		float SquashRate = 0.f;
		float Turning = 0.f; // handlebars
		float Wheel = 0.f;   // how far round the wheels are
		float Slope = 0.f;   // of the ground, along the way they are going
		float SideSlope = 0.f;
		float Spin = 0.f; // of the back wheel, for how much dirt it throws
		float Crouched = 0.f; // 0 to 1
		// Tricks.
		Trick Doing = Trick::None;
		float TrickAmount = 0.f;
		float TrickHeld = 0.f;
		float Flipped = 0.f; // radians
		int Flips = 0;
		bool TrickLanded = false;
		// Falling off.
		float DownFor = 0.f; // seconds until they are back on
		float DownSince = 0.f;
		V3 Thrown;      // where the rider's body has got to
		V3 ThrownSpeed;
		float ThrownSpin = 0.f;
		float GhostFor = 0.f; // cannot be hit for a while after
		float Boost = 0.f;
		bool Boosting = false;
		Controls Doing_;
		// The race.
		float Reaction = 0.f;
		int Place = 1;
		int Lap = 1;
		float LapStart = 0.f;
		float LastLap = 0.f;
		float BestLap = 0.f;
		float FinishTime = -1.f;
		float Swerve = 0.f; // to get past somebody
		float SwerveFor = 0.f;
		float SaidBump = 0.f; // seconds until another knock is worth mentioning
		int NextJump = 0;
		bool IsDown() const { return DownFor > 0.f; }
		bool HasFinished() const { return FinishTime >= 0.f; }
	};

	enum class Happening { GateDrop, Holeshot, TookOff, Landed, CleanLanding, HardLanding, TrickDone, Crashed, BackOn, Lap, LastLap, Finished, Bumped, PlaceGained };

	struct Event
	{
		Happening What;
		int Who = 0;
		float Amount = 0.f;
		Trick Which = Trick::None;
	};

	enum class Stage { Gate, Racing, Over };

	class Race
	{
	public:
		Race(const Tuning& Tune, const Track& Where);

		/** Lines everybody up. Level is one of the [Level.] sections in Riders.ini. */
		void Line(uint32_t Seed, const std::string& Level);
		/** Moves everything on. Call it once a frame; it goes in small steps by itself. */
		void Advance(float Seconds, const Controls& Player);

		Stage Now = Stage::Gate;
		std::vector<Rider> Riders; // number 0 is the player
		std::vector<Event> Events; // since the last time these were cleared
		std::vector<int> Order;    // riders, first to last
		float Clock = 0.f;         // since the gate dropped; less than 0 before
		int Laps = 3;
		/** Everybody rides by themselves, for the start screen. */
		bool Watching = false;

		/** How far there is to go to finish, from where S is 0. */
		float Distance() const { return Where.Finish() + static_cast<float>(Laps - 1) * Where.Lap(); }
		const Track& On() const { return Where; }
		/** The place the bike itself has: on the ground or in the air, leaning and all. */
		Place BikeAt(const Rider& R) const;

	private:
		void Step(float Dt, const Controls& Player);
		void Ride(Rider& R, const Controls& C, float Dt);
		void Fall(Rider& R, float Bang);
		void Land(Rider& R, float Slope, float Drop);
		void Tumble(Rider& R, float Dt);
		Controls Think(Rider& R, float Dt);
		void Jostle(float Dt);
		void Knock(Rider& R, float How);
		void Sort();
		void CountLaps(Rider& R);
		void Say(Happening What, const Rider& R, float Amount = 0.f, Trick Which = Trick::None) { Events.push_back({What, R.Id, Amount, Which}); }

		const Tuning& Tune;
		const Track& Where;
		Random Dice;
		float LevelPace = 1.f;
		float LevelBoost = 0.f; // the share of them who use theirs
		bool Taken = false; // somebody has the holeshot
		int BestPlace = 40;

		// Read once: these are asked for a few thousand times a frame.
		struct FBike
		{
			float Top, Pull, Brake, Drag, BoostTop, BoostPull, BoostUse;
			float Grip, BermGrip, Turn, TurnFast, Straighten, CornerHelp, OffTrack;
			float Gravity, Preload, PreloadTime, Tip, GasTip, BrakeTip, Steer, FlipTime;
			float Clean, Rough, Crash, SoftDrop, HardDrop, Kick, Down;
			float BoostStart, BoostClean, BoostTrick, BoostPass;
			float Slowest, Fastest, CatchUp, Mistake, Reaction;
		} Is;
	};
}
