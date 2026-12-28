// The cave between floors: Dave, who has an anvil, and whoever you have killed, who have come for a word.
#include "Gameplay/Simulation.h"

#include <algorithm>
#include <iterator>

namespace collapse
{
	// ---- Dave ---------------------------------------------------------------------

	void Simulation::OpenForge(Vec Where)
	{
		const Vec Front{-0.707f, -0.707f};
		const Vec Along{-0.707f, 0.707f};
		HasForge = true;
		Anvil.clear();
		Welded = -1;
		ForgeAt = Where + Front * 0.95f;
		Map.Posts.push_back({Furniture::Anvil, ForgeAt, Front, 0.38f});
		Map.Posts.push_back({Furniture::Forge, Where - Front * 0.9f - Along * 0.7f, Front, 0.6f});
		Map.Posts.push_back({Furniture::Space, Where, Front, 0.35f});
		Unit Dave = MakeHostile(UnitKind::Friend, Cast.FindEnemy("Smith"), Where);
		Dave.Awake = true;
		Dave.Facing = Front;
		Units.push_back(Dave);
	}

	/** Hits whatever it is a few times and then has a look at it, until somebody comes over. */
	void Simulation::RunDave(Unit& U, float Dt)
	{
		const bool Wanted = AtForge();
		const Vec Look = ((Wanted ? Leader().Pos : ForgeAt) - U.Pos).Unit();
		U.Facing = (U.Facing + (Look - U.Facing) * std::min(1.f, Dt * 6.f)).Unit();
		HammerIn -= Dt;
		if (HammerIn > 0.f || Wanted)
		{
			return;
		}
		HammerIn = Tune.Number("Gameplay", "Forge", ++Blows % 3 == 0 ? "Admires" : "Hammers");
		U.SinceSwing = 0.f;
		Emit(EventKind::Hammered, ForgeAt);
	}

	bool Simulation::AtForge() const
	{
		return HasForge && (ForgeAt - Leader().Pos).Length() < 1.6f;
	}

	bool Simulation::Workable(int Item) const
	{
		if (Item < 0)
		{
			return false;
		}
		const ItemDef& What = Rules.Gear.Items[Item];
		return What.Gives <= 0.f && !What.Scroll && Sheet().Carries(Rules, Item);
	}

	bool Simulation::Lay(int Item)
	{
		Welded = -1;
		if (const auto Here = std::find(Anvil.begin(), Anvil.end(), Item); Here != Anvil.end())
		{
			Anvil.erase(Here);
			return true;
		}
		if (!Workable(Item))
		{
			return false;
		}
		const bool Same = Anvil.empty() || Rules.Gear.Items[Anvil[0]].Rank == Rules.Gear.Items[Item].Rank;
		if (!Same && Anvil.size() == 1)
		{
			Anvil.clear(); // changed their mind
		}
		else if (!Same || Anvil.size() >= 3)
		{
			return false;
		}
		Anvil.push_back(Item);
		return true;
	}

	/** Everything that three of these could turn into. */
	std::vector<int> Simulation::WeldsInto() const
	{
		std::vector<int> Out;
		if (Anvil.size() != 3)
		{
			return Out;
		}
		const std::vector<ItemDef>& Items = Rules.Gear.Items;
		const Tier Rank = Items[Anvil[0]].Rank;
		if (Rank >= Tier::God)
		{
			return Out;
		}
		const Tier Next = static_cast<Tier>(static_cast<int>(Rank) + 1);
		const HeroSheet& Hero = Sheet();
		const ItemSlot Slot = Items[Anvil[0]].Slot;
		const bool Alike = std::all_of(Anvil.begin(), Anvil.end(), [&](int I) { return Items[I].Slot == Slot; });
		std::vector<int> Same;
		std::vector<int> Old;
		for (int I = 0; I < static_cast<int>(Items.size()); ++I)
		{
			if (Items[I].Rank != Next || Items[I].Gives > 0.f || Items[I].Scroll || Hero.Has(Rules, I))
			{
				continue;
			}
			if (std::find(Hero.Found.begin(), Hero.Found.end(), I) != Hero.Found.end())
			{
				Old.push_back(I);
				continue;
			}
			Out.push_back(I);
			if (Alike && Items[I].Slot == Slot)
			{
				Same.push_back(I);
			}
		}
		if (Next == Tier::God)
		{
			// Up there they know what you do for a living.
			const bool Puncher = Hero.Class == Rules.Brawler && Rules.Brawler >= 0;
			const WeaponKind Kind = Hero.Class > 0 ? Rules.Classes[Hero.Class].Kind : Hero.HeldKind(Rules);
			for (const int I : Out)
			{
				if (Puncher ? Items[I].Weapon < 0 : Items[I].Weapon >= 0 && Rules.Gear.Weapons[Items[I].Weapon].Kind == Kind)
				{
					return {I};
				}
			}
		}
		return !Same.empty() ? Same : !Out.empty() ? Out : Old;
	}

	/** Takes something away from the hero, wherever they have it. */
	void Simulation::Take(HeroSheet& Hero, int Item)
	{
		Hero.Bag.erase(std::remove(Hero.Bag.begin(), Hero.Bag.end(), Item), Hero.Bag.end());
		std::replace(Hero.Worn, Hero.Worn + WornPlaces, Item, -1);
		if (const int Weapon = Rules.Gear.Items[Item].Weapon; Weapon >= 0)
		{
			std::replace(Hero.Weapons, Hero.Weapons + QuickSlots, Weapon, -1);
			for (int I = 0; I < QuickSlots && Hero.Weapons[Hero.Held] < 0 && !Hero.LikesFists(Rules); ++I)
			{
				Hero.Held = Hero.Weapons[I] >= 0 ? I : Hero.Held;
			}
		}
		Hero.Honed[Item] = 0;
	}

	bool Simulation::Weld()
	{
		const std::vector<int> Could = WeldsInto();
		if (Could.empty())
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		// Something for your class is likelier, as it is anywhere else.
		const WeaponKind Mine = Rules.Classes[Sheet().Class].Kind;
		std::vector<float> Odds;
		float Total = 0.f;
		for (const int I : Could)
		{
			const int Weapon = Rules.Gear.Items[I].Weapon;
			Odds.push_back(Weapon >= 0 && Mine != WeaponKind::Tool && Rules.Gear.Weapons[Weapon].Kind == Mine ? Rules.Gear.ClassWeapon : 1.f);
			Total += Odds.back();
		}
		float Roll = Rng.Unit() * Total;
		size_t Which = 0;
		while (Which + 1 < Could.size() && Roll >= Odds[Which])
		{
			Roll -= Odds[Which++];
		}
		Unit& U = Units[Controlled];
		for (const int Item : Anvil)
		{
			Take(Sheets[U.Type], Item);
		}
		Anvil.clear();
		RefreshHero(U);
		GiveItem(U, Could[Which]);
		LastItemFor = 0.f; // it is on the anvil for all to see
		Welded = Could[Which];
		RefreshHero(U);
		U.Health = std::min(U.Health, U.MaxHealth);
		const bool Holy = Rules.Gear.Items[Welded].Rank == Tier::God;
		Emit(Holy ? EventKind::Ascended : EventKind::Welded, ForgeAt, Welded);
		if (Holy)
		{
			Verdict = Tune.Text("Gameplay", "Forge", "SayGodAfter");
			Say(Tune.Text("Gameplay", "Forge", "SayGod"));
		}
		else
		{
			SayOnce(Tune.Text("Gameplay", "Forge", "SayWeld"));
		}
		return true;
	}

	int Simulation::HoneCost(int Item) const
	{
		return Rules.Gear.HoneGems[static_cast<int>(Rules.Gear.Items[Item].Rank)] * (Sheet().Honed[Item] + 1);
	}

	bool Simulation::CanHone(int Item) const
	{
		return Workable(Item) && Rules.Gear.Items[Item].Spell < 0 && Sheet().Honed[Item] < Rules.Gear.HoneMost && Purse.Gems >= HoneCost(Item);
	}

	bool Simulation::Hone(int Item)
	{
		if (!CanHone(Item))
		{
			Emit(EventKind::TooDear, Leader().Pos);
			return false;
		}
		Purse.Gems -= HoneCost(Item);
		Unit& U = Units[Controlled];
		++Sheets[U.Type].Honed[Item];
		RefreshHero(U);
		Emit(EventKind::Honed, ForgeAt, Item);
		SayOnce(Tune.Text("Gameplay", "Forge", "SayHone"));
		return true;
	}

	// ---- The late ones -------------------------------------------------------------

	/** Remembers who that was, if they were anybody. */
	void Simulation::Mourn(const Unit& U)
	{
		const bool Boss = U.Kind == UnitKind::Boss;
		if (!Tune.Has("Afterlife", "Guest." + StatsOf(U).Id, "Say1"))
		{
			return;
		}
		auto Known = std::find_if(Late.begin(), Late.end(), [&](const Departed& D) { return D.Boss == Boss && D.Type == U.Type; });
		if (Known == Late.end())
		{
			Known = Late.insert(Late.end(), Departed{Boss, U.Type});
		}
		++Known->Times;
		Known->Fresh = true;
	}

	/** The latest first, bosses before anybody else, round the fire. */
	void Simulation::SeatTheLate(Vec Fire)
	{
		const Vec Up{0.707f, 0.707f};
		const Vec Right{-0.707f, 0.707f};
		const Vec Chairs[] = {Fire + Right * 2.5f - Up * 0.4f, Fire - Right * 2.5f - Up * 0.3f, Fire + Right * 1.7f + Up * 1.5f, Fire - Right * 1.2f + Up * 1.7f};
		std::vector<int> Order(Late.size());
		for (int I = 0; I < static_cast<int>(Order.size()); ++I)
		{
			Order[I] = I;
		}
		const auto Lines = [this](const Departed& D) { return Told(D, D.Said) ? 1 : 0; };
		std::stable_sort(Order.begin(), Order.end(), [&](int A, int B)
		{
			const auto Matters = [&](const Departed& D) { return Lines(D) * 8 + (D.Fresh ? 4 : 0) + (D.Boss ? 2 : 0); };
			return Matters(Late[A]) > Matters(Late[B]);
		});
		size_t Next = 0;
		for (const int Which : Order)
		{
			Departed& D = Late[Which];
			D.Fresh = false;
			const auto Taken = [this](Vec Chair) { return std::any_of(Units.begin(), Units.end(), [&](const Unit& U) { return U.Guest >= 0 && (U.Pos - Chair).Length() < 0.8f; }); };
			while (Next < std::size(Chairs) && Taken(Chairs[Next]))
			{
				++Next;
			}
			if (Next >= std::size(Chairs) || Lines(D) == 0 || std::any_of(Units.begin(), Units.end(), [Which](const Unit& U) { return U.Guest == Which; }))
			{
				continue; // no room, or nothing left to say
			}
			Unit Guest = MakeHostile(D.Boss ? UnitKind::Boss : UnitKind::Enemy, D.Type, Chairs[Next++]);
			Guest.Guest = Which;
			Guest.Awake = !D.Boss; // so that nobody takes it for a fight
			Guest.Size = Tune.Number("Afterlife", "Fire", D.Boss ? "BossSize" : "Size");
			Guest.Facing = (Fire - Guest.Pos).Unit();
			Units.push_back(Guest);
		}
		Talker = -1;
		TalkFor = TalkIn = 0.f;
		for (int H = 0; H < Heroes && Next > 0; ++H)
		{
			const Turn Theirs(*this, H);
			SayOnce(Tune.Text("Afterlife", "Fire", "SayFirst"));
		}
	}

	std::string Simulation::LateId(const Departed& D) const
	{
		return (D.Boss ? Cast.Bosses[D.Type] : Cast.Enemies[D.Type]).Id;
	}

	bool Simulation::Told(const Departed& D, int Which) const
	{
		return Tune.Has("Afterlife", "Guest." + LateId(D), "Say" + std::to_string(Which + 1));
	}

	/** Whoever you stand beside says what they came to say, one thing at a time. */
	void Simulation::HearTheLate(float Dt)
	{
		TalkFor -= Dt;
		TalkIn -= Dt;
		Unit* Near = nullptr;
		float Nearest = Tune.Number("Afterlife", "Fire", "Earshot");
		for (Unit& U : Units)
		{
			if (U.Guest < 0)
			{
				continue;
			}
			const Turn Theirs(*this, MarkFor(U));
			const Vec Me = Leader().Pos;
			const float Far = (U.Pos - Me).Length() - StatsOf(U).Radius * U.Size;
			const Vec Look = Far < 3.f ? (Me - U.Pos).Unit() : (Map.Posts[0].Pos - U.Pos).Unit();
			U.Facing = (U.Facing + (Look - U.Facing) * std::min(1.f, Dt * 5.f)).Unit();
			if (Far < Nearest)
			{
				Nearest = Far;
				Near = &U;
			}
		}
		for (int H = 0; H < Heroes; ++H)
		{
			const Turn Theirs(*this, H);
			if (IsUp(H) && AtForge())
			{
				SayOnce(Tune.Text("Gameplay", "Forge", "SayMeet"));
			}
		}
		if (TalkFor > 0.f || TalkIn > 0.f || !Near || SayingFor > 0.f)
		{
			return;
		}
		Departed& D = Late[Near->Guest];
		if (!Told(D, D.Said))
		{
			return;
		}
		++D.Said;
		Talker = Near->Id;
		TalkId = "Guest" + LateId(D) + std::to_string(D.Said);
		Talk = Tune.Text("Afterlife", "Guest." + LateId(D), "Say" + std::to_string(D.Said));
		TalkFor = Tune.Number("Afterlife", "Fire", "Least") + Tune.Number("Afterlife", "Fire", "PerLetter") * static_cast<float>(Talk.size());
		TalkIn = TalkFor + Tune.Number("Afterlife", "Fire", "Pause");
		Emit(EventKind::GuestSpoke, Near->Pos, Near->Id);
	}
}
