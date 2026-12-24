#include "Economy/Economy.h"

#include <cmath>

namespace collapse
{
	int ShopItem::GoldPrice() const
	{
		return static_cast<int>(std::lround(static_cast<float>(Gold) * std::pow(Growth, static_cast<float>(Owned))));
	}

	int ShopItem::GemPrice() const
	{
		return static_cast<int>(std::lround(static_cast<float>(Gems) * std::pow(Growth, static_cast<float>(Owned))));
	}

	void Economy::Reset(const Tuning& Tune)
	{
		Gold = 0;
		Gems = 0;
		GoldEarned = 0;
		Shop.clear();
		const std::string Prefix = "Shop.";
		for (const std::string& Section : Tune.Sections("Economy", Prefix))
		{
			ShopItem Item;
			Item.Id = Section.substr(Prefix.size());
			Item.Label = Tune.Text("Economy", Section, "Label");
			Item.Gold = Tune.Whole("Economy", Section, "Gold");
			Item.Gems = Tune.Whole("Economy", Section, "Gems");
			Item.Growth = Tune.Number("Economy", Section, "Growth");
			Item.Effect = Tune.Number("Economy", Section, "Effect");
			Item.Max = Tune.Whole("Economy", Section, "Max");
			Shop.push_back(Item);
		}
	}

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

	bool Economy::CanBuy(int Item) const
	{
		if (Item < 0 || Item >= static_cast<int>(Shop.size()))
		{
			return false;
		}
		const ShopItem& S = Shop[Item];
		return S.Owned < S.Max && Gold >= S.GoldPrice() && Gems >= S.GemPrice();
	}

	bool Economy::Buy(int Item)
	{
		if (!CanBuy(Item))
		{
			return false;
		}
		ShopItem& S = Shop[Item];
		Gold -= S.GoldPrice();
		Gems -= S.GemPrice();
		++S.Owned;
		return true;
	}

	float Economy::Bonus(const char* Id) const
	{
		for (const ShopItem& S : Shop)
		{
			if (S.Id == Id)
			{
				return S.Effect * static_cast<float>(S.Owned);
			}
		}
		return 0.f;
	}

	int Economy::Owned(const char* Id) const
	{
		for (const ShopItem& S : Shop)
		{
			if (S.Id == Id)
			{
				return S.Owned;
			}
		}
		return 0;
	}

	void Economy::SetOwned(const char* Id, int Count)
	{
		for (ShopItem& S : Shop)
		{
			if (S.Id == Id)
			{
				S.Owned = Count;
			}
		}
	}
}
