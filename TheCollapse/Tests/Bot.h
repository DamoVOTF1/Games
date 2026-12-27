// A simple player used for tests and balance runs. It only uses what a person could see:
// lit cells and the exit compass.
#pragma once

#include "Gameplay/Simulation.h"

#include <functional>
#include <queue>

struct Bot
{
	int WantedClass = 1;
	float Veins = 0.f; // goes this many blocks out of its way for gold and gems in view
	int Goal = -1;
	float GoalFor = 0.f;
	collapse::Vec LastPos;
	float StuckFor = 0.f;
	bool SameMap = false; // set by whoever knows that no tile has changed, to save looking for the way again
	std::vector<int> Path;
	int PathFrom = -1, PathTo = -1;
	float PathCost = 0.f;

	/** Time to dig through a tile, counted in tiles walked. */
	static float DigCost(const collapse::Simulation& S)
	{
		return 1.f + static_cast<float>(S.HitsToBreak()) * 0.45f * S.StatsOf(S.Leader()).Speed / collapse::Hex::Width;
	}

	std::vector<int> Route(const collapse::Simulation& S, int To) const
	{
		using namespace collapse;
		const FloorMap& M = S.Map;
		const float DigCost = Bot::DigCost(S);
		std::vector<float> Cost(M.Cells.size(), 1e9f);
		std::vector<int> From(M.Cells.size(), -1);
		using Node = std::pair<float, int>;
		std::priority_queue<Node, std::vector<Node>, std::greater<Node>> Open;
		const int Start = M.IndexAt(S.Leader().Pos);
		Cost[Start] = 0.f;
		Open.push({0.f, Start});
		while (!Open.empty())
		{
			const auto [Spent, Here] = Open.top();
			Open.pop();
			if (Spent > Cost[Here]) continue;
			if (Here == To) break;
			for (int Side = 0; Side < 6; ++Side)
			{
				const int Next = M.Neighbour(Here, Side);
				if (Next < 0) continue;
				const Cell& C = M.Cells[Next];
				float Step = 1.f + (DigCost - 1.f) * 0.6f; // unlit: assume it may need digging
				if (C.Seen)
				{
					if (C.Kind == Tile::Bedrock || C.Kind == Tile::Brick || (C.Kind == Tile::Gate && M.Solid(Next))) continue;
					Step = M.Diggable(Next) ? DigCost : C.Kind == Tile::Pool ? 60.f : 1.f;
				}
				if (Spent + Step < Cost[Next])
				{
					Cost[Next] = Spent + Step;
					From[Next] = Here;
					Open.push({Cost[Next], Next});
				}
			}
		}
		std::vector<int> Path;
		for (int At = To; At >= 0 && At != Start; At = From[At]) Path.push_back(At);
		return Path; // last entry is the next cell
	}

	/** With empty hands: a weapon on the table of the shop on this floor that it has the money for, or -1. */
	static int WeaponForSale(const collapse::Simulation& S)
	{
		using namespace collapse;
		if (S.State != Phase::Playing || !S.HasShop || S.Sheet().Weapons[S.Sheet().Held] >= 0 || S.TimeLeft < 60.f || !S.Map.Cells[S.Map.IndexAt(S.ShopAt)].Seen) return -1;
		for (int I = 0; I < static_cast<int>(S.Wares.size()); ++I) if (S.Rules.Gear.Items[S.Wares[I].Item].Weapon >= 0 && S.CanBuyWare(I)) return I;
		return -1;
	}

	void PickGoal(const collapse::Simulation& S, collapse::Random& Rng)
	{
		using namespace collapse;
		const FloorMap& M = S.Map;
		const int Exit = M.IndexAt(M.Exit);
		for (const Loot& Gift : S.Drops) if ((Gift.Pos - S.Leader().Pos).Length() < 8.f) { Goal = M.IndexAt(Gift.Pos); return; }
		const int Buy = WeaponForSale(S);
		if (Buy >= 0) { Goal = M.IndexAt(S.Wares[Buy].Pos + Vec{-0.6f, -0.6f}); return; }
		if (Veins > 0.f && S.TimeLeft > 45.f)
		{
			float Nearest = Veins;
			int Vein = -1;
			for (const int Spot : M.Near(S.Leader().Pos, Nearest))
			{
				const Cell& C = M.Cells[Spot];
				const float Far = (M.CenterOf(Spot) - S.Leader().Pos).Length();
				if (C.Seen && (C.Kind == Tile::Gold || C.Kind == Tile::Gem) && Far < Nearest) { Nearest = Far; Vein = Spot; }
			}
			if (Vein >= 0) { Goal = Vein; return; }
		}
		if (M.Cells[Exit].Seen && (S.ExitOpen() || !S.FoundLockedExit)) { Goal = Exit; return; }
		Vec Hint;
		const bool Compass = S.Compass(Hint);
		float Best = -1e9f;
		for (int Try = 0; Try < 60; ++Try)
		{
			const int Spot = Rng.Int(0, M.Count() - 1);
			const Vec P = M.CenterOf(Spot);
			int Dark = 0;
			for (const int Near : M.Near(P, 3.8f)) Dark += !M.Cells[Near].Seen;
			const Vec Offset = P - S.Leader().Pos;
			float Score = static_cast<float>(Dark) * 1.4f - Offset.Length() * 0.9f;
			if (Compass) Score += Offset.Unit().Dot(Hint) * 60.f;
			if (Score > Best) { Best = Score; Goal = Spot; }
		}
	}

	collapse::PlayerInput Play(const collapse::Simulation& S, collapse::Random& Rng, float Dt)
	{
		using namespace collapse;
		PlayerInput In;
		const Unit& Me = S.Leader();
		const FloorMap& M = S.Map;
		GoalFor -= Dt;
		StuckFor = (Me.Pos - LastPos).Length() < 0.01f ? StuckFor + Dt : 0.f;
		LastPos = Me.Pos;
		const int Room = M.ArenaAt(Me.Pos);
		const bool Fighting = Room >= 0 && M.Arenas[Room].State != ArenaState::Cleared;
		if (GoalFor <= 0.f || Goal < 0 || M.IndexAt(Me.Pos) == Goal || StuckFor > 3.f) { PickGoal(S, Rng); GoalFor = 1.5f; StuckFor = 0.f; }

		const int Here = M.IndexAt(Me.Pos);
		if (!SameMap || Here != PathFrom || Goal != PathTo || DigCost(S) != PathCost)
		{
			Path = Route(S, Goal);
			PathFrom = Here;
			PathTo = Goal;
			PathCost = DigCost(S);
		}
		if (!Path.empty())
		{
			const Vec To = M.CenterOf(Path.back());
			In.Move = (To - Me.Pos).Unit();
			In.Aim = To;
			if (M.Diggable(Path.back()))
			{
				In.Dig = true;
				if ((To - Me.Pos).Length() < 1.f) In.Move = Vec{};
			}
		}
		if (Goal == M.IndexAt(M.Exit) && (M.Exit - Me.Pos).Length() < 1.7f && !In.Dig)
		{
			// Round to the front of the door, and in.
			const Vec North = FloorMap::Inwards, East{North.Y, -North.X};
			const float Deep = (Me.Pos - M.Exit).Dot(North), Side = (Me.Pos - M.Exit).Dot(East);
			const Vec Out = East * (Side < 0.f ? -1.f : 1.f);
			In.Move = std::fabs(Side) < 0.3f && Deep < 0.15f ? North : Deep > -0.6f ? (std::fabs(Side) < 1.05f ? Out : North * -1.f) : Out * -1.f;
		}
		In.Use = S.WareAt() >= 0 && S.WareAt() == WeaponForSale(S);
		const Unit* Foe = nullptr;
		const Stats& InHand = S.StatsOf(Me); // a bow with no breath left behind it is only a stick
		float Near = Fighting ? 20.f : InHand.Range + 0.3f;
		for (const Unit& U : S.Units)
		{
			const float D = (U.Pos - Me.Pos).Length() - S.StatsOf(U).Radius;
			if (U.Kind != UnitKind::Hero && U.Alive && U.Awake && D < Near && M.ClearLine(Me.Pos, U.Pos)) { Near = D; Foe = &U; }
		}
		if (Foe)
		{
			In.Aim = Foe->Pos;
			In.Attack = !Me.Holding; // one press after another
			In.Dig = false;
			const bool Shooter = S.StatsOf(Me).Projectile > 0.f;
			if (Fighting) In.Move = Near > InHand.Range * 0.8f ? (Foe->Pos - Me.Pos).Unit() : Vec{};
			if (Shooter && Near < 3.f) In.Move = (Me.Pos - Foe->Pos).Unit();
			for (int Slot = 0; Slot < SpellKeys; ++Slot)
			{
				const int I = S.Sheet().Spells[Slot];
				if (!S.CanCast(I)) continue;
				const SpellKind Kind = S.Rules.Spells[I].Kind;
				const bool Hurting = Me.Health < Me.MaxHealth * 0.5f;
				if (Kind == SpellKind::Bolt || (Kind == SpellKind::Burst && Near < 2.5f) || (Kind == SpellKind::Chain && Near < 3.5f) || ((Kind == SpellKind::Rain || Kind == SpellKind::Storm) && Near < 6.f) ||
					((Kind == SpellKind::Heal || Kind == SpellKind::Shield || Kind == SpellKind::Safe) && Hurting) || (Kind == SpellKind::Slow && Fighting)) In.Spell = Slot;
			}
		}
		for (const Slam& L : S.Slams)
		{
			if ((Me.Pos - L.Pos).Length() < L.Radius + 0.4f) In.Move = (Me.Pos - L.Pos + Vec{0.01f, 0.f}).Unit();
			if ((Me.Pos - L.Pos).Length() < L.Radius && L.LandsIn < 0.3f) In.Jump = true;
		}
		// Runs when there is breath to spare and no fight on.
		In.Sprint = !Foe && !In.Dig && S.Sheet().SprintLeft > S.Sheet().MaxSprint * 0.3f;
		// Uses whichever weapon does the most damage a second.
		float Most = 0.f;
		for (int Slot = 0; Slot < QuickSlots; ++Slot)
		{
			const int Weapon = S.Sheet().Weapons[Slot];
			if (Weapon < 0) continue;
			const float Rate = S.Sheet().WeaponDamage(S.Rules, Weapon) / S.Rules.Gear.Weapons[Weapon].Interval;
			if (Rate > Most) { Most = Rate; In.Weapon = Slot; }
		}
		In.Potion = Me.Health < Me.MaxHealth * 0.35f;
		In.ManaPotion = S.Sheet().UsesMana(S.Rules) && S.Sheet().Mana < S.Sheet().MaxMana * 0.3f;
		return In;
	}

	/** Spends stat points on the class's main stat and Constitution in turn. */
	void LevelUp(collapse::Simulation& S) const
	{
		using namespace collapse;
		S.ChooseClass(WantedClass);
		const Attribute Main = WantedClass == 1 ? Attribute::Strength : WantedClass == 2 ? Attribute::Dexterity : Attribute::Intelligence;
		for (int I = static_cast<int>(S.Sheet().Bag.size()) - 1; I >= 0; --I) S.ReadBook(I);
		while (S.Sheet().Unspent > 0) S.SpendPoint(S.Sheet().Unspent % 2 ? Main : Attribute::Constitution);
	}

	static void Spend(collapse::Simulation& S)
	{
		using namespace collapse;
		for (int I = static_cast<int>(S.Sheet().Bag.size()) - 1; I >= 0; --I) S.ReadBook(I);
		// Sells what it is not using, then buys whatever is on the table that beats what it has, weapons first, then potions.
		while (!S.Sheet().Bag.empty()) S.SellFromBag(0);
		const int Count = static_cast<int>(S.Wares.size());
		for (int Turn = 0; Turn < 2 * Count; ++Turn)
		{
			const int I = Turn % Count;
			const ItemDef& Item = S.Rules.Gear.Items[S.Wares[I].Item];
			if ((Item.Weapon >= 0) != (Turn < Count)) continue;
			bool Better = Item.Spell < 0 || Item.Scroll || S.Sheet().Get(Attribute::Intelligence) >= S.Rules.Spells[Item.Spell].Intelligence;
			if (Item.Weapon >= 0) Better = S.Sheet().WeaponDamage(S.Rules, Item.Weapon) / S.Rules.Gear.Weapons[Item.Weapon].Interval > S.Sheet().Worth(S.Rules, S.Sheet().Held);
			for (int Place = 0; Place < WornPlaces; ++Place)
			{
				const int Now = S.Sheet().Worn[Place];
				if (SlotOfPlace(Place) == Item.Slot) Better = Now < 0 || S.Rules.Gear.Items[Now].Rank < Item.Rank;
			}
			if (Better) S.BuyWare(I);
		}
		for (const int Item : S.KeeperHas)
		{
			while (S.Rules.Gear.Items[Item].Slot == ItemSlot::HealthPotion && S.Sheet().PotionCount(S.Rules, ItemSlot::HealthPotion) < 3 && S.CanBuyFromKeeper(Item)) S.BuyFromKeeper(Item);
		}
	}
};
