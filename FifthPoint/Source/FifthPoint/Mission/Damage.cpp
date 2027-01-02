#include "Mission/Damage.h"

#include <algorithm>

namespace fp
{
	void DamageRules::Read(const Tuning& Tune)
	{
		const auto Of = [&](const char* Key) { return Tune.Number("Flight", "Damage", Key); };
		Armour = Of("Armour");
		Share = Of("Share");
		Dead = Of("Dead");
		Wait = Of("Wait");
		Takes[0] = Of("Life");
		Takes[1] = Of("Engines");
		Takes[2] = Of("Radar");
		Takes[3] = Of("Primary");
		Takes[4] = Of("Secondary");
		Air = Of("Air");
		Fatal = Of("Fatal");
		Curve = Of("Curve");
		Fragile = Of("Fragile");
		Bounce = Of("Bounce");
		Drag = Of("Drag");
		Least = Of("Least");
	}

	float DamageRules::Blow(float Thrown, bool bBothSmall) const
	{
		return Thrown < Least * 0.5f ? 0.f : std::pow(Thrown / Fatal, Curve) * (bBothSmall ? Fragile : 1.f);
	}

	bool Damage::bWhole() const
	{
		return std::all_of(std::begin(Works), std::end(Works), [](float W) { return W >= 1.f; });
	}

	void Damage::Take(float Much, Part Where, const DamageRules& Is, Random& Dice)
	{
		if (Much <= 0.f || bGone())
		{
			return;
		}
		// What is behind each side of it. Each row adds up to 1
		static constexpr float Behind[PartCount][DeviceCount] = {
			// Life, Engines, Radar, Primary, Secondary
			{0.15f, 0.00f, 0.60f, 0.25f, 0.00f},   // nose
			{0.10f, 0.80f, 0.00f, 0.00f, 0.10f},   // tail
			{0.00f, 0.20f, 0.00f, 0.45f, 0.35f},   // port
			{0.00f, 0.20f, 0.00f, 0.45f, 0.35f},   // starboard
			{0.50f, 0.00f, 0.20f, 0.00f, 0.30f}};  // above and below
		float& Plate = Armour[static_cast<int>(Where)];
		const float Soaked = std::min(Plate * Is.Armour, Much * Is.Share);
		Plate = std::max(0.f, Plate - Soaked / std::max(0.01f, Is.Armour));
		const float In = Much - Soaked;
		Frame = std::max(0.f, Frame - In / (1.f - Is.Armour));
		for (int I = 0; I < DeviceCount; ++I)
		{
			// Mostly what was behind it, and everything gets shaken
			const float Lost = In * (2.2f * Behind[static_cast<int>(Where)][I] + 0.35f) * Dice.In(0.75f, 1.25f);
			Works[I] = std::max(0.f, Works[I] - (Lost < 0.02f ? 0.f : Lost));
		}
		Since = 0.f;
		Mending = -1;
	}

	Damage::News Damage::Mend(float Dt, const DamageRules& Is)
	{
		News Out;
		Since += Dt;
		Air = Works[0] < Is.Dead ? Air - Dt : std::min(Is.Air, Air + 6.f * Dt);
		if (bGone() || Since < Is.Wait)
		{
			return Out;
		}
		// Down the list. The next one waits until this one is as good as new
		Mending = -1;
		for (int I = 0; I < DeviceCount; ++I)
		{
			if (Works[I] < 1.f)
			{
				const float Was = Works[I];
				Works[I] = std::min(1.f, Was + Dt / std::max(0.1f, Is.Takes[I]));
				Mending = I;
				if (Was < Is.Dead && Works[I] >= Is.Dead)
				{
					Out.Alive = I;
				}
				if (Works[I] >= 1.f)
				{
					Out.Whole = I;
					Out.bAll = bWhole();
					Mending = -1;
				}
				break;
			}
		}
		return Out;
	}
}
