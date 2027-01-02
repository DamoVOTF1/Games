#include "Mission/Arms.h"

#include <algorithm>

namespace fp
{
	void Arms::Read(const Tuning& Tune)
	{
		const auto Gun = [&](const char* Key) { return Tune.Number("Flight", "Guns", Key); };
		const auto Mis = [&](const char* Key) { return Tune.Number("Flight", "Missiles", Key); };
		Speed = Gun("Speed");
		Every = Gun("Every");
		Lasts = Gun("Lasts");
		Help = Gun("Help");
		Damage = Gun("Damage");
		Fast = Mis("Speed");
		ReloadFor = Mis("Reload");
		Bank = Rack = static_cast<int>(Mis("Bank"));
		Flies = Mis("Lasts");
		Reach = Mis("Reach");
		MissileDamage = Mis("Damage");
	}

	void Arms::Clear()
	{
		Bolts.clear();
		Missiles.clear();
		Bursts.clear();
		Smoke.clear();
		Target = -1;
	}

	bool Arms::Lead(const V3& At, const V3& Going, const V3& ToAt, const V3& ToGoing, float Quick, float Share, V3& Out)
	{
		// How long it takes to get to where the other will be by then. What is fired starts with some of the ship's own speed
		const V3 Gone = ToAt - At, Rate = ToGoing - Going * Share;
		const float A = Dot(Rate, Rate) - Quick * Quick, B = 2.f * Dot(Gone, Rate), C = Dot(Gone, Gone);
		const float Under = B * B - 4.f * A * C;
		// Something quicker can only be met if it is coming this way
		if (std::fabs(A) < 1.f || Under < 0.f)
		{
			return false;
		}
		const float When = (-B - std::sqrt(Under)) / (2.f * A);
		if (When <= 0.f)
		{
			return false;
		}
		Out = At + Gone + Rate * When;
		return true;
	}

	void Arms::Shoot(const Place& From, const V3& Going, const V3& Way, int By, int Team)
	{
		Bolts.push_back({From.Point({5.6f, By % 2 ? 1.2f : -1.2f, 0.f}), Going + Way * Speed, Lasts, By, Team, false});
		Reports.push_back({Did::Shot, -2, false, By, {}});
	}

	void Arms::Spray(const V3& From, const V3& Going, const V3& Way, int By, int Team)
	{
		Bolt B;
		B.At = From;
		B.Going = Going + Way * Speed;
		B.Left = Lasts * 1.15f;
		B.By = By;
		B.Team = Team;
		B.bShell = true;
		Bolts.push_back(B);
	}

	void Arms::Launch(const Place& From, const V3& Going, int By, int Team)
	{
		Missile M;
		M.Now = From;
		M.Now.At = From.Point({2.f, 0.f, -1.6f});
		M.Going = Going * 0.25f + From.X * 60.f;
		M.By = By;
		M.Team = Team;
		Missiles.push_back(M);
		Reports.push_back({Did::Launched, -2, true, By, {}});
	}

	void Arms::Choose(const Hands& Do, const Craft& Me, const std::vector<Thing>& Things)
	{
		const int Count = static_cast<int>(Things.size());
		const auto Good = [&](int I) { return I >= 0 && I < Count && Things[static_cast<size_t>(I)].bMark && Things[static_cast<size_t>(I)].bHere; };
		if (Do.bNext)
		{
			for (int I = 1; I <= Count; ++I)
			{
				const int Next = (std::max(0, Target) + I) % Count;
				if (Good(Next))
				{
					Target = Next;
					break;
				}
			}
		}
		if (Do.bNear || Do.bWho)
		{
			// The nearest there is, or the nearest of those who are after the player
			float Best = 1e18f;
			for (int I = 0; I < Count; ++I)
			{
				const float Far = (Things[static_cast<size_t>(I)].Now.At - Me.Now.At).Length();
				if (Good(I) && Far < Best && (Do.bNear || Things[static_cast<size_t>(I)].Foe == -1))
				{
					Best = Far;
					Target = I;
				}
			}
		}
		if (!Good(Target))
		{
			// Whatever is most nearly ahead
			Target = -1;
			float Best = -1e9f;
			for (int I = 0; I < Count; ++I)
			{
				if (Good(I))
				{
					const V3 Gone = Things[static_cast<size_t>(I)].Now.At - Me.Now.At;
					const float Score = Dot(Gone.Unit(), Me.Now.X) - Gone.Length() * 0.0003f;
					if (Score > Best)
					{
						Best = Score;
						Target = I;
					}
				}
			}
		}
	}

	bool Arms::Meets(const V3& From, const V3& To, float Dt, float Wide, int By, int Team, const Craft& Me, const std::vector<Thing>& Things, int& Which, V3& Where) const
	{
		const float Long = (To - From).Length();
		float First = 2.f;
		const auto Passes = [&](const V3& At, const V3& Going, float Size, int Who) {
			// Both of them have moved, so it is worked out as the other one sees it
			const V3 A = From - (At - Going * Dt), B = To - At, Go = B - A;
			const float Here = Clamp(-Dot(A, Go) / std::max(1e-6f, Dot(Go, Go)), 0.f, 1.f);
			if (Here < First && (A + Go * Here).Length() < Size)
			{
				First = Here;
				Which = Who;
			}
		};
		// People who do this for a living do not hit their own side. The player might
		if (By >= 0 && Team != 1)
		{
			Passes(Me.Now.At, Me.Going, 6.f + Wide, -1);
		}
		for (int I = 0; I < static_cast<int>(Things.size()); ++I)
		{
			const Thing& T = Things[static_cast<size_t>(I)];
			if (!T.bHere || T.Does == Thing::Ways::Parked || T.bStall || I == By || (By >= 0 && T.Team == Team))
			{
				continue;
			}
			if (T.Solid)
			{
				if ((T.Now.At - To).Length() > T.Long + Long)
				{
					continue;
				}
				const int Cuts = Within(static_cast<int>(Long / 5.f) + 1, 1, 12);
				for (int K = 1; K <= Cuts; ++K)
				{
					const float At = static_cast<float>(K) / static_cast<float>(Cuts);
					if (At < First && T.Solid->Meet(T.Now.Inside(Lerp(From, To, At)), 0.6f).bHit)
					{
						First = At;
						Which = I;
						break;
					}
				}
			}
			else
			{
				Passes(T.Now.At, T.Going, T.Long * 0.55f + Wide, I);
			}
		}
		if (First > 1.f)
		{
			return false;
		}
		Where = Lerp(From, To, First);
		return true;
	}

	void Arms::Land(int Which, int By, float Much, const V3& At, bool bMissile, std::vector<Thing>& Things)
	{
		if (Which >= 0)
		{
			Thing& T = Things[static_cast<size_t>(Which)];
			T.Hull = std::max(0.f, T.Hull - Much);
			T.Struck = 0.f;
		}
		Bursts.push_back({bMissile ? Burst::Kinds::Blast : Burst::Kinds::Spark, At, 0.f, 1.f});
		Reports.push_back({bMissile ? Did::Blast : Did::Struck, Which, bMissile, By, At});
	}

	void Arms::Advance(float Dt, const Hands& Do, bool bFree, const Craft& Me, std::vector<Thing>& Things)
	{
		for (Thing& T : Things)
		{
			T.Struck += Dt;
		}
		Wait = std::max(0.f, Wait - Dt);
		Reload = std::max(0.f, Reload - Dt);

		if (bFree && !bBlind)
		{
			Choose(Do, Me, Things);
		}
		else
		{
			Target = -1;
		}

		// ---- What is already on its way, before anything new is fired
		for (size_t I = 0; I < Bolts.size();)
		{
			Bolt& B = Bolts[I];
			const V3 Was = B.At;
			B.At = B.At + B.Going * Dt;
			B.Left -= Dt;
			int Which = -1;
			V3 Where;
			const bool bHit = Meets(Was, B.At, Dt, 1.6f, B.By, B.Team, Me, Things, Which, Where);
			if (bHit)
			{
				Land(Which, B.By, Damage, Where, false, Things);
			}
			if (bHit || B.Left <= 0.f)
			{
				B = Bolts.back();
				Bolts.pop_back();
			}
			else
			{
				++I;
			}
		}
		for (size_t I = 0; I < Missiles.size();)
		{
			Missile& M = Missiles[I];
			M.Age += Dt;
			const float Going = Ease(M.Going.Length(), Fast, 5.f, Dt);
			M.Going = M.Now.X * Going;
			const V3 Was = M.Now.At;
			M.Now.At = M.Now.At + M.Going * Dt;
			M.Puffed += Dt;
			if (M.Puffed > 0.03f)
			{
				M.Puffed = 0.f;
				Puff P;
				P.At = M.Now.Point({-1.6f, 0.f, 0.f});
				Smoke.push_back(P);
			}
			int Which = -1;
			V3 Where;
			const bool bHit = M.Age > 0.12f && Meets(Was, M.Now.At, Dt, Reach, M.By, M.Team, Me, Things, Which, Where);
			if (bHit)
			{
				Land(Which, M.By, MissileDamage, Where, true, Things);
			}
			else if (M.Age > Flies)
			{
				Bursts.push_back({Burst::Kinds::Blast, M.Now.At, 0.f, 1.f});
			}
			if (bHit || M.Age > Flies)
			{
				M = Missiles.back();
				Missiles.pop_back();
			}
			else
			{
				++I;
			}
		}

		// ---- Firing
		if (bFree && Do.bGun && Wait <= 0.f && bNoGuns)
		{
			Wait = 0.4f;
			Reports.push_back({Did::Empty, -2, false, -1, {}});
		}
		else if (bFree && Do.bGun && Wait <= 0.f)
		{
			Wait = Every * Slower;
			V3 Aim = Me.Now.X;
			if (V3 To; Target >= 0 && Lead(Me, Things[static_cast<size_t>(Target)], To))
			{
				const V3 Way = (To - Me.Now.At).Unit();
				if (Dot(Way, Me.Now.X) > std::cos(Help * Pi / 180.f))
				{
					Aim = Way;
				}
			}
			// One side and then the other. They meet where the target is, or a long way off
			bOther = !bOther;
			const V3 From = Me.Now.Point({5.6f, bOther ? 1.2f : -1.2f, 0.f});
			const float Far = Target >= 0 ? std::max(60.f, (Things[static_cast<size_t>(Target)].Now.At - Me.Now.At).Length()) : 1200.f;
			const V3 Way = (Me.Now.At + Aim * Far - From).Unit();
			Bolts.push_back({From, Me.Going + Way * Speed, Lasts, -1, 1, false});
			++Shots;
			Reports.push_back({Did::Shot, -2, false, -1, {}});
		}
		if (Do.bMissile && !bHeld && bFree)
		{
			if (Reload <= 0.f && Rack > 0 && !bNoRack)
			{
				Missile M;
				M.Now = Me.Now;
				M.Now.At = Me.Now.Point({2.f, Launched % 2 ? 1.6f : -1.6f, -1.6f});
				M.Going = Me.Going * 0.25f + Me.Now.X * 60.f;
				Missiles.push_back(M);
				++Launched;
				--Rack;
				Reload = ReloadFor * SlowerRack;
				Reports.push_back({Did::Launched, -2, true, -1, {}});
			}
			else
			{
				Reports.push_back({Did::Empty, -2, true, -1, {}});
			}
		}
		bHeld = Do.bMissile;

		for (Burst& B : Bursts)
		{
			B.Age += Dt;
			B.At = B.At + B.Going * Dt;
		}
		for (Puff& P : Smoke)
		{
			P.Age += Dt;
		}
		Bursts.erase(std::remove_if(Bursts.begin(), Bursts.end(), [](const Burst& B) { return B.Age > B.Lasts(); }), Bursts.end());
		Smoke.erase(std::remove_if(Smoke.begin(), Smoke.end(), [](const Puff& P) { return P.Age > P.Lasts; }), Smoke.end());
	}
}
