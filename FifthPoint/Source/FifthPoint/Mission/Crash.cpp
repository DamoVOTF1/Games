// Ships running into each other: who touches what, what it does to both of them, and what becomes of whoever does not survive it.
#include "Mission/Mission.h"

#include <algorithm>

namespace fp
{
	namespace
	{
		/** Which way a ship turns when something pushes at a place on it. Round is radians a second, about an axis in the world. */
		V3 AsSpin(const Place& Ship, const V3& Round)
		{
			const V3 Nose = fp::Cross(Round, Ship.X), Wing = Cross(Round, Ship.Y);
			return {Dot(Nose, Ship.Y), Dot(Nose, Ship.Z), -Dot(Wing, Ship.Z)};
		}

		V3 Capped(const V3& A, float Most)
		{
			return {Clamp(A.X, -Most, Most), Clamp(A.Y, -Most, Most), Clamp(A.Z, -Most, Most)};
		}
	}

	bool Mission::Flying(const Thing& T)
	{
		switch (T.Does)
		{
		case Thing::Ways::Wing:
		case Thing::Ways::Lead: return !T.bStall;
		case Thing::Ways::Post:
		case Thing::Ways::Torpedo:
		case Thing::Ways::Bomber: return true;
		case Thing::Ways::Ferry: return T.Stage == Thing::Trip::With || T.Stage == Thing::Trip::Going;
		default: return false;
		}
	}

	bool Mission::CanTouch(const Thing& T)
	{
		// Not in a bay, and not on the way in or out of one: deck control has those
		const bool bIndoors = T.Does == Thing::Ways::Parked || T.bStall || (T.Does == Thing::Ways::Ferry && !Flying(T));
		return T.bHere && !T.bDead && (T.Solid || !bIndoors);
	}

	Handling Mission::Limp(const Handling& Is, const Damage& State)
	{
		const float E = State.Of(Device::Engines);
		Handling Out = Is;
		Out.Cruise *= 0.35f + 0.65f * E;
		Out.Burn *= 0.35f + 0.65f * E;
		Out.Gain *= 0.4f + 0.6f * E;
		Out.BurnGain *= 0.4f + 0.6f * E;
		// The small jets have tanks of their own, and get by
		Out.TurnRate *= 0.6f + 0.4f * E;
		Out.PitchRate *= 0.6f + 0.4f * E;
		Out.RollRate *= 0.6f + 0.4f * E;
		Out.Jets *= 0.6f + 0.4f * E;
		return Out;
	}

	void Mission::Shift(Thing& T, float Dt)
	{
		// Whatever follows a line has been knocked off it, and comes back to it if there is still somebody flying it
		if (!T.bShoved || T.bDead)
		{
			return;
		}
		const bool bCan = T.SinceHit > 1.5f && T.State.Works_(Device::Engines, Rules_);
		const bool bHeavy = T.Mass > 200.f;
		if (bCan || bHeavy)
		{
			// Hard enough to stop it drifting, and then gently home
			T.Shoving = T.Shoving + Capped(T.Shoved * -0.12f - T.Shoving * 0.8f, 9.f) * Dt;
			T.Tumbling = T.Tumbling + Capped(T.Tumbled * -0.9f - T.Tumbling * 1.8f, 1.2f) * Dt;
		}
		T.Shoved = T.Shoved + T.Shoving * Dt;
		T.Tumbled = T.Tumbled + T.Tumbling * Dt;
		T.Going = T.Does == Thing::Ways::Still ? T.Shoving : T.Going + T.Shoving;
		if (T.Does == Thing::Ways::Drift || T.Does == Thing::Ways::Still)
		{
			// These go on from wherever they are
			T.Now.At = T.Now.At + T.Shoving * Dt;
			T.Now = Turned(T.Now, T.Tumbling.X * Dt, T.Tumbling.Y * Dt, T.Tumbling.Z * Dt);
			T.Shoved = T.Tumbled = {};
			T.Clean = T.Now;
		}
		else
		{
			T.Now.At = T.Now.At + T.Shoved;
			T.Now = Turned(T.Now, T.Tumbled.X, T.Tumbled.Y, T.Tumbled.Z);
		}
		if (T.SinceHit > 3.f && T.Shoved.Length() < 0.1f && T.Shoving.Length() < 0.05f && T.Tumbled.Length() < 0.01f && T.Tumbling.Length() < 0.01f)
		{
			T.bShoved = false;
			T.Shoved = T.Shoving = T.Tumbled = T.Tumbling = {};
		}
	}

	void Mission::Touching(float Dt)
	{
		struct Body
		{
			int Who;
			Place* Now;
			V3 Going;
			const std::vector<Ball>* Balls;
			float Mass, Around;
			bool bFree;
		};
		std::vector<Body> Small;
		const bool bMine = Dock <= 0.f && Cross >= Gate::Out && !bAboard && Dead < 0.f;
		if (bMine)
		{
			Small.push_back({-1, &Me.Now, Me.Going, &MyBalls, MyMass, MyAround, true});
		}
		for (int I = 0; I < static_cast<int>(Things.size()); ++I)
		{
			Thing& T = Things[static_cast<size_t>(I)];
			if (!T.Balls.empty() && CanTouch(T))
			{
				Small.push_back({I, &T.Now, T.Going, &T.Balls, T.Mass, T.Around, Flying(T)});
			}
		}
		const auto Left_ = [&](const Body& B) { return B.Who == -1 ? Dead < 0.f : !Things[static_cast<size_t>(B.Who)].bDead; };

		// ---- Something small against something big
		for (Body& A : Small)
		{
			// The wing keeps itself off hulls: see Fly. What gets knocked into one is another matter
			if (A.Who != -1 && !(A.bFree && Things[static_cast<size_t>(A.Who)].SinceHit < 6.f) && !(!A.bFree && Things[static_cast<size_t>(A.Who)].bShoved))
			{
				continue;
			}
			for (int I = 0; I < static_cast<int>(Things.size()) && Left_(A); ++I)
			{
				Thing& Big = Things[static_cast<size_t>(I)];
				if (!Big.Solid || !CanTouch(Big) || (Big.Now.At - A.Now->At).Length() > Big.Long + A.Around)
				{
					continue;
				}
				const V3 Rel = A.Going - Big.Going;
				const int Cuts = Within(static_cast<int>(Rel.Length() * Dt / 2.f) + 1, 1, 10);
				const V3 End = A.Now->At;
				for (int K = 1; K <= Cuts; ++K)
				{
					Place At = *A.Now;
					At.At = End - Rel * (Dt * (1.f - static_cast<float>(K) / static_cast<float>(Cuts)));
					Walls::Touch Worst;
					V3 Where;
					for (const Ball& B : *A.Balls)
					{
						const V3 Middle = At.Point(B.At);
						const Walls::Touch Hit = Big.Solid->Meet(Big.Now.Inside(Middle), B.Size);
						if (Hit.bHit && Hit.Deep > Worst.Deep)
						{
							Worst = Hit;
							Where = Middle - Big.Now.Way(Hit.Out) * B.Size;
						}
					}
					if (Worst.bHit)
					{
						const V3 Out = Big.Now.Way(Worst.Out);
						A.Now->At = At.At + Out * (Worst.Deep + 0.02f);
						Knock(A.Who, I, Out, Where);
						A.Going = A.Who == -1 ? Me.Going : Things[static_cast<size_t>(A.Who)].Going;
						break;
					}
				}
			}
		}

		// ---- And two of the small ones
		for (size_t I = 0; I < Small.size(); ++I)
		{
			for (size_t J = I + 1; J < Small.size(); ++J)
			{
				Body& A = Small[I];
				Body& B = Small[J];
				if ((!A.bFree && !B.bFree) || !Left_(A) || !Left_(B))
				{
					continue;
				}
				const V3 Rel = A.Going - B.Going, Gone_ = A.Now->At - B.Now->At;
				const float Goes = Rel.Length() * Dt;
				if (Gone_.Length() > A.Around + B.Around + Goes)
				{
					continue;
				}
				const int Cuts = Within(static_cast<int>(Goes / 1.2f) + 1, 1, 16);
				for (int K = 1; K <= Cuts; ++K)
				{
					// Where the first one was, as the second one sees it
					const V3 Back = Rel * (-Dt * (1.f - static_cast<float>(K) / static_cast<float>(Cuts)));
					float Deep = 0.f;
					V3 Out, Where;
					for (const Ball& P : *A.Balls)
					{
						const V3 Pa = A.Now->Point(P.At) + Back;
						if ((Pa - B.Now->At).Length() > B.Around + P.Size)
						{
							continue;
						}
						for (const Ball& Q : *B.Balls)
						{
							const V3 Between = Pa - B.Now->Point(Q.At);
							const float In = P.Size + Q.Size - Between.Length();
							if (In > Deep)
							{
								Deep = In;
								Out = Between.Length() > 0.01f ? Between.Unit() : Gone_.Unit();
								Where = Pa - Out * P.Size;
							}
						}
					}
					if (Deep > 0.f)
					{
						// Apart again, and the heavier one moves less
						const float Share_ = B.Mass / (A.Mass + B.Mass);
						A.Now->At = A.Now->At + Back + Out * ((Deep + 0.02f) * Share_);
						B.Now->At = B.Now->At - Out * ((Deep + 0.02f) * (1.f - Share_));
						Knock(A.Who, B.Who, Out, Where);
						A.Going = A.Who == -1 ? Me.Going : Things[static_cast<size_t>(A.Who)].Going;
						B.Going = Things[static_cast<size_t>(B.Who)].Going;
						break;
					}
				}
			}
		}
	}

	void Mission::Knock(int One, int Other, const V3& Out, const V3& Where)
	{
		// Out is away from Other. One is always small
		const auto ThingOf = [&](int I) -> Thing& { return Things[static_cast<size_t>(I)]; };
		const V3 GoingA = One == -1 ? Me.Going : ThingOf(One).Going, GoingB = ThingOf(Other).Going;
		const float Ma = One == -1 ? MyMass : ThingOf(One).Mass, Mb = ThingOf(Other).Mass;
		const V3 Rel = GoingA - GoingB;
		const float Into = -Dot(Rel, Out);
		if (Into <= 0.f)
		{
			return;
		}
		const float Both = 1.f / (1.f / Ma + 1.f / Mb);
		const V3 Along = Rel + Out * Into;
		const float Push = (1.f + Rules_.Bounce) * Into * Both;
		const float Hold_ = std::min(Rules_.Drag * Push, Along.Length() * Both);
		const V3 Blow_ = Out * Push - (Along.Length() > 0.01f ? Along.Unit() * Hold_ : V3{});
		const bool bSmall = !ThingOf(Other).Balls.empty();

		const auto Give = [&](int Who, const V3& Impulse) {
			const float Mass_ = Who == -1 ? MyMass : ThingOf(Who).Mass;
			const float Size_ = (Who == -1 ? MyAround : ThingOf(Who).Around) * 0.62f;
			const Place& Now_ = Who == -1 ? Me.Now : ThingOf(Who).Now;
			const V3 Thrown_ = Impulse * (1.f / Mass_);
			const V3 Round = fp::Cross(Where - Now_.At, Impulse) * (0.6f / (Mass_ * Size_ * Size_));
			const V3 Spin = Capped(AsSpin(Now_, Round), 3.2f);
			if (Who == -1)
			{
				Me.Going = Me.Going + Thrown_;
				Me.Spin = Capped(Me.Spin + Spin, 3.6f);
				Reeling = Clamp(std::max(Reeling, (Thrown_.Length() - 2.f) / 11.f), 0.f, 1.6f);
			}
			else
			{
				Thing& T = ThingOf(Who);
				if (T.Balls.empty())
				{
					return 0.f; // thousands of tonnes. It feels nothing
				}
				T.SinceHit = 0.f;
				if (Flying(T))
				{
					T.Going = T.Going + Thrown_;
					T.Spin = Capped(T.Spin + Spin, 3.6f);
				}
				else
				{
					T.bShoved = true;
					T.Shoving = T.Shoving + Thrown_;
					T.Tumbling = Capped(T.Tumbling + Spin, 3.f);
				}
			}
			return Rules_.Blow(Thrown_.Length(), bSmall);
		};
		const float OnA = Give(One, Blow_), OnB = Give(Other, -Blow_);
		if (Into < Rules_.Least)
		{
			return;
		}
		Burst Spark;
		Spark.Kind = Burst::Kinds::Scrape;
		Spark.At = Where;
		Spark.Size = Clamp(0.5f + Into / 30.f, 0.5f, 3.f);
		if (SinceSpark > 0.05f || One != -1)
		{
			Guns.Bursts.push_back(Spark);
			SinceSpark = 0.f;
		}
		const std::string Her = ThingOf(Other).Name;
		if (One == -1 && Into > 5.f && SinceScrape > 0.6f)
		{
			++Scrapes;
			SinceScrape = 0.f;
			Events.push_back({Happening::Scraped, Other, Into});
		}
		// The other one first, so that it is known who did it before the player is gone
		if (bSmall)
		{
			Harm(Other, OnB, Where, One, Into);
		}
		Harm(One, OnA, Where, Other, Into);
	}

	void Mission::Harm(int Who, float Much, const V3& Where, int By, float Speed)
	{
		Damage& State = Who == -1 ? MyState : Things[static_cast<size_t>(Who)].State;
		const Place& Ship = Who == -1 ? Me.Now : Things[static_cast<size_t>(Who)].Now;
		if (Much <= 0.004f || State.bGone() || (Who == -1 && Dead >= 0.f))
		{
			return;
		}
		bool bWorked[DeviceCount];
		for (int I = 0; I < DeviceCount; ++I)
		{
			bWorked[I] = State.Works_(static_cast<Device>(I), Rules_);
		}
		State.Take(Much, PartOf(Ship, Where), Rules_, Dice);
		if (State.bGone())
		{
			Kill(Who, By, Speed);
			return;
		}
		if (Who != -1)
		{
			if (By == -1 && Much > 0.05f)
			{
				Remark(SayFriend);
			}
			return;
		}
		Events.push_back({Happening::Damaged, By, Much});
		for (int I = 0; I < DeviceCount; ++I)
		{
			if (bWorked[I] && !State.Works_(static_cast<Device>(I), Rules_))
			{
				Events.push_back({Happening::DeviceDown, I});
			}
		}
		if (Much > 0.05f)
		{
			Remark(SayHit);
		}
	}

	void Mission::Remark(const std::vector<int>& Which)
	{
		// Once for each bang, and not over somebody else
		if (!Which.empty() && Dead < 0.f && !bFailed && SinceRemark > 8.f)
		{
			Queue.insert(Queue.begin(), Which[static_cast<size_t>(Remarks++) % Which.size()]);
			Gap = std::min(Gap, 0.3f);
			SinceRemark = 0.f;
		}
	}

	void Mission::Kill(int Who, int By, float Speed)
	{
		const Place Ship = Who == -1 ? Me.Now : Things[static_cast<size_t>(Who)].Now;
		const V3 Going = Who == -1 ? Me.Going : Things[static_cast<size_t>(Who)].Going;
		const float Size_ = Who == -1 ? MyAround : Things[static_cast<size_t>(Who)].Around;
		Burst Bang;
		Bang.Kind = Burst::Kinds::Wreck;
		Bang.At = Ship.At;
		Bang.Size = Clamp(Size_ / 6.5f, 0.6f, 3.f);
		Bang.Going = Going * 0.6f;
		Guns.Bursts.push_back(Bang);
		// What is left of it goes on the way it was going, and outwards
		for (int I = 0; I < 12; ++I)
		{
			Scrap S;
			const V3 Way = Dice.Way();
			S.Now = Facing(Ship.Point(Way * (Size_ * 0.45f)), Dice.Way(), Dice.Way());
			S.Going = Going * Dice.In(0.55f, 0.95f) + Way * Dice.In(4.f, 26.f);
			S.Spin = Dice.Way() * Dice.In(0.5f, 4.f);
			S.Size = Size_ * Dice.In(0.10f, 0.34f);
			Scraps.push_back(S);
		}
		if (Scraps.size() > 48)
		{
			Scraps.erase(Scraps.begin(), Scraps.begin() + static_cast<std::ptrdiff_t>(Scraps.size() - 48));
		}
		Events.push_back({Happening::Destroyed, Who, Speed});
		if (Who == -1)
		{
			Dead = 0.f;
			DeadSpeed = Speed;
			DeadBy = By >= 0 ? Things[static_cast<size_t>(By)].Name : std::string();
			bOut = true;
			bHeld = bMatched = false;
			Me.Hold = -1.f;
			Me.bBurning = false;
			Strayed = 0;
			Queue = SayDown;
			StandDown();
			if (Saying >= 0)
			{
				Events.push_back({Happening::Quiet, Saying});
				Saying = -1;
			}
			Gap = 1.2f;
			return;
		}
		Thing& T = Things[static_cast<size_t>(Who)];
		T.bDead = true;
		T.bHere = false;
		T.bMark = false;
		if (T.Does == Thing::Ways::Torpedo)
		{
			// Whoever rams one has stopped it
			T.Hits = T.Need;
			T.bOut = true;
			MyKills += By == -1 ? 1 : 0;
			StoppedByWing += By >= 0 ? 1 : 0;
			return;
		}
		T.bOut = true;
		if ((By == -1 && (T.Team != 2 || bHarmless())) || Who == Chief || T.Does == Thing::Ways::Ferry)
		{
			Fail(T.Name, By == -1);
		}
	}

	void Mission::StandDown()
	{
		// It was only an exercise, and it is over. Whoever fired them can switch them off
		for (Thing& T : Things)
		{
			T.bMark = false;
			if (T.Does == Thing::Ways::Torpedo && T.bHere)
			{
				T.bHere = false;
				T.bOut = true;
			}
		}
		Coming = 0;
	}

	void Mission::Fail(const std::string& Who, bool bMyFault)
	{
		if (bFailed || Dead >= 0.f)
		{
			return;
		}
		bFailed = true;
		bMine_ = bMyFault;
		LostName = Who;
		FailFor = 0.f;
		bHeld = false;
		StandDown();
		Queue = SayFail;
		Gap = std::min(Gap, 0.5f);
		Events.push_back({Happening::Failed});
	}

	void Mission::Repair(float Dt)
	{
		SinceRemark += Dt;
		SinceSpark += Dt;
		for (Thing& T : Things)
		{
			T.SinceHit += Dt;
			if (T.State.bHurt() && !T.bDead)
			{
				T.State.Mend(Dt, Rules_);
			}
		}
		for (Scrap& S : Scraps)
		{
			S.Age += Dt;
			S.Now.At = S.Now.At + S.Going * Dt;
			S.Now = Turned(S.Now, S.Spin.X * Dt, S.Spin.Y * Dt, S.Spin.Z * Dt);
		}
		Scraps.erase(std::remove_if(Scraps.begin(), Scraps.end(), [](const Scrap& S) { return S.Age > 45.f; }), Scraps.end());
		if (Dead >= 0.f)
		{
			Dead += Dt;
			Me.Now.At = Me.Now.At + Me.Going * (0.6f * Dt);
			bOver = bOver || Dead > 7.f;
			return;
		}
		if (bFailed)
		{
			FailFor += Dt;
			bOver = bOver || (FailFor > 3.f && Saying < 0 && Queue.empty()) || FailFor > 14.f;
		}
		// Deck control looks after whoever is in the bay
		const Damage::News News = MyState.Mend(Dt, Rules_);
		if (News.Alive >= 0)
		{
			Events.push_back({Happening::DeviceUp, News.Alive});
		}
		if (News.Whole >= 0)
		{
			Events.push_back({Happening::DeviceWhole, News.Whole});
		}
		if (News.bAll)
		{
			Events.push_back({Happening::AllWhole});
			Remark(SayFixed);
		}
		if (MyState.Air <= 0.f && Dock <= 0.f)
		{
			bNoAir = true;
			Kill(-1, -2, 0.f);
		}
	}
}
