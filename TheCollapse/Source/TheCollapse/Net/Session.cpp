#include "Net/Session.h"

#include "Gameplay/Packing.h"
#include "Net/Bytes.h"

#include <algorithm>

namespace collapse
{
	namespace
	{
		enum class Kind : uint8_t { Hello = 1, Lobby, Sorry, Frames, Inputs, Piece, Pieces, Bye };
		constexpr uint16_t Mark = 0xC07A;
		constexpr size_t PieceSize = 1000;
		constexpr double GiveUp = 12.0;       // seconds of nothing before somebody is gone
		constexpr uint32_t Remembered = 1800; // ticks a host keeps, for whoever is catching up
		constexpr size_t MostPending = 90;
		constexpr double ComeBack = 60.0;     // seconds that somebody who has lost touch has before their hero gives up

		BytesOut Begin(Kind What)
		{
			BytesOut Out;
			Out.Put(Mark);
			Out.Put(static_cast<uint8_t>(What));
			return Out;
		}

		/** What somebody is taken to be pressing when nothing has come: whatever they were holding down. */
		PlayerInput Held(const PlayerInput& Was)
		{
			PlayerInput Out;
			Out.Move = Was.Move;
			Out.Aim = Was.Aim;
			Out.Stand = Was.Stand;
			Out.Dig = Was.Dig;
			Out.Sprint = Was.Sprint;
			Out.Attack = Was.Attack;
			return Out;
		}

		/** Two in the time of one. Nothing that was pressed gets lost. */
		PlayerInput Both(const PlayerInput& First, PlayerInput Second)
		{
			Second.Jump |= First.Jump;
			Second.Potion |= First.Potion;
			Second.ManaPotion |= First.ManaPotion;
			Second.Use |= First.Use;
			Second.Skip |= First.Skip;
			Second.Weapon = Second.Weapon >= 0 ? Second.Weapon : First.Weapon;
			Second.Spell = Second.Spell >= 0 ? Second.Spell : First.Spell;
			return Second;
		}

		std::string Tidy(const std::string& Text)
		{
			std::string Out;
			for (const char C : Text.substr(0, 160))
			{
				Out += static_cast<unsigned char>(C) < 32 ? ' ' : C;
			}
			return Out;
		}
	}

	Session::Session(const Tuning& InTune, std::unique_ptr<Wire> InWire, const std::string& InVersion, const std::string& Name, int InStart, int InMost)
		: Tune(InTune), Net(std::move(InWire)), Version(InVersion), Hosting(true), Where(Stage::Lobby), MostPlayers(std::min(InMost, Simulation::MostHeroes)), Real(std::make_unique<Dungeon>(InTune))
	{
		Everybody.push_back({Tidy(Name), InStart, true, true, 0});
	}

	Session::Session(const Tuning& InTune, std::unique_ptr<Wire> InWire, const std::string& InVersion, const std::string& Name, int InStart, uint32_t Key)
		: Tune(InTune), Net(std::move(InWire)), Version(InVersion), MyKey(Key), Real(std::make_unique<Dungeon>(InTune)), Ahead(std::make_unique<Dungeon>(InTune))
	{
		Everybody.push_back({Tidy(Name), InStart, false, true, 0});
	}

	void Session::SetHero(int InStart)
	{
		Everybody[Mine].Start = InStart;
	}

	void Session::SetReady(bool Ready)
	{
		Everybody[Mine].Ready = Ready || Hosting;
	}

	bool Session::CanBegin() const
	{
		return Hosting && Where == Stage::Lobby && std::all_of(Everybody.begin(), Everybody.end(), [](const Guest& G) { return G.Ready || !G.Here; });
	}

	std::vector<Simulation::Newcomer> Session::Newcomers() const
	{
		std::vector<Simulation::Newcomer> Out;
		for (const Guest& G : Everybody)
		{
			Out.push_back({G.Name, G.Start});
		}
		return Out;
	}

	void Session::Start(const std::vector<Simulation::Newcomer>& Who)
	{
		Real->Start(Seed, Who);
		RealTick = 0;
		Past.clear();
		Pending.clear();
		Pressed = 0;
		Sums.clear();
		Shows.clear();
		ToShow.clear();
		Coming.clear();
		Lately.assign(Who.size(), PlayerInput());
		SumTick = SumThen = 0;
		Behind = true;
		Astray = false;
		Where = Stage::Playing;
		if (!Hosting)
		{
			WorkAhead();
		}
	}

	void Session::Begin(uint32_t InSeed)
	{
		if (!CanBegin())
		{
			return;
		}
		// Whoever has left does not take up a place.
		for (int I = static_cast<int>(Everybody.size()) - 1; I > 0; --I)
		{
			if (!Everybody[I].Here)
			{
				Everybody.erase(Everybody.begin() + I);
				Peers.erase(std::remove_if(Peers.begin(), Peers.end(), [I](const Peer& P) { return P.Player == I; }), Peers.end());
				for (Peer& P : Peers)
				{
					P.Player -= P.Player > I ? 1 : 0;
				}
			}
		}
		Seed = InSeed;
		++Round;
		for (Peer& P : Peers)
		{
			P.Queue.clear();
			P.Used = P.Newest = P.Has = 0;
			P.Last = PlayerInput();
			P.Whole.clear();
			P.Playing = false;
		}
		Start(Newcomers());
	}

	void Session::Again()
	{
		if (Hosting)
		{
			Where = Stage::Lobby;
			for (size_t I = 1; I < Everybody.size(); ++I)
			{
				Everybody[I].Ready = false;
			}
		}
	}

	void Session::Say(const std::string& Text)
	{
		const std::string Clean = Tidy(Text);
		if (Clean.empty())
		{
			return;
		}
		Lines.push_back({Mine, Clean});
		if (Hosting)
		{
			TellEverybody({Mine, Clean});
		}
		else
		{
			Mail.Add({Mine, Clean});
		}
	}

	void Session::TellEverybody(const Line& What, int But)
	{
		for (Peer& P : Peers)
		{
			if (!P.Gone && P.Player != But)
			{
				P.Mail.Add(What);
			}
		}
	}

	void Session::Leave()
	{
		const BytesOut Out = Session::Farewell();
		for (int Times = 0; Times < 3; ++Times)
		{
			if (!Hosting)
			{
				Net->Send(0, Out.All);
			}
			for (const Peer& P : Peers)
			{
				Net->Send(P.Address, Out.All);
			}
		}
		Where = Stage::Lost;
		Reason = "You have left.";
	}

	BytesOut Session::Farewell()
	{
		return collapse::Begin(Kind::Bye);
	}

	std::vector<Session::Line> Session::TakeLines()
	{
		std::vector<Line> Out;
		Out.swap(Lines);
		return Out;
	}

	std::vector<Event> Session::TakeEvents(bool InCave)
	{
		std::vector<Event> Out;
		for (const Seen& One : ToShow)
		{
			if (One.Cave == InCave)
			{
				Out.push_back(One.What);
			}
		}
		ToShow.clear();
		return Out;
	}

	// ---- What there is to see and hear --------------------------------------------------------------

	/** Takes what has just happened. If it was only a guess at the time, it is remembered, so as not to be shown again once it is certain. */
	void Session::Gather(Dungeon& From, uint32_t Tick, bool Certain)
	{
		for (Simulation* const Place : {&From.Floor, &From.Cave})
		{
			Place->TakeChangedCells();
			for (const Event& One : Place->TakeEvents())
			{
				const Seen Now{One, Place == &From.Cave, Tick};
				if (Certain && !Hosting)
				{
					const auto Shown = std::find_if(Shows.begin(), Shows.end(), [&](const Seen& S)
					{
						return S.What.Kind == One.Kind && S.Cave == Now.Cave && S.What.By == One.By && (S.What.Pos - One.Pos).Length() < 1.2f;
					});
					if (Shown != Shows.end())
					{
						Shows.erase(Shown);
						continue;
					}
				}
				else if (!Hosting)
				{
					Shows.push_back(Now);
				}
				ToShow.push_back(Now);
			}
		}
		while (!Shows.empty() && Shows.front().Tick + 40 < RealTick)
		{
			Shows.pop_front(); // it never happened after all
		}
	}

	// ---- Hosting -----------------------------------------------------------------------------------------

	void Session::Tick(const PlayerInput& In)
	{
		if (Where != Stage::Playing)
		{
			return;
		}
		if (Hosting)
		{
			ServeTick(Rounded(In));
		}
		else
		{
			GuestTick(Rounded(In));
		}
	}

	void Session::ServeTick(const PlayerInput& In)
	{
		Frame Now;
		Now.Inputs.assign(Everybody.size(), PlayerInput());
		Now.Inputs[Mine] = In;
		for (Peer& P : Peers)
		{
			PlayerInput& Theirs = Now.Inputs[P.Player];
			if (P.Gone)
			{
				Theirs.Wants.What = Clock > P.Until ? Order::Quit : Order::None;
				continue;
			}
			if (P.Queue.empty())
			{
				Theirs = Held(P.Last);
				continue;
			}
			Theirs = P.Queue.front();
			P.Queue.pop_front();
			++P.Used;
			if (P.Queue.size() > 8 && Theirs.Wants.What == Order::None)
			{
				// Too far behind to catch up at a walk.
				Theirs = Both(Theirs, P.Queue.front());
				P.Queue.pop_front();
				++P.Used;
			}
			P.Last = Theirs;
		}
		Now.Used.assign(Everybody.size(), 0);
		for (const Peer& P : Peers)
		{
			Now.Used[P.Player] = P.Used;
		}
		Real->Step(TickTime, Now.Inputs.data());
		++RealTick;
		Past.push_back(std::move(Now));
		while (Past.size() > Remembered)
		{
			Past.pop_front();
		}
		if (RealTick % 60 == 0)
		{
			SumTick = RealTick;
			SumThen = Packing::Sum(*Real);
		}
		Gather(*Real, RealTick, true);
	}

	// ---- Being a guest ---------------------------------------------------------------------------------------

	void Session::GuestTick(const PlayerInput& In)
	{
		if (Behind)
		{
			WorkAhead();
		}
		if (Pending.size() >= MostPending)
		{
			return; // there is no telling what is going on any more
		}
		Pending.push_back(In);
		++Pressed;
		Lately[Mine] = In;
		Ahead->Step(TickTime, Lately.data());
		for (size_t P = 0; P < Lately.size(); ++P)
		{
			Lately[P] = Held(Lately[P]);
		}
		Gather(*Ahead, RealTick + static_cast<uint32_t>(Pending.size()), false);
	}

	/** From what is certain to where our own player has got to. */
	void Session::WorkAhead()
	{
		Behind = false;
		Packing::Copy(*Real, *Ahead);
		std::vector<PlayerInput> All = Lately;
		for (PlayerInput& One : All)
		{
			One = Held(One);
		}
		for (const PlayerInput& In : Pending)
		{
			All[Mine] = In;
			Ahead->Step(TickTime, All.data());
		}
		// That has all been shown.
		for (Simulation* const Place : {&Ahead->Floor, &Ahead->Cave})
		{
			Place->TakeEvents();
			Place->TakeChangedCells();
		}
	}

	// ---- Packets ------------------------------------------------------------------------------------------------

	void Session::PutMail(BytesOut& Out, const Post& Mail)
	{
		Out.Put(Mail.In);
		const size_t Many = std::min<size_t>(3, Mail.Out.size());
		Out.Put(static_cast<uint8_t>(Many));
		for (size_t I = 0; I < Many; ++I)
		{
			Out.Put(Mail.Out[I].Number);
			Out.Put(static_cast<int8_t>(Mail.Out[I].What.From));
			Out.Text(Mail.Out[I].What.Text);
		}
	}

	std::vector<Session::Line> Session::GetMail(BytesIn& In, Post& Mail)
	{
		std::vector<Line> Out;
		const uint16_t Had = In.Get<uint16_t>();
		const int Many = In.Get<uint8_t>();
		std::vector<Note> Got;
		for (int I = 0; I < Many && !In.Bad; ++I)
		{
			Note One;
			One.Number = In.Get<uint16_t>();
			One.What.From = In.Get<int8_t>();
			One.What.Text = In.Text();
			Got.push_back(One);
		}
		if (In.Bad)
		{
			return Out;
		}
		while (!Mail.Out.empty() && static_cast<uint16_t>(Had - Mail.Out.front().Number) < 0x8000)
		{
			Mail.Out.pop_front();
		}
		for (const Note& One : Got)
		{
			if (One.Number == static_cast<uint16_t>(Mail.In + 1))
			{
				Mail.In = One.Number;
				Out.push_back(One.What);
			}
		}
		return Out;
	}

	void Session::Poll(double InClock)
	{
		const bool First = SentAt < 0.0;
		Clock = InClock;
		HeardAt = First ? Clock : HeardAt;
		int From = 0;
		std::vector<uint8_t> Bytes;
		for (int Many = 0; Many < 400 && Where != Stage::Lost && Net->Receive(From, Bytes); ++Many)
		{
			if (Hosting)
			{
				FromGuest(From, Bytes);
			}
			else if (From == 0)
			{
				FromHost(Bytes);
			}
		}
		if (Where == Stage::Lost)
		{
			return;
		}
		if (!Hosting && Clock - HeardAt > GiveUp)
		{
			Where = Stage::Lost;
			Reason = Round > 0 || Everybody.size() > 1 ? "The host has gone quiet." : "Nobody answered.";
			return;
		}
		for (Peer& P : Peers)
		{
			if (!P.Gone && Clock - P.Heard > GiveUp)
			{
				Drop(P, " has lost touch", ComeBack);
			}
		}
		const double Every = Where == Stage::Playing ? 0.0155 : 0.1;
		if (First || Clock - SentAt >= Every)
		{
			SentAt = Clock;
			SendAll();
		}
	}

	void Session::Drop(Peer& One, const std::string& Why, double Wait)
	{
		One.Gone = true;
		One.Until = Clock + Wait;
		Everybody[One.Player].Here = false;
		const Line What{-1, Everybody[One.Player].Name + Why};
		Lines.push_back(What);
		TellEverybody(What);
	}

	void Session::SendAll()
	{
		if (Hosting)
		{
			for (Peer& P : Peers)
			{
				if (!P.Gone)
				{
					SendTo(P);
				}
			}
			return;
		}
		if (Where == Stage::Playing)
		{
			BytesOut Out = collapse::Begin(Kind::Inputs);
			Out.Put(Clock);
			PutMail(Out, Mail);
			Out.Put(static_cast<uint8_t>(Round));
			Out.Put(RealTick);
			Out.Put(static_cast<uint8_t>(Astray ? 1 : 0));
			const uint32_t Oldest = Pressed - static_cast<uint32_t>(Pending.size()) + 1;
			Out.Put(Oldest);
			const size_t CountAt = Out.All.size();
			Out.Put(static_cast<uint8_t>(0));
			uint8_t Many = 0;
			for (const PlayerInput& In : Pending)
			{
				if (Out.All.size() > Wire::Most - 40)
				{
					break;
				}
				Out.Input(In);
				++Many;
			}
			Out.All[CountAt] = Many;
			Net->Send(0, Out.All);
			if (!Coming.empty())
			{
				// Which pieces are here already.
				BytesOut Have = collapse::Begin(Kind::Pieces);
				Have.Put(ComingId);
				for (size_t I = 0; I < Came.size(); I += 8)
				{
					int Bits = 0;
					for (size_t B = 0; B < 8 && I + B < Came.size(); ++B)
					{
						Bits |= Came[I + B] ? 1 << B : 0;
					}
					Have.Put(static_cast<uint8_t>(Bits));
				}
				Net->Send(0, Have.All);
			}
			return;
		}
		BytesOut Out = collapse::Begin(Kind::Hello);
		Out.Put(Clock);
		PutMail(Out, Mail);
		Out.Text(Version);
		Out.Put(static_cast<uint32_t>(Tune.Sum()));
		Out.Put(MyKey);
		Out.Text(Everybody[Mine].Name, 40);
		Out.Put(static_cast<uint8_t>(Everybody[Mine].Start));
		Out.Put(static_cast<uint8_t>(Everybody[Mine].Ready ? 1 : 0));
		Net->Send(0, Out.All);
	}

	void Session::SendTo(Peer& One)
	{
		// Until they have the dungeon they are told about it, and after that what happens in it.
		if (Where != Stage::Playing || !One.Playing)
		{
			BytesOut Out = collapse::Begin(Kind::Lobby);
			Out.Put(One.Echo);
			PutMail(Out, One.Mail);
			Out.Put(static_cast<uint8_t>(One.Player));
			Out.Put(static_cast<uint8_t>(Where == Stage::Playing ? 1 : 0));
			Out.Put(static_cast<uint8_t>(Round));
			Out.Put(Seed);
			Out.Put(static_cast<uint8_t>(Chosen.Fighting ? 1 : 0));
			Out.Put(static_cast<uint8_t>(Everybody.size()));
			for (const Guest& G : Everybody)
			{
				Out.Text(G.Name, 40);
				Out.Put(static_cast<uint8_t>(G.Start));
				Out.Put(static_cast<uint8_t>((G.Ready ? 1 : 0) | (G.Here ? 2 : 0)));
				Out.Put(static_cast<uint16_t>(G.Ping));
			}
			Net->Send(One.Address, Out.All);
		}
		if (Where != Stage::Playing)
		{
			return;
		}
		if (!One.Whole.empty())
		{
			SendWhole(One);
		}
		const uint32_t Oldest = RealTick - static_cast<uint32_t>(Past.size()); // the tick before the first that is still remembered
		const uint32_t From = std::max(One.Has, Oldest);
		BytesOut Out = collapse::Begin(Kind::Frames);
		Out.Put(One.Echo);
		PutMail(Out, One.Mail);
		Out.Put(static_cast<uint8_t>(Round));
		const size_t UsedAt = Out.All.size();
		uint32_t Used = One.Used;
		Out.Put(Used);
		Out.Put(static_cast<uint8_t>(std::min<size_t>(255, One.Queue.size())));
		Out.Put(SumTick);
		Out.Put(SumThen);
		uint8_t Here = 0;
		for (size_t I = 0; I < Everybody.size(); ++I)
		{
			Here = static_cast<uint8_t>(Here | (Everybody[I].Here ? 1 << I : 0));
		}
		Out.Put(Here);
		Out.Put(From);
		const size_t CountAt = Out.All.size();
		Out.Put(static_cast<uint8_t>(0));
		uint8_t Many = 0;
		for (uint32_t Tick = From; Tick < RealTick && Many < 250 && One.Has >= Oldest; ++Tick)
		{
			const Frame& Then = Past[Tick - Oldest];
			BytesOut Next;
			for (const PlayerInput& In : Then.Inputs)
			{
				Next.Input(In);
			}
			if (Out.All.size() + Next.All.size() > Wire::Most)
			{
				break;
			}
			Out.All.insert(Out.All.end(), Next.All.begin(), Next.All.end());
			Used = Then.Used[One.Player];
			++Many;
		}
		Out.All[CountAt] = Many;
		std::memcpy(Out.All.data() + UsedAt, &Used, sizeof(Used));
		Net->Send(One.Address, Out.All);
	}

	void Session::SendWhole(Peer& One)
	{
		int Sent = 0;
		for (size_t I = 0; I < One.Got.size() && Sent < 12; ++I)
		{
			const size_t Which = (I + One.Turn) % One.Got.size();
			if (One.Got[Which])
			{
				continue;
			}
			++Sent;
			BytesOut Out = collapse::Begin(Kind::Piece);
			Out.Put(One.WholeId);
			Out.Put(static_cast<uint8_t>(Round));
			Out.Put(One.WholeTick);
			Out.Put(One.WholeUsed);
			Out.Put(static_cast<uint32_t>(One.Whole.size()));
			Out.Put(static_cast<uint16_t>(Which));
			const size_t At = Which * PieceSize;
			Out.All.insert(Out.All.end(), One.Whole.begin() + static_cast<long>(At), One.Whole.begin() + static_cast<long>(std::min(One.Whole.size(), At + PieceSize)));
			Net->Send(One.Address, Out.All);
			One.Lately = Which;
		}
		One.Turn = One.Got.empty() ? 0 : (One.Lately + 1) % One.Got.size();
	}

	void Session::FromGuest(int Address, const std::vector<uint8_t>& Bytes)
	{
		BytesIn In{Bytes};
		if (In.Get<uint16_t>() != Mark)
		{
			return;
		}
		const Kind What = static_cast<Kind>(In.Get<uint8_t>());
		auto One = std::find_if(Peers.begin(), Peers.end(), [Address](const Peer& P) { return P.Address == Address && !P.Gone; });
		if (What == Kind::Hello)
		{
			Post Fresh;
			const double Theirs = In.Get<double>();
			const size_t MailAt = In.At;
			GetMail(In, Fresh);
			const std::string TheirVersion = In.Text();
			const uint32_t TheirSum = In.Get<uint32_t>();
			const uint32_t Key = In.Get<uint32_t>();
			const std::string Name = Tidy(In.Text());
			const int TheirStart = In.Get<uint8_t>();
			const bool Ready = In.Get<uint8_t>() != 0;
			if (In.Bad)
			{
				return;
			}
			const auto Refuse = [&](const std::string& Why)
			{
				BytesOut Out = collapse::Begin(Kind::Sorry);
				Out.Text(Why);
				Net->Send(Address, Out.All);
			};
			if (TheirVersion != Version)
			{
				Refuse("They have version " + Version + " and you have " + TheirVersion + ".");
				return;
			}
			if (TheirSum != Tune.Sum())
			{
				Refuse("Your Tuning files are not the same as theirs.");
				return;
			}
			if (One == Peers.end())
			{
				// Somebody who dropped out and has come back gets their old place.
				One = std::find_if(Peers.begin(), Peers.end(), [Key](const Peer& P) { return P.Key == Key; });
				if (One != Peers.end())
				{
					const int Player = One->Player;
					*One = Peer();
					One->Player = Player;
					Everybody[Player].Here = true;
				}
				else if (Where == Stage::Playing)
				{
					Refuse("They have started without you.");
					return;
				}
				else if (static_cast<int>(std::count_if(Everybody.begin(), Everybody.end(), [](const Guest& G) { return G.Here; })) >= MostPlayers)
				{
					Refuse("There is no room left.");
					return;
				}
				else
				{
					Peers.push_back(Peer());
					One = Peers.end() - 1;
					// The place of somebody who has gone, or a new one.
					const auto Empty = std::find_if(Everybody.begin() + 1, Everybody.end(), [](const Guest& G) { return !G.Here; });
					if (Empty != Everybody.end())
					{
						const int Player = static_cast<int>(Empty - Everybody.begin());
						*Empty = Guest();
						Peers.erase(std::remove_if(Peers.begin(), Peers.end() - 1, [Player](const Peer& P) { return P.Player == Player; }), Peers.end() - 1);
						One = Peers.end() - 1;
						One->Player = Player;
					}
					else
					{
						One->Player = static_cast<int>(Everybody.size());
						Everybody.push_back(Guest());
					}
				}
				One->Address = Address;
				One->Key = Key;
				Everybody[One->Player].Name = Name;
				const Line Told{-1, Name + " is here"};
				Lines.push_back(Told);
				TellEverybody(Told, One->Player);
			}
			One->Heard = Clock;
			One->Echo = Theirs;
			In.At = MailAt;
			for (const Line& Said : GetMail(In, One->Mail))
			{
				Lines.push_back({One->Player, Said.Text});
				TellEverybody({One->Player, Said.Text}, One->Player);
			}
			if (Where != Stage::Playing)
			{
				Everybody[One->Player].Start = TheirStart;
				Everybody[One->Player].Ready = Ready;
			}
			return;
		}
		if (One == Peers.end())
		{
			return;
		}
		One->Heard = Clock;
		if (What == Kind::Bye)
		{
			Drop(*One, " has left", 0.0);
		}
		else if (What == Kind::Pieces)
		{
			if (In.Get<uint8_t>() == One->WholeId)
			{
				for (size_t I = 0; I < One->Got.size(); I += 8)
				{
					const int Bits = In.Get<uint8_t>();
					for (size_t B = 0; B < 8 && I + B < One->Got.size() && !In.Bad; ++B)
					{
						One->Got[I + B] = One->Got[I + B] || (Bits & (1 << B)) != 0;
					}
				}
			}
		}
		else if (What == Kind::Inputs)
		{
			One->Echo = In.Get<double>();
			for (const Line& Said : GetMail(In, One->Mail))
			{
				Lines.push_back({One->Player, Said.Text});
				TellEverybody({One->Player, Said.Text}, One->Player);
			}
			if (In.Get<uint8_t>() != static_cast<uint8_t>(Round) || Where != Stage::Playing)
			{
				return;
			}
			const uint32_t Has = In.Get<uint32_t>();
			const bool Lost_ = In.Get<uint8_t>() != 0;
			const uint32_t First = In.Get<uint32_t>();
			const int Many = In.Get<uint8_t>();
			for (int I = 0; I < Many && !In.Bad; ++I)
			{
				const PlayerInput Next = In.Input();
				if (!In.Bad && First + static_cast<uint32_t>(I) == One->Newest + 1)
				{
					++One->Newest;
					One->Queue.push_back(Next);
				}
			}
			if (In.Bad)
			{
				return;
			}
			One->Has = std::max(One->Has, Has);
			One->Playing = true;
			const uint32_t Oldest = RealTick - static_cast<uint32_t>(Past.size());
			if (!One->Whole.empty() && Has >= One->WholeTick)
			{
				One->Whole.clear(); // it has got there
			}
			else if (One->Whole.empty() && (Lost_ || Has < Oldest))
			{
				One->Whole = Packing::Pack(*Real);
				One->WholeTick = RealTick;
				One->WholeUsed = One->Used;
				++One->WholeId;
				One->Got.assign((One->Whole.size() + PieceSize - 1) / PieceSize, false);
				One->Turn = 0;
			}
		}
	}

	void Session::FromHost(const std::vector<uint8_t>& Bytes)
	{
		BytesIn In{Bytes};
		if (In.Get<uint16_t>() != Mark)
		{
			return;
		}
		const Kind What = static_cast<Kind>(In.Get<uint8_t>());
		HeardAt = Clock;
		switch (What)
		{
		case Kind::Sorry:
			Reason = In.Text();
			Where = Stage::Lost;
			return;
		case Kind::Bye:
			Reason = "The host has gone home.";
			Where = Stage::Lost;
			return;
		case Kind::Lobby:
		{
			const double Echo = In.Get<double>();
			std::vector<Line> News = GetMail(In, Mail);
			const int Player = In.Get<uint8_t>();
			const bool Playing = In.Get<uint8_t>() != 0;
			const int TheirRound = In.Get<uint8_t>();
			const uint32_t TheirSeed = In.Get<uint32_t>();
			House Theirs;
			Theirs.Fighting = In.Get<uint8_t>() != 0;
			std::vector<Guest> All(std::min<size_t>(Simulation::MostHeroes, In.Get<uint8_t>()));
			for (Guest& G : All)
			{
				G.Name = In.Text();
				G.Start = In.Get<uint8_t>();
				const int Bits = In.Get<uint8_t>();
				G.Ready = (Bits & 1) != 0;
				G.Here = (Bits & 2) != 0;
				G.Ping = In.Get<uint16_t>();
			}
			if (In.Bad || Player >= static_cast<int>(All.size()))
			{
				return;
			}
			Lines.insert(Lines.end(), News.begin(), News.end());
			// What we have chosen for ourselves is newer than what they have heard about it.
			const Guest Own = Everybody[Mine];
			Mine = Player;
			Everybody = All;
			Chosen = Theirs;
			Lag = Echo > 0.0 ? Clock - Echo : Lag;
			const bool New = Playing && (Where != Stage::Playing || TheirRound != (Round & 0xFF));
			if (!Playing)
			{
				if (Where != Stage::Joining)
				{
					Everybody[Mine].Start = Own.Start;
					Everybody[Mine].Ready = Where == Stage::Playing ? false : Own.Ready;
				}
				else
				{
					Everybody[Mine].Start = Own.Start;
				}
				Where = Stage::Lobby;
			}
			else if (New)
			{
				Round = TheirRound;
				Seed = TheirSeed;
				Start(Newcomers());
			}
			return;
		}
		case Kind::Frames:
		{
			const double Echo = In.Get<double>();
			std::vector<Line> News = GetMail(In, Mail);
			const int TheirRound = In.Get<uint8_t>();
			const uint32_t Used = In.Get<uint32_t>();
			const int InHand = In.Get<uint8_t>();
			const uint32_t TheirSumTick = In.Get<uint32_t>();
			const uint32_t TheirSum = In.Get<uint32_t>();
			const int Here = In.Get<uint8_t>();
			const uint32_t From = In.Get<uint32_t>();
			const int Many = In.Get<uint8_t>();
			if (In.Bad)
			{
				return;
			}
			Lines.insert(Lines.end(), News.begin(), News.end());
			if (Where != Stage::Playing || TheirRound != (Round & 0xFF))
			{
				return;
			}
			for (size_t I = 0; I < Everybody.size(); ++I)
			{
				Everybody[I].Here = (Here & (1 << I)) != 0;
			}
			Lag = Clock - Echo;
			Everybody[Mine].Ping = static_cast<int>(Lag * 1000.0);
			// Two in hand at the other end is about right: none and they would have to guess, more and it takes longer to get there.
			Waiting = InHand;
			Hurry = InHand < 1 ? 1.06f : InHand < 2 ? 1.02f : InHand > 5 ? 0.94f : InHand > 3 ? 0.98f : 1.f;
			bool More = false;
			std::vector<PlayerInput> All(Everybody.size());
			for (int I = 0; I < Many; ++I)
			{
				for (PlayerInput& One : All)
				{
					One = In.Input();
				}
				if (In.Bad)
				{
					break;
				}
				if (From + static_cast<uint32_t>(I) != RealTick || Astray)
				{
					continue; // had it, or something is missing before it, or it is no use until ours has been put right
				}
				Real->Step(TickTime, All.data());
				++RealTick;
				Lately = All;
				More = true;
				Gather(*Real, RealTick, true);
				if (RealTick % 60 == 0)
				{
					Sums[RealTick] = Packing::Sum(*Real);
					while (Sums.size() > 40)
					{
						Sums.erase(Sums.begin());
					}
				}
			}
			// How many of our own are in there. It is told for the newest tick, so it only counts once we have got that far.
			if (More && RealTick == From + static_cast<uint32_t>(Many))
			{
				Certain(Used);
			}
			if (const auto Ours = Sums.find(TheirSumTick); Ours != Sums.end() && Ours->second != TheirSum)
			{
				Astray = true;
			}
			Behind = Behind || More;
			return;
		}
		case Kind::Piece:
		{
			const uint8_t Id = In.Get<uint8_t>();
			const int TheirRound = In.Get<uint8_t>();
			const uint32_t Tick = In.Get<uint32_t>();
			const uint32_t Used = In.Get<uint32_t>();
			const uint32_t Size = In.Get<uint32_t>();
			const size_t Which = In.Get<uint16_t>();
			if (In.Bad || Where != Stage::Playing || TheirRound != (Round & 0xFF) || Size > 4000000 || Tick <= RealTick)
			{
				return;
			}
			if (Coming.empty() || Id != ComingId)
			{
				Coming.assign(Size, 0);
				Came.assign((Size + PieceSize - 1) / PieceSize, false);
				CameCount = 0;
				ComingId = Id;
				ComingTick = Tick;
			}
			const size_t At = Which * PieceSize;
			const size_t Long = Bytes.size() - In.At;
			if (Which >= Came.size() || Came[Which] || At + Long > Coming.size())
			{
				return;
			}
			std::copy(Bytes.begin() + static_cast<long>(In.At), Bytes.end(), Coming.begin() + static_cast<long>(At));
			Came[Which] = true;
			if (++CameCount < static_cast<int>(Came.size()))
			{
				return;
			}
			if (Packing::Unpack(Coming, *Real))
			{
				RealTick = ComingTick;
				Certain(Used);
				Sums.clear();
				Shows.clear();
				Astray = false;
				Behind = true;
				++Mended;
			}
			Coming.clear();
			return;
		}
		default:
			return;
		}
	}

	/** Everything we pressed up to this one is in the real dungeon now. */
	void Session::Certain(uint32_t Used)
	{
		while (!Pending.empty() && Pressed - static_cast<uint32_t>(Pending.size()) < Used)
		{
			Pending.pop_front();
		}
		Pressed = std::max(Pressed, Used);
	}
}
