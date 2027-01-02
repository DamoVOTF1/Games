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
		int By = -1;         // who fired it: a thing, or -1 for the player
		int Team = 1;
		bool bShell = false; // out of one of the big ship's own guns, and heavier than what a fighter fires
	};

	struct Missile
	{
		Place Now;
		V3 Going;
		float Age = 0.f;
		float Puffed = 0.f;
		int By = -1;
		int Team = 1;
	};

	/** A flash where something met something. */
	struct Burst
	{
		/** Scrape is metal on metal, and Wreck is a whole ship going up. */
		enum class Kinds { Spark, Blast, Jump, Scrape, Wreck } Kind = Kinds::Spark;
		V3 At;
		float Age = 0.f;
		float Size = 1.f;
		V3 Going{};
		float Lasts() const { return Kind == Kinds::Wreck ? 4.5f : 1.2f; }
	};

	/** What a missile leaves behind it, or what a torpedo does, which is blue and stays for longer. */
	struct Puff
	{
		V3 At;
		float Age = 0.f;
		float Lasts = 1.6f;
		bool bBlue = false;
		V3 Way;              // along it, for the ones that are blue
	};

	class Arms
	{
	public:
		enum class Did { Shot, Launched, Struck, Blast, Empty };
		struct Report
		{
			Did What;
			int Which = -1;      // the thing, or -1 for the player
			bool bMissile = false;
			int By = -1;         // who fired it, in the same way
			V3 At;
		};

		void Read(const Tuning& Tune);
		/** bFree is whether anybody is allowed to fire. */
		void Advance(float Dt, const Hands& Do, bool bFree, const Craft& Me, std::vector<Thing>& Things);
		/** Everything in flight is gone, such as after a jump. */
		void Clear();

		/** Where to point the nose to hit something with the guns, or with a missile. False if nothing could get there. */
		bool Lead(const Craft& Me, const Thing& T, V3& Out, bool bMissile = false) const { return Lead(Me.Now.At, Me.Going, T.Now.At, T.Going, bMissile ? Fast : Speed, bMissile ? 0.f : 1.f, Out); }
		/** The same for anybody. Share is how much of the ship's own speed goes with it. */
		static bool Lead(const V3& At, const V3& Going, const V3& ToAt, const V3& ToGoing, float Quick, float Share, V3& Out);
		/** Somebody other than the player fires. */
		void Shoot(const Place& From, const V3& Going, const V3& Way, int By, int Team);
		void Launch(const Place& From, const V3& Going, int By, int Team);
		/** One of the guns on a big ship. */
		void Spray(const V3& From, const V3& Going, const V3& Way, int By, int Team);

		std::vector<Bolt> Bolts;
		std::vector<Missile> Missiles;
		std::vector<Burst> Bursts;
		std::vector<Puff> Smoke;
		std::vector<Report> Reports; // whoever reads them empties it

		int Target = -1;
		int Bank = 20, Rack = 20;    // missiles: how many there are to begin with, and how many are left
		float Reload = 0.f;          // seconds until another missile can go
		// ---- What does not work on the player's ship just now
		bool bBlind = false, bNoGuns = false, bNoRack = false;
		float Slower = 1.f;          // how much longer the guns take between shots
		float SlowerRack = 1.f;

		int Shots = 0, Struck = 0, Launched = 0, Landed = 0;

		float Speed = 1000.f, Every = 0.1f, Lasts = 1.6f, Help = 3.f, Damage = 0.f;
		float Fast = 520.f, ReloadFor = 0.7f, Reach = 9.f, Flies = 5.f, MissileDamage = 0.f;

	private:
		void Choose(const Hands& Do, const Craft& Me, const std::vector<Thing>& Things);
		bool Meets(const V3& From, const V3& To, float Dt, float Wide, int By, int Team, const Craft& Me, const std::vector<Thing>& Things, int& Which, V3& Where) const;
		void Land(int Which, int By, float Much, const V3& At, bool bMissile, std::vector<Thing>& Things);
		float Wait = 0.f;
		bool bHeld = false;
		bool bOther = false;         // which of the guns is next
	};
}
