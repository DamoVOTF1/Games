// One car, and everything that pushes it about.
//
// The body sits on four springs and leans, dives and squats on them. That moves weight between the four tyres, and each
// tyre can only push as hard as the weight on it lets it, in whichever mixture of along and across is being asked for.
// The wings add weight with speed that does not have to be stopped or turned. Everything else follows from that.
#pragma once

#include "Rules/Maths.h"
#include "Rules/Tuning.h"
#include "Track/Track.h"

#include <array>
#include <vector>

namespace circuit
{
	/** What a driver is asking for. */
	struct Controls
	{
		float Gas = 0.f;
		float Brake = 0.f;
		float Steer = 0.f; // right is positive
		bool bTidy = false; // never lets the back step out
	};

	/** The five things that can be made better. Every kart and car there is goes on the same scale from 0 to 10, and these are in tenths of that, so 8
	 *  is 0.8 out of 10. No kart gets past 2.0. */
	struct Parts
	{
		static constexpr int Many = 5;

		int Engine = 2;
		int Tyres = 2;
		int Wings = 2;
		int Suspension = 2;
		int Gearbox = 2;

		static Parts All(int Tenths) { return {Tenths, Tenths, Tenths, Tenths, Tenths}; }
		int& operator[](int Which) { return Which == 0 ? Engine : Which == 1 ? Tyres : Which == 2 ? Wings : Which == 3 ? Suspension : Gearbox; }
		int operator[](int Which) const { return Which == 0 ? Engine : Which == 1 ? Tyres : Which == 2 ? Wings : Which == 3 ? Suspension : Gearbox; }
		/** All of them together, out of 10. */
		float Overall() const { return static_cast<float>(Engine + Tyres + Wings + Suspension + Gearbox) * 0.1f / static_cast<float>(Many); }
	};

	/** What karts race against each other, and the lowest and highest their parts may be, in tenths. */
	struct League
	{
		static constexpr int Many = 3;

		std::string Name;
		int Low = 2;
		int High = 8;

		/** 0 is basic, 1 intermediate and 2 racing. */
		static League Read(const Tuning& Tune, int Which);
	};

	/** The parts of a car that can be broken. */
	enum class Zone
	{
		Front,
		Rear,
		Left,
		Right,
		Count
	};

	/** A car as built, in kilograms, metres and newtons. */
	struct Spec
	{
		/** Class is the tuning file it comes from: Karts or Cars. */
		Spec(const Tuning& Tune, const Parts& Fitted, float Ballast = 0.f, const std::string& Class = "Karts");

		std::string Model; // what it is drawn as

		float Dry; // with the driver, without fuel
		float Fuel;
		float FuelPerLap;
		float ToFront; // from the middle of the weight to the front axle
		float ToRear;
		float Side; // from the middle to each wheel
		float Length;
		float Width;
		float Spread;
		float RollSpread;
		float PitchSpread;
		float Unsprung;
		float Power; // watts
		float FromRest; // the part of its push it has at a standstill, while the clutch takes up and the revs are low
		float FullBy; // and how fast it has to go to have all of it
		float ClutchBite; // seconds for the clutch to take up when setting off. 0 is a car, which does not lag
		float Rolling; // how hard it is to roll along, as a part of its weight
		float Redline; // turns a minute
		float Grip;
		float LoadLoss;
		float UsualLoad;
		float WiderBack;
		float FrontBite;
		float Down;
		float Drag;
		float Draft; // how much of that goes away right behind somebody
		float Spring;
		float Damping;
		float High; // of the weight
		float LeanLoss;
		std::vector<float> Gears; // turns of the engine for one of the wheel
		float Shift; // seconds without any push while it changes
		float Holds; // part of the engine's power that gets through
		float BrakeTorque;
		float BrakeFront;
		float Traction;
		float AntiLock;
		float Catch;
		float FullLock;
		float Turns; // how far the front wheels can turn, in radians
		float Steady;
		float SteerSpeed;
		float Bounce, SideBounce, Scrape, WallBounce, WallScrape, Twist, KnockTwist, Jolts;
		float WheelRadius;
		float WheelInertia;
		float AxleInertia;
		float AxleLock;
		float TyreLife; // joules
		float HurtFrom; // metres a second
		float HurtBy;
		float TopAlone = 0.f;
		float HurtPower, HurtFront, HurtSide, HurtDrag, HurtPull;

		/** The hardest it can push at this speed, in newtons, in whichever gear is best. */
		float PushAt(float Speed) const;
		/** As fast as it goes by itself on the level, in metres a second. */
		float Top() const { return TopAlone; }
		/** The same behind somebody, where 1 is right up against them. */
		float TopWith(float Tow) const;
	};

	struct Wheel
	{
		float Spin = 0.f; // radians a second
		float Turned = 0.f; // radians altogether, for drawing it
		float Load = 0.f; // newtons pressing it on to the ground
		float Travel = 0.f; // how far the spring is squashed from where it rests, in metres
		float Slip = 0.f; // 1 is as hard as the tyre can hold, and more than that is sliding
		float Along = 0.f; // the slip in each direction, which takes a moment to build up
		float Across = 0.f;
		float Wear = 0.f; // 0 is new and 1 is finished
		float Rough = 0.f; // height of the ground under it now
		Ground On = Ground::Tarmac;
	};

	class Car
	{
	public:
		explicit Car(const Spec& Built) : Made(Built) { Fuel = Made.Fuel; }

		/** Puts it somewhere, standing still. */
		void Place(const Track& On, const Spot& At);
		void Step(float Dt, const Controls& Asked, const Track& On);
		/** Something hit it at a point, with a push in newton seconds. */
		void Push(const V2& Where, const V2& Impulse);
		/** The same from another car, which shakes the tyres loose for a moment and rocks it as well. */
		void Shove(const V2& Where, const V2& Impulse);
		/** A part this broken falls off. */
		static constexpr float FallsOff = 0.90f;

		/** Breaks whatever is nearest to where it was hit, by how fast it was hit. Soft is less than 1 for soft things. Says how much worse it is. */
		float Hurt(const V2& Point, float Speed, float Soft = 1.f);
		/** All of the damage together, from 0 to 1. */
		float Broken() const;
		/** The most worn tyre. */
		float Worn() const;
		/** New tyres, and everything mended. */
		void Mend();
		/** What is left of a tyre's grip once it is this worn. */
		static float GripLeft(float Wear);

		float HurtAt(Zone Where_) const { return Damage[static_cast<size_t>(Where_)]; }
		float Mass() const { return Made.Dry + Fuel; }
		/** How hard it is to turn round. */
		float Turning() const { return Mass() * Square(Made.Spread); }
		float Speed() const { return Going.Length(); }
		/** Speed along the way it points. */
		float Forward() const { return Going.Dot(Facing(Yaw)); }
		V2 PointSpeed(const V2& Where) const;
		/** The most the front wheels may turn at this speed, in radians. More than this only slides. */
		float MostSteer() const;
		/** The hardest it could corner now, in metres a second each second. */
		float MostSideways() const;

		Spec Made;
		V2 Where;
		V2 Going;
		float Yaw = 0.f;
		float YawRate = 0.f;
		Spot At;

		// How the body sits on its springs
		float Heave = 0.f; // up
		float Roll = 0.f; // right side down
		float Pitch = 0.f; // nose down
		float HeaveRate = 0.f;
		float RollRate = 0.f;
		float PitchRate = 0.f;

		std::array<Wheel, 4> Wheels; // front left, front right, rear left, rear right
		std::array<float, static_cast<size_t>(Zone::Count)> Damage{}; // 0 is as new and 1 is as bad as it gets
		float Steered = 0.f; // radians
		float Fuel = 0.f;
		int Gear = 0;
		float Revs = 3000.f;
		float ShiftLeft = 0.f; // while the clutch is in
		float Clutch = 0.f; // how far a kart's clutch has taken up
		float Gas = 0.f; // after traction control
		float Braking = 0.f;
		bool bReverse = false;
		// The hill it is on
		float Level = 0.f; // height of the ground under it
		V2 Slope; // how much that climbs along X and along Y
		float Lift = 0.f; // extra weight from the ground curving up or leaning in, in metres a second each second. Over a crest, or on a corner that leans out, it is less than 0
		V2 Pushed; // how hard it is being pushed, in metres a second each second
		float Jolt = 0.f; // 1 is just after a hard knock, and then it fades
		float Loose = 0.f; // how far the back has let go, from 0 to 1
		float Tow = 0.f; // 1 is right behind somebody
		float Downforce = 0.f;
		V2 Pull; // along and across, in g

	private:
		float Clock = 0.f;
		float HillDue = 0.f;
	};
}
