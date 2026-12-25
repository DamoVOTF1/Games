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
			const int X = Here % M.Size, Y = Here / M.Size;
			const int NX[4] = {X + 1, X - 1, X, X}, NY[4] = {Y, Y, Y + 1, Y - 1};
			for (int D = 0; D < 4; ++D)
			{
				if (!M.Inside(NX[D], NY[D])) continue;
				const int Next = M.Index(NX[D], NY[D]);
				const Cell& C = M.Cells[Next];
				float Step = 3.5f; // unlit: assume it may need digging
				if (C.Seen)
				{
					if (C.Kind == Tile::Bedrock || (C.Kind == Tile::Gate && M.Solid(NX[D], NY[D]))) continue;
					Step = M.Diggable(Next) ? 5.f : C.Kind == Tile::Pool ? 60.f : 1.f;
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
		if (M.Cells[Exit].Seen && (S.ExitOpen() || !S.FoundLockedExit)) { Goal = Exit; return; }
		Vec Hint;
		const bool Compass = S.Compass(Hint);
		float Best = -1e9f;
		for (int Try = 0; Try < 60; ++Try)
		{
			const int X = Rng.Int(3, M.Size - 4), Y = Rng.Int(3, M.Size - 4);
			int Dark = 0;
			for (int DY = -3; DY <= 3; ++DY) for (int DX = -3; DX <= 3; ++DX) Dark += !M.Cells[M.Index(X + DX, Y + DY)].Seen;
			const Vec Offset = M.CenterOf(M.Index(X, Y)) - S.Leader().Pos;
			float Score = static_cast<float>(Dark) - Offset.Length() * 0.9f;
			if (Compass) Score += Offset.Unit().Dot(Hint) * 60.f;
			if (Score > Best) { Best = Score; Goal = M.Index(X, Y); }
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
				In.Attack = true;
				if ((To - Me.Pos).Length() < 0.95f) In.Move = Vec{};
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
			In.Attack = true;
			const bool Shooter = S.StatsOf(Me).Projectile > 0.f;
			if (Fighting) In.Move = Near > S.StatsOf(Me).Range * 0.8f ? (Foe->Pos - Me.Pos).Unit() : Vec{};
			if (Shooter && Near < 3.f) In.Move = (Me.Pos - Foe->Pos).Unit();
			for (int I = 0; I < static_cast<int>(S.Rules.Spells.size()); ++I)
			{
				const SpellKind Kind = S.Rules.Spells[I].Kind;
				if (S.CanCast(I) && (Kind == SpellKind::Bolt || (Kind == SpellKind::Heal && Me.Health < Me.MaxHealth * 0.5f))) In.Spell = I;
			}
		}
		for (const Slam& L : S.Slams)
		{
			if ((Me.Pos - L.Pos).Length() < L.Radius + 0.4f) In.Move = (Me.Pos - L.Pos + Vec{0.01f, 0.f}).Unit();
			if ((Me.Pos - L.Pos).Length() < L.Radius && L.LandsIn < 0.3f) In.Jump = true;
		}
		// Runs when there is breath to spare and no fight on.
		In.Sprint = !Foe && !In.Attack && S.Sheet().SprintLeft > S.Sheet().MaxSprint * 0.3f;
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
		for (bool Bought = true; Bought;)
		{
			Bought = false;
			int Cheapest = -1;
			for (int I = 0; I < static_cast<int>(S.Purse.Shop.size()); ++I)
			{
				if (S.Purse.CanBuy(I) && (Cheapest < 0 || S.Purse.Shop[I].GoldPrice() < S.Purse.Shop[Cheapest].GoldPrice())) Cheapest = I;
			}
			if (Cheapest >= 0) Bought = S.Purse.Buy(Cheapest);
		}
	}
};
