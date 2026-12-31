// The guns and the missiles: what has been fired, where it has got to, and what it met. How they behave is in Flight.ini.
#pragma once

#include "Flight/Craft.h"
#include "Mission/Thing.h"

#include <vector>

namespace fp
{
	struct Bolt
	{
		V3 At, Going;
		float Left = 1.f;    // seconds
	};

	struct Missile
	{
		Place Now;
		V3 Going;
		int To = -1;         // which thing it is after
		float Age = 0.f;
		float Puffed = 0.f;
	};

	/** A flash where something met something. */
	struct Burst
	{
		enum class Kinds { Spark, Blast, Jump } Kind = Kinds::Spark;
		V3 At;
		float Age = 0.f;
	};

	/** What a missile leaves behind it. */
	struct Puff
	{
		V3 At;
		float Age = 0.f;
	};

	class Arms
	{
	public:
		enum class Did { Shot, Launched, Struck, Blast, Locked, Empty };
		struct Report
		{
			Did What;
			int Which = -1;      // the thing, if it was one
			bool bMissile = false;
		};

		void Read(const Tuning& Tune);
		/** bFree is whether anybody is allowed to fire. */
		void Advance(float Dt, const Hands& Do, bool bFree, const Craft& Me, std::vector<Thing>& Things);
		/** Everything in flight is gone, such as after a jump. */
		void Clear();

		/** Where to point the nose to hit something with the guns. False if nothing could get there. */
		bool Lead(const Craft& Me, const Thing& T, V3& Out) const;

		std::vector<Bolt> Bolts;
		std::vector<Missile> Missiles;
		std::vector<Burst> Bursts;
		std::vector<Puff> Smoke;
		std::vector<Report> Reports; // since the last Advance

		int Target = -1;
		float Lock = 0.f;            // 0 to 1
		bool bLocked() const { return Lock >= 1.f; }
		float Reload = 0.f;          // seconds until another missile can go
		int Shots = 0, Struck = 0, Launched = 0, Landed = 0;

		float Speed = 1000.f, Every = 0.1f, Lasts = 1.6f, Help = 3.f, Damage = 0.f;
		float Fast = 340.f, Turn = 150.f, ReloadFor = 1.6f, LockFor = 1.4f, LockWithin = 2400.f, LockCone = 12.f, Reach = 9.f, MissileDamage = 0.f;

	private:
		void Choose(const Hands& Do, const Craft& Me, const std::vector<Thing>& Things);
		bool Meets(const V3& From, const V3& To, float Dt, float Wide, const std::vector<Thing>& Things, int& Which, V3& Where) const;
		void Land(int Which, float Much, const V3& At, bool bMissile, std::vector<Thing>& Things);
		float Wait = 0.f;
		bool bHeld = false;
	};
}
