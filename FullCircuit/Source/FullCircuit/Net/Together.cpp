#include "Net/Together.h"

#include "Career/Career.h"

#include <cctype>
#include <cmath>
#include <cstring>

namespace circuit
{
	namespace
	{
		constexpr float StateEvery = 0.4f;
		constexpr float PingEvery = 0.5f;
		constexpr float KartsEvery = 1.f / 30.f;

		enum class Kind : uint8_t
		{
			State = 1,
			Karts,
			Knock,
			Shove,
			Litter,
			Ping,
			Pong,
			Bye
		};

		class Writer
		{
		public:
			explicit Writer(Kind What)
			{
				Byte('F');
				Byte('C');
				Byte(static_cast<uint8_t>(Together::Version));
				Byte(static_cast<uint8_t>(What));
			}
			void Byte(uint8_t V) { Out.push_back(V); }
			void Whole(int32_t V) { Raw(&V, sizeof V); }
			void Real(float V) { Raw(&V, sizeof V); }
			void Point(const V2& V)
			{
				Real(V.X);
				Real(V.Y);
			}
			/** Something between 0 and 1, roughly. */
			void Share(float V) { Byte(static_cast<uint8_t>(std::lround(Clamp(V, 0.f, 1.f) * 255.f))); }
			/** Something between -Most and Most, to within a thousandth or so. */
			void Near(float V, float Most)
			{
				const int16_t W = static_cast<int16_t>(std::lround(Clamp(V / Most, -1.f, 1.f) * 32000.f));
				Raw(&W, sizeof W);
			}
			void Text(const std::string& V)
			{
				const size_t Many = std::min<size_t>(V.size(), 60);
				Byte(static_cast<uint8_t>(Many));
				Raw(V.data(), Many);
			}
			void Fitted(const Parts& V)
			{
				for (int I = 0; I < Parts::Many; ++I)
				{
					Byte(static_cast<uint8_t>(V[I]));
				}
			}

			Bytes Out;

		private:
			void Raw(const void* From, size_t Many)
			{
				const uint8_t* At = static_cast<const uint8_t*>(From);
				Out.insert(Out.end(), At, At + Many);
			}
		};

		/** Reads the same things back. Past the end, everything is 0 and bGood is false. */
		class Reader
		{
		public:
			explicit Reader(const Bytes& From_) : From(From_) {}

			uint8_t Byte()
			{
				uint8_t V = 0;
				Raw(&V, 1);
				return V;
			}
			int32_t Whole()
			{
				int32_t V = 0;
				Raw(&V, sizeof V);
				return V;
			}
			float Real()
			{
				float V = 0.f;
				Raw(&V, sizeof V);
				if (!std::isfinite(V))
				{
					bGood = false;
					return 0.f;
				}
				return V;
			}
			V2 Point()
			{
				const float X = Real();
				return {X, Real()};
			}
			float Share() { return static_cast<float>(Byte()) / 255.f; }
			float Near(float Most)
			{
				int16_t W = 0;
				Raw(&W, sizeof W);
				return static_cast<float>(W) / 32000.f * Most;
			}
			std::string Text()
			{
				const size_t Many = Byte();
				if (At + Many > From.size())
				{
					bGood = false;
					return {};
				}
				const std::string V(From.begin() + static_cast<std::ptrdiff_t>(At), From.begin() + static_cast<std::ptrdiff_t>(At + Many));
				At += Many;
				return V;
			}
			Parts Fitted()
			{
				Parts V;
				for (int I = 0; I < Parts::Many; ++I)
				{
					V[I] = Byte();
				}
				return V;
			}

			bool bGood = true;

		private:
			void Raw(void* To, size_t Many)
			{
				if (At + Many > From.size())
				{
					bGood = false;
					return;
				}
				std::memcpy(To, From.data() + At, Many);
				At += Many;
			}

			const Bytes& From;
			size_t At = 0;
		};
	}

	Together::Together(const Tuning& Tune_, Wire& Line_, bool bHost_, const std::string& Name) : bHost(bHost_), Tune(Tune_), Line(Line_)
	{
		Mine.Name = Name.empty() ? std::string(bHost ? "Host" : "Guest") : Name;
		Refit();
	}

	// ---- The room --------------------------------------------------------------------------

	int Together::Money(int Class, int Budget) const
	{
		// From nothing at all to every part there is in the class, in round figures
		if (Budget <= 0)
		{
			return 0;
		}
		const Shop Prices(Tune);
		const League In = League::Read(Tune, Class);
		int All = 0;
		for (int I = 0; I < Parts::Many; ++I)
		{
			for (int T = In.Low + 1; T <= In.High; ++T)
			{
				All += Prices.Price(I, T);
			}
		}
		if (Budget >= RoomRules::Budgets - 1)
		{
			return All;
		}
		const float Part = static_cast<float>(All) * static_cast<float>(Budget) / static_cast<float>(RoomRules::Budgets - 1);
		const float Round = Part > 5000.f ? 500.f : Part > 1000.f ? 100.f : 50.f;
		return static_cast<int>(std::lround(Part / Round) * std::lround(Round));
	}

	int Together::Spent(const Parts& On) const
	{
		const Shop Prices(Tune);
		const League In = League::Read(Tune, Now.Class);
		int All = 0;
		for (int I = 0; I < Parts::Many; ++I)
		{
			for (int T = In.Low + 1; T <= On[I]; ++T)
			{
				All += Prices.Price(I, T);
			}
		}
		return All;
	}

	bool Together::Fit(int Part, int By)
	{
		const League In = League::Read(Tune, Now.Class);
		Parts After = Mine.Fitted;
		After[Part] += By;
		if (Mine.bReady || After[Part] < In.Low || After[Part] > In.High || (By > 0 && Spent(After) > Money()))
		{
			return false;
		}
		Mine.Fitted = After;
		Due = 0.f;
		return true;
	}

	void Together::Refit()
	{
		Mine.Fitted = Parts::All(League::Read(Tune, Now.Class).Low);
	}

	void Together::Pick(const RoomRules& New)
	{
		if (!bHost || New == Now)
		{
			return;
		}
		const bool bAfresh = New.Class != Now.Class;
		Now = New;
		if (bAfresh || Spent(Mine.Fitted) > Money())
		{
			Refit();
		}
		// It may not be what somebody said yes to.
		Mine.bReady = Theirs.bReady = false;
		Due = 0.f;
	}

	void Together::SayReady(bool bReady)
	{
		Mine.bReady = bReady;
		Due = 0.f;
	}

	void Together::Leave()
	{
		Line.Send(Writer(Kind::Bye).Out, true);
		bGone = true;
	}

	LineUp Together::Grid() const
	{
		LineUp Who;
		const Racer& Host = bHost ? Mine : Theirs;
		const Racer& Guest = bHost ? Theirs : Mine;
		const auto Colour = [this](const std::string& Key) {
			const std::vector<float> C = Tune.Numbers("Race", "Colours", Key);
			return C.size() == 3 ? V3{C[0] / 255.f, C[1] / 255.f, C[2] / 255.f} : V3{1.f, 1.f, 1.f};
		};
		const auto Shorter = [](const std::string& Name) {
			std::string S;
			for (const char C : Name)
			{
				if (S.size() < 3 && std::isalnum(static_cast<unsigned char>(C)))
				{
					S += static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
				}
			}
			return S.empty() ? std::string("P") : S;
		};
		const LineUp::Look One{Host.Name, Shorter(Host.Name), Colour("Body1"), Colour("Wing1")};
		const LineUp::Look Two{Guest.Name, Shorter(Guest.Name), Colour("Body2"), Colour("Wing2")};
		Who.Looks = bHost ? std::vector<LineUp::Look>{One, Two} : std::vector<LineUp::Look>{Two, One};
		// The computer's karts are as good as the two of yours are between them.
		int Sum = 0;
		for (int I = 0; I < Parts::Many; ++I)
		{
			Sum += Host.Fitted[I] + Guest.Fitted[I];
		}
		const int Same = static_cast<int>(std::lround(static_cast<float>(Sum) / static_cast<float>(2 * Parts::Many)));
		Who.Fitted = {Mine.Fitted, Theirs.Fitted, Parts::All(Same)};
		Who.Far = {1};
		Who.Many = 2 + std::max(0, Now.Rivals);
		if (!bHost)
		{
			for (int I = 2; I < Who.Many; ++I)
			{
				Who.Far.push_back(I);
			}
		}
		// The two of you start next to each other at the back, and take turns to be in front.
		for (int I = Who.Many - 1; I > 1; --I)
		{
			Who.Start.push_back(I);
		}
		const bool bHostFirst = Number % 2 == 1;
		Who.Start.push_back(bHostFirst == bHost ? 0 : 1);
		Who.Start.push_back(bHostFirst == bHost ? 1 : 0);
		Who.Box = bHost ? 0 : 1;
		return Who;
	}

	// ---- Keeping up with each other -----------------------------------------------------------

	void Together::Tick(float Seconds)
	{
		Time += Seconds;
		Silence += Seconds;
		Bytes What;
		while (Line.Next(What))
		{
			Read(What);
		}
		if (bGone)
		{
			return;
		}
		if (Silence > GivesUp)
		{
			bGone = true;
			return;
		}
		// Off you go
		if (bHost && Mine.bReady && Theirs.bReady)
		{
			++Number;
			Mine.bReady = Theirs.bReady = false;
			Due = 0.f;
		}
		Due -= Seconds;
		if (Due <= 0.f)
		{
			Due = StateEvery;
			SendState();
		}
		PingDue -= Seconds;
		if (PingDue <= 0.f)
		{
			PingDue = PingEvery;
			Writer Out(Kind::Ping);
			Out.Real(Time);
			Line.Send(Out.Out, false);
		}
	}

	void Together::SendState()
	{
		Writer Out(Kind::State);
		Out.Byte(bHost ? 1 : 0);
		Out.Text(Mine.Name);
		Out.Fitted(Mine.Fitted);
		Out.Whole(Number);
		// Ready for the one after this, so that an old message cannot start the next one.
		Out.Whole(Mine.bReady ? Number + 1 : 0);
		Out.Whole(Mine.On);
		Out.Byte(static_cast<uint8_t>(Mine.Won));
		if (bHost)
		{
			Out.Byte(static_cast<uint8_t>(Now.Class));
			Out.Byte(static_cast<uint8_t>(Now.Budget));
			Out.Byte(static_cast<uint8_t>(Now.Circuit));
			Out.Byte(static_cast<uint8_t>(Now.Laps));
			Out.Byte(static_cast<uint8_t>(Now.Level));
			Out.Byte(static_cast<uint8_t>(Now.Rivals));
		}
		else
		{
			// Which class and how much money that was for
			Out.Byte(static_cast<uint8_t>(Now.Class));
			Out.Byte(static_cast<uint8_t>(Now.Budget));
		}
		Line.Send(Out.Out, true);
	}

	void Together::Read(const Bytes& What)
	{
		Reader In(What);
		if (In.Byte() != 'F' || In.Byte() != 'C')
		{
			return;
		}
		Silence = 0.f;
		if (In.Byte() != Version)
		{
			bOtherVersion = true;
			return;
		}
		switch (static_cast<Kind>(In.Byte()))
		{
		case Kind::State:
		{
			const bool bFromHost = In.Byte() == 1;
			if (bFromHost == bHost)
			{
				return;
			}
			Racer They = Theirs;
			They.Name = In.Text();
			They.Fitted = In.Fitted();
			const int Which = In.Whole();
			const int ReadyFor = In.Whole();
			They.On = In.Whole();
			They.Won = In.Byte();
			RoomRules Picked = Now;
			Picked.Class = In.Byte();
			Picked.Budget = In.Byte();
			if (bFromHost)
			{
				Picked.Circuit = In.Byte();
				Picked.Laps = In.Byte();
				Picked.Level = In.Byte();
				Picked.Rivals = In.Byte();
			}
			const League Allowed = League::Read(Tune, std::clamp(Picked.Class, 0, League::Many - 1));
			for (int I = 0; I < Parts::Many; ++I)
			{
				In.bGood = In.bGood && They.Fitted[I] >= Allowed.Low && They.Fitted[I] <= Allowed.High;
			}
			if (!In.bGood || Picked.Class >= League::Many || Picked.Budget >= RoomRules::Budgets || Picked.Laps < 1 || Picked.Rivals > 10)
			{
				return;
			}
			bMet = true;
			if (bFromHost)
			{
				if (!(Picked == Now))
				{
					const bool bAfresh = Picked.Class != Now.Class;
					Now = Picked;
					Mine.bReady = false;
					if (bAfresh || Spent(Mine.Fitted) > Money())
					{
						Refit();
					}
					Due = 0.f;
				}
				if (Which > Number)
				{
					Number = Which;
					Mine.bReady = false;
				}
				They.bReady = ReadyFor == Number + 1;
			}
			else
			{
				// Yes to what is picked now, and not to what was picked before
				They.bReady = ReadyFor == Number + 1 && Picked == Now && Spent(They.Fitted) <= Money();
			}
			Theirs = They;
			break;
		}
		case Kind::Karts:
		case Kind::Knock:
		case Kind::Shove:
		case Kind::Litter:
			if (Waiting.size() < 400)
			{
				Waiting.push_back(What);
			}
			break;
		case Kind::Ping:
		{
			Writer Out(Kind::Pong);
			Out.Real(In.Real());
			Line.Send(Out.Out, false);
			break;
		}
		case Kind::Pong:
		{
			const float Took = Time - In.Real();
			if (In.bGood && Took >= 0.f && Took < 5.f)
			{
				Lag = Lag <= 0.f ? Took : Mix(Lag, Took, 0.25f);
			}
			break;
		}
		case Kind::Bye: bGone = true; break;
		default: break;
		}
	}

	// ---- In a race ------------------------------------------------------------------------------

	void Together::Tell(Race& In, float Seconds)
	{
		for (const Race::Knock& One : In.Knocks)
		{
			Writer Out(Kind::Knock);
			Out.Whole(Number);
			Out.Real(One.S);
			Out.Real(One.D);
			Out.Real(One.Speed);
			Out.Real(One.Heavy);
			Line.Send(Out.Out, true);
		}
		In.Knocks.clear();
		for (const Race::Shove& One : In.Shoves)
		{
			Writer Out(Kind::Shove);
			Out.Whole(Number);
			Out.Byte(static_cast<uint8_t>(One.Who));
			Out.Point(One.Local);
			Out.Point(One.Impulse);
			Out.Real(One.In);
			Line.Send(Out.Out, true);
		}
		In.Shoves.clear();
		for (const Litter& One : In.Fallen)
		{
			Writer Out(Kind::Litter);
			Out.Whole(Number);
			Out.Byte(static_cast<uint8_t>(One.Of));
			Out.Byte(static_cast<uint8_t>(One.Which));
			Out.Point(One.At);
			Out.Point(One.Going);
			Out.Real(One.Rise);
			Out.Real(One.Yaw);
			Out.Real(One.Spin);
			Line.Send(Out.Out, true);
		}
		In.Fallen.clear();
		KartsDue -= Seconds;
		if (KartsDue > 0.f || bGone)
		{
			return;
		}
		KartsDue = std::max(KartsDue + KartsEvery, 0.f);
		Writer Out(Kind::Karts);
		Out.Whole(Number);
		const Timing When = In.When();
		Out.Real(When.Clock);
		Out.Byte(static_cast<uint8_t>(When.Now));
		Out.Byte(static_cast<uint8_t>(When.Lights));
		Out.Real(When.Wait);
		int Many = 0;
		for (int I = 0; I < static_cast<int>(In.Cars.size()); ++I)
		{
			Many += IsMine(I) ? 1 : 0;
		}
		Out.Byte(static_cast<uint8_t>(Many));
		for (int I = 0; I < static_cast<int>(In.Cars.size()); ++I)
		{
			if (!IsMine(I))
			{
				continue;
			}
			const Entrant& E = In.Cars[static_cast<size_t>(I)];
			const Car& C = E.Machine;
			Out.Byte(static_cast<uint8_t>(I));
			Out.Point(C.Where);
			Out.Near(C.Going.X, 100.f);
			Out.Near(C.Going.Y, 100.f);
			Out.Near(Wrap(C.Yaw), 3.2f);
			Out.Near(C.YawRate, 12.f);
			Out.Real(E.Gone);
			Out.Near(C.At.S, 1200.f);
			Out.Near(C.Steered, 1.f);
			Out.Near(C.Revs, 32000.f);
			Out.Near(C.Roll, 0.6f);
			Out.Near(C.Pitch, 0.6f);
			Out.Near(C.Heave, 0.5f);
			Out.Share(C.Gas);
			Out.Share(C.Braking);
			Out.Share(C.Loose);
			Out.Byte(static_cast<uint8_t>(C.Gear));
			Out.Byte(static_cast<uint8_t>((C.bReverse ? 1 : 0) | (E.PitLeft > 0.f ? 2 : 0)));
			for (const float One : C.Damage)
			{
				Out.Share(One);
			}
			for (const Wheel& W : C.Wheels)
			{
				Out.Share(W.Wear);
				Out.Share(W.Slip * 0.25f);
			}
			Out.Byte(static_cast<uint8_t>(E.Lap));
			Out.Byte(static_cast<uint8_t>(E.Stops));
			Out.Real(E.LapStart);
			Out.Real(E.LastLap);
			Out.Real(E.BestLap);
			Out.Real(E.FinishTime);
			Out.Real(E.PitLeft);
			Out.Real(E.PitLong);
		}
		Line.Send(Out.Out, false);
	}

	void Together::Hear(Race& Race_)
	{
		std::vector<Bytes> All;
		All.swap(Waiting);
		for (const Bytes& What : All)
		{
			Reader In(What);
			In.Byte();
			In.Byte();
			In.Byte();
			const Kind Which = static_cast<Kind>(In.Byte());
			if (In.Whole() != Number)
			{
				continue;
			}
			if (Which == Kind::Knock)
			{
				const float S = In.Real();
				const float D = In.Real();
				const float Speed = In.Real();
				const float Heavy = In.Real();
				if (In.bGood && S >= 0.f && S <= Race_.On().Lap())
				{
					Race_.Walls.Hit(S, D, Speed, Heavy);
				}
				continue;
			}
			if (Which == Kind::Shove)
			{
				Race::Shove One;
				One.Who = Swap(In.Byte());
				One.Local = In.Point();
				One.Impulse = In.Point();
				One.In = In.Real();
				if (In.bGood)
				{
					Race_.HeardShove(One);
				}
				continue;
			}
			if (Which == Kind::Litter)
			{
				Litter One;
				One.Of = Swap(In.Byte());
				One.Which = In.Byte();
				One.At = In.Point();
				One.Going = In.Point();
				One.Rise = Clamp(In.Real(), 0.f, 6.f);
				One.Yaw = In.Real();
				One.Spin = Clamp(In.Real(), -20.f, 20.f);
				One.Up = 0.25f;
				One.Hidden = 0.9f;
				if (In.bGood && std::fabs(One.At.X) < 400.f && std::fabs(One.At.Y) < 400.f && One.Going.Length() < 80.f)
				{
					Race_.HeardLitter(One);
				}
				continue;
			}
			Timing When;
			When.Clock = In.Real();
			When.Now = static_cast<Stage>(std::min<uint8_t>(In.Byte(), 2));
			When.Lights = In.Byte();
			When.Wait = In.Real();
			if (!In.bGood)
			{
				continue;
			}
			if (!bHost)
			{
				Race_.Keep(When, Lag * 0.5f);
			}
			// One that was overtaken on the way is of no use.
			const bool bOld = When.Now == Stage::Racing && When.Clock < LastKarts && LastKarts - When.Clock < 5.f;
			if (bOld)
			{
				continue;
			}
			LastKarts = When.Clock;
			const int Many = In.Byte();
			for (int K = 0; K < Many; ++K)
			{
				const int Who = Swap(In.Byte());
				Word R;
				R.Where = In.Point();
				R.Going.X = In.Near(100.f);
				R.Going.Y = In.Near(100.f);
				R.Yaw = In.Near(3.2f);
				R.YawRate = In.Near(12.f);
				R.Gone = In.Real();
				R.S = In.Near(1200.f);
				R.Steered = In.Near(1.f);
				R.Revs = In.Near(32000.f);
				R.Roll = In.Near(0.6f);
				R.Pitch = In.Near(0.6f);
				R.Heave = In.Near(0.5f);
				R.Gas = In.Share();
				R.Braking = In.Share();
				R.Loose = In.Share();
				R.Gear = In.Byte();
				R.bReverse = (In.Byte() & 1) != 0;
				for (float& One : R.Damage)
				{
					One = In.Share();
				}
				for (size_t I = 0; I < 4; ++I)
				{
					R.Wear[I] = In.Share();
					R.Slip[I] = In.Share() * 4.f;
				}
				R.Lap = In.Byte();
				R.Stops = In.Byte();
				R.LapStart = In.Real();
				R.LastLap = In.Real();
				R.BestLap = In.Real();
				R.FinishTime = In.Real();
				R.PitLeft = In.Real();
				R.PitLong = In.Real();
				if (!In.bGood || std::fabs(R.Where.X) > 400.f || std::fabs(R.Where.Y) > 400.f)
				{
					break;
				}
				const float Age = When.Now == Stage::Racing ? Clamp(Race_.Clock - When.Clock, 0.f, 0.4f) : 0.f;
				Race_.Heard(Who, R, Age);
			}
		}
	}
}
