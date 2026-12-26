#include "Economy/Economy.h"

#include <cmath>

namespace collapse
{
	int Economy::EarnGold(const Tuning& Tune, const char* Reward, int Floor, float Times)
	{
		const float Scale = 1.f + Tune.Number("Economy", "Rewards", "GoldPerFloor") * static_cast<float>(Floor - 1);
		const int Amount = static_cast<int>(std::lround(Tune.Number("Economy", "Rewards", Reward) * Scale * Times));
		Gold += Amount;
		GoldEarned += Amount;
		return Amount;
	}

	int Economy::EarnGems(const Tuning& Tune, const char* Reward)
	{
		const int Amount = Tune.Whole("Economy", "Rewards", Reward);
		Gems += Amount;
		return Amount;
	}
}
