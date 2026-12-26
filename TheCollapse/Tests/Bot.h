// A simple player used for tests and balance runs. It only uses what a person could see:
// lit cells and the exit compass.
#pragma once

#include "Gameplay/Simulation.h"

#include <functional>
#include <queue>

struct Bot
{
	int WantedClass = 1;
	int Goal = -1;
	float GoalFor = 0.f;
	collapse::Vec LastPos;
	float StuckFor = 0.f;

	std::vector<int> Route(const collapse::Simulation& S, int To) const
	{
		using namespace collapse;
		const FloorMap& M = S.Map;
		// Time to dig through a tile, counted in tiles walked.
		const float DigCost = 1.f + static_cast<float>(S.HitsToBreak()) * 0.45f * S.StatsOf(S.Leader()).Speed / Hex::Width;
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
					if (C.Kind == Tile::Bedrock || (C.Kind == Tile::Gate && M.Solid(Next))) continue;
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

	void PickGoal(const collapse::Simulation& S, collapse::Random& Rng)
	{
		using namespace collapse;
		const FloorMap& M = S.Map;
		const int Exit = M.IndexAt(M.Exit);
		for (const Loot& Gift : S.Drops) if ((Gift.Pos - S.Leader().Pos).Length() < 8.f) { Goal = M.IndexAt(Gift.Pos); return; }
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

		const std::vector<int> Path = Route(S, Goal);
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
		const Unit* Foe = nullptr;
		float Near = Fighting ? 20.f : S.StatsOf(Me).Range + 0.3f;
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
			if (Fighting) In.Move = Near > S.StatsOf(Me).Range * 0.8f ? (Foe->Pos - Me.Pos).Unit() : Vec{};
			if (Shooter && Near < 3.f) In.Move = (Me.Pos - Foe->Pos).Unit();
			for (int I = 0; I < static_cast<int>(S.Rules.Spells.size()); ++I)
			{
				const SpellKind Kind = S.Rules.Spells[I].Kind;
				if (S.CanCast(I) && (Kind == SpellKind::Bolt || (Kind == SpellKind::Burst && Near < 2.5f) || (Kind == SpellKind::Heal && Me.Health < Me.MaxHealth * 0.5f))) In.Spell = I;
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
		for (int Slot = 0; Slot < WeaponSlots; ++Slot)
		{
			const int Weapon = S.Sheet().Weapons[Slot];
			if (Weapon < 0) continue;
			const float Rate = S.Sheet().WeaponDamage(S.Rules, S.Purse, Weapon) / S.Rules.Gear.Weapons[Weapon].Interval;
			if (Rate > Most) { Most = Rate; In.Weapon = Slot; }
		}
		In.Potion = Me.Health < Me.MaxHealth * 0.35f;
		return In;
	}

	/** Spends stat points on the class's main stat and Constitution in turn. */
	void LevelUp(collapse::Simulation& S) const
	{
		using namespace collapse;
		S.ChooseClass(WantedClass);
		const Attribute Main = WantedClass == 1 ? Attribute::Strength : WantedClass == 2 ? Attribute::Dexterity : Attribute::Intelligence;
		while (S.Sheet().Unspent > 0) S.SpendPoint(S.Sheet().Unspent % 2 ? Main : Attribute::Constitution);
	}

	static void Spend(collapse::Simulation& S)
	{
		// First whatever is on the table that beats what is in hand, or is a charm.
		for (int I = 0; I < static_cast<int>(S.Wares.size()); ++I)
		{
			const int Weapon = S.Rules.Gear.Items[S.Wares[I].Item].Weapon;
			const float Rate = Weapon < 0 ? 1e9f : S.Sheet().WeaponDamage(S.Rules, S.Purse, Weapon) / S.Rules.Gear.Weapons[Weapon].Interval;
			if (S.CanBuyWare(I) && Rate > S.Sheet().Worth(S.Rules, S.Purse, S.Sheet().Held)) S.BuyWare(I);
		}
		for (bool Bought = true; Bought;)
		{
			Bought = false;
			int Cheapest = -1;
			for (int I = 0; I < static_cast<int>(S.Purse.Shop.size()); ++I)
			{
				if (S.Purse.CanBuy(I) && (Cheapest < 0 || S.Purse.Shop[I].GoldPrice() < S.Purse.Shop[Cheapest].GoldPrice())) Cheapest = I;
			}
			if (Cheapest >= 0) Bought = S.BuyUpgrade(Cheapest);
		}
	}
};
