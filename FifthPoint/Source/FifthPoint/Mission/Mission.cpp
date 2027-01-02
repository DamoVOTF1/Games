#include "Mission/Mission.h"

#include "Mission/Stalls.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace fp
{
	namespace
	{
		V3 Three(const std::vector<std::string>& In, size_t From = 0)
		{
			const auto At = [&](size_t I) { return I < In.size() ? std::strtof(In[I].c_str(), nullptr) : 0.f; };
			return {At(From), At(From + 1), At(From + 2)};
		}

		// Where things are in the Warthog, in her own metres. The same as in Tools/models/warthog.py.
		constexpr V3 DoorAt{-5.f, 112.f, 0.5f};
		constexpr V3 PadAt{-5.f, 74.f, Stalls::Floor};

		// Her small guns, and which way each of them looks. All but the last few have another on the port side
		struct Mount
		{
			V3 At, Out;
			bool bBoth;
		};
		constexpr Mount Mounts[] = {
			{{330.f, 48.f, 31.f}, {0.3f, 0.6f, 0.75f}, true}, {{290.f, 58.f, 34.f}, {0.f, 0.6f, 0.8f}, true}, {{160.f, 80.f, 36.f}, {0.f, 0.65f, 0.75f}, true},
			{{8.f, 90.f, 39.f}, {0.f, 0.65f, 0.75f}, true}, {{-46.f, 92.f, 39.f}, {0.f, 0.65f, 0.75f}, true}, {{-140.f, 84.f, 37.f}, {0.f, 0.65f, 0.75f}, true},
			{{-180.f, 80.f, 35.f}, {-0.2f, 0.65f, 0.7f}, true}, {{350.f, 36.f, -34.f}, {0.5f, 0.5f, -0.7f}, true}, {{262.f, 56.f, -43.f}, {0.f, 0.6f, -0.8f}, true},
			{{60.f, 82.f, -50.f}, {0.f, 0.65f, -0.75f}, true}, {{-50.f, 82.f, -50.f}, {0.f, 0.65f, -0.75f}, true}, {{-150.f, 74.f, -48.f}, {0.f, 0.65f, -0.75f}, true},
			{{60.f, 32.f, 65.f}, {0.4f, 0.3f, 0.85f}, true}, {{-180.f, 26.f, 62.f}, {-0.5f, 0.3f, 0.8f}, true}, {{-318.f, 62.f, 44.f}, {-0.75f, 0.4f, 0.5f}, true},
			{{-300.f, 60.f, -50.f}, {-0.75f, 0.4f, -0.5f}, true},
		};
		/** One of them, with the port side after the starboard one. */
		Mount MountAt(int Which)
		{
			Mount M = Mounts[Which / 2];
			if (Which % 2)
			{
				M.At.Y = -M.At.Y;
				M.Out.Y = -M.Out.Y;
			}
			return M;
		}
		constexpr int MountCount = 2 * static_cast<int>(sizeof(Mounts) / sizeof(Mounts[0]));
	}

	Mission::Mission(const Tuning& Tune, const std::string& Area)
	{
		const auto Text = [&](const std::string& S, const char* K) { return Tune.Text(Area, S, K); };
		const auto Number = [&](const std::string& S, const char* K) { return Tune.Number(Area, S, K); };
		const auto List = [&](const std::string& S, const char* K) { return Tune.List(Area, S, K); };

		Title = Text("Mission", "Title");
		Flown = Text("Mission", "Ship");
		Bound = Text("Mission", "Bound");
		System = Text("Mission", "System");
		Arrived = Text("Mission", "Arrived");
		Sky = Tune.Has(Area, "Mission", "Sky") ? Text("Mission", "Sky") : std::string();
		Mine.Read(Tune, Flown);
		Theirs.Read(Tune, "Ulysses");
		Guns.Read(Tune);
		Rules_.Read(Tune);
		const auto Shape = [&Tune](const std::string& Model, std::vector<Ball>& Balls, float& Mass, float& Reach) {
			Mass = Tune.Number("Shapes", Model, "Mass");
			if (Tune.Has("Shapes", Model, "Balls"))
			{
				const std::vector<std::string> All = Tune.List("Shapes", Model, "Balls");
				Reach = 0.f;
				for (size_t I = 0; I + 3 < All.size(); I += 4)
				{
					Ball B;
					B.At = Three(All, I);
					B.Size = std::strtof(All[I + 3].c_str(), nullptr);
					Balls.push_back(B);
					Reach = std::max(Reach, B.At.Length() + B.Size);
				}
			}
		};
		Shape(Flown, MyBalls, MyMass, MyAround);
		MyState.Air = Rules_.Air;
		for (const std::string& S : Tune.Sections(Area, "Page "))
		{
			Page P;
			P.Said.Id = S.substr(5);
			P.Said.Who = Text(S, "Who");
			P.Said.Text = Text(S, "Text");
			P.Said.Seconds = 1.5f + 0.062f * static_cast<float>(P.Said.Text.size());
			P.Rank = Text(S, "Rank");
			P.Show = Text(S, "Show");
			Pages.push_back(P);
		}
		BayWithin = Tune.Number("Flight", "Bay", "Within");
		BaySpeed = Tune.Number("Flight", "Bay", "Speed");
		BaySeconds = Tune.Number("Flight", "Bay", "Seconds");

		LiftFor = Tune.Number("Flight", "Launch", "Lift");
		GearFor = Tune.Number("Flight", "Launch", "Gear");
		TaxiAt = Tune.Number("Flight", "Launch", "Taxi");
		TaxiPush = Tune.Number("Flight", "Launch", "Push");
		LaunchClear = Tune.Number("Flight", "Launch", "Clear");
		LaunchGap = Tune.Number("Flight", "Launch", "Gap");
		LaunchCall = Tune.Number("Flight", "Launch", "Call");
		TorpedoSpeed = Tune.Number("Flight", "Torpedo", "Speed");
		GunReach = Tune.Number("Flight", "PointDefence", "Reach");
		GunWild = Tune.Number("Flight", "PointDefence", "Wild");
		GunEvery = Tune.Number("Flight", "PointDefence", "Every");
		Guard = Tune.Number("Flight", "Torpedo", "Guard");
		Battery.resize(static_cast<size_t>(MountCount));

		HarbourWithin = Tune.Number("Flight", "Harbour", "Within");
		HarbourSpeed = Tune.Number("Flight", "Harbour", "Speed");

		for (const std::string& S : Tune.Sections(Area, "Line "))
		{
			Line L;
			L.Id = S.substr(5);
			L.Who = Text(S, "Who");
			L.Text = Text(S, "Text");
			L.Seconds = 1.3f + 0.062f * static_cast<float>(L.Text.size());
			Lines.push_back(L);
		}
		const auto Named = [&](const std::string& Id) {
			for (int I = 0; I < static_cast<int>(Lines.size()); ++I)
			{
				if (Lines[static_cast<size_t>(I)].Id == Id)
				{
					return I;
				}
			}
			return -1;
		};
		const auto Several = [&](const std::string& S, const char* Key) {
			std::vector<int> Out;
			for (const std::string& Id : List(S, Key))
			{
				if (const int Which = Named(Id); Which >= 0)
				{
					Out.push_back(Which);
				}
			}
			return Out;
		};
		for (const std::string& S : Tune.Sections(Area, "Thing "))
		{
			Thing T;
			T.Id = S.substr(6);
			T.Name = Text(S, "Name");
			T.Model = Text(S, "Model");
			T.Long = Tune.Number("Ships", T.Model, "Long");
			T.bShown = !T.Name.empty();
			Shape(T.Model, T.Balls, T.Mass, T.Around);
			T.State.Air = Rules_.Air;
			T.Kind = Tune.Has("Ships", T.Model, "Class") ? Tune.Text("Ships", T.Model, "Class") : std::string();
			T.Badge = Tune.Has(Area, S, "Badge") ? Text(S, "Badge") : std::string();
			const auto What = [](const std::string& Does) {
				return Does == "Drift" ? Thing::Ways::Drift : Does == "Route" ? Thing::Ways::Route : Does == "Lead" ? Thing::Ways::Lead : Does == "Wing" ? Thing::Ways::Wing : Does == "Round" ? Thing::Ways::Round
					: Does == "Parked" ? Thing::Ways::Parked : Does == "Turning" ? Thing::Ways::Turning : Does == "Emerge" ? Thing::Ways::Emerge : Does == "Post" ? Thing::Ways::Post : Does == "Bomber" ? Thing::Ways::Bomber : Does == "Ferry" ? Thing::Ways::Ferry : Thing::Ways::Still;
			};
			T.Does = What(Text(S, "Does"));
			T.Now = T.Rest = Facing(Three(List(S, "At")), Three(List(S, "Facing")));
			if (T.Does != Thing::Ways::Still && T.Does != Thing::Ways::Parked)
			{
				T.Speed = Number(S, "Speed");
			}
			if (T.Does == Thing::Ways::Route)
			{
				const std::vector<std::string> All = List(S, "Route");
				for (size_t I = 0; I + 2 < All.size(); I += 3)
				{
					T.Route.push_back(Three(All, I));
				}
				T.Along = Number(S, "Along");
			}
			const bool bWing = T.Does == Thing::Ways::Wing || T.Does == Thing::Ways::Lead;
			if (bWing)
			{
				T.Slot = Three(List(S, "Slot"));
			}
			if (T.Does == Thing::Ways::Round)
			{
				T.Wide = Number(S, "Wide");
				T.Along = Number(S, "Along");
			}
			if (T.Does == Thing::Ways::Round || T.Does == Thing::Ways::Parked || T.Does == Thing::Ways::Turning)
			{
				T.Parent = Find(Text(S, "Of"));
				if (Tune.Has(Area, S, "Bay"))
				{
					T.Bay = static_cast<int>(Number(S, "Bay"));
					T.Now = T.Rest = Stalls::Stand(T.Bay);
				}
				T.Slot = T.Now.At;
				T.Gear = T.Bay > 0 ? 1.f : 0.f;
				if (T.Does == Thing::Ways::Parked && T.Parent >= 0)
				{
					T.Now = Things[static_cast<size_t>(T.Parent)].Now * T.Now;
				}
			}
			if (T.Does == Thing::Ways::Ferry)
			{
				T.Parent = Find(Text(S, "Of"));
				T.Host = Find(Text(S, "To"));
				T.Berth = Facing(Three(List(S, "Into")), Three(List(S, "IntoFacing")));
				T.Slot = Three(List(S, "Slot"));
			}
			if (T.Does == Thing::Ways::Emerge)
			{
				// On its way in, with its bow just at the way out
				T.From = Number(S, "From");
				T.Slow = Number(S, "Slow");
				T.Now.At = T.Rest.Point({-T.From - T.Long * 0.5f, 0.f, 0.f});
			}
			if (T.Does == Thing::Ways::Post)
			{
				T.Rest = Facing(Three(List(S, "Post")), Three(List(S, "PostFacing")));
			}
			T.bWaits = bWing || T.Does == Thing::Ways::Post || T.Does == Thing::Ways::Emerge || T.Does == Thing::Ways::Bomber;
			if (T.Does != Thing::Ways::Parked && Tune.Has(Area, S, "Bay"))
			{
				// Has to get out of there first
				T.Bay = static_cast<int>(Number(S, "Bay"));
				T.bStall = true;
				T.Gear = 1.f;
			}
			T.bHere = !T.bWaits;
			Epitaphs.push_back(-1);
			if (Tune.Has(Area, S, "Team"))
			{
				T.Team = static_cast<int>(Number(S, "Team"));
				T.Skill = Number(S, "Skill");
				Epitaphs.back() = Tune.Has(Area, S, "Out") ? Named(Text(S, "Out")) : -1;
			}
			Things.push_back(T);
		}
		for (const std::string& S : Tune.Sections(Area, "Step "))
		{
			Step One;
			One.Goal = Text(S, "Goal");
			One.Kind = Text(S, "Kind");
			One.Say = Several(S, "Say");
			if (Tune.Has(Area, S, "Send"))
			{
				One.Send = Find(Text(S, "Send"));
			}
			if (One.Kind == "Deliver")
			{
				One.Upto = static_cast<int>(Number(S, "Upto"));
			}
			if (One.Kind == "Land" || One.Kind == "Launch" || One.Kind == "Deliver")
			{
				One.Then = Several(S, "Then");
			}
			if (One.Kind == "Launch" && Tune.Has(Area, S, "Times"))
			{
				for (const std::string& Word : Tune.List(Area, S, "Times"))
				{
					One.Times.push_back(std::strtof(Word.c_str(), nullptr));
				}
			}
			if (One.Kind == "Follow")
			{
				One.Upto = static_cast<int>(Number(S, "Upto"));
				One.Mark = Tune.Has(Area, S, "Mark") ? Named(Text(S, "Mark")) : -1;
			}
			One.Cues = List(S, "Cues");
			if (One.Kind == "Reach" || One.Kind == "Near" || One.Kind == "Look")
			{
				One.On = Text(S, "On");
				One.At = Three(List(S, "At"));
				One.Size = Number(S, "Size");
			}
			if (One.Kind == "Throttle")
			{
				One.Speed = Number(S, "Speed");
			}
			if (One.Kind == "Fight")
			{
				for (const std::string& Id : List(S, "Marks"))
				{
					if (const int Which = Find(Id); Which >= 0)
					{
						One.Marks.push_back(Which);
					}
				}
				One.Hits = static_cast<int>(Number(S, "Hits"));
				One.Worth = static_cast<int>(Number(S, "Missile"));
				One.Most = Number(S, "Most");
				One.After = Number(S, "After");
				One.Won = Several(S, "Won");
				One.Lost = Several(S, "Lost");
			}
			if (One.Kind == "Strike")
			{
				for (const std::string& Id : List(S, "Marks"))
				{
					if (const int Which = Find(Id); Which >= 0)
					{
						One.Marks.push_back(Which);
					}
				}
				One.Hits = static_cast<int>(Number(S, "Hits"));
				One.Worth = static_cast<int>(Number(S, "Missile"));
				One.Torpedoes = static_cast<int>(Number(S, "Torpedoes"));
				One.Away = Number(S, "Away");
				One.First = Number(S, "First");
				One.Between = Number(S, "Between");
				One.Stay = Number(S, "Stay");
				One.Allowed = static_cast<int>(Number(S, "Allowed"));
				One.Won = Several(S, "Won");
				One.Lost = Several(S, "Lost");
				// Somewhere to keep them until they are fired
				for (int I = 0; I < One.Torpedoes * static_cast<int>(One.Marks.size()); ++I)
				{
					Thing T;
					T.Id = "Torpedo" + std::to_string(I + 1);
					T.Name = "Torpedo " + std::to_string(I + 1);
					T.Model = "Torpedo";
					T.Long = Tune.Number("Ships", T.Model, "Long");
					Shape(T.Model, T.Balls, T.Mass, T.Around);
					T.Does = Thing::Ways::Torpedo;
					T.Team = 2;
					T.bWaits = true;
					T.bHere = false;
					T.Need = One.Hits;
					Things.push_back(T);
					Epitaphs.push_back(-1);
				}
			}
			One.Test = Tune.Has(Area, S, "Test") ? Named(Text(S, "Test")) : -1;
			if (One.Kind == "Wait")
			{
				One.Seconds = Number(S, "Seconds");
				if (Tune.Has(Area, S, "Appraise"))
				{
					One.Appraise = Several(S, "Appraise");
				}
			}
			Steps.push_back(One);
		}
		Home = Find("Warthog");
		Chief = Find(Text("Formation", "Leader"));
		Leader = Chief >= 0 ? Things[static_cast<size_t>(Chief)].Name : std::string();
		if (Tune.Has(Area, "Formation", "Ahead"))
		{
			Ahead = Number("Formation", "Ahead");
		}
		Behind = Number("Formation", "Behind");
		Below = Number("Formation", "Below");
		Near = Number("Formation", "Near");
		Warn = Number("Formation", "Warn");
		WarnAfter = Number("Formation", "WarnAfter");
		Far = Number("Formation", "Far");
		FarAfter = Number("Formation", "FarAfter");
		Mild = Several("Formation", "Say");
		Firm = Several("Formation", "SayFar");
		Returned = Several("Formation", "SayBack");
		if (Tune.Has(Area, "Formation", "SayLand"))
		{
			Missed = Several("Formation", "SayLand");
		}
		if (Tune.Has(Area, "Range", "Middle"))
		{
			Range = Find(Text("Range", "Middle"));
			RangeWithin = Number("Range", "Within");
			Stand = Three(List("Range", "Wing"));
			Leaving = Several("Range", "SayLeaving");
			Careful = Several("Range", "SayCareful");
			Cheers = Several("Range", "SayKill");
			if (Tune.Has(Area, "Range", "SaySix"))
			{
				Six = Several("Range", "SaySix");
				Obituary = Several("Range", "SayOut");
			}
			if (Tune.Has(Area, "Range", "SayBearing"))
			{
				Bearing = Several("Range", "SayBearing");
				Loosed_ = Several("Range", "SayTorpedoes");
				Engaging = Several("Range", "SayGuns");
				Impacts = Several("Range", "SayImpact");
				Released = Several("Range", "SayRelease");
			}
		}
		SayHit = Several("Damage", "SayHit");
		SayFriend = Several("Damage", "SayFriend");
		SayFixed = Several("Damage", "SayFixed");
		SayDown = Several("Damage", "SayDown");
		SayFail = Several("Damage", "SayFail");
		std::vector<Track::Point> Points;
		const auto Add = [&](const char* Key, const Place& Base) {
			const std::vector<std::string> All = List("Path", Key);
			for (size_t I = 0; I + 3 < All.size(); I += 4)
			{
				Points.push_back({Base.Point(Three(All, I)), std::strtof(All[I + 3].c_str(), nullptr)});
			}
		};
		const Place Her = Home >= 0 ? Things[static_cast<size_t>(Home)].Rest : Place();
		Add("Out", Place());
		if (Tune.Has(Area, "Path", "Pattern"))
		{
			Add("Pattern", Her);
		}
		Path.Build(Points);
		Points.clear();
		for (const std::string& One : List("Path", "Waypoints"))
		{
			Ways.push_back(Path.Corner(std::atoi(One.c_str()) - 1));
		}
		if (Tune.Has(Area, "Path", "Land"))
		{
			Add("Land", Her);
			Down.Build(Points);
		}
		if (Tune.Has(Area, "Start", "Aboard"))
		{
			// In the bay, with the door ahead
			bAboard = true;
			MyBay = static_cast<int>(Number("Start", "Bay"));
			Me.Now = Berth(MyBay);
			Me.Throttle = 0.35f;
			Gear = 1.f;
			bGearDown = true;
			Led = Path.Nearest(Berth(MyBay, 1.f, 60.f + LaunchClear).At, 0.f, 1500.f) + Behind + std::max(0.f, Ahead);
		}
		else
		{
			Cross = 0.f;
			Me.Now = Facing({}, {1.f, 0.f, 0.f});
			Me.Throttle = 0.35f;
			Me.Going = Me.Now.X * 200.f; // thrown out, and slowing down
		}
		Begin(0);
	}

	bool Mission::Fighting() const
	{
		const Step* S = Doing();
		return S && (S->Kind == "Fight" || S->Kind == "Strike") && !bOver_ && !bFailed && Dead < 0.f;
	}

	bool Mission::Striking() const
	{
		return Fighting() && Doing()->Kind == "Strike";
	}

	float Mission::Until(const Thing& T) const
	{
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		return (Ship.Point(T.Aim) - T.Now.At).Length() / std::max(20.f, T.Going.Length());
	}

	int Mission::Left(int Team) const
	{
		int Many = Team == 1 && !bOut ? 1 : 0;
		for (const Thing& T : Things)
		{
			Many += T.Team == Team && !T.bOut ? 1 : 0;
		}
		return Many;
	}

	bool Mission::Watching() const
	{
		// Until she is nearly all the way in
		return bAboard && Home >= 0 && (!Things[static_cast<size_t>(Home)].bHere || Things[static_cast<size_t>(Home)].Age < 15.2f);
	}

	int Mission::Waypoint(V3& Out) const
	{
		if (!WithWing() || WayNow >= static_cast<int>(Ways.size()))
		{
			return 0;
		}
		Out = Path.At(Ways[static_cast<size_t>(WayNow)]).At;
		return WayNow + 1;
	}

	void Mission::Harden(const std::string& Model, const std::shared_ptr<Walls>& Solid)
	{
		for (Thing& T : Things)
		{
			if (T.Model == Model)
			{
				T.Solid = Solid;
			}
		}
	}

	int Mission::Find(const std::string& Id) const
	{
		for (int I = 0; I < static_cast<int>(Things.size()); ++I)
		{
			if (Things[static_cast<size_t>(I)].Id == Id)
			{
				return I;
			}
		}
		return -1;
	}

	Place Mission::Door() const
	{
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		return Ship * Facing(DoorAt, {0.f, -1.f, 0.f});
	}

	Place Mission::Pad() const
	{
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		return Ship * Facing(PadAt, {0.f, -1.f, 0.f});
	}

	Place Mission::Berth(int Bay, float Up, float Along) const
	{
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		return Ship * Stalls::WayOut(Bay, Up, Along);
	}

	void Mission::Begin(int Which)
	{
		Now = Which;
		InStep = 0.f;
		Held = 0.f;
		bGone = false;
		PaceWas = LedSpeed;
		if (const Step* S = Doing())
		{
			Queue.insert(Queue.end(), S->Say.begin(), S->Say.end());
			if (!S->Appraise.empty() && !S->Say.empty())
			{
				// After the first thing that is said, and before the rest
				const int Best = static_cast<int>(S->Appraise.size()) - 1;
				Queue.insert(Queue.end() - static_cast<std::ptrdiff_t>(S->Say.size()) + 1, S->Appraise[static_cast<size_t>(Within(MyKills, 0, Best))]);
			}
			for (Thing& T : Things)
			{
				T.bMark = false;
			}
			bBrought = false;
			if (S->Send >= 0)
			{
				Thing& T = Things[static_cast<size_t>(S->Send)];
				if (T.Stage == Thing::Trip::Aboard)
				{
					T.Stage = Thing::Trip::Leaving;
					T.InStage = 0.f;
				}
			}
			if (S->Kind == "Strike")
			{
				bOver_ = bOut = bWon = false;
				bFought = bStruck = true;
				FightFor = OutFor = 0.f;
				MyKills = Fired = Coming = StoppedByWing = StoppedByGuns = Through = Wave = 0;
				NextWave = S->First;
				bEngaged = false;
			}
			if (S->Kind == "Fight")
			{
				// Everybody starts with nothing against them
				bOver_ = bOut = bWon = false;
				bFought = true;
				FightFor = OutFor = SinceSix = Chased = 0.f;
				MyHits = MyKills = 0;
				MyNeed = S->Hits;
				MyLast = -1;
				std::fill(std::begin(MyParts), std::end(MyParts), 0);
				for (Thing& T : Things)
				{
					if (T.Team > 0)
					{
						T.Hits = T.Kills = 0;
						T.Need = S->Hits;
						T.Last = -1;
						std::fill(std::begin(T.Parts), std::end(T.Parts), 0);
						T.bOut = T.bDead;
						T.Foe = -2;
						T.Rockets = Guns.Bank;
						T.Rounds = 0;
						T.Think = T.Dodge = T.Idle = 0.f;
						T.Trigger = Dice.In(1.f, 2.5f);
						T.Rocket = Dice.In(9.f, 20.f);
					}
				}
				for (const int Foe : S->Marks)
				{
					Things[static_cast<size_t>(Foe)].bMark = !Things[static_cast<size_t>(Foe)].bDead;
				}
			}
			for (const std::string& Cue : S->Cues)
			{
				const int Who = Find(Cue);
				if (Who < 0)
				{
					continue;
				}
				Thing& T = Things[static_cast<size_t>(Who)];
				if (T.bDead)
				{
					continue;
				}
				T.Age = 0.f;
				if (T.bHere && (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing))
				{
					continue; // came out ahead of the player, and is waiting
				}
				T.bHere = true;
				if (T.Does == Thing::Ways::Lead)
				{
					Led = Path.Nearest(Me.Now.At, 0.f, Ahead >= 0.f ? 1500.f : 1e6f) + Behind + (Ahead >= 0.f ? Ahead : 160.f);
					LedSpeed = 45.f;
				}
				if (Ahead >= 0.f && (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing))
				{
					// Waiting for the player, in their places
					T.Now = Post(T.Slot);
					T.Going = T.Now.X * LedSpeed;
					T.Spin = {};
				}
				else if (T.Does == Thing::Ways::Post)
				{
					// Already on its way out there
					T.Going = T.Now.X * 90.f;
				}
				else if (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing)
				{
					// Comes up from behind, so that they are first seen going past
					T.Now = Me.Now;
					T.Now.At = Me.Now.Point({-420.f + T.Slot.X, T.Slot.Y * 2.f, 34.f});
					T.Going = Me.Going + Me.Now.X * 90.f;
				}
				Events.push_back({Happening::Cue, Who});
			}
		}
	}

	bool Mission::Target(V3& Out) const
	{
		const Step* S = Doing();
		if (!S || Cross < Crossing || bAboard)
		{
			return false;
		}
		if (S->Kind == "Land")
		{
			// Not through her, for anybody who is on the wrong side: over the top, and down again
			const Place& Her = Things[static_cast<size_t>(Home)].Now;
			const V3 In = Her.Inside(Me.Now.At);
			const bool bAtDoor = bGuided || (std::fabs(In.X + 5.f) < 34.f && std::fabs(In.Z) < 16.f && In.Y > 60.f);
			if (!bAtDoor && In.Y >= 125.f && In.Y < 520.f && std::sqrt(Sq(In.X + 5.f) + Sq(In.Z)) > 0.32f * (In.Y - 60.f))
			{
				// On the right side of her, but not in line. Out a bit, and round to it
				Out = Her.Point({-5.f, 720.f, 20.f});
				return true;
			}
			if (!bAtDoor && In.Y < 125.f)
			{
				const bool bClear = In.Z > 215.f || std::fabs(In.X) > 560.f || In.Y < -900.f;
				Out = Her.Point(bClear ? V3{-5.f, 760.f, In.Y < -900.f ? 420.f : 230.f} : V3{In.X, In.Y - 60.f, 420.f});
				return true;
			}
			// Through the middle of the door, and not at the pad, which is lower than the sill
			Out = Door().Point({bGuided ? 12.f : -40.f, 0.f, 0.f});
			if (const float Along = Down.Nearest(Me.Now.At, 0.f, 1e6f); !bGuided && Along < Down.Length() - 150.f)
			{
				Out = Down.At(Along + 130.f).At;
			}
			return true;
		}
		if (WithWing())
		{
			Out = Slot().At;
			return true;
		}
		if (Shooting())
		{
			if (Guns.Target < 0)
			{
				return false;
			}
			Out = Things[static_cast<size_t>(Guns.Target)].Now.At;
			return true;
		}
		if (S->Kind != "Reach" && S->Kind != "Near" && S->Kind != "Look")
		{
			return false;
		}
		const int On = S->On.empty() ? -1 : Find(S->On);
		Out = On >= 0 ? Things[static_cast<size_t>(On)].Now.Point(S->At) : S->At;
		return true;
	}

	void Mission::Move(Thing& T, float Dt)
	{
		if (T.bDead)
		{
			return;
		}
		if (T.Does == Thing::Ways::Ferry)
		{
			T.Age += Dt;
			Carry(T, Dt); // which is here as soon as the ship that it is in is
			return;
		}
		if (!T.bHere)
		{
			return;
		}
		T.Age += Dt;
		const Place Before = T.Now;
		const V3 Was = T.Now.At;
		switch (T.Does)
		{
		case Thing::Ways::Drift:
			// Under way from the moment it is wanted
			T.Now.At = T.Now.At + T.Now.X * (T.Speed * Dt);
			T.Plume = 0.75f;
			break;
		case Thing::Ways::Turning:
			if (T.Parent >= 0)
			{
				const Place& Middle = Things[static_cast<size_t>(T.Parent)].Now;
				T.Along += T.Speed * Pi / 180.f * Dt;
				T.Now = Middle * Turned(Place(), T.Along, 0.f, 0.f);
				T.Now.At = Middle.Point(T.Slot);
			}
			return;
		case Thing::Ways::Emerge:
			// Eight hundred metres of her, and she comes out at a walk and takes half a minute to stop
			T.Now.At = T.Rest.Point({-(T.From + T.Long * 0.5f) * std::exp(-T.Age / T.Slow), 0.f, 0.f});
			T.Plume = 0.25f + 0.75f * std::exp(-T.Age / T.Slow);
			break;
		case Thing::Ways::Parked:
			T.Now = Things[static_cast<size_t>(T.Parent)].Now * T.Rest;
			return;
		case Thing::Ways::Post:
			if (Fighting() && !T.bOut)
			{
				Dog(T, static_cast<int>(&T - Things.data()), Dt);
			}
			else if (bFought && Range >= 0)
			{
				// Out of it, and watching the rest
				const Place& Middle = Things[static_cast<size_t>(Range)].Now;
				const V3 At = Middle.At + Stand + V3{T.Rest.At.X * 0.02f, T.Rest.At.Y - 2600.f, 60.f};
				Go(T, Facing(At, Middle.At - At), Theirs.Cruise, Dt);
			}
			else
			{
				Go(T, T.Rest, Theirs.Burn, Dt);
			}
			return;
		case Thing::Ways::Bomber: Bomb(T, Dt); return;
		case Thing::Ways::Torpedo: Run(T, Dt); return;
		case Thing::Ways::Route:
		{
			if (T.Route.size() < 3)
			{
				break;
			}
			// Along a smooth line through every place on the list, and round again
			const int N = static_cast<int>(T.Route.size());
			const auto On = [&](float U) {
				const int I = static_cast<int>(std::floor(U));
				const float F = U - static_cast<float>(I);
				const auto P = [&](int K) { return T.Route[static_cast<size_t>(((I + K) % N + N) % N)]; };
				const V3 A = P(-1), B = P(0), C = P(1), D = P(2);
				return (B * 2.f + (C - A) * F + (A * 2.f - B * 5.f + C * 4.f - D) * (F * F) + (B * 3.f - A - C * 3.f + D) * (F * F * F)) * 0.5f;
			};
			const V3 Slope = On(T.Along + 0.01f) - On(T.Along - 0.01f);
			T.Along += T.Speed * Dt / std::max(1.f, Slope.Length() * 50.f);
			T.Along = std::fmod(T.Along, static_cast<float>(N));
			const V3 At = On(T.Along);
			T.Now = Blend(T.Now, Facing(At, On(T.Along + 0.02f) - At), std::min(1.f, Dt * 2.5f));
			T.Now.At = At;
			T.Plume = 0.6f;
			break;
		}
		case Thing::Ways::Round:
		{
			const Place& Middle = Things[static_cast<size_t>(T.Parent)].Now;
			T.Along += T.Speed * Dt / std::max(1.f, T.Wide);
			const auto On = [&](float A) { return Middle.Point(T.Slot + V3{std::cos(A) * T.Wide, std::sin(A) * T.Wide * 0.55f, std::sin(A * 2.f) * 40.f}); };
			const V3 At = On(T.Along);
			// There is no air to lean on. It is held in its circle by the jets on the outside of it
			T.Now = Facing(At, On(T.Along + 0.02f) - At, V3{0.f, 0.f, 1.f});
			T.Plume = 0.7f;
			break;
		}
		case Thing::Ways::Lead:
		case Thing::Ways::Wing:
		{
			if (T.bStall)
			{
				return; // Throw does this
			}
			if (Striking())
			{
				Chase(T, static_cast<int>(&T - Things.data()), Dt);
				return;
			}
			if (WithWing() || bAboard)
			{
				const Place To = Post(T.Slot);
				Steer(T, To, To.X * LedSpeed, Dt);
			}
			else if (Fighting() && Range >= 0)
			{
				if (!T.bOut)
				{
					Dog(T, static_cast<int>(&T - Things.data()), Dt);
				}
				else
				{
					// Out of the line of fire, watching
					const Place& Middle = Things[static_cast<size_t>(Range)].Now;
					const V3 At = Middle.At + Stand + V3{T.Slot.Y * 1.4f, T.Slot.X, 0.f};
					Go(T, Facing(At, Middle.At - At), Theirs.Cruise, Dt);
				}
			}
			else if (Down.IsEmpty())
			{
				// Nowhere in particular to be, so beside the player
				Place To = Me.Now;
				To.At = Me.Now.Point({60.f + T.Slot.X, 46.f + T.Slot.Y * 1.3f, 12.f});
				Steer(T, To, Me.Going, Dt);
			}
			else
			{
				// Out of the way, above the door, until the player is down
				Place To = Door();
				To.At = Door().Point({-380.f + T.Slot.X, T.Slot.Y * 1.6f, 210.f});
				Go(T, To, TopAt(T.Now.At, Theirs.Cruise), Dt);
			}
			return;
		}
		default: return;
		}
		if (Dt > 0.f)
		{
			Feel(T, Before, Dt);
			T.Going = (T.Now.At - Was) * (1.f / Dt);
		}
	}

	void Mission::Carry(Thing& T, float Dt)
	{
		if (T.Parent < 0 || T.Host < 0)
		{
			return;
		}
		const Place From_ = Things[static_cast<size_t>(T.Parent)].Now, Host = Things[static_cast<size_t>(T.Host)].Now;
		const Place Was = T.Now;
		const auto Next = [&T](Thing::Trip To) {
			T.Stage = To;
			T.InStage = 0.f;
		};
		T.InStage += Dt;
		T.bHere = Things[static_cast<size_t>(T.Parent)].bHere;
		switch (T.Stage)
		{
		case Thing::Trip::Aboard:
			T.Now = From_ * T.Rest;
			T.Going = Things[static_cast<size_t>(T.Parent)].Going;
			T.Plume = 0.f;
			return;
		case Thing::Trip::Leaving:
		{
			// Off the floor, along the lane at a walk, and the engines only once it is outside
			const float Up = Smooth(0.f, 3.f, T.InStage);
			const float Out = std::max(0.f, T.InStage - 2.5f);
			const float Top = T.Gone > 130.f ? 70.f : 16.f;
			T.Pace = Out > 0.f ? std::min(Top, T.Pace + (T.Gone > 130.f ? 22.f : 6.f) * Dt) : 0.f;
			T.Gone += T.Pace * Dt;
			T.Now = From_ * T.Rest;
			T.Now.At = T.Now.Point({T.Gone, 0.f, 7.f * Up + 6.f * Smooth(0.f, 90.f, T.Gone)});
			T.Plume = T.Gone > 130.f ? 0.6f : 0.15f;
			if (T.Gone > 300.f)
			{
				T.Age = 0.f;
				Next(Thing::Trip::With);
			}
			break;
		}
		case Thing::Trip::With:
		{
			const Place To = Post(T.Slot);
			if (WithWing() && (To.At - T.Now.At).Length() < 2600.f && Doing()->Send < 0)
			{
				Steer(T, To, To.X * LedSpeed, Dt);
			}
			else
			{
				// Until they come by
				Go(T, From_ * Facing({40.f, 400.f, 8.f}, {1.f, 0.2f, 0.f}), 50.f, Dt);
			}
			if (Doing() && Doing()->Kind == "Deliver")
			{
				Next(Thing::Trip::Going);
			}
			return;
		}
		case Thing::Trip::Going:
		{
			Place Mouth = Host * T.Berth;
			Mouth.At = Mouth.Point({-210.f, 0.f, 9.f});
			Go(T, Mouth, 80.f, Dt);
			if ((Mouth.At - T.Now.At).Length() < 24.f && T.Going.Length() < 20.f)
			{
				T.Began = T.Now;
				Next(Thing::Trip::Docking);
			}
			return;
		}
		case Thing::Trip::Docking:
		{
			// In over the sill, and down
			constexpr float Long_ = 13.f;
			const float Done_ = Clamp(T.InStage / Long_, 0.f, 1.f);
			const Place To = Host * T.Berth;
			T.Now = Blend(T.Began, To, Smooth(0.f, 0.45f, Done_));
			T.Now.At = Lerp(T.Began.At, To.At + To.Z * 7.f, Smooth(0.f, 0.86f, Done_)) - To.Z * (7.f * Smooth(0.72f, 1.f, Done_));
			T.Plume = 0.15f * (1.f - Done_);
			if (Done_ >= 1.f)
			{
				Next(Thing::Trip::There);
			}
			break;
		}
		case Thing::Trip::There:
			T.Now = Host * T.Berth;
			T.Going = {};
			T.Plume = 0.f;
			return;
		}
		if (Dt > 0.f)
		{
			Feel(T, Was, Dt);
			T.Going = (T.Now.At - Was.At) * (1.f / Dt);
		}
	}

	void Mission::Feel(Thing& T, const Place& Was, float Dt)
	{
		// For whatever is only moved along a line: what its jets would have had to do to make it go like that
		const V3 Going = (T.Now.At - Was.At) * (1.f / Dt);
		if (T.Age > 2.f * Dt)
		{
			const V3 Spin{Dot(T.Now.X, Was.Y) / Dt, Dot(T.Now.X, Was.Z) / Dt, -Dot(T.Now.Y, Was.Z) / Dt};
			T.Push = Ease(T.Push, T.Now.InsideWay((Going - T.Going) * (1.f / Dt)), 8.f, Dt);
			T.Twist = Ease(T.Twist, (Spin - T.Spin) * (1.f / Dt), 8.f, Dt);
			T.Spin = Spin;
		}
	}

	void Mission::Swing(Thing& T, const Place& To, float Dt)
	{
		// Turned by its jets: they have to start it, and they have to stop it again
		const V3 Gone{std::atan2(Dot(To.X, T.Now.Y), Dot(To.X, T.Now.X)), std::asin(Clamp(Dot(To.X, T.Now.Z), -1.f, 1.f)), std::atan2(-Dot(To.Y, T.Now.Z), Dot(To.Y, T.Now.Y))};
		const float Grip = std::max(0.06f, Smooth(0.2f, 3.5f, T.SinceHit)) * (0.5f + 0.5f * T.State.Of(Device::Engines));
		const auto One = [&](float Left, float Now_, float Most) {
			const float Want = Clamp(Left * 2.6f, -Most, Most);
			return Clamp((Want - Now_) * 6.f, -Most * 3.2f, Most * 3.2f) * Grip;
		};
		const V3 Twist{One(Gone.X, T.Spin.X, Theirs.TurnRate), One(Gone.Y, T.Spin.Y, Theirs.PitchRate), One(Gone.Z, T.Spin.Z, Theirs.RollRate * 0.6f)};
		T.Spin = T.Spin + Twist * Dt;
		T.Now = Turned(T.Now, T.Spin.X * Dt, T.Spin.Y * Dt, T.Spin.Z * Dt);
		T.Twist = Ease(T.Twist, Twist, 20.f, Dt);
	}

	float Mission::TopAt(const V3& At, float Top) const
	{
		// The same limit as for the player
		const bool bNear = Home >= 0 && (At - Things[static_cast<size_t>(Home)].Now.At).Length() < HarbourWithin;
		return bNear ? std::min(Top, HarbourSpeed) : Top;
	}

	V3 Mission::Around(const Thing& T, const V3& Way, float Room) const
	{
		V3 Out = Way;
		for (const Thing& Big : Things)
		{
			if (Big.Solid && Big.bHere && Big.Long < 2000.f)
			{
				const V3 To = Big.Now.At - T.Now.At;
				const float Wide_ = Big.Long * 0.5f + Room;
				const V3 On = T.Going.Length() > 5.f ? T.Going.Unit() : Way;
				const float Ahead_ = Dot(To, On);
				if (To.Length() < Wide_ + 380.f && Ahead_ > 0.f && (To - On * Ahead_).Length() < Wide_ && Dot(To, Way) > 0.f)
				{
					Out = (On * 0.6f - (To - On * Ahead_).Unit()).Unit();
				}
			}
		}
		return Out;
	}

	void Mission::Go(Thing& T, const Place& To, float Top, float Dt)
	{
		const V3 Gone_ = To.At - T.Now.At;
		const float Left_ = Gone_.Length();
		if (Left_ < 45.f && T.Going.Length() < 26.f)
		{
			// There. The small jets do the rest
			V3 Want = Gone_ * 0.35f;
			if (Want.Length() > 9.f)
			{
				Want = Want.Unit() * 9.f;
			}
			Fly(T, Want, Dt, 0.35f);
			Swing(T, Facing(T.Now.At, To.X, To.Z), Dt);
			return;
		}
		const V3 Way = Left_ > 160.f ? Around(T, Gone_.Unit(), 35.f) : Gone_.Unit();
		// Turned towards it first, because the engine only pushes one way
		const float On = std::max(0.f, Dot(Way, T.Now.X));
		const float Pace = Clamp(Left_ * 0.24f, 6.f, Top) * (0.30f + 0.70f * On * On);
		Fly(T, Lerp(T.Now.X, Way, 0.30f).Unit() * Pace, Dt, 0.45f);
		Place Face = Facing(T.Now.At, Way, T.Now.Z);
		Face = Turned(Face, 0.f, 0.f, Clamp(Dot(Way, T.Now.Y) * 0.8f, -0.7f, 0.7f));
		Swing(T, Face, Dt);
	}

	V3 Mission::Avoid(const Thing& T, const V3& Want) const
	{
		// Whoever would come too close in the next couple of seconds, if nobody did anything about it
		V3 Out = Want;
		const auto From_ = [&](const V3& At, const V3& Going_, float Reach) {
			const V3 Gone_ = At - T.Now.At, Rate = Going_ - T.Going;
			const float Room = Reach + T.Around + 7.f;
			if (Gone_.Length() > 700.f)
			{
				return;
			}
			const float When = Clamp(-Dot(Gone_, Rate) / std::max(1.f, Dot(Rate, Rate)), 0.f, 2.4f);
			const V3 Then = Gone_ + Rate * When;
			if (Then.Length() < Room)
			{
				const V3 Side = Then.Length() > 0.5f ? -Then.Unit() : T.Now.Z;
				Out = Out + Side * ((Room - Then.Length()) * 3.2f + 14.f);
			}
		};
		// Unless this is the player, with the computer flying
		if (!bAboard && Dock <= 0.f && Dead < 0.f && (T.Now.At - Me.Now.At).Length() > 0.01f)
		{
			From_(Me.Now.At, Me.Going, MyAround);
		}
		for (const Thing& One : Things)
		{
			if (&One != &T && !One.Balls.empty() && CanTouch(One))
			{
				From_(One.Now.At, One.Going, One.Around);
			}
		}
		return Out;
	}

	void Mission::Fly(Thing& T, const V3& Going, float Dt, float Hard)
	{
		V3 Want = Avoid(T, Going);
		// It takes a moment to get hold of a ship that has just been hit, and there is no doing anything without an engine
		const float Can = T.State.Of(Device::Engines), Grip = std::max(0.06f, Smooth(0.2f, 3.5f, T.SinceHit));
		Hard *= Grip * (T.State.Works_(Device::Engines, Rules_) ? 0.35f + 0.65f * Can : 0.f);
		const float Top = Theirs.Burn * 1.04f * (0.35f + 0.65f * Can); // no faster than the player, but for a little to catch up with
		if (Want.Length() > Top)
		{
			Want = Want.Unit() * Top;
		}
		// Hard along the nose, where the engine is, and less hard any other way, where there are only jets
		V3 Push = T.Now.InsideWay((Want - T.Going) * 2.4f);
		Push = {Clamp(Push.X, -80.f * Hard, 95.f * Hard), Clamp(Push.Y, -70.f * Hard, 70.f * Hard), Clamp(Push.Z, -70.f * Hard, 70.f * Hard)};
		T.Push = Ease(T.Push, Push, 20.f, Dt);
		T.Going = T.Going + T.Now.Way(Push) * Dt;
		T.Now.At = T.Now.At + T.Going * Dt;
		for (const Thing& Big : Things)
		{
			if (T.SinceHit > 6.f && Big.Solid && (Big.Now.At - T.Now.At).Length() < Big.Long)
			{
				if (const Walls::Touch Hit = Big.Solid->Meet(Big.Now.Inside(T.Now.At), 9.f); Hit.bHit)
				{
					const V3 Out = Big.Now.Way(Hit.Out);
					T.Now.At = T.Now.At + Out * Hit.Deep;
					T.Going = T.Going + Out * std::max(0.f, 4.f - Dot(T.Going, Out));
				}
			}
		}
		T.Plume = T.State.Works_(Device::Engines, Rules_) ? Ease(T.Plume, Clamp(0.14f + T.Going.Length() / 420.f + Push.X / 130.f, 0.05f, 1.f), 6.f, Dt) : 0.f;
	}

	void Mission::Steer(Thing& T, const Place& Post_, const V3& Pace, float Dt)
	{
		V3 To = Post_.At;
		// If where it wants to be is inside a ship, it holds further out
		for (const Thing& Big : Things)
		{
			if (Big.Solid && (Big.Now.At - To).Length() < Big.Long)
			{
				if (const Walls::Touch Hit = Big.Solid->Meet(Big.Now.Inside(To), 26.f); Hit.bHit)
				{
					To = To + Big.Now.Way(Hit.Out) * Hit.Deep;
				}
			}
		}
		const V3 Gone = To - T.Now.At;
		V3 Want = Pace + Gone * (1.1f * Clamp(T.Age / 6.f, 0.25f, 1.f));
		// Never on top of the player, who has less practice
		const V3 Clear = T.Now.At - Me.Now.At;
		if (Clear.Length() < 27.f && Clear.Length() > 0.01f)
		{
			Want = Want + Clear.Unit() * ((27.f - Clear.Length()) * 16.f);
		}
		Fly(T, Want, Dt);
		const float Speed = T.Going.Length();
		// Points where it is going when that matters, and otherwise the way the formation does
		const V3 Way = Lerp(Post_.X, T.Going.Unit(), Smooth(25.f, 140.f, Speed) * Smooth(10.f, 90.f, Gone.Length()));
		Place Face = Facing(T.Now.At, Way, Post_.Z);
		Face = Turned(Face, 0.f, 0.f, Clamp(Dot(Gone, Face.Y) * 0.02f, -0.8f, 0.8f));
		Swing(T, Face, Dt);
			}

	bool Mission::WithWing() const
	{
		const Step* S = Doing();
		return S && !Path.IsEmpty() && (S->Kind == "Form" || S->Kind == "Follow" || S->Kind == "Hold" || S->Kind == "Deliver");
	}

	Place Mission::Post(const V3& In) const
	{
		// Along the path and not straight back from the leader, so that everybody turns in the same place
		Place P = Path.At(Led + In.X);
		P.At = P.At + P.Y * In.Y + P.Z * In.Z;
		return P;
	}

	Place Mission::Slot() const
	{
		return Post({-Behind, 0.f, -Below});
	}

	void Mission::Skip()
	{
		while (Cross < Crossing - 0.65f || Watching())
		{
			Advance(1.f / 60.f, Hands());
		}
	}

	void Mission::Lead(float Dt)
	{
		if (!WithWing() || Chief < 0 || !Things[static_cast<size_t>(Chief)].bHere)
		{
			return;
		}
		float Want = Path.Speed(Led);
		if (Doing()->Kind == "Form")
		{
			Want = std::min(Want, 50.f);
		}
		if (bWaitsForGo())
		{
			Want = std::min(Want, std::max(45.f, PaceWas));
		}
		if (Doing()->Kind == "Hold")
		{
			// To the end of it, and there he stops
			Want = std::min(Want, (Path.Length() - Led) * 0.3f);
		}
		if (Doing()->Kind == "Deliver")
		{
			// He waits outside until it is in
			Want = std::min(Want, std::max(0.f, Path.Corner(Doing()->Upto - 1) - Led) * 0.3f);
		}
		// He does not leave anybody behind, but he does not stop for them either until they are a long way back.
		const float Back = Led - Behind - Path.Nearest(Me.Now.At, Led - Behind, 1600.f);
		Want *= 1.f - 0.88f * Smooth(80.f, 650.f, std::max(Back, Off - 100.f));
		LedSpeed += Clamp(Want - LedSpeed, -62.f * Dt, 60.f * Dt);
		Led = std::min(Path.Length(), Led + LedSpeed * Dt);
	}

	void Mission::Watch(float Dt, const Hands& Do)
	{
		SinceTold += Dt;
		const auto Say = [&](int Which_) {
			Queue.insert(Queue.begin(), Which_);
			Gap = 0.f;
			SinceTold = 0.f;
		};
		const auto Tell = [&](const std::vector<int>& From_) {
			if (!From_.empty() && Saying < 0 && SinceTold > 9.f)
			{
				Say(From_[static_cast<size_t>(Told++) % From_.size()]);
			}
		};
		// Each time he has to say something he has less patience left, and it does not come back. The last two are for ever after
		const auto Scold = [&](const std::vector<int>& From_) {
			// Once he has run out of things to say he says them less often
			// Nobody is told off for what their ship cannot do
			if (!From_.empty() && Works(Device::Engines) && Works(Device::Radar) && MyState.Since > 15.f && Saying < 0 && SinceTold > (Temper > static_cast<int>(From_.size()) ? 22.f : 9.f))
			{
				const int Last = static_cast<int>(From_.size()) - 1;
				Say(From_[static_cast<size_t>(Temper <= Last ? Temper : Last - (Temper - Last) % 2)]);
				++Temper;
				bScolded = true;
			}
		};
		if (bScolded && Strayed == 0 && Off < Near && WithWing() && Saying < 0 && Queue.empty() && !Returned.empty())
		{
			const int Last = static_cast<int>(Returned.size()) - 1;
			Say(Returned[static_cast<size_t>(Within(Temper / 2, 0, Last))]);
			bScolded = false;
		}
		if (!WithWing() || Chief < 0 || !Things[static_cast<size_t>(Chief)].bHere)
		{
			bMatched = false;
			Me.Hold = -1.f;
			const Step* S = Doing();
			if (S && S->Kind == "Land" && Dock <= 0.f && !bGuided && !Down.IsEmpty() && InStep > 6.f)
			{
				// On their own, but there is still a line to keep to
				const float Along = Down.Nearest(Me.Now.At, 0.f, 1e6f);
				Off = (Down.At(Along).At - Me.Now.At).Length();
				bJoined = bJoined || Off < Warn;
				Astray = bJoined && Off > Warn * 1.6f ? Astray + Dt : 0.f;
				const int Was = Strayed;
				Strayed = Astray > WarnAfter ? 1 : Off < Warn ? 0 : Strayed;
				if (Strayed > Was)
				{
					++Warnings;
					Events.push_back({Happening::Strayed, 1});
				}
				if (Strayed > 0)
				{
					Tell(Missed);
				}
			}
			else if (Fighting() && Range >= 0)
			{
				// As far as the edge of the range, and no further
				Off = (Things[static_cast<size_t>(Range)].Now.At - Me.Now.At).Length();
				const int Was = Strayed;
				Strayed = InStep > 4.f && Off > RangeWithin ? 1 : Off < RangeWithin * 0.9f ? 0 : Strayed;
				if (Strayed > Was)
				{
					++Warnings;
					Events.push_back({Happening::Strayed, 1});
				}
				if (Strayed > 0)
				{
					Tell(Leaving);
				}
			}
			else
			{
				Strayed = 0;
				Astray = 0.f;
			}
			return;
		}
		const Place Mine_ = Slot();
		Off = (Mine_.At - Me.Now.At).Length();
		if (Do.bMatch)
		{
			bMatched = !bMatched;
		}
		if (!Works(Device::Engines) || !Works(Device::Radar) || std::fabs(Do.Power) > 0.1f || Do.Set >= 0 || Do.bDrift)
		{
			bMatched = false;
		}
		// When the wing is on its burners, so is the player if they ask for it, and at the same speed as everybody else
		const bool bAll = bFast() && bShifted;
		// The leader's speed, and a bit more or less to close up
		Me.Hold = bMatched || bAll ? std::max(0.f, LedSpeed + Clamp(Dot(Mine_.At - Me.Now.At, Me.Now.X) * 0.55f, -60.f, 85.f)) : -1.f;

		if (Doing()->Kind == "Form")
		{
			// Still joining. He only says something if it is taking a long time.
			Strayed = 0;
			if (InStep > 40.f && Off > Warn)
			{
				if (SinceTold > 16.f)
				{
					Scold(Mild);
				}
			}
			return;
		}
		// The next waypoint, once this one has been passed
		if (WayNow < static_cast<int>(Ways.size()) && Path.Nearest(Me.Now.At, Led - Behind, 1600.f) > Ways[static_cast<size_t>(WayNow)] - Behind - 15.f)
		{
			++WayNow;
			Events.push_back({Happening::Waypoint, WayNow});
		}
		InWing += Dt;
		InPlace += Off < Near * 1.5f ? Dt : 0.f;
		const bool bCan = Works(Device::Engines) && Works(Device::Radar);
		Astray = Off > Warn && bCan ? Astray + Dt : 0.f;
		Lost = Off > Far && bCan ? Lost + Dt : 0.f;
		// It takes less to be warned than to be let off, so that it does not come and go.
		const int Was = Strayed;
		Strayed = Lost > FarAfter ? 2 : Astray > WarnAfter ? std::max(1, Off > Far * 0.8f ? Strayed : 1) : Off < Warn * 0.75f ? 0 : Strayed;
		if (Strayed > Was)
		{
			++Warnings;
			SinceTold = std::max(SinceTold, 9.1f);
			Events.push_back({Happening::Strayed, Strayed});
		}
		if (Strayed > 0)
		{
			Scold(Strayed == 2 ? Firm : Mild);
		}
	}

	bool Mission::Done(const Step& S, float Dt)
	{
		const bool bQuiet = Saying < 0 && Queue.empty();
		V3 At;
		const bool bPlace = Target(At);
		if (S.Kind == "Wait")
		{
			return InStep >= S.Seconds && bQuiet && Cross > Crossing;
		}
		if (S.Kind == "Throttle")
		{
			return Cross > Crossing + 1.f && Me.Speed() >= S.Speed && Me.Throttle > 0.6f;
		}
		if (S.Kind == "Reach" || S.Kind == "Near")
		{
			return bPlace && (Me.Now.At - At).Length() < S.Size;
		}
		if (S.Kind == "Look")
		{
			const bool bSeen = bPlace && Dot(Me.Now.X, (At - Me.Now.At).Unit()) > 0.955f;
			Held = bSeen ? Held + Dt : 0.f;
			return Held > 1.2f && bQuiet;
		}
		if (S.Kind == "Form")
		{
			Held = Off < Near && Chief >= 0 && Things[static_cast<size_t>(Chief)].Age > 5.f ? Held + Dt : 0.f;
			if (Held > 2.5f && Saying < 0 && Queue.empty())
			{
				bFormed = true;
				bMatched = true;
				Events.push_back({Happening::Formed});
				return true;
			}
			return false;
		}
		if (S.Kind == "Launch")
		{
			return !bAboard;
		}
		if (S.Kind == "Hold")
		{
			return Led > Path.Length() - 12.f && LedSpeed < 6.f && Off < Warn && bQuiet;
		}
		if (S.Kind == "Deliver")
		{
			if (!bBrought && std::any_of(Things.begin(), Things.end(), [](const Thing& T) { return T.Does == Thing::Ways::Ferry && T.Stage == Thing::Trip::There; }))
			{
				bBrought = true;
				Queue.insert(Queue.end(), S.Then.begin(), S.Then.end());
				return false;
			}
			return bBrought && bQuiet;
		}
		if (S.Kind == "Follow")
		{
			return Led - Behind >= Path.Corner(S.Upto - 1) && Off < Far;
		}
		if (S.Kind == "Fight" || S.Kind == "Strike")
		{
			return bOver_ && bQuiet;
		}
		return S.Kind == "Land" && Dock >= 1.f;
	}

	void Mission::Legs(float Dt)
	{
		// Down for whoever is standing on it, and up again once they are off the floor and moving
		const float By = Dt / GearFor;
		const auto Swing_ = [By](float& Now_, bool bDown) { Now_ = Clamp(Now_ + (bDown ? By : -By), 0.f, 1.f); };
		for (Thing& T : Things)
		{
			if (T.Bay > 0)
			{
				Swing_(T.Gear, T.Does == Thing::Ways::Parked || (T.bStall && T.Gone < 3.f));
			}
		}
		// The player's comes down when deck control takes over
		const bool bDown = bAboard ? MyGone < 3.f : bGuided || Dock > 0.f;
		if (bDown != bGearDown)
		{
			bGearDown = bDown;
			Events.push_back({Happening::Gear, bDown ? 1 : 0});
		}
		const float Was = Gear;
		Swing_(Gear, bDown);
		if ((Was < 1.f && Gear >= 1.f) || (Was > 0.f && Gear <= 0.f))
		{
			Events.push_back({Happening::GearLocked, bDown ? 1 : 0});
		}
	}

	void Mission::Land(float Dt)
	{
		const Step* S = Doing();
		const bool bLanding = S && S->Kind == "Land";
		const Place Gate = Door();
		if (bAboard)
		{
			return;
		}
		if (Dock <= 0.f)
		{
			const V3 In = Gate.Inside(Me.Now.At);
			const float Aside = std::max(std::fabs(In.Y), std::fabs(In.Z));
			bGuided = bLanding && In.X > -BayWithin && In.X < 6.f && Aside < 20.f + 0.38f * std::fabs(In.X) && Dot(Me.Now.X, Gate.X) > 0.6f;
			bHarbour = Home >= 0 && (bLanding || !bFlewOut) && (Me.Now.At - Things[static_cast<size_t>(Home)].Now.At).Length() < HarbourWithin;
			Me.Limit = std::min(bHarbour ? HarbourSpeed : 1e9f, bGuided ? BaySpeed + std::max(0.f, -In.X - 60.f) * 0.35f : 1e9f);
			if (bGuided && !bHanded)
			{
				bHanded = true;
				Queue.insert(Queue.end(), S->Then.begin(), S->Then.end());
			}
			// Through the door, and deck control does the rest
			if (bLanding && In.X > 0.f && In.X < 60.f && std::fabs(In.Y) < 29.f && std::fabs(In.Z) < 11.f)
			{
				Dock = 1e-4f;
				From = Me.Now;
				FromGoing = Me.Going;
				Events.push_back({Happening::Docking});
			}
			return;
		}
		const float Was = Dock;
		Dock = std::min(1.f, Dock + Dt / BaySeconds);
		// Over the pad first, then turned level, then down
		const Place Rest = Pad();
		const float T = Dock * BaySeconds;
		const float Over = Smooth(0.f, 0.72f, Dock);
		const V3 Above = Rest.At + Rest.Z * 6.f;
		const V3 Carry = From.At + FromGoing * (1.4f * (1.f - std::exp(-T / 1.4f)));
		const V3 Was_ = Me.Now.At;
		Place To = Blend(From, Rest, Smooth(0.05f, 0.62f, Dock));
		To.At = Lerp(Lerp(Carry, Above, Over), Rest.At, Smooth(0.66f, 0.97f, Dock));
		Me.Now = To;
		Me.Going = Dt > 0.f ? (To.At - Was_) * (1.f / Dt) : V3{};
		Me.Throttle = Lerp(0.2f, 0.f, Dock);
		Me.bBurning = false;
		Me.Spin = {};
		if (Was < 0.97f && Dock >= 0.97f)
		{
			Events.push_back({Happening::Docked});
		}
	}

	bool Mission::Silent(const std::string& Who) const
	{
		// Nobody who has been destroyed has anything more to say
		return std::any_of(Things.begin(), Things.end(), [&Who](const Thing& T) { return T.bDead && T.Name.rfind(Who, 0) == 0; });
	}

	void Mission::Radio(float Dt)
	{
		if (Saying >= 0)
		{
			SaidFor += Dt;
			if (SaidFor > Lines[static_cast<size_t>(Saying)].Seconds)
			{
				Events.push_back({Happening::Quiet, Saying});
				if (bWaitsForGo() && Saying == Doing()->Mark)
				{
					bGone = true;
					Events.push_back({Happening::Go});
				}
				if (Doing() && Doing()->Test >= 0 && Saying == Doing()->Test)
				{
					TestFor = 6.5f;
				}
				Saying = -1;
				Gap = 0.45f;
			}
			return;
		}
		Gap -= Dt;
		// Nobody says they are through before they are
		const bool bYet = bAboard && Home >= 0 && !(Things[static_cast<size_t>(Home)].bHere && Things[static_cast<size_t>(Home)].Age > 3.f);
		if (Gap <= 0.f && !Queue.empty() && Cross > Crossing - 0.6f && !bYet)
		{
			const int Next = Queue.front();
			Queue.erase(Queue.begin());
			if (Silent(Lines[static_cast<size_t>(Next)].Who))
			{
				return;
			}
			Saying = Next;
			SaidFor = 0.f;
			Events.push_back({Happening::Said, Saying});
		}
	}

	void Mission::Emerge(float Dt)
	{
		for (Thing& T : Things)
		{
			if (T.Does != Thing::Ways::Emerge)
			{
				continue;
			}
			if (Clock <= Dt * 1.5f && !Portal.bOpen())
			{
				// The way opens first, big enough for her, and then she is there
				Portal = Mouth();
				Portal.Now = T.Rest;
				Portal.Now.At = T.Rest.Point({-T.From, 0.f, 0.f});
				Portal.Size = std::max(1.f, T.Long / 240.f);
				Portal.Clock = Gate::Mouth;
				Portal.bHold = true;
				Events.push_back({Happening::Opened, 0, Portal.Size});
			}
			if (Portal.bOpen() && Portal.Clock >= Gate::Out && !T.bHere)
			{
				T.bHere = true;
				T.Age = 0.f;
				Events.push_back({Happening::Through, 0, Portal.Size});
			}
			// It shuts behind her, once there is nothing of her left in it
			Portal.bHold = !T.bHere || T.Now.Inside(Portal.Now.At).X > -T.Long * 0.5f - 30.f;
		}
		if (Portal.bOpen())
		{
			Portal.Clock += Dt * Gate::Rate;
			if (Portal.bHold && Portal.Clock > 11.8f)
			{
				Portal.Held += Portal.Clock - 11.8f;
				Portal.Clock = 11.8f;
			}
		}
	}

	void Mission::Hold(float Dt)
	{
		// Flown by the same hands as the rest of the wing, with the same jets
		Thing T;
		T.Now = Me.Now;
		T.Going = Me.Going;
		T.Spin = Me.Spin;
		T.Twist = Me.Twist;
		T.Push = Me.Push;
		T.Age = 99.f;
		T.Around = MyAround;
		T.State = MyState;
		const Place To = Slot();
		Steer(T, To, To.X * LedSpeed, Dt);
		Me.Now = T.Now;
		Me.Going = T.Going;
		Me.Spin = T.Spin;
		Me.Twist = T.Twist;
		Me.Push = T.Push;
		Me.bBurning = Me.Speed() > Mine.Cruise * 1.05f;
		Me.Throttle = Clamp(Me.Speed() / Mine.Cruise, 0.f, 1.f);
		Me.Fuel = std::min(1.f, Me.Fuel + Dt / Mine.BurnBack);
	}

	bool Mission::Taxi(float& Lift, float& Gone_, float& Pace, float Dt) const
	{
		// Up off the floor on its jets, across to the lane at a walk, and the engine only once it is out of the door
		Lift = std::min(1.f, Lift + Dt / LiftFor);
		if (Lift < 0.8f)
		{
			return false;
		}
		const bool bOutside = Stalls::WayOut(1, 1.f, Gone_).At.Y > Stalls::DoorY - 6.f;
		Pace = bOutside ? std::min(Theirs.Cruise, Pace + std::min(38.f, (Theirs.Cruise * 1.1f - Pace) * Theirs.Gain) * Dt) : std::min(TaxiAt, Pace + TaxiPush * Dt);
		Gone_ += Pace * Dt;
		return true;
	}

	void Mission::Throw(float Dt)
	{
		const Step* S = Doing();
		const V3 Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Going : V3{};
		const auto Outside = [this](int Bay, float Along) { return Stalls::WayOut(Bay, 1.f, Along).At.Y > Stalls::DoorY + LaunchClear; };
		// ---- The wing goes first, one after another, as they are called
		if (Counting >= 0.f)
		{
			Counting += Dt;
		}
		int Order = 0;
		for (Thing& T : Things)
		{
			if (!T.bStall)
			{
				continue;
			}
			// As deck control says it, and every line says it at its own pace
			const size_t Turn = static_cast<size_t>(Order++);
			const bool bTimed = S && Turn < S->Times.size();
			const float For = Counting - (bTimed ? S->Times[Turn] : LaunchCall + LaunchGap * static_cast<float>(Turn));
			const Place Was = T.Now;
			const V3 Before = T.Going;
			T.bHere = Home >= 0 && Things[static_cast<size_t>(Home)].bHere;
			const bool bOff = Counting >= 0.f && For > 0.f;
			const bool bGoing = bOff && Taxi(T.Lift, T.Gone, T.Pace, Dt);
			T.Now = Berth(T.Bay, T.Lift, T.Gone);
			T.Going = bOff && Dt > 0.f ? (T.Now.At - Was.At) * (1.f / Dt) : Ship;
			T.Plume = bGoing ? (T.Pace > TaxiAt * 1.05f ? 0.9f : 0.22f) : 0.f;
			if (bOff && T.Age > 0.1f && Dt > 0.f)
			{
				T.Push = Ease(T.Push, T.Now.InsideWay((T.Going - Before) * (1.f / Dt)), 8.f, Dt);
				const V3 Spin{Dot(T.Now.X, Was.Y) / Dt, Dot(T.Now.X, Was.Z) / Dt, 0.f};
				T.Twist = Ease(T.Twist, (Spin - T.Spin) * (1.f / Dt), 8.f, Dt);
				T.Spin = Spin;
			}
			else
			{
				T.Spin = T.Push = T.Twist = {};
			}
			T.Age += Dt;
			if (Outside(T.Bay, T.Gone))
			{
				T.bStall = false;
				T.Age = 3.f;
			}
		}
		if (!bAboard)
		{
			return;
		}
		const V3 Was = Me.Now.At;
		if (Thrown < 0.f)
		{
			Me.Spin = {};
			// Not until she has all but stopped, and everybody has said what they have to
			Me.Now = Berth(MyBay);
			Me.Going = Ship;
			const bool bSlow = Home >= 0 && Things[static_cast<size_t>(Home)].bHere && Things[static_cast<size_t>(Home)].Going.Length() < 16.f && !Watching();
			if (S && S->Kind == "Launch" && bSlow && Saying < 0 && Queue.empty())
			{
				if (!bCounted && !S->Then.empty())
				{
					bCounted = true;
					Queue.insert(Queue.end(), S->Then.begin(), S->Then.end());
				}
				else
				{
					Thrown = 0.f;
					Events.push_back({Happening::Thrown});
				}
			}
			if (bCounted && Counting < 0.f && Saying >= 0)
			{
				Counting = 0.f;
			}
			return;
		}
		// Deck control flies it out, and then it is the player's
		Thrown += Dt;
		Taxi(MyLift, MyGone, MyPace, Dt);
		const Place Before = Me.Now;
		const V3 WasGoing = Me.Going;
		Me.Now = Berth(MyBay, MyLift, MyGone);
		if (Dt > 0.f)
		{
			Me.Going = (Me.Now.At - Was) * (1.f / Dt);
			const V3 Spin{Dot(Me.Now.X, Before.Y) / Dt, Dot(Me.Now.X, Before.Z) / Dt, 0.f};
			Me.Twist = Ease(Me.Twist, (Spin - Me.Spin) * (1.f / Dt), 8.f, Dt);
			Me.Push = Ease(Me.Push, Me.Now.InsideWay((Me.Going - WasGoing) * (1.f / Dt)), 8.f, Dt);
			Me.Spin = Spin;
		}
		Me.Throttle = Clamp(MyPace / Theirs.Cruise, 0.f, 0.8f);
		if (Outside(MyBay, MyGone))
		{
			bAboard = false;
			Me.Spin = Me.Twist = {};
			bFlewOut = true;
		}
	}

	// ---- The strike ----------------------------------------------------------------------------------------------------

	void Mission::Strike(float Dt)
	{
		if (!Striking() || Home < 0)
		{
			return;
		}
		const Step& S = *Doing();
		FightFor += Dt;
		const Place& Ship = Things[static_cast<size_t>(Home)].Now;
		if (Wave < static_cast<int>(S.Marks.size()))
		{
			NextWave -= Dt;
			if (NextWave <= 0.f)
			{
				// Out of nowhere, from anywhere, but never twice running from much the same side
				V3 From_;
				for (int Try = 0; Try < 20; ++Try)
				{
					const float Round = Dice.In(-Pi, Pi), High = Dice.In(-0.55f, 0.55f);
					From_ = {std::cos(Round) * std::cos(High), std::sin(Round) * std::cos(High), std::sin(High)};
					if (Wave == 0 || Dot(From_, CameFrom) < 0.45f)
					{
						break;
					}
				}
				CameFrom = From_;
				Thing& T = Things[static_cast<size_t>(S.Marks[static_cast<size_t>(Wave)])];
				const V3 At = Ship.Point(From_ * S.Away);
				T.Now = Facing(At, Ship.At - At);
				T.Going = T.Now.X * 130.f;
				T.Spin = T.Push = T.Twist = {};
				T.Age = 0.f;
				T.Plume = 1.f;
				T.Loose = 0;
				T.bHere = true;
				Guns.Bursts.push_back({Burst::Kinds::Jump, At, 0.f, 7.f});
				Events.push_back({Happening::Popped, S.Marks[static_cast<size_t>(Wave)]});
				if (Bearing.size() >= 6)
				{
					const float X = std::fabs(From_.X), Y = std::fabs(From_.Y), Z = std::fabs(From_.Z) * 1.6f;
					const int Which = Z > X && Z > Y ? (From_.Z > 0.f ? 4 : 5) : X >= Y ? (From_.X > 0.f ? 0 : 1) : (From_.Y > 0.f ? 2 : 3);
					// This comes before anything else anybody was going to say
					Queue.insert(Queue.begin(), Bearing[static_cast<size_t>(Which)]);
				}
				++Wave;
				NextWave = S.Between * Dice.In(0.8f, 1.15f);
			}
		}
		Coming = 0;
		bool bAnybody = Wave < static_cast<int>(S.Marks.size());
		for (Thing& T : Things)
		{
			if (T.Does == Thing::Ways::Torpedo && T.bHere)
			{
				++Coming;
				T.bMark = true;
			}
			bAnybody = bAnybody || (T.Does == Thing::Ways::Bomber && T.bHere);
		}
		Last_ = Coming > 0 || bAnybody ? 0.f : Last_ + Dt;
		if (Last_ > 2.5f)
		{
			bOver_ = true;
			bWon = Through <= S.Allowed;
			Queue = bWon ? S.Won : S.Lost;
		}
	}

	void Mission::Bomb(Thing& T, float Dt)
	{
		// In, straight at her, both away, and gone again before anybody could get there
		const Step* S = Doing();
		const float Stay = S && S->Kind == "Strike" ? S->Stay : 9.f;
		T.Now.At = T.Now.At + T.Going * Dt;
		T.Plume = 0.8f;
		if (Striking() && T.Loose < S->Torpedoes && T.Age > 2.2f + 1.6f * static_cast<float>(T.Loose))
		{
			for (Thing& One : Things)
			{
				if (One.Does != Thing::Ways::Torpedo || One.bHere || One.bOut)
				{
					continue;
				}
				One.Now = T.Now;
				One.Now.At = T.Now.Point({6.f, T.Loose % 2 ? 3.2f : -3.2f, -1.5f});
				One.Going = T.Going;
				One.bHere = One.bMark = true;
				One.Age = One.Trail = 0.f;
				One.Hits = 0;
				One.Need = S->Hits;
				One.Hull = 100.f;
				One.Struck = 9.f;
				// Somewhere along her, and not the same place twice
				One.Aim = {Dice.In(-260.f, 280.f), 0.f, Dice.In(-12.f, 14.f)};
				++T.Loose;
				++Fired;
				Events.push_back({Happening::Loosed, static_cast<int>(&One - Things.data())});
				break;
			}
			if (T.Loose == S->Torpedoes)
			{
				if (Wave == 1)
				{
					Queue.insert(Queue.end(), Released.begin(), Released.end());
				}
				else if (!Loosed_.empty())
				{
					Queue.push_back(Loosed_[static_cast<size_t>(Wave) % Loosed_.size()]);
				}
			}
		}
		if (T.Age > Stay)
		{
			T.bHere = false;
			Guns.Bursts.push_back({Burst::Kinds::Jump, T.Now.At, 0.f, 7.f});
		}
	}

	void Mission::Run(Thing& T, float Dt)
	{
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		const V3 To = Ship.Point(T.Aim), Gone_ = To - T.Now.At;
		// Up to speed after it is let go, and then it does not change its mind
		const float Fast = Ease(T.Going.Length(), TorpedoSpeed, 1.2f, Dt);
		const V3 Way = Ease(T.Now.X, Gone_.Unit(), 1.5f, Dt).Unit();
		const V3 Was = T.Now.At;
		T.Now = Facing(T.Now.At, Way, T.Now.Z);
		T.Going = Way * Fast;
		T.Now.At = Was + T.Going * Dt;
		T.Plume = 1.f;
		T.Trail += Dt;
		if (T.Trail > 0.11f)
		{
			T.Trail = 0.f;
			Puff P;
			P.At = T.Now.Point({-T.Long * 0.5f - 1.f, 0.f, 0.f});
			P.Lasts = 6.5f;
			P.bBlue = true;
			P.Way = T.Now.X;
			Guns.Smoke.push_back(P);
		}
		const std::shared_ptr<Walls>& Skin = Home >= 0 ? Things[static_cast<size_t>(Home)].Solid : nullptr;
		if (Gone_.Length() < 12.f || (Skin && Skin->Meet(Ship.Inside(T.Now.At), 3.f).bHit))
		{
			T.bHere = T.bMark = false;
			T.bOut = true;
			++Through;
			Guns.Bursts.push_back({Burst::Kinds::Blast, T.Now.At, 0.f, 3.2f});
			Events.push_back({Happening::Impact, Through});
			if (!Impacts.empty())
			{
				Queue.push_back(Impacts[static_cast<size_t>(Through - 1) % Impacts.size()]);
			}
		}
	}

	void Mission::Intercept(const Arms::Report& R, const Step& S)
	{
		if (R.Which < 0)
		{
			return;
		}
		Thing& T = Things[static_cast<size_t>(R.Which)];
		if (T.Does != Thing::Ways::Torpedo)
		{
			if (T.Team == 1 && R.By == -1 && !Careful.empty() && Saying < 0 && SinceTold > 6.f)
			{
				Queue.insert(Queue.begin(), Careful.front());
				Gap = 0.f;
				SinceTold = 0.f;
			}
			return;
		}
		if (T.bOut)
		{
			return;
		}
		if (R.By == -1)
		{
			++(R.bMissile ? Guns.Landed : Guns.Struck);
		}
		T.Hits = std::min(T.Need, T.Hits + (R.bMissile ? S.Worth : 1));
		T.Last = static_cast<int>(PartOf(T.Now, R.At));
		T.Parts[T.Last] += 1;
		if (T.Hits < T.Need)
		{
			return;
		}
		T.bOut = true;
		T.bHere = T.bMark = false;
		Guns.Bursts.push_back({Burst::Kinds::Blast, T.Now.At, 0.f, 2.6f});
		Events.push_back({Happening::Tagged, R.Which, static_cast<float>(R.By)});
		if (R.By == -1)
		{
			++MyKills;
			if (!Cheers.empty() && Queue.size() < 2)
			{
				Queue.push_back(Cheers[static_cast<size_t>(MyKills - 1) % Cheers.size()]);
			}
		}
		else
		{
			++(R.By == Home ? StoppedByGuns : StoppedByWing);
			if (R.By != Home)
			{
				++Things[static_cast<size_t>(R.By)].Kills;
			}
		}
	}

	void Mission::Chase(Thing& T, int Self, float Dt)
	{
		T.Think -= Dt;
		T.Trigger -= Dt;
		const Place Ship = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		const int Count = static_cast<int>(Things.size());
		const auto Good = [&](int I) { return I >= 0 && Things[static_cast<size_t>(I)].Does == Thing::Ways::Torpedo && Things[static_cast<size_t>(I)].bHere; };
		if (T.Think <= 0.f || !Good(T.Foe))
		{
			// The one that is soonest got to, and that nobody else is on
			T.Think = Dice.In(3.f, 6.f);
			T.Foe = -2;
			float Best = 1e9f;
			for (int I = 0; I < Count; ++I)
			{
				if (!Good(I))
				{
					continue;
				}
				const Thing& One = Things[static_cast<size_t>(I)];
				V3 Meet;
				const bool bCan = Arms::Lead(T.Now.At, {}, One.Now.At, One.Going, Theirs.Burn, 0.f, Meet);
				float Cost = bCan ? (Meet - T.Now.At).Length() / Theirs.Burn : 200.f;
				Cost += Cost > Until(One) ? 60.f : 0.f;
				for (int K = 0; K < Count; ++K)
				{
					Cost += K != Self && Things[static_cast<size_t>(K)].Team == 1 && Things[static_cast<size_t>(K)].Foe == I ? 25.f : 0.f;
				}
				Cost += Guns.Target == I ? 12.f : 0.f;
				// They are the last line. The first one is the player
				Cost += (One.Now.At - Ship.At).Length() > Guard ? 1e9f : 0.f;
				if (Cost < Best && Cost < 1e8f)
				{
					Best = Cost;
					T.Foe = I;
				}
			}
		}
		if (!Good(T.Foe))
		{
			// Round the ship, spread out, and waiting for the next
			const float Round = 0.9f + 2.1f * static_cast<float>(Self % 3);
			Go(T, Facing(Ship.Point({std::cos(Round) * 760.f, std::sin(Round) * 620.f, 160.f}), Ship.Way({std::cos(Round), std::sin(Round), 0.f})), Theirs.Cruise, Dt);
			return;
		}
		const Thing& Foe = Things[static_cast<size_t>(T.Foe)];
		const V3 Gone_ = Foe.Now.At - T.Now.At;
		const float Off_ = Gone_.Length();
		V3 Aim = Foe.Now.At, Meet = Foe.Now.At;
		const bool bCan = Arms::Lead(T.Now.At, T.Going, Foe.Now.At, Foe.Going, Guns.Speed, 1.f, Aim);
		// They are quicker than anybody, so there is no following one: get to where it has to come past
		if (!Arms::Lead(T.Now.At, {}, Foe.Now.At, Foe.Going, Theirs.Burn, 0.f, Meet))
		{
			Meet = Ship.At + (Foe.Now.At - Ship.At).Unit() * 620.f;
		}
		V3 Way = ((Off_ > 900.f ? Meet : Aim) - T.Now.At).Unit();
		float Pace = Off_ > 700.f ? Theirs.Burn : Clamp(Foe.Going.Length() + (Off_ - 260.f) * 0.3f, 60.f, Theirs.Burn);
		if (Off_ < 70.f)
		{
			Way = (Way * 0.3f + T.Now.Y * (Dot(Gone_, T.Now.Y) > 0.f ? -1.f : 1.f)).Unit();
		}
		Way = Around(T, Way, 60.f);
		Pace *= 0.45f + 0.55f * std::max(0.f, Dot(Way, T.Now.X));
		Fly(T, Lerp(T.Now.X, Way, 0.35f).Unit() * Pace, Dt);
		Place Face = Facing(T.Now.At, Way, T.Now.Z);
		Face = Turned(Face, 0.f, 0.f, Clamp(Dot(Way, T.Now.Y) * 1.2f, -1.0f, 1.0f));
		Swing(T, Face, Dt);
		const float Straight = Dot((Aim - T.Now.At).Unit(), T.Now.X);
		if (!T.State.Works_(Device::Primary, Rules_))
		{
			T.Rounds = 0;
		}
		else if (T.Rounds > 0 && T.Trigger <= 0.f)
		{
			const float Wild = 0.014f + 0.060f * (1.f - T.Skill);
			const V3 To = ((Straight > 0.990f ? (Aim - T.Now.At).Unit() : T.Now.X) + T.Now.Y * Dice.In(-Wild, Wild) + T.Now.Z * Dice.In(-Wild, Wild)).Unit();
			Guns.Shoot(T.Now, T.Going, To, Self, T.Team);
			--T.Rounds;
			T.Trigger = T.Rounds > 0 ? 0.13f : Dice.In(1.0f, 2.2f);
		}
		else if (T.Rounds == 0 && T.Trigger <= 0.f && bCan && Straight > 0.990f && Off_ < 650.f)
		{
			T.Rounds = 4 + static_cast<int>(Dice.Share() * 4.f);
		}
	}

	void Mission::Defend(float Dt)
	{
		TestFor = std::max(0.f, TestFor - Dt);
		const bool bStrike = Striking() && Coming > 0;
		if ((!bStrike && TestFor <= 0.f) || Home < 0 || !Things[static_cast<size_t>(Home)].bHere)
		{
			return;
		}
		const Thing& Ship = Things[static_cast<size_t>(Home)];
		for (int I = 0; I < MountCount; ++I)
		{
			Gun& G = Battery[static_cast<size_t>(I)];
			const Mount M = MountAt(I);
			const V3 At = Ship.Now.Point(M.At);
			V3 Way = Ship.Now.Way(M.Out).Unit();
			G.Wait -= Dt;
			if (bStrike)
			{
				// Whatever is nearest, and where it can see it
				int Which = -1;
				float Best = GunReach;
				for (int K = 0; K < static_cast<int>(Things.size()); ++K)
				{
					const Thing& T = Things[static_cast<size_t>(K)];
					const V3 Gone_ = T.Now.At - At;
					const float Long = Gone_.Length();
					if (T.Does == Thing::Ways::Torpedo && T.bHere && Long < Best && Long > 380.f && Dot(Gone_.Unit(), Way) > 0.12f)
					{
						Best = Long;
						Which = K;
					}
				}
				V3 Aim;
				if (Which < 0 || !Arms::Lead(At, Ship.Going, Things[static_cast<size_t>(Which)].Now.At, Things[static_cast<size_t>(Which)].Going, Guns.Speed, 1.f, Aim))
				{
					G.Burst = 0.f;
					continue;
				}
				Way = (Aim - At).Unit();
				if (!bEngaged)
				{
					bEngaged = true;
					Queue.insert(Queue.end(), Engaging.begin(), Engaging.end());
				}
			}
			else
			{
				// Sweeping, well clear of anybody
				const float Swing_ = 0.5f * std::sin(Clock * 1.3f + static_cast<float>(I) * 0.9f);
				Way = (Way + Ship.Now.X * Swing_).Unit();
				bool bFriend = false;
				for (int K = -1; K < static_cast<int>(Things.size()); ++K)
				{
					const V3 Gone_ = (K < 0 ? Me.Now.At : Things[static_cast<size_t>(K)].Now.At) - At;
					bFriend = bFriend || ((K < 0 || Things[static_cast<size_t>(K)].Team == 1) && Dot(Gone_.Unit(), Way) > 0.90f);
				}
				if (bFriend)
				{
					continue;
				}
			}
			// In bursts, one gun after another round the ship
			if (G.Burst <= 0.f && G.Pause <= 0.f)
			{
				G.Burst = Dice.In(0.7f, 1.3f);
				G.Pause = Dice.In(0.5f, 1.2f);
			}
			else if (G.Burst > 0.f)
			{
				G.Burst -= Dt;
				if (G.Wait <= 0.f)
				{
					G.Wait = GunEvery;
					const V3 Aside{Dice.In(-GunWild, GunWild), Dice.In(-GunWild, GunWild), Dice.In(-GunWild, GunWild)};
					Guns.Spray(At + Way * 6.f, Ship.Going, (Way + Aside).Unit(), Home, 1);
					Events.push_back({Happening::Shell, I});
				}
			}
			else
			{
				G.Pause -= Dt;
			}
		}
	}

	void Mission::Dog(Thing& T, int Self, float Dt)
	{
		struct Other
		{
			V3 At, Going, X;
			bool bGood = false;
		};
		const auto Of = [&](int I) {
			Other O;
			if (I == -1)
			{
				O = {Me.Now.At, Me.Going, Me.Now.X, T.Team != 1 && !bOut};
			}
			else if (I >= 0)
			{
				const Thing& F = Things[static_cast<size_t>(I)];
				O = {F.Now.At, F.Going, F.Now.X, F.Team > 0 && F.Team != T.Team && !F.bOut && F.bHere};
			}
			return O;
		};
		const int Count = static_cast<int>(Things.size());
		T.Think -= Dt;
		T.Dodge -= Dt;
		T.Trigger -= Dt;
		T.Rocket -= Dt;
		T.Idle += Dt;
		if (T.Idle > 8.f && T.Dodge < -3.f)
		{
			// Going round and round after each other gets nobody anywhere. Out, and back in again
			T.Dodge = Dice.In(2.2f, 4.2f);
			T.Jink = (T.Now.X + T.Now.Y * Dice.In(-1.1f, 1.1f) + T.Now.Z * Dice.In(-1.1f, 1.1f)).Unit();
			T.Idle = 0.f;
		}

		// ---- Who to go after: somebody near, ahead, and without too many on them already
		if (T.Think <= 0.f || !Of(T.Foe).bGood)
		{
			T.Think = Dice.In(5.f, 9.f);
			T.Foe = -2;
			float Best = 1e9f;
			for (int I = -1; I < Count; ++I)
			{
				const Other O = Of(I);
				if (!O.bGood)
				{
					continue;
				}
				int On = 0;
				for (int K = 0; K < Count; ++K)
				{
					On += K != Self && Things[static_cast<size_t>(K)].Team == T.Team && !Things[static_cast<size_t>(K)].bOut && Things[static_cast<size_t>(K)].Foe == I ? 1 : 0;
				}
				if (I == -1 && On > 0 && Left(1) > 1)
				{
					continue; // one at a time is enough for somebody's first day
				}
				const V3 Gone_ = O.At - T.Now.At;
				const float Cost = Gone_.Length() - 350.f * Dot(Gone_.Unit(), T.Now.X) + 900.f * static_cast<float>(On) + Dice.In(0.f, 400.f);
				if (Cost < Best)
				{
					Best = Cost;
					T.Foe = I;
				}
			}
		}
		const Other Foe = Of(T.Foe);
		const V3 Middle = Range >= 0 ? Things[static_cast<size_t>(Range)].Now.At : V3{};
		if (!Foe.bGood)
		{
			Steer(T, Facing(Middle, T.Now.X), {}, Dt);
			return;
		}

		// ---- Is anybody behind, with their nose on this one?
		if (T.Dodge < -4.f)
		{
			for (int I = -1; I < Count; ++I)
			{
				const Other O = Of(I);
				const V3 Here = T.Now.At - O.At;
				if (O.bGood && Here.Length() < 620.f && Dot(Here.Unit(), O.X) > 0.985f && Dot(Here.Unit(), T.Now.X) > 0.2f)
				{
					// Not everybody notices at once
					if (Dice.Share() < (0.15f + 0.6f * T.Skill) * Dt)
					{
						T.Dodge = Dice.In(1.4f, 2.4f);
						T.Jink = T.Now.Way({0.25f, Dice.In(-1.f, 1.f), Dice.In(-1.f, 1.f)}).Unit();
					}
					break;
				}
			}
		}

		const V3 Gone_ = Foe.At - T.Now.At;
		const float Far_ = Gone_.Length();
		V3 Aim = Foe.At;
		const bool bCan = Arms::Lead(T.Now.At, T.Going, Foe.At, Foe.Going, Guns.Speed, 1.f, Aim);
		V3 Way = (Aim - T.Now.At).Unit();
		float Pace = Clamp(Foe.Going.Length() + (Far_ - 240.f) * 0.25f, 60.f, Far_ > 900.f ? Theirs.Burn : Theirs.Cruise * 1.15f);
		if (Dot(Gone_.Unit(), T.Now.X) < 0.75f)
		{
			Pace = 62.f; // nobody turns inside anybody at full throttle
		}
		if (T.Dodge > 0.f)
		{
			Way = (T.Jink + T.Now.X * 0.4f).Unit();
			Pace = Theirs.Burn * 0.9f;
		}
		else if (Far_ < 95.f + 0.5f * std::max(0.f, Dot(T.Going - Foe.Going, Gone_.Unit())))
		{
			// About to run into each other
			const V3 Side = (T.Now.Y * (Dot(Gone_, T.Now.Y) > 0.f ? -1.f : 1.f) + T.Now.Z * 0.5f).Unit();
			Way = (Side + T.Now.X * 0.5f).Unit();
			Pace = Theirs.Cruise;
		}
		// Back towards the middle at the edge, and round anything solid
		if (const V3 In = Middle - T.Now.At; In.Length() > 1500.f)
		{
			Way = Lerp(Way, In.Unit(), Smooth(1500.f, 2300.f, In.Length())).Unit();
		}
		for (const Thing& Big : Things)
		{
			if (Big.Solid && Big.bHere)
			{
				const V3 To = Big.Now.At - T.Now.At;
				const float Room = Big.Long * 0.62f;
				const V3 Go = T.Going.Unit();
				const float Ahead_ = Dot(To, Go);
				if (To.Length() < Room + 420.f && Ahead_ > 0.f && (To - Go * Ahead_).Length() < Room + 45.f)
				{
					Way = (Go * 0.6f - (To - Go * Ahead_).Unit()).Unit();
				}
			}
		}
		// The engine only pushes one way, so it goes more or less where it points
		const V3 Want = Lerp(T.Now.X, Way, 0.35f).Unit() * Pace;
		Fly(T, Want, Dt);
		Place Face = Facing(T.Now.At, Way, T.Now.Z);
		Face = Turned(Face, 0.f, 0.f, Clamp(Dot(Way, T.Now.Y) * 1.3f, -1.1f, 1.1f) * Smooth(0.03f, 0.25f, std::fabs(Dot(Way, T.Now.Y))));
		Swing(T, Face, Dt);

		// ---- Shooting: a few at a time, and none of them perfect
		const float Straight = Dot((Aim - T.Now.At).Unit(), T.Now.X);
		if (!T.State.Works_(Device::Primary, Rules_))
		{
			T.Rounds = 0;
		}
		else if (T.Rounds > 0 && T.Trigger <= 0.f)
		{
			const float Wild = (0.012f + 0.040f * (1.f - T.Skill)) * (T.Foe == -1 ? 1.25f : 1.f);
			const V3 To = ((Straight > 0.990f ? (Aim - T.Now.At).Unit() : T.Now.X) + T.Now.Y * Dice.In(-Wild, Wild) + T.Now.Z * Dice.In(-Wild, Wild)).Unit();
			Guns.Shoot(T.Now, T.Going, To, Self, T.Team);
			--T.Rounds;
			T.Trigger = T.Rounds > 0 ? 0.13f : Dice.In(0.9f, 2.4f) + 0.8f * (1.f - T.Skill) + (T.Foe == -1 ? 0.8f : 0.f);
		}
		else if (T.Rounds == 0 && T.Trigger <= 0.f && bCan && T.Dodge <= 0.f && Straight > 0.990f && Far_ < 850.f)
		{
			T.Rounds = 4 + static_cast<int>(Dice.Share() * 4.f);
			T.Idle = 0.f;
		}
		if (T.State.Works_(Device::Secondary, Rules_) && T.Rocket <= 0.f && T.Rockets > 0 && T.Dodge <= 0.f && Far_ < 480.f && Far_ > 120.f)
		{
			V3 There;
			if (Arms::Lead(T.Now.At, T.Going, Foe.At, Foe.Going, Guns.Fast * 0.85f, 0.f, There) && Dot((There - T.Now.At).Unit(), T.Now.X) > 0.9985f)
			{
				Guns.Launch(T.Now, T.Going, Self, T.Team);
				--T.Rockets;
				T.Rocket = Dice.In(9.f, 22.f) - 6.f * T.Skill;
			}
		}
		// Somebody ought to tell the player about this
		if (T.Foe == -1 && Far_ < 600.f && Straight > 0.97f && Dot(Gone_.Unit(), Me.Now.X) > 0.3f)
		{
			Chased += Dt * 2.f;
		}
	}

	void Mission::Score(const Arms::Report& R, const Step& S)
	{
		const int Much = R.bMissile ? S.Worth : 1;
		const int Side = R.By == -1 ? 1 : Things[static_cast<size_t>(R.By)].Team;
		const auto Credit = [&]() { ++(R.By == -1 ? MyKills : Things[static_cast<size_t>(R.By)].Kills); };
		if (R.Which == -1)
		{
			if (bOut)
			{
				return;
			}
			MyHits = std::min(MyNeed, MyHits + Much);
			MyLast = static_cast<int>(PartOf(Me.Now, R.At));
			MyParts[MyLast] += Much;
			Events.push_back({Happening::Hurt, R.By, static_cast<float>(Much)});
			if (MyHits >= MyNeed)
			{
				bOut = true;
				Credit();
				Events.push_back({Happening::Lost});
				Queue.insert(Queue.end(), Obituary.begin(), Obituary.end());
			}
			return;
		}
		Thing& T = Things[static_cast<size_t>(R.Which)];
		if ((T.Team == 0 && R.Which != Home) || T.bOut)
		{
			return;
		}
		if (T.Team == Side || T.Team == 0)
		{
			// Only the player ever does this. It is not scored, but it is remarked on
			if (R.By == -1 && !Careful.empty() && Saying < 0 && SinceTold > 6.f)
			{
				Queue.insert(Queue.begin(), Careful.front());
				Gap = 0.f;
				SinceTold = 0.f;
			}
			return;
		}
		if (R.By == -1)
		{
			++(R.bMissile ? Guns.Landed : Guns.Struck);
		}
		T.Hits = std::min(T.Need, T.Hits + Much);
		T.Last = static_cast<int>(PartOf(T.Now, R.At));
		T.Parts[T.Last] += Much;
		if (T.Hits < T.Need)
		{
			if (T.Dodge < -2.f && Dice.Share() < 0.15f + 0.4f * T.Skill)
			{
				// Nobody sits still for that
				T.Dodge = Dice.In(1.4f, 2.8f);
				T.Jink = T.Now.Way({0.2f, Dice.In(-1.f, 1.f), Dice.In(-1.f, 1.f)}).Unit();
			}
			return;
		}
		T.bOut = true;
		T.bMark = false;
		Credit();
		Events.push_back({Happening::Tagged, R.Which, static_cast<float>(R.By)});
		if (const int Said = Epitaphs[static_cast<size_t>(R.Which)]; Said >= 0)
		{
			Queue.push_back(Said);
		}
		if (R.By == -1 && !Cheers.empty() && Left(2) > 0)
		{
			Queue.push_back(Cheers[static_cast<size_t>(Within(MyKills - 1, 0, static_cast<int>(Cheers.size()) - 1))]);
		}
	}

	void Mission::Judge(const Step& S, float Dt)
	{
		FightFor += Dt;
		OutFor += bOut ? Dt : 0.f;
		SinceSix += Dt;
		Chased = std::max(0.f, Chased - Dt);
		if (Chased > 2.2f && SinceSix > 24.f && !bOut && Saying < 0 && Queue.empty() && !Six.empty())
		{
			Queue.push_back(Six.front());
			SinceSix = 0.f;
			Chased = 0.f;
		}
		const int Ours = Left(1), Beta = Left(2);
		if (Ours > 0 && Beta > 0 && OutFor < S.After && FightFor < S.Most)
		{
			return;
		}
		// By how many are left, and if that is even, by who has been hit least
		int Taken[3] = {0, MyHits, 0};
		for (const Thing& T : Things)
		{
			if (T.Team > 0)
			{
				Taken[T.Team] += T.Hits;
			}
		}
		bWon = Ours != Beta ? Ours > Beta : Taken[1] <= Taken[2];
		bOver_ = true;
		for (Thing& T : Things)
		{
			T.bMark = false;
		}
		// Whatever anybody was going to say, this comes first
		Queue = bWon ? S.Won : S.Lost;
	}

	void Mission::Fire(float Dt, const Hands& Do)
	{
		const float First_ = MyState.Of(Device::Primary), Second_ = MyState.Of(Device::Secondary);
		Guns.bBlind = !Works(Device::Radar);
		Guns.bNoGuns = !Works(Device::Primary);
		Guns.bNoRack = !Works(Device::Secondary);
		Guns.Slower = 1.f + 1.6f * (1.f - First_);
		Guns.SlowerRack = 1.f + 2.f * (1.f - Second_);
		Guns.Advance(Dt, Do, Shooting() && HasStick(), Me, Things);
		const Step* S = Doing();
		const std::vector<Arms::Report> Reports = Guns.Reports;
		Guns.Reports.clear();
		for (const Arms::Report& R : Reports)
		{
			switch (R.What)
			{
			case Arms::Did::Shot: Events.push_back({R.By == -1 ? Happening::Shot : Happening::TheirShot, R.By}); break;
			case Arms::Did::Launched: Events.push_back({R.By == -1 ? Happening::Launched : Happening::TheirMissile, R.By}); break;
			case Arms::Did::Empty: Events.push_back({Happening::Empty}); break;
			case Arms::Did::Struck:
			case Arms::Did::Blast:
				if (R.By == -1)
				{
					Events.push_back({R.bMissile ? Happening::Blast : Happening::Struck, R.Which});
				}
				if (!bHarmless() && (R.Which == -1 || !Things[static_cast<size_t>(R.Which)].Balls.empty()))
				{
					Harm(R.Which, (R.bMissile ? Guns.MissileDamage : Guns.Damage) / 100.f, R.At, R.By, 0.f);
				}
				if (Striking())
				{
					Intercept(R, *S);
				}
				else if (Fighting())
				{
					Score(R, *S);
				}
				break;
			}
		}
		if (Fighting() && !Striking())
		{
			Judge(*S, Dt);
		}
	}

	void Mission::Advance(float Dt, Hands Do)
	{
		Events.clear();
		if (Dt <= 0.f)
		{
			return;
		}
		const float Before = Cross;
		if (Do.bForm)
		{
			if (bHeld)
			{
				bHeld = false;
				Events.push_back({Happening::LetGo});
			}
			else if (WithWing() && HasStick() && Works(Device::Engines) && Works(Device::Radar) && Chief >= 0 && Things[static_cast<size_t>(Chief)].bHere)
			{
				bHeld = true;
				Events.push_back({Happening::Held});
			}
		}
		const bool bLost = !Works(Device::Engines) || !Works(Device::Radar) || Reeling > 0.3f;
		if (bHeld && (!WithWing() || bLost))
		{
			// There is nothing left to hold on to, so it is the player's again
			bHeld = false;
			Me.Hold = -1.f;
			Events.push_back({Happening::LetGo, bLost ? 2 : 1});
		}
		if (bHeld || (bFast() && Do.bBurn))
		{
			Do.bBurn = false; // the speed is taken care of
			Do.bDrift = Do.bDrift && !bHeld;
			bShifted = !bHeld;
		}
		else
		{
			bShifted = false;
		}
		Clock += Dt;
		Cross += Dt * Gate::Rate;
		Emerge(Dt);
		InStep += Dt;
		SinceScrape += Dt;
		if (Before < Gate::Out && Cross >= Gate::Out)
		{
			Events.push_back({Happening::Crossed});
		}
		if (!HasStick() || Dead >= 0.f)
		{
			Do = Hands();
		}
		if (!Works(Device::Engines))
		{
			// It goes on the way it was going
			Do.bDrift = true;
			Do.bBurn = false;
		}
		Lead(Dt);
		Watch(Dt, Do);
		// Nothing moves until it is all the way through
		if (Dock <= 0.f && Cross >= Gate::Out && !bAboard && Dead < 0.f)
		{
			if (bHeld)
			{
				Hold(Dt);
			}
			else
			{
				if (!Works(Device::Engines))
				{
					Me.Hold = -1.f;
				}
				Handling Is = Limp(Mine, MyState);
				Reeling = std::max(0.f, Reeling - 0.45f * Dt);
				Is.Answer /= 1.f + 9.f * Reeling;
				Is.Grip /= 1.f + 7.f * Reeling;
				Is.Jets /= 1.f + 4.f * Reeling;
				Me.Fly(Is, Do, Dt);
			}
		}
		for (Thing& T : Things)
		{
			if (T.bShoved)
			{
				T.Now = T.Clean;
			}
			Move(T, Dt);
			T.Clean = T.Now;
			Shift(T, Dt);
		}
		Touching(Dt);
		Throw(Dt);
		Land(Dt);
		Legs(Dt);
		Strike(Dt);
		Defend(Dt);
		Fire(Dt, Do);
		if (Cross > Crossing && !bAboard)
		{
			Fastest = std::max(Fastest, Me.Speed());
		}
		Radio(Dt);
		Repair(Dt);
		if (const Step* S = Doing(); S && !bOver && !bFailed && Dead < 0.f && Done(*S, Dt))
		{
			Events.push_back({Happening::StepDone, Now});
			Begin(Now + 1);
			bOver = Doing() == nullptr;
		}
	}
}
