#include "Net/Together.h"

#include "Career/Career.h"

#include <algorithm>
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
			State = 1, // what somebody has to say about themselves
			Room, // and what the host says about everybody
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
			void Number(uint64_t V) { Raw(&V, sizeof V); }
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
			uint64_t Number()
			{
				uint64_t V = 0;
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

	Together::Together(const Tuning& Tune_, Wire& Line_, const std::string& Name) : Tune(Tune_), Line(Line_), Host(Line_.Maker())
	{
		Mine.Id = Line.Me();
		Mine.Name = Name.empty() ? std::string("Racer") : Name;
		Refit();
		Mirror();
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
		Mirror();
		Due = 0.f;
		return true;
	}

	void Together::Refit()
	{
		Mine.Fitted = Parts::All(League::Read(Tune, Now.Class).Low);
	}

	bool Together::Suits(const Parts& Has) const
	{
		const League In = League::Read(Tune, Now.Class);
		for (int I = 0; I < Parts::Many; ++I)
		{
			if (Has[I] < In.Low || Has[I] > In.High)
			{
				return false;
			}
		}
		return Spent(Has) <= Money();
	}

	void Together::Pick(const RoomRules& New)
	{
		if (!IsHost() || New == Now)
		{
			return;
		}
		const bool bAfresh = New.Class != Now.Class;
		Now = New;
		++Revision;
		if (bAfresh || Spent(Mine.Fitted) > Money())
		{
			Refit();
		}
		// It may not be what somebody said yes to.
		Mine.bReady = false;
		for (Racer& One : People)
		{
			One.bReady = false;
		}
		Mirror();
		Due = 0.f;
	}

	void Together::SayReady(bool bReady)
	{
		Mine.bReady = bReady;
		Mirror();
		Due = 0.f;
	}

	void Together::SayRacing(bool bRacing)
	{
		if (Mine.bRacing != bRacing)
		{
			Mine.bRacing = bRacing;
			Mirror();
			Due = 0.f;
		}
	}

	int Together::NotReady() const
	{
		return static_cast<int>(std::count_if(People.begin(), People.end(), [](const Racer& One) { return !One.bReady; }));
	}

	void Together::StartNow()
	{
		if (IsHost() && Mine.bReady && People.size() > 1)
		{
			Start();
		}
	}

	void Together::Start()
	{
		++Number;
		Mine.bReady = false;
		for (Racer& One : People)
		{
			One.bReady = false;
		}
		Mirror();
		Field = People;
		for (Racer& One : Field)
		{
			if (!Suits(One.Fitted))
			{
				One.Fitted = Parts::All(League::Read(Tune, Now.Class).Low);
			}
		}
		Waiting.clear();
		for (Peer& One : Peers)
		{
			One.LastKarts = -1.f;
		}
		Due = 0.f;
	}

	void Together::Leave()
	{
		SendAll(Writer(Kind::Bye).Out, true);
		bGone = true;
	}

	int Together::RivalsWith(int People_) const
	{
		return std::clamp(Now.Rivals, 0, std::max(0, Most - People_));
	}

	LineUp Together::Grid(const std::vector<Racer>& In) const
	{
		LineUp Who;
		const int Folk = static_cast<int>(In.size());
		const int Me = std::max(0, IndexOf(In, Mine.Id));
		const auto Seen = [Me](int I) { return I == 0 ? Me : I == Me ? 0 : I; };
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
		int Sum = 0;
		for (int I = 0; I < Folk; ++I)
		{
			const Racer& One = In[static_cast<size_t>(Seen(I))];
			const std::string Paint = std::to_string(Seen(I) + 1);
			Who.Looks.push_back({One.Name, Shorter(One.Name), Colour("Body" + Paint), Colour("Wing" + Paint)});
			Who.Fitted.push_back(One.Fitted);
			for (int P = 0; P < Parts::Many; ++P)
			{
				Sum += One.Fitted[P];
			}
		}
		// The computer's karts are as good as everybody else's are between them.
		Who.Fitted.push_back(Parts::All(static_cast<int>(std::lround(static_cast<float>(Sum) / static_cast<float>(std::max(1, Folk * Parts::Many))))));
		Who.Many = Folk + RivalsWith(Folk);
		for (int I = 1; I < Who.Many; ++I)
		{
			if (I < Folk || !IsHost())
			{
				Who.Far.push_back(I);
			}
		}
		// The people start behind the computer's karts, and take turns to be the first of them.
		for (int I = Who.Many - 1; I >= Folk; --I)
		{
			Who.Start.push_back(I);
		}
		for (int I = 0; I < Folk; ++I)
		{
			Who.Start.push_back(Seen((I + std::max(0, Number - 1)) % Folk));
		}
		Who.Box = Me;
		return Who;
	}

	// ---- Who is here --------------------------------------------------------------------------

	int Together::IndexOf(const std::vector<Racer>& In, uint64_t Who)
	{
		const auto At = std::find_if(In.begin(), In.end(), [Who](const Racer& One) { return One.Id == Who; });
		return At == In.end() ? -1 : static_cast<int>(At - In.begin());
	}

	Together::Peer* Together::Find(uint64_t Who)
	{
		const auto At = std::find_if(Peers.begin(), Peers.end(), [Who](const Peer& One) { return One.Id == Who; });
		return At == Peers.end() ? nullptr : &*At;
	}

	std::string Together::HostName() const
	{
		const int At = IndexOf(People, Host);
		return At < 0 ? std::string("The host") : People[static_cast<size_t>(At)].Name;
	}

	float Together::LagTo(uint64_t Who) const
	{
		const auto At = std::find_if(Peers.begin(), Peers.end(), [Who](const Peer& One) { return One.Id == Who; });
		return At == Peers.end() ? 0.f : At->Lag;
	}

	/** Puts what you know about yourself in the list with the others. */
	void Together::Mirror()
	{
		const int At = IndexOf(People, Mine.Id);
		if (At >= 0)
		{
			People[static_cast<size_t>(At)] = Mine;
		}
		else
		{
			People.insert(IsHost() ? People.begin() : People.end(), Mine);
		}
	}

	void Together::Attend(float Seconds)
	{
		const std::vector<uint64_t> Here = Line.Others();
		std::vector<uint64_t> Went;
		for (const Peer& One : Peers)
		{
			if (std::find(Here.begin(), Here.end(), One.Id) == Here.end())
			{
				Went.push_back(One.Id);
			}
		}
		for (const uint64_t One : Went)
		{
			Peers.erase(std::remove_if(Peers.begin(), Peers.end(), [One](const Peer& P) { return P.Id == One; }), Peers.end());
			Lost(One);
		}
		for (const uint64_t One : Here)
		{
			if (!Find(One))
			{
				Peer New;
				New.Id = One;
				Peers.push_back(New);
				Due = 0.f;
			}
		}
		for (size_t I = 0; I < Peers.size(); ++I)
		{
			Peers[I].Silence += Seconds;
			if (!Peers[I].bOut && Peers[I].Silence > GivesUp)
			{
				Peers[I].bOut = true;
				Lost(Peers[I].Id);
			}
		}
		if (std::none_of(Peers.begin(), Peers.end(), [](const Peer& One) { return !One.bOut; }))
		{
			bGone = true;
		}
	}

	void Together::Lost(uint64_t Who)
	{
		if (Who == Host)
		{
			// Whoever is next on the list. Everybody has the same list.
			uint64_t Next = 0;
			for (const Racer& One : People)
			{
				const Peer* On = Find(One.Id);
				if (Next == 0 && One.Id != Who && (One.Id == Mine.Id || (On && !On->bOut)))
				{
					Next = One.Id;
				}
			}
			if (!bMet || Next == 0)
			{
				bGone = true;
				return;
			}
			Host = Next;
			HostQuiet = 0.f;
			Due = 0.f;
			if (!IsHost())
			{
				return;
			}
			++Term;
			++Revision;
			for (Racer& One : People)
			{
				One.bReady = false;
			}
			Mine.bReady = false;
			// Others may have gone at the same time.
			for (Racer& One : Field)
			{
				const Peer* On = Find(One.Id);
				One.bLost = One.bLost || (One.Id != Mine.Id && (!On || On->bOut));
			}
			People.erase(std::remove_if(People.begin(), People.end(), [this](const Racer& One) {
				const Peer* On = Find(One.Id);
				return One.Id != Mine.Id && (!On || On->bOut);
			}), People.end());
			Mirror();
			return;
		}
		if (IsHost())
		{
			People.erase(std::remove_if(People.begin(), People.end(), [Who](const Racer& One) { return One.Id == Who; }), People.end());
			for (Racer& One : Field)
			{
				One.bLost = One.bLost || One.Id == Who;
			}
			Due = 0.f;
		}
	}

	// ---- Keeping up with each other -----------------------------------------------------------

	void Together::Tick(float Seconds)
	{
		if (bGone)
		{
			return;
		}
		Time += Seconds;
		HostQuiet += Seconds;
		Attend(Seconds);
		uint64_t From = 0;
		Bytes What;
		while (Line.Next(From, What))
		{
			if (Peer* const One = Find(From))
			{
				Read(*One, What);
			}
		}
		if (bGone)
		{
			return;
		}
		// Off you go
		if (IsHost() && People.size() > 1 && NotReady() == 0)
		{
			Start();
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
			SendAll(Out.Out, false);
		}
	}

	void Together::SendAll(const Bytes& What, bool bSure)
	{
		for (const Peer& One : Peers)
		{
			Line.Send(One.Id, What, bSure);
		}
	}

	/** To the others in the race. */
	void Together::SendField(const Bytes& What, bool bSure)
	{
		for (const Racer& One : Field)
		{
			if (One.Id != Mine.Id && !One.bLost)
			{
				Line.Send(One.Id, What, bSure);
			}
		}
	}

	void Together::SendState()
	{
		if (!IsHost())
		{
			Writer Out(Kind::State);
			Out.Text(Mine.Name);
			Out.Fitted(Mine.Fitted);
			// Ready for the one after this, and for what is picked now, so that an old message cannot start anything.
			Out.Whole(Mine.bReady ? Number + 1 : 0);
			Out.Whole(Revision);
			Out.Whole(Mine.On);
			Out.Byte(static_cast<uint8_t>(Mine.Won));
			Out.Byte(Mine.bRacing ? 1 : 0);
			Line.Send(Host, Out.Out, true);
			return;
		}
		Writer Out(Kind::Room);
		Out.Whole(Term);
		Out.Whole(Revision);
		Out.Byte(static_cast<uint8_t>(Now.Class));
		Out.Byte(static_cast<uint8_t>(Now.Budget));
		Out.Byte(static_cast<uint8_t>(Now.Circuit));
		Out.Byte(static_cast<uint8_t>(Now.Laps));
		Out.Byte(static_cast<uint8_t>(Now.Level));
		Out.Byte(static_cast<uint8_t>(Now.Rivals));
		Out.Whole(Number);
		for (const std::vector<Racer>* const List : {&People, &Field})
		{
			Out.Byte(static_cast<uint8_t>(List->size()));
			for (const Racer& One : *List)
			{
				Out.Number(One.Id);
				Out.Text(One.Name);
				Out.Fitted(One.Fitted);
				Out.Byte(static_cast<uint8_t>((One.bReady ? 1 : 0) | (One.bRacing ? 2 : 0) | (One.bLost ? 4 : 0)));
				Out.Whole(One.On);
				Out.Byte(static_cast<uint8_t>(One.Won));
			}
		}
		SendAll(Out.Out, true);
	}

	void Together::Read(Peer& From, const Bytes& What)
	{
		Reader In(What);
		if (In.Byte() != 'F' || In.Byte() != 'C')
		{
			return;
		}
		if (From.bBye)
		{
			return;
		}
		From.Silence = 0.f;
		From.bOut = false;
		if (In.Byte() != Version)
		{
			bOtherVersion = true;
			return;
		}
		switch (static_cast<Kind>(In.Byte()))
		{
		case Kind::State:
		{
			if (!IsHost())
			{
				return;
			}
			Racer They;
			They.Id = From.Id;
			They.Name = In.Text();
			They.Fitted = In.Fitted();
			const int ReadyFor = In.Whole();
			const int Knows = In.Whole();
			They.On = In.Whole();
			They.Won = In.Byte();
			They.bRacing = In.Byte() == 1;
			if (!In.bGood)
			{
				return;
			}
			// Yes to what is picked now, and not to what was picked before
			They.bReady = ReadyFor == Number + 1 && Knows == Revision && Suits(They.Fitted);
			const int At = IndexOf(People, From.Id);
			if (At >= 0)
			{
				const Racer& Was = People[static_cast<size_t>(At)];
				Due = They.bReady != Was.bReady || They.On != Was.On ? 0.f : Due;
				People[static_cast<size_t>(At)] = They;
			}
			else if (static_cast<int>(People.size()) < Most)
			{
				People.push_back(They);
				Due = 0.f;
			}
			bMet = true;
			break;
		}
		case Kind::Room:
		{
			const int Theirs = In.Whole();
			// Somebody else only becomes the host if the one there was has stopped being it, or if you have only just come and don't know any better.
			const bool bNew = From.Id != Host;
			if (bNew && bMet && (Theirs <= Term || (!IsHost() && HostQuiet < 3.f)))
			{
				return;
			}
			const int Knows = In.Whole();
			RoomRules Picked;
			Picked.Class = In.Byte();
			Picked.Budget = In.Byte();
			Picked.Circuit = In.Byte();
			Picked.Laps = In.Byte();
			Picked.Level = In.Byte();
			Picked.Rivals = In.Byte();
			const int Which = In.Whole();
			std::vector<Racer> Lists[2];
			const int Low = League::Read(Tune, 0).Low;
			const int High = League::Read(Tune, League::Many - 1).High;
			for (std::vector<Racer>& List : Lists)
			{
				const int Many = In.Byte();
				In.bGood = In.bGood && Many <= Most;
				for (int I = 0; I < Many && In.bGood; ++I)
				{
					Racer One;
					One.Id = In.Number();
					One.Name = In.Text();
					One.Fitted = In.Fitted();
					const uint8_t Is = In.Byte();
					One.bReady = (Is & 1) != 0;
					One.bRacing = (Is & 2) != 0;
					One.bLost = (Is & 4) != 0;
					One.On = In.Whole();
					One.Won = In.Byte();
					for (int P = 0; P < Parts::Many; ++P)
					{
						In.bGood = In.bGood && One.Fitted[P] >= Low && One.Fitted[P] <= High;
					}
					In.bGood = In.bGood && One.Id != 0 && IndexOf(List, One.Id) < 0;
					List.push_back(One);
				}
			}
			if (!In.bGood || Picked.Class >= League::Many || Picked.Budget >= RoomRules::Budgets || Picked.Laps < 1 || Picked.Rivals >= Most || Which < 0)
			{
				return;
			}
			bMet = true;
			Host = From.Id;
			Term = Theirs;
			HostQuiet = 0.f;
			People = Lists[0];
			Field = Lists[1];
			if (Knows != Revision || !(Picked == Now))
			{
				const bool bAfresh = Picked.Class != Now.Class;
				Now = Picked;
				Revision = Knows;
				Mine.bReady = false;
				if (bAfresh || Spent(Mine.Fitted) > Money())
				{
					Refit();
				}
				Due = 0.f;
			}
			if (Which != Number)
			{
				Number = Which;
				Mine.bReady = false;
				Waiting.clear();
				for (Peer& One : Peers)
				{
					One.LastKarts = -1.f;
				}
			}
			Mirror();
			break;
		}
		case Kind::Karts:
		case Kind::Knock:
		case Kind::Shove:
		case Kind::Litter:
			if (Waiting.size() < 1000)
			{
				Waiting.push_back({From.Id, What});
			}
			break;
		case Kind::Ping:
		{
			Writer Out(Kind::Pong);
			Out.Real(In.Real());
			Line.Send(From.Id, Out.Out, false);
			break;
		}
		case Kind::Pong:
		{
			const float Took = Time - In.Real();
			if (In.bGood && Took >= 0.f && Took < 5.f)
			{
				From.Lag = From.Lag <= 0.f ? Took : Mix(From.Lag, Took, 0.25f);
			}
			break;
		}
		case Kind::Bye:
			From.bOut = From.bBye = true;
			Lost(From.Id);
			break;
		default: break;
		}
	}

	// ---- The race that is on ----------------------------------------------------------------------

	bool Together::AmIRacing() const
	{
		const int At = IndexOf(Field, Mine.Id);
		return Number > 0 && At >= 0 && !Field[static_cast<size_t>(At)].bLost;
	}

	int Together::Swap(int Who) const
	{
		const int Me = std::max(0, IndexOf(Field, Mine.Id));
		return Who == 0 ? Me : Who == Me ? 0 : Who;
	}

	uint64_t Together::Owner(int Kart) const
	{
		const bool bTheirs = Kart >= 0 && Kart < static_cast<int>(Field.size()) && !Field[static_cast<size_t>(Kart)].bLost;
		return bTheirs ? Field[static_cast<size_t>(Kart)].Id : Host;
	}

	bool Together::IsSomebody(int Kart) const
	{
		const int Who = Swap(Kart);
		return Who < static_cast<int>(Field.size()) && !Field[static_cast<size_t>(Who)].bLost;
	}

	void Together::OnGrid()
	{
		Mine.On = Number;
		Mirror();
		Due = 0.f;
	}

	std::vector<std::string> Together::LateForGrid() const
	{
		std::vector<std::string> Late;
		for (const Racer& One : Field)
		{
			const int At = IndexOf(People, One.Id);
			if (!One.bLost && (At < 0 || People[static_cast<size_t>(At)].On != Number))
			{
				Late.push_back(One.Name);
			}
		}
		return Late;
	}

	// ---- In a race ------------------------------------------------------------------------------

	void Together::Tell(Race& In, float Seconds)
	{
		if (!AmIRacing() || bGone)
		{
			In.Knocks.clear();
			In.Shoves.clear();
			In.Fallen.clear();
			return;
		}
		for (const Race::Knock& One : In.Knocks)
		{
			Writer Out(Kind::Knock);
			Out.Whole(Number);
			Out.Real(One.S);
			Out.Real(One.D);
			Out.Real(One.Speed);
			Out.Real(One.Heavy);
			SendField(Out.Out, true);
		}
		In.Knocks.clear();
		for (const Race::Shove& One : In.Shoves)
		{
			// Only whoever drives it has to know.
			const int Whose = Swap(One.Who);
			Writer Out(Kind::Shove);
			Out.Whole(Number);
			Out.Byte(static_cast<uint8_t>(Whose));
			Out.Point(One.Local);
			Out.Point(One.Impulse);
			Out.Real(One.In);
			Line.Send(Owner(Whose), Out.Out, true);
		}
		In.Shoves.clear();
		for (const Litter& One : In.Fallen)
		{
			Writer Out(Kind::Litter);
			Out.Whole(Number);
			Out.Byte(static_cast<uint8_t>(Swap(One.Of)));
			Out.Byte(static_cast<uint8_t>(One.Which));
			Out.Point(One.At);
			Out.Point(One.Going);
			Out.Real(One.Rise);
			Out.Real(One.Yaw);
			Out.Real(One.Spin);
			SendField(Out.Out, true);
		}
		In.Fallen.clear();
		KartsDue -= Seconds;
		if (KartsDue > 0.f)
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
			Out.Byte(static_cast<uint8_t>(Swap(I)));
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
		SendField(Out.Out, false);
	}

	void Together::Hear(Race& Race_)
	{
		std::vector<Letter> All;
		All.swap(Waiting);
		if (!AmIRacing() || bGone)
		{
			return;
		}
		// Whoever has gone leaves a kart behind, and it is the host who drives that.
		for (int I = 1; I < static_cast<int>(Race_.Cars.size()); ++I)
		{
			Entrant& E = Race_.Cars[static_cast<size_t>(I)];
			if (E.bFar && IsMine(I))
			{
				Race_.TakeOver(I);
			}
			else if (!E.bFar && !IsMine(I))
			{
				E.bFar = true;
			}
		}
		if (IsHost())
		{
			Race_.Lead();
		}
		for (const Letter& One_ : All)
		{
			Reader In(One_.What);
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
				if (In.bGood && Owner(Swap(One.Of)) == One_.From && std::fabs(One.At.X) < 400.f && std::fabs(One.At.Y) < 400.f && One.Going.Length() < 80.f)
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
			Peer* const From = Find(One_.From);
			if (!From)
			{
				continue;
			}
			if (From->Id == Host)
			{
				Race_.Keep(When, From->Lag * 0.5f);
			}
			// One that was overtaken on the way is of no use.
			const bool bOld = When.Now == Stage::Racing && When.Clock < From->LastKarts && From->LastKarts - When.Clock < 5.f;
			if (bOld)
			{
				continue;
			}
			From->LastKarts = When.Clock;
			const int Many = In.Byte();
			for (int K = 0; K < Many; ++K)
			{
				const int Kart = In.Byte();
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
				if (Owner(Kart) == From->Id)
				{
					Race_.Heard(Swap(Kart), R, Age);
				}
			}
		}
	}
}
