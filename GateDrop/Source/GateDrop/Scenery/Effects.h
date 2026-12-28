// Dust, flying dirt, fire, sparks and confetti. Only where they are and what colour; Unreal draws them. No Unreal types in here.
#pragma once

#include "Race/Race.h"
#include "Scenery/Layout.h"

#include <vector>

namespace moto
{
	enum class Speck { Dust, Dirt, Fire, Spark, Paper, Kinds };

	struct Bit
	{
		Speck Kind = Speck::Dust;
		V3 At;
		V3 Speed;
		V3 Colour;
		float Size = 1.f;
		float Grow = 0.f;
		float Age = 0.f;
		float Life = 1.f;
		float Turn = 0.f;
		float Spin = 0.f;
		float Strength = 1.f;
		/** How solid or bright it is now. */
		float Now() const;
	};

	class Effects
	{
	public:
		explicit Effects(const Tuning& Tune) : Paint(Tune) {}

		std::vector<Bit> Bits;
		/** Eye is where the camera is: nobody needs dust they cannot see. bShow sets off the fireworks. */
		void Update(float Dt, const Race& R, const std::vector<Event>& Events, const Layout& Place_, const V3& Eye, bool bShow);
		/** How hard each flame burns, from 0 to 1. Goes with Layout::Flames. */
		std::vector<float> Burning;
		/** Whether a rocket went off just now, for the sound of it. */
		bool bBang = false;
		void Clear() { Bits.clear(); }

	private:
		void Add(const Bit& B);
		V3 DirtAt(const Track& On, float S) const;

		Palette Paint;
		Random Dice{99};
		std::vector<float> Owed; // dust each rider has still to throw up
		float NextRocket = 0.f;
	};
}
