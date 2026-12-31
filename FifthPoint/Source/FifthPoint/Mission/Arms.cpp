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
		Turn = Mis("Turn");
		ReloadFor = Mis("Reload");
		LockFor = Mis("LockSeconds");
		LockWithin = Mis("LockWithin");
		LockCone = Mis("LockCone");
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
		Lock = 0.f;
	}

	bool Arms::Lead(const Craft& Me, const Thing& T, V3& Out) const
	{
		// How long a bolt takes to get to where the thing will be by then. Bolts start with the ship's own speed
		const V3 Gone = T.Now.At - Me.Now.At, Rate = T.Going - Me.Going;
		const float A = Dot(Rate, Rate) - Speed * Speed, B = 2.f * Dot(Gone, Rate), C = Dot(Gone, Gone);
		const float Under = B * B - 4.f * A * C;
		if (A >= -1.f || Under < 0.f)
		{
			return false;
		}
		const float When = (-B - std::sqrt(Under)) / (2.f * A);
		if (When <= 0.f)
		{
			return false;
		}
		Out = Me.Now.At + Gone + Rate * When;
		return true;
	}

	void Arms::Choose(const Hands& Do, const Craft& Me, const std::vector<Thing>& Things)
	{
		const int Count = static_cast<int>(Things.size());
		const auto Good = [&](int I) { return I >= 0 && I < Count && Things[static_cast<size_t>(I)].bMark && Things[static_cast<size_t>(I)].bHere; };
		const int Was = Target;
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
		if (Target != Was)
		{
			Lock = 0.f;
		}
	}

	bool Arms::Meets(const V3& From, const V3& To, float Dt, float Wide, const std::vector<Thing>& Things, int& Which, V3& Where) const
	{
		const float Long = (To - From).Length();
		float First = 2.f;
		for (int I = 0; I < static_cast<int>(Things.size()); ++I)
		{
			const Thing& T = Things[static_cast<size_t>(I)];
			if (!T.bHere || T.Does == Thing::Ways::Parked)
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
				// Both of them have moved, so it is worked out as the thing sees it
				const float Size = T.Long * 0.55f + Wide;
				const V3 A = From - (T.Now.At - T.Going * Dt), B = To - T.Now.At, Go = B - A;
				const float At = Clamp(-Dot(A, Go) / std::max(1e-6f, Dot(Go, Go)), 0.f, 1.f);
				if (At < First && (A + Go * At).Length() < Size)
				{
					First = At;
					Which = I;
				}
			}
		}
		if (First > 1.f)
		{
			return false;
		}
		Where = Lerp(From, To, First);
		return true;
	}

	void Arms::Land(int Which, float Much, const V3& At, bool bMissile, std::vector<Thing>& Things)
	{
		Thing& T = Things[static_cast<size_t>(Which)];
		T.Hull = std::max(0.f, T.Hull - Much);
		T.Struck = 0.f;
		Bursts.push_back({bMissile ? Burst::Kinds::Blast : Burst::Kinds::Spark, At, 0.f});
		Reports.push_back({bMissile ? Did::Blast : Did::Struck, Which, bMissile});
	}

	void Arms::Advance(float Dt, const Hands& Do, bool bFree, const Craft& Me, std::vector<Thing>& Things)
	{
		Reports.clear();
		for (Thing& T : Things)
		{
			T.Struck += Dt;
		}
		Wait = std::max(0.f, Wait - Dt);
		Reload = std::max(0.f, Reload - Dt);

		if (bFree)
		{
			Choose(Do, Me, Things);
		}
		else
		{
			Target = -1;
			Lock = 0.f;
		}

		// ---- Keeping it in the ring
		if (Target >= 0)
		{
			const V3 Gone = Things[static_cast<size_t>(Target)].Now.At - Me.Now.At;
			const bool bIn = Gone.Length() < LockWithin && Dot(Gone.Unit(), Me.Now.X) > std::cos(LockCone * Pi / 180.f);
			const float Was = Lock;
			Lock = Clamp(Lock + (bIn ? Dt / LockFor : -Dt * 1.5f), 0.f, 1.f);
			if (Lock >= 1.f && Was < 1.f)
			{
				Reports.push_back({Did::Locked, Target, true});
			}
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
			const bool bHit = Meets(Was, B.At, Dt, 1.6f, Things, Which, Where);
			if (bHit)
			{
				Land(Which, Damage, Where, false, Things);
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
			const float Going = Ease(M.Going.Length(), Fast, 2.f, Dt);
			// It drops clear of the ship before it turns
			if (M.To >= 0 && M.Age > 0.25f)
			{
				const Thing& T = Things[static_cast<size_t>(M.To)];
				const V3 Gone = T.Now.At - M.Now.At;
				const V3 Want = (Gone + T.Going * Clamp(Gone.Length() / Fast, 0.f, 2.5f)).Unit();
				const float Off = std::acos(Clamp(Dot(Want, M.Now.X), -1.f, 1.f));
				const float May = Turn * Pi / 180.f * Dt;
				M.Now = Facing(M.Now.At, Off <= May ? Want : Lerp(M.Now.X, Want, May / Off), M.Now.Z);
			}
			M.Going = M.Now.X * Going;
			const V3 Was = M.Now.At;
			M.Now.At = M.Now.At + M.Going * Dt;
			M.Puffed += Dt;
			if (M.Puffed > 0.03f)
			{
				M.Puffed = 0.f;
				Smoke.push_back({M.Now.Point({-1.6f, 0.f, 0.f}), 0.f});
			}
			int Which = -1;
			V3 Where;
			const bool bHit = M.Age > 0.15f && Meets(Was, M.Now.At, Dt, Reach, Things, Which, Where);
			if (bHit)
			{
				Land(Which, MissileDamage, Where, true, Things);
			}
			else if (M.Age > 9.f)
			{
				Bursts.push_back({Burst::Kinds::Blast, M.Now.At, 0.f});
			}
			if (bHit || M.Age > 9.f)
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
		if (bFree && Do.bGun && Wait <= 0.f)
		{
			Wait = Every;
			V3 Aim = Me.Now.X;
			if (V3 To; Target >= 0 && Lead(Me, Things[static_cast<size_t>(Target)], To))
			{
				const V3 Way = (To - Me.Now.At).Unit();
				if (Dot(Way, Me.Now.X) > std::cos(Help * Pi / 180.f))
				{
					Aim = Way;
				}
			}
			for (const float Side : {-1.2f, 1.2f})
			{
				// Both guns meet where the target is, or a long way off
				const V3 From = Me.Now.Point({5.6f, Side, 0.f});
				const float Far = Target >= 0 ? std::max(60.f, (Things[static_cast<size_t>(Target)].Now.At - Me.Now.At).Length()) : 1200.f;
				const V3 Way = (Me.Now.At + Aim * Far - From).Unit();
				Bolts.push_back({From, Me.Going + Way * Speed, Lasts});
				++Shots;
			}
			Reports.push_back({Did::Shot});
		}
		if (Do.bMissile && !bHeld && bFree)
		{
			if (Reload <= 0.f)
			{
				Missile M;
				M.Now = Me.Now;
				M.Now.At = Me.Now.Point({2.f, Launched % 2 ? 1.6f : -1.6f, -1.6f});
				M.Going = Me.Going + Me.Now.X * 40.f;
				M.To = bLocked() ? Target : -1;
				Missiles.push_back(M);
				++Launched;
				Reload = ReloadFor;
				Reports.push_back({Did::Launched, M.To, true});
			}
			else
			{
				Reports.push_back({Did::Empty});
			}
		}
		bHeld = Do.bMissile;

		const auto Old = [Dt](auto& List, float Last) {
			for (auto& One : List)
			{
				One.Age += Dt;
			}
			List.erase(std::remove_if(List.begin(), List.end(), [Last](const auto& One) { return One.Age > Last; }), List.end());
		};
		Old(Bursts, 1.2f);
		Old(Smoke, 1.6f);
	}
}
