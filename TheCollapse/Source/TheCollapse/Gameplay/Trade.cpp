// Swapping gold, gems and items with another player in the rest area.
#include "Gameplay/Simulation.h"

#include <algorithm>

namespace collapse
{
	int Simulation::Trader() const
	{
		if (!Together || State != Phase::Rest || !IsUp(Controlled))
		{
			return -1;
		}
		int Best = -1;
		float Nearest = Tune.Number("Gameplay", "Together", "TradeReach");
		const float Reach = Nearest;
		for (int H = 0; H < Heroes; ++H)
		{
			const float Far = (Units[H].Pos - Leader().Pos).Length();
			if (H == Controlled || !IsUp(H) || Far >= Reach)
			{
				continue;
			}
			// Somebody who is waiting for you is as good as standing on your toes.
			const float Counts = Of(H).TradeWith == Controlled ? Far - Reach : Far;
			if (Counts < Nearest)
			{
				Nearest = Counts;
				Best = H;
			}
		}
		return Best;
	}

	bool Simulation::StartTrade(int Who)
	{
		if (Who < 0 || Who >= Heroes || Who == Controlled || !Together || State != Phase::Rest || !IsUp(Who) || !IsUp(Controlled) ||
			(Units[Who].Pos - Leader().Pos).Length() >= Tune.Number("Gameplay", "Together", "TradeReach"))
		{
			return false;
		}
		if (TradeWith == Who)
		{
			return true;
		}
		StopTrade();
		TradeWith = Who;
		if (!IsTrading())
		{
			Of(Who).Banner = NameOfHero(Controlled) + " wants to trade with you";
			Of(Who).BannerFor = 5.f;
			Emit(EventKind::Asked, Leader().Pos, Who);
		}
		return true;
	}

	void Simulation::StopTrade()
	{
		if (TradeWith >= 0 && TradeWith < Heroes && Of(TradeWith).TradeWith == Controlled)
		{
			// It takes two.
			Personal& Other = Of(TradeWith);
			Other.TradeWith = -1;
			Other.Puts.clear();
			Other.PutsGold = Other.PutsGems = 0;
			Other.Agreed = false;
			++Other.PutsChanged;
		}
		TradeWith = -1;
		Puts.clear();
		PutsGold = PutsGems = 0;
		Agreed = false;
		++PutsChanged;
	}

	bool Simulation::Holds(const HeroSheet& Hero, int Item, int Many) const
	{
		const ItemDef& What = Rules.Gear.Items[Item];
		if (What.Gives > 0.f)
		{
			return Hero.Potions[Item] >= Many;
		}
		if (What.Scroll && What.Spell >= 0)
		{
			return Hero.Scrolls[What.Spell] >= Many;
		}
		return Many <= 1 && Hero.Carries(Rules, Item);
	}

	bool Simulation::CanPut(int Item) const
	{
		if (!IsTrading() || static_cast<int>(Puts.size()) >= MostPuts)
		{
			return false;
		}
		const ItemDef& What = Rules.Gear.Items[Item];
		const HeroSheet& Theirs = Sheets[Units[TradeWith].Type];
		const int Already = static_cast<int>(std::count(Puts.begin(), Puts.end(), Item));
		if (What.Weapon == Rules.Gear.Pickaxe || !Holds(Sheet(), Item, Already + 1))
		{
			return false;
		}
		if (What.Gives > 0.f)
		{
			// As many as they have room for.
			const int Coming = static_cast<int>(std::count_if(Puts.begin(), Puts.end(), [&](int I) { return Rules.Gear.Items[I].Slot == What.Slot; }));
			return Theirs.PotionCount(Rules, What.Slot) + Coming < Tune.Whole("Items", "Potions", "Most");
		}
		return What.Scroll || !Theirs.Has(Rules, Item);
	}

	bool Simulation::PutIn(int Item)
	{
		if (!CanPut(Item))
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		Puts.push_back(Item);
		Agreed = Of(TradeWith).Agreed = false;
		++PutsChanged;
		return true;
	}

	bool Simulation::TakeBack(int Index)
	{
		if (!IsTrading() || Index < 0 || Index >= static_cast<int>(Puts.size()))
		{
			return false;
		}
		Puts.erase(Puts.begin() + Index);
		Agreed = Of(TradeWith).Agreed = false;
		++PutsChanged;
		return true;
	}

	void Simulation::PutMoney(int Gold, int Gems)
	{
		if (!IsTrading())
		{
			return;
		}
		// Kept well inside what an int holds, whatever was asked for.
		const auto Between = [](int Now, int More, int Most) { return static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(Now) + More, 0, std::max(0, Most))); };
		const int NewGold = Between(PutsGold, Gold, Purse.Gold);
		const int NewGems = Between(PutsGems, Gems, Purse.Gems);
		if (NewGold == PutsGold && NewGems == PutsGems)
		{
			return;
		}
		PutsGold = NewGold;
		PutsGems = NewGems;
		Agreed = Of(TradeWith).Agreed = false;
		++PutsChanged;
	}

	bool Simulation::Agree(int Seen)
	{
		// Not to something that changed while they were clicking.
		if (!IsTrading() || (Of(TradeWith).PutsChanged & 0x7FFF) != (Seen & 0x7FFF))
		{
			return false;
		}
		Agreed = !Agreed;
		return !Agreed || !Of(TradeWith).Agreed || Swap();
	}

	bool Simulation::Swap()
	{
		const int People[2] = {Controlled, TradeWith};
		struct Offer
		{
			std::vector<int> Items;
			std::vector<int> Honed;
			int Gold = 0;
			int Gems = 0;
		};
		Offer Offers[2];
		// Everything leaves both of them before any of it arrives.
		for (int Side = 0; Side < 2; ++Side)
		{
			const Turn Theirs(*this, People[Side]);
			HeroSheet& Hero = Sheets[Leader().Type];
			Offer& Out = Offers[Side];
			Out.Items = Puts;
			Out.Gold = PutsGold;
			Out.Gems = PutsGems;
			Purse.Gold -= PutsGold;
			Purse.Gems -= PutsGems;
			for (const int Item : Puts)
			{
				const ItemDef& What = Rules.Gear.Items[Item];
				Out.Honed.push_back(What.Gives > 0.f || What.Scroll ? 0 : Hero.Honed[Item]);
				if (What.Gives > 0.f)
				{
					--Hero.Potions[Item];
				}
				else if (What.Scroll && What.Spell >= 0)
				{
					Hero.UseScroll(Rules, What.Spell);
				}
				else
				{
					Take(Hero, Item);
				}
			}
			Anvil.clear();
		}
		for (int Side = 0; Side < 2; ++Side)
		{
			const Turn Theirs(*this, People[Side]);
			const Offer& In = Offers[1 - Side];
			Unit& U = Units[Controlled];
			const float Share = U.Health / U.MaxHealth;
			RefreshHero(U);
			Purse.Gold += In.Gold;
			Purse.Gems += In.Gems;
			for (size_t I = 0; I < In.Items.size(); ++I)
			{
				GiveItem(U, In.Items[I]);
				Sheets[U.Type].Honed[In.Items[I]] = std::max(Sheets[U.Type].Honed[In.Items[I]], In.Honed[I]);
			}
			RefreshHero(U);
			U.Health = U.MaxHealth * Share; // changing clothes is no cure
			Announce("You have a deal with " + NameOfHero(People[1 - Side]), 4.f);
			Emit(EventKind::Traded, U.Pos, People[1 - Side]);
		}
		// Still open, for whatever is next.
		for (const int Who : People)
		{
			Personal& One = Of(Who);
			One.Puts.clear();
			One.PutsGold = One.PutsGems = 0;
			One.Agreed = false;
			++One.PutsChanged;
		}
		return true;
	}

	/** Nobody can offer what they have not got any more, or trade with somebody who has wandered off. */
	void Simulation::MindTrades()
	{
		for (int H = 0; H < Heroes; ++H)
		{
			if (Of(H).TradeWith < 0)
			{
				continue;
			}
			const Turn Theirs(*this, H);
			if (State != Phase::Rest || !IsUp(H) || !IsUp(TradeWith) || (Units[TradeWith].Pos - Units[H].Pos).Length() >= Tune.Number("Gameplay", "Together", "TradeReach") * 1.3f)
			{
				StopTrade();
				continue;
			}
			bool Less = PutsGold > Purse.Gold || PutsGems > Purse.Gems;
			PutsGold = std::min(PutsGold, std::max(0, Purse.Gold));
			PutsGems = std::min(PutsGems, std::max(0, Purse.Gems));
			for (size_t I = 0; I < Puts.size();)
			{
				if (Holds(Sheets[H], Puts[I], static_cast<int>(std::count(Puts.begin(), Puts.begin() + static_cast<long>(I) + 1, Puts[I]))))
				{
					++I;
					continue;
				}
				Puts.erase(Puts.begin() + static_cast<long>(I));
				Less = true;
			}
			if (Less)
			{
				Agreed = Of(TradeWith).Agreed = false;
				++PutsChanged;
			}
		}
	}
}
