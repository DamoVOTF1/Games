// Gold, gems and the shop between floors.
#pragma once

#include "Rules/Tuning.h"

#include <string>
#include <vector>

namespace collapse
{
	struct ShopItem
	{
		std::string Id;
		std::string Label;
		int Gold = 0;
		int Gems = 0;
		float Growth = 1.f;
		float Effect = 0.f;
		int Max = 1;
		int Owned = 0;

		int GoldPrice() const;
		int GemPrice() const;
	};

	class Economy
	{
	public:
		int Gold = 0;
		int Gems = 0;
		int GoldEarned = 0;
		std::vector<ShopItem> Shop;

		/** Empties the purse and restocks the shop from Economy.ini. */
		void Reset(const Tuning& Tune);

		/** Pays out a reward from Economy.ini, scaled for the floor. Returns the gold added. */
		int EarnGold(const Tuning& Tune, const char* Reward, int Floor, float Times = 1.f);
		int EarnGems(const Tuning& Tune, const char* Reward);

		bool CanBuy(int Item) const;
		bool Buy(int Item);

		/** Total effect of an upgrade: levels owned times its Effect. */
		float Bonus(const char* Id) const;
		int Owned(const char* Id) const;
		void SetOwned(const char* Id, int Count);
	};
}
