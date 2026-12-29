#include "Race/Marshals.h"

#include "Race/Race.h"

namespace circuit
{
	namespace
	{
		constexpr float Apart = 85.f; // metres between posts, about
		constexpr float Behind = 1.15f; // the wall
		constexpr size_t MostLitter = 14;
	}

	std::vector<Post> FindPosts(const Tuning& Tune, const std::string& Area, const Track& On)
	{
		std::vector<std::vector<float>> Wet;
		for (int I = 1; Tune.Has(Area, "Water", "Pool" + std::to_string(I)); ++I)
		{
			Wet.push_back(Tune.Numbers(Area, "Water", "Pool" + std::to_string(I)));
		}
		// Not where something has been built. These are X, Y, how far each way, and how far up the screen from them they hide.
		std::vector<std::array<float, 4>> Built;
		for (int I = 1; Tune.Has(Area, "Scenery", "Thing" + std::to_string(I)); ++I)
		{
			const std::vector<std::string> Is = Tune.List(Area, "Scenery", "Thing" + std::to_string(I));
			if (Is.size() >= 4 && Is[0] != "Gantry")
			{
				Built.push_back({std::strtof(Is[1].c_str(), nullptr), std::strtof(Is[2].c_str(), nullptr), Is[0] == "Pits" || Is[0] == "Crane" ? 15.f : Is[0] == "Warehouse" ? 9.f : Is[0] == "Stand" || Is[0] == "Truck" ? 6.f : 3.5f, Is[0] == "Tower" || Is[0] == "Headframe" ? 17.f : Is[0] == "Chalet" ? 10.f : 0.f});
			}
		}
		const PitLane& Lane = On.Pits();
		const float Lap = On.Lap();
		const auto Round = [Lap](float S) { return S < 0.f ? S + Lap : S >= Lap ? S - Lap : S; };
		const auto Try = [&](float S, float Side, Post& Out) {
			const float Out_ = On.Wall(S, Side) + Behind;
			const V2 P = On.At(S, Side * Out_);
			if (On.DeckAt(Round(S - 9.f)) || On.DeckAt(S) || On.DeckAt(Round(S + 9.f)) || std::fabs(P.X) > 97.f || P.Y > 55.f || P.Y < -55.f)
			{
				return false;
			}
			const float Along = On.FromLine(S);
			if (Lane.bThere && Side * Lane.Side > 0.f && Along > Lane.Opens - 6.f && Along < Lane.Closes + 6.f)
			{
				return false;
			}
			// Not on some other bit of the track, nor under a bridge
			const Spot Near = On.Find(P);
			if (std::fabs(Near.D) < On.Wall(Near.S, Near.D) + Behind * 0.75f || std::fabs(On.Hills().Height(P) - On.High(On.Middle(S), S)) > 1.6f)
			{
				return false;
			}
			for (const Deck& One : On.Decks())
			{
				if ((P - On.Middle(One.Over)).Length() < On.Half() + 13.f)
				{
					return false;
				}
			}
			for (const std::vector<float>& W : Wet)
			{
				if (W.size() == 4 && P.X > W[0] - 0.6f && P.X < W[2] + 0.6f && P.Y > W[1] - 0.6f && P.Y < W[3] + 0.6f)
				{
					return false;
				}
			}
			for (const std::array<float, 4>& B : Built)
			{
				if (std::fabs(P.X - B[0]) < B[2] && std::fabs(P.Y - B[1]) < std::min(B[2], 5.f))
				{
					return false;
				}
				// Nor behind something tall, where nobody could see the flag
				if (B[3] > 0.f && std::fabs(P.X - B[0]) < 4.5f && P.Y < B[1] && P.Y > B[1] - B[3])
				{
					return false;
				}
			}
			Out.S = S;
			Out.Side = Side;
			Out.At = P;
			Out.High = On.Hills().Height(P);
			return true;
		};
		std::vector<Post> All;
		// The one at the line is across from the pits.
		for (float More = 2.5f; More < 24.f && All.empty(); More += 1.5f)
		{
			Post Line;
			if (Try(More, Lane.bThere ? -Lane.Side : 1.f, Line))
			{
				Line.bLine = true;
				All.push_back(Line);
			}
		}
		const int Many = std::max(4, static_cast<int>(std::lround(Lap / Apart)));
		for (int I = 1; I < Many; ++I)
		{
			const float Wanted = Lap * static_cast<float>(I) / static_cast<float>(Many);
			Post Best;
			bool bFound = false;
			for (float Off = 0.f; Off < Apart * 0.45f && !bFound; Off += 1.5f)
			{
				for (const float Way : {-1.f, 1.f})
				{
					const float S = Round(Wanted + Off * Way);
					// On the outside of a bend for choice, where everybody is looking
					const float Side = On.Bend(S) > 0.f ? -1.f : 1.f;
					bFound = Try(S, Side, Best) || Try(S, -Side, Best);
					if (bFound)
					{
						break;
					}
				}
			}
			if (bFound && std::fabs(On.FromLine(Best.S) - (All.empty() ? -99.f : On.FromLine(All.back().S))) > 20.f)
			{
				All.push_back(Best);
			}
		}
		return All;
	}

	Marshals::Marshals(const Tuning& Tune, const std::string& Area, const Track& On) : Road(On)
	{
		for (const Post& One : FindPosts(Tune, Area, On))
		{
			Marshal M;
			M.Home = One;
			Posts.push_back(M);
		}
		Reset();
	}

	void Marshals::Reset()
	{
		Lying.clear();
		Troubles.clear();
		Slow.clear();
		Blues.clear();
		Numbers = 0;
		for (Marshal& M : Posts)
		{
			const V2 To = Road.At(M.Home.S, 0.f) - M.Home.At;
			Marshal New;
			New.Home = M.Home;
			New.Where = M.Home.At;
			New.Yaw = std::atan2(To.Y, To.X);
			M = New;
		}
	}

	void Marshals::Drop(const Litter& What)
	{
		if (Lying.size() >= MostLitter)
		{
			// The oldest that nobody has hold of gets kicked away.
			const auto Old = std::find_if(Lying.begin(), Lying.end(), [](const Litter& L) { return !L.bCarried; });
			if (Old == Lying.end())
			{
				return;
			}
			Lying.erase(Old);
		}
		Lying.push_back(What);
		Lying.back().Number = ++Numbers;
		Lying.back().Place = Road.Find(What.At, What.Place.S);
	}

	float Marshals::Ahead(float From, float To) const
	{
		const float D = std::fmod(To - From, Road.Lap());
		return D < 0.f ? D + Road.Lap() : D;
	}

	float Marshals::Until(float S, const std::vector<Entrant>& Cars) const
	{
		float Soonest = 60.f;
		for (const Entrant& E : Cars)
		{
			const float V = std::max(6.f, E.Machine.Speed());
			const float To = Ahead(E.Machine.At.S, S);
			// One that has only just gone by, or is beside it, is there now.
			Soonest = std::min(Soonest, To > Road.Lap() - 4.f ? 0.f : To / V);
		}
		return Soonest;
	}

	void Marshals::Fly(Litter& L, float Dt) const
	{
		L.Age += Dt;
		L.Hidden = std::max(0.f, L.Hidden - Dt);
		if (L.bCarried || L.IsStill())
		{
			return;
		}
		L.At += L.Going * Dt;
		L.Yaw += L.Spin * Dt;
		if (L.Up > 0.f || L.Rise > 0.f)
		{
			L.Up += L.Rise * Dt;
			L.Rise -= Gravity * Dt;
			if (L.Up <= 0.f)
			{
				L.Up = 0.f;
				L.Rise = L.Rise < -2.f ? -0.35f * L.Rise : 0.f;
			}
		}
		else
		{
			// Scraping to a stop
			const float Fast = L.Going.Length();
			L.Going = Fast > 0.01f ? L.Going * (std::max(0.f, Fast - 7.5f * Dt) / Fast) : V2{};
			L.Spin *= std::exp(-3.f * Dt);
		}
		L.Place = Road.Find(L.At, L.Place.S);
		const float Most = Road.Wall(L.Place.S, L.Place.D) - 0.35f;
		if (std::fabs(L.Place.D) > Most)
		{
			L.At = Road.At(L.Place.S, Sign(L.Place.D) * Most);
			L.Place.D = Sign(L.Place.D) * Most;
			L.Going = L.Going * -0.25f;
		}
	}

	void Marshals::Run(Marshal& M, float Dt, const std::vector<Entrant>& Cars)
	{
		M.bRunning = false;
		const V2 Home = M.Home.At;
		const auto Bit = std::find_if(Lying.begin(), Lying.end(), [&M](const Litter& L) { return L.Number == M.Fetching; });
		if (M.Fetching < 0)
		{
			const V2 To = Road.At(M.Home.S, 0.f) - Home;
			M.Where = Home;
			M.Yaw = std::atan2(To.Y, To.X);
			return;
		}
		if (Bit == Lying.end())
		{
			M.bBack = true;
			M.bCarrying = false;
		}
		const float Left = Until(Road.Find(M.Where, M.Home.S).S, Cars);
		if (!M.bBack && Left < 2.6f)
		{
			// Somebody is coming.
			M.bBack = true;
			M.bCarrying = false;
			if (Bit != Lying.end())
			{
				Bit->bCarried = false;
			}
		}
		const V2 Goal = M.bBack ? Home : Bit->At;
		const V2 To = Goal - M.Where;
		const float Far = To.Length();
		const float Speed = RunsAt * (M.bBack && Left < 2.6f ? 1.35f : 1.f);
		if (Far > 0.35f)
		{
			M.Where += To * (std::min(Far, Speed * Dt) / Far);
			M.Yaw = std::atan2(To.Y, To.X);
			M.bRunning = true;
			return;
		}
		if (!M.bBack)
		{
			Bit->bCarried = true;
			M.bCarrying = true;
			M.bBack = true;
			return;
		}
		// Home again, with it or without
		if (M.bCarrying && Bit != Lying.end())
		{
			Lying.erase(Bit);
		}
		M.Fetching = -1;
		M.bBack = M.bCarrying = false;
	}

	void Marshals::Step(float Dt, const std::vector<Entrant>& Cars, bool bRacing, float Clock)
	{
		const float Lap = Road.Lap();
		for (Litter& L : Lying)
		{
			Fly(L, Dt);
		}
		// Nobody runs out on to a bridge, or into a wall of traffic for ever. It gets kicked off the side in the end.
		Lying.erase(std::remove_if(Lying.begin(), Lying.end(), [this](const Litter& L) { return !L.bCarried && (L.Age > 90.f || (L.Age > 14.f && Road.DeckAt(L.Place.S))); }), Lying.end());

		// ---- Trouble
		Troubles.clear();
		Slow.resize(Cars.size(), 0.f);
		Blues.assign(Cars.size(), false);
		bool bOver = false;
		for (size_t I = 0; I < Cars.size(); ++I)
		{
			const Entrant& E = Cars[I];
			const Car& C = E.Machine;
			bOver = bOver || E.HasFinished();
			const bool bWrong = Facing(C.Yaw).Dot(Road.Way(C.At.S)) < 0.1f;
			const bool bInWay = bRacing && Clock > 6.f && !Road.InPits(C.At) && (C.Speed() < 3.2f || bWrong) && !E.HasFinished();
			Slow[I] = bInWay ? Slow[I] + Dt : 0.f;
			if (Slow[I] > 0.6f)
			{
				Troubles.push_back(C.At.S);
			}
			// Whoever is a lap down and about to be passed for it
			for (size_t J = 0; bRacing && J < Cars.size(); ++J)
			{
				const Entrant& O = Cars[J];
				if (J == I || E.HasFinished() || O.HasFinished() || O.Gone - E.Gone < Lap * 0.7f)
				{
					continue;
				}
				const float Gap = Ahead(O.Machine.At.S, C.At.S);
				Blues[I] = Blues[I] || (Gap < 4.f + O.Machine.Speed() * 0.9f && O.Machine.Speed() > C.Speed() - 2.f);
			}
		}
		for (const Litter& L : Lying)
		{
			if (!L.bCarried && L.IsStill() && std::fabs(L.Place.D) < Road.Half() + 0.3f)
			{
				Troubles.push_back(L.Place.S);
			}
		}
		for (const Marshal& M : Posts)
		{
			if (M.Fetching >= 0 && std::fabs(Road.Find(M.Where, M.Home.S).D) < Road.Half() + 1.f)
			{
				Troubles.push_back(Road.Find(M.Where, M.Home.S).S);
			}
		}

		// ---- Somebody goes for whatever is lying there, once there is time to get there and back.
		for (const Litter& L : Lying)
		{
			if (L.bCarried || !L.IsStill() || L.Age < 3.f || Road.DeckAt(L.Place.S))
			{
				continue;
			}
			Marshal* Best = nullptr;
			float Nearest = 40.f;
			bool bGoing = false;
			for (Marshal& M : Posts)
			{
				bGoing = bGoing || M.Fetching == L.Number;
				const float Far = (M.Home.At - L.At).Length();
				if (M.Fetching < 0 && Far < Nearest && std::fabs(Road.Hills().Height(L.At) - M.Home.High) < 4.f)
				{
					Nearest = Far;
					Best = &M;
				}
			}
			if (!bGoing && Best && Until(L.Place.S, Cars) > Nearest / RunsAt + 3.2f && Until(Best->Home.S, Cars) > 3.f)
			{
				Best->Fetching = L.Number;
				Best->bBack = Best->bCarrying = false;
			}
		}
		for (Marshal& M : Posts)
		{
			Run(M, Dt, Cars);
		}
		for (Litter& L : Lying)
		{
			for (const Marshal& M : Posts)
			{
				if (L.bCarried && M.Fetching == L.Number)
				{
					L.At = M.Where + Facing(M.Yaw) * 0.45f;
					L.Up = 0.9f;
					L.Rise = 0.f;
					L.Going = {};
				}
			}
			if (L.bCarried && std::none_of(Posts.begin(), Posts.end(), [&L](const Marshal& M) { return M.Fetching == L.Number && M.bCarrying; }))
			{
				L.bCarried = false;
			}
		}

		// ---- Flags
		for (size_t I = 0; I < Posts.size(); ++I)
		{
			Marshal& M = Posts[I];
			const float Next = Ahead(M.Home.S, Posts[(I + 1) % Posts.size()].Home.S);
			const float Later = Next + Ahead(Posts[(I + 1) % Posts.size()].Home.S, Posts[(I + 2) % Posts.size()].Home.S);
			Flag Now = Flag::None;
			for (const float S : Troubles)
			{
				const float To = Ahead(M.Home.S, S);
				if (To < Next)
				{
					Now = Flag::Waved;
				}
				else if (To < Later && Now != Flag::Waved)
				{
					Now = Flag::Yellow;
				}
			}
			for (size_t K = 0; Now == Flag::None && K < Cars.size(); ++K)
			{
				const float To = Ahead(Cars[K].Machine.At.S, M.Home.S);
				Now = IsBlue(static_cast<int>(K)) && To < 70.f ? Flag::Blue : Now;
			}
			if (M.Home.bLine && bOver)
			{
				Now = Flag::Chequered;
			}
			const bool bWas = M.Shows == Flag::Waved || M.Shows == Flag::Yellow;
			if (Now == Flag::None && (bWas || (M.Shows == Flag::Green && M.For < 2.5f)))
			{
				Now = Flag::Green;
			}
			// Blue ones do not come and go with every metre.
			if (Now == Flag::None && M.Shows == Flag::Blue && M.For < 1.2f)
			{
				Now = Flag::Blue;
			}
			M.For = Now == M.Shows ? M.For + Dt : 0.f;
			M.Shows = Now;
		}
	}

	bool Marshals::IsYellow(float S) const
	{
		// From the post before the trouble until just past it
		for (const float T : Troubles)
		{
			float From = 60.f;
			for (const Marshal& M : Posts)
			{
				From = Ahead(M.Home.S, T) < From ? Ahead(M.Home.S, T) : From;
			}
			if (Ahead(S, T) < std::max(25.f, From + 12.f) || Ahead(T, S) < 5.f)
			{
				return true;
			}
		}
		return false;
	}

	float Marshals::TroubleAhead(float S) const
	{
		float Nearest = 2000.f;
		for (const float T : Troubles)
		{
			Nearest = std::min(Nearest, Ahead(S, T));
		}
		return Nearest;
	}
}
