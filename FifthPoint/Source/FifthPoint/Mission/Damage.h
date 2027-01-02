// What a hit does to a ship: armour that stays gone, and the systems inside, which mend themselves one after another. The numbers are in Flight.ini.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <cmath>
#include <string>

namespace fp
{
	/** Where a ship was hit, as whoever is in it would say. Middle is from above or below. */
	enum class Part { Nose, Tail, Left, Right, Middle, Count };
	inline Part PartOf(const Place& Ship, const V3& At)
	{
		const V3 In = Ship.InsideWay(At - Ship.At);
		const float X = std::fabs(In.X), Y = std::fabs(In.Y) * 1.15f, Z = std::fabs(In.Z);
		return X >= Y && X >= Z ? (In.X > 0.f ? Part::Nose : Part::Tail) : Y >= Z ? (In.Y > 0.f ? Part::Right : Part::Left) : Part::Middle;
	}

	/** In the order in which they are repaired. */
	enum class Device { Life, Engines, Radar, Primary, Secondary, Count };
	constexpr int DeviceCount = static_cast<int>(Device::Count);
	constexpr int PartCount = static_cast<int>(Part::Count);

	struct DamageRules
	{
		float Armour = 0.25f;              // how much one side soaks up before it is gone, where 1 is enough to destroy a ship that is as good as new
		float Share = 0.6f;                // and the most of any one blow that it stops
		float Dead = 0.35f;                // a system that is worse than this does not work at all
		float Wait = 2.5f;                 // seconds before the repairs begin
		float Takes[DeviceCount] = {25.f, 35.f, 20.f, 25.f, 25.f};   // seconds, from nothing to as good as new
		float Air = 90.f;                  // seconds that the pilot has without life support
		// How hard a knock kills, in metres a second of it, for a ship with a crew in it
		float Fatal = 26.f, Curve = 1.3f;
		float Fragile = 2.4f;              // and how much worse it is when both of them are small
		float Bounce = 0.22f, Drag = 0.25f;
		float Least = 2.5f;                // slower than this is only parking

		void Read(const Tuning& Tune);
		/** How bad it is to be thrown by this much: 1 destroys a ship that is as good as new. */
		float Blow(float Thrown, bool bBothSmall) const;
	};

	struct Damage
	{
		float Armour[PartCount] = {1.f, 1.f, 1.f, 1.f, 1.f};   // never comes back
		float Frame = 1.f;                 // nor does this. At nothing there is no ship
		float Works[DeviceCount] = {1.f, 1.f, 1.f, 1.f, 1.f};
		int Mending = -1;                  // which one is being repaired now
		float Since = 99.f;                // seconds since the last hit
		float Air = 90.f;

		bool bGone() const { return Frame <= 0.f; }
		bool bWhole() const;               // every system is as good as new
		bool bHurt() const { return Frame < 1.f || !bWhole(); }
		bool Works_(Device Which, const DamageRules& Is) const { return Works[static_cast<int>(Which)] >= Is.Dead; }
		float Of(Device Which) const { return Works[static_cast<int>(Which)]; }
		/** Much is what Blow gives. */
		void Take(float Much, Part Where, const DamageRules& Is, Random& Dice);
		/** Which one came back to life, or was finished, in this moment: -1 for none. */
		struct News
		{
			int Alive = -1, Whole = -1;
			bool bAll = false;
		};
		News Mend(float Dt, const DamageRules& Is);
	};
}
