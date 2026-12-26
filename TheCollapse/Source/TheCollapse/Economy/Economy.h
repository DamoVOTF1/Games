// Gold and gems.
#pragma once

#include "Rules/Tuning.h"

namespace collapse
{
	class Economy
	{
	public:
		int Gold = 0;
		int Gems = 0;
		int GoldEarned = 0;

		/** Pays out a reward from Economy.ini, scaled for the floor. Returns the gold added. */
		int EarnGold(const Tuning& Tune, const char* Reward, int Floor, float Times = 1.f);
		int EarnGems(const Tuning& Tune, const char* Reward);
	};
}
