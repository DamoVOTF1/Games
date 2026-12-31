#include "Mission/Mission.h"

#include <cstdlib>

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
		constexpr V3 PadAt{-5.f, 74.f, -11.87f};
	}

	Mission::Mission(const Tuning& Tune, const std::string& Area)
	{
		const auto Text = [&](const std::string& S, const char* K) { return Tune.Text(Area, S, K); };
		const auto Number = [&](const std::string& S, const char* K) { return Tune.Number(Area, S, K); };
		const auto List = [&](const std::string& S, const char* K) { return Tune.List(Area, S, K); };

		Title = Text("Mission", "Title");
		Flown = Text("Mission", "Ship");
		Bound = Text("Mission", "Bound");
		for (int Side = 0; Side < 2; ++Side)
		{
			const std::string End = Side == 0 ? "" : "2";
			const auto Maybe = [&](const char* Key) { return Tune.Has(Area, "Mission", Key + End) ? Text("Mission", (Key + End).c_str()) : std::string(); };
			Systems[Side] = Maybe("System");
			Arrivals[Side] = Maybe("Arrived");
			Skies[Side] = Maybe("Sky");
		}
		Mine.Read(Tune, Flown);
		Theirs.Read(Tune, "Harpy");
		Guns.Read(Tune);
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
		for (const std::string& S : Tune.Sections(Area, "Thing "))
		{
			Thing T;
			T.Id = S.substr(6);
			T.Name = Text(S, "Name");
			T.Model = Text(S, "Model");
			T.Long = Tune.Number("Ships", T.Model, "Long");
			T.bShown = !T.Name.empty();
			const auto What = [](const std::string& Does) {
				return Does == "Drift" ? Thing::Ways::Drift : Does == "Route" ? Thing::Ways::Route : Does == "Lead" ? Thing::Ways::Lead : Does == "Wing" ? Thing::Ways::Wing : Does == "Round" ? Thing::Ways::Round
					: Does == "Parked" ? Thing::Ways::Parked : Does == "Turning" ? Thing::Ways::Turning : Does == "Emerge" ? Thing::Ways::Emerge : Thing::Ways::Still;
			};
			T.Does = What(Text(S, "Does"));
			T.Now = Facing(Three(List(S, "At")), Three(List(S, "Facing")));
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
				T.Slot = T.Now.At;
				if (T.Does == Thing::Ways::Parked && T.Parent >= 0)
				{
					T.Now = Things[static_cast<size_t>(T.Parent)].Now * T.Now;
				}
			}
			// Which side of the jump it is on: the first unless it says otherwise, and both for the wing and for whatever has a place on each
			const bool bSecond = Tune.Has(Area, S, "At2"), bOnly = Tune.Has(Area, S, "In") && Number(S, "In") > 1.5f;
			const bool bWaits = bWing || (Tune.Has(Area, S, "Waits") && Number(S, "Waits") > 0.5f);
			T.Stays[0] = {bWing || !bOnly, bWaits, T.Now, T.Does};
			T.Stays[1] = {bWing || bOnly || bSecond, bWaits, T.Now, T.Does};
			if (bSecond)
			{
				T.Stays[1].Now = Facing(Three(List(S, "At2")), Three(List(S, "Facing2")));
				T.Stays[1].Does = What(Text(S, "Does2"));
				T.Stays[1].bWaits = T.Stays[1].Does == Thing::Ways::Emerge;
			}
			Things.push_back(T);
		}
		for (const std::string& S : Tune.Sections(Area, "Step "))
		{
			Step One;
			One.Goal = Text(S, "Goal");
			One.Kind = Text(S, "Kind");
			const auto Said = [&](const char* Key) {
				std::vector<int> Out;
				for (const std::string& Id : List(S, Key))
				{
					for (int I = 0; I < static_cast<int>(Lines.size()); ++I)
					{
						if (Lines[static_cast<size_t>(I)].Id == Id)
						{
							Out.push_back(I);
						}
					}
				}
				return Out;
			};
			One.Say = Said("Say");
			if (One.Kind == "Land")
			{
				One.Then = Said("Then");
			}
			if (One.Kind == "Follow")
			{
				One.Upto = static_cast<int>(Number(S, "Upto"));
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
			if (One.Kind == "Jump")
			{
				One.At = Three(List(S, "At"));
				One.Facing = Three(List(S, "Facing"));
			}
			if (One.Kind == "Guns" || One.Kind == "Missiles" || One.Kind == "Duel")
			{
				for (const std::string& Id : List(S, "Marks"))
				{
					if (const int Which = Find(Id); Which >= 0)
					{
						One.Marks.push_back(Which);
					}
				}
				One.Hits = static_cast<int>(Number(S, "Hits"));
			}
			if (One.Kind == "Wait")
			{
				One.Seconds = Number(S, "Seconds");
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
		const auto Lines_ = [&](const char* Key) {
			std::vector<int> Found;
			for (const std::string& Id : List("Formation", Key))
			{
				for (int I = 0; I < static_cast<int>(Lines.size()); ++I)
				{
					if (Lines[static_cast<size_t>(I)].Id == Id)
					{
						Found.push_back(I);
					}
				}
			}
			return Found;
		};
		Mild = Lines_("Say");
		Firm = Lines_("SayFar");
		Returned = Lines_("SayBack");
		if (Tune.Has(Area, "Formation", "SayLand"))
		{
			Missed = Lines_("SayLand");
		}
		if (Tune.Has(Area, "Range", "Middle"))
		{
			Range = Find(Text("Range", "Middle"));
			RangeWithin = Number("Range", "Within");
			Stand = Three(List("Range", "Wing"));
			for (int I = 0; I < static_cast<int>(Lines.size()); ++I)
			{
				const std::string& Id = Lines[static_cast<size_t>(I)].Id;
				if (Id == Text("Range", "SayLeaving")) { Leaving.push_back(I); }
				if (Id == Text("Range", "SayCareful")) { Careful.push_back(I); }
			}
		}
		std::vector<Track::Point> Points;
		const auto Add = [&](const char* Key, const Place& Base) {
			const std::vector<std::string> All = List("Path", Key);
			for (size_t I = 0; I + 3 < All.size(); I += 4)
			{
				Points.push_back({Base.Point(Three(All, I)), std::strtof(All[I + 3].c_str(), nullptr)});
			}
		};
		const Place Her = Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place();
		Add("Out", Place());
		if (Tune.Has(Area, "Path", "Pattern"))
		{
			Add("Pattern", Her);
		}
		Paths[0].Build(Points);
		Points.clear();
		if (Tune.Has(Area, "Path", "Out2"))
		{
			Add("Out2", Place());
			Paths[1].Build(Points);
			Points.clear();
		}
		if (Tune.Has(Area, "Path", "Land"))
		{
			Add("Land", Her);
			Down.Build(Points);
		}
		Enter(0);
		if (Tune.Has(Area, "Start", "At"))
		{
			// Already out there, and under way
			Me.Now = Facing(Three(List("Start", "At")), Three(List("Start", "Facing")));
			Me.Throttle = Number("Start", "Throttle");
			Me.Going = Me.Now.X * Number("Start", "Speed");
		}
		else
		{
			Cross = 0.f;
			Me.Now = Facing({}, {1.f, 0.f, 0.f});
			Me.Throttle = 0.35f;
			Me.Going = Me.Now.X * 320.f; // thrown out, and slowing down
		}
		Begin(0);
	}

	void Mission::Enter(int Side)
	{
		Leg = Side;
		System = Systems[Side];
		Arrived = Arrivals[Side];
		Sky = Skies[Side];
		Path = Paths[Side];
		Led = LedSpeed = 0.f;
		Portal = Mouth();
		for (Thing& T : Things)
		{
			const Thing::Stay& Now_ = T.Stays[Side];
			T.bHere = Now_.bIn && !Now_.bWaits;
			T.Now = Now_.Now;
			T.Does = Now_.Does;
			T.Going = {};
			T.Spin = T.Twist = T.Push = {};
			T.Age = 0.f;
		}
	}

	void Mission::Jump()
	{
		Cross = 0.f;
		Enter(1);
		Guns.Clear();
		Me.Now = Facing({}, {1.f, 0.f, 0.f});
		Me.Spin = {};
		Me.Throttle = 0.35f;
		Me.Going = Me.Now.X * 320.f;
		Me.Fuel = 1.f;
		bMatched = false;
		Me.Hold = -1.f;
		Queue.clear();
		Saying = -1;
		Events.push_back({Happening::Jumped});
	}

	bool Mission::Shooting() const
	{
		const Step* S = Doing();
		return S && (S->Kind == "Guns" || S->Kind == "Missiles" || S->Kind == "Duel");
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

	void Mission::Begin(int Which)
	{
		Now = Which;
		InStep = 0.f;
		Held = 0.f;
		if (const Step* S = Doing())
		{
			Queue.insert(Queue.end(), S->Say.begin(), S->Say.end());
			for (Thing& T : Things)
			{
				T.bMark = false;
			}
			for (const int Which_ : S->Marks)
			{
				Thing& T = Things[static_cast<size_t>(Which_)];
				T.bMark = true;
				T.Hits = 0;
				T.Need = S->Hits;
			}
			if (S->Kind == "Jump")
			{
				Portal = Mouth();
				Portal.Now = Facing(S->At, S->Facing);
				Portal.Clock = Gate::Mouth;
				Portal.bHold = true;
				Events.push_back({Happening::Opened});
			}
			for (const std::string& Cue : S->Cues)
			{
				const int Who = Find(Cue);
				if (Who < 0)
				{
					continue;
				}
				Thing& T = Things[static_cast<size_t>(Who)];
				T.Age = 0.f;
				if (T.Does == Thing::Ways::Emerge)
				{
					// The way opens first, big enough for her, and then she is there
					Portal = Mouth();
					Portal.Now = T.Now;
					Portal.Size = std::max(1.f, T.Long / 240.f);
					Portal.Clock = Gate::Mouth;
					T.Along = 0.f;
					Events.push_back({Happening::Opened, Who, Portal.Size});
					continue;
				}
				T.bHere = true;
				if (T.Does == Thing::Ways::Lead)
				{
					Led = Path.Nearest(Me.Now.At, 0.f, 1e6f) + Behind + (Ahead >= 0.f ? Ahead : 160.f);
					LedSpeed = 45.f;
				}
				if (Ahead >= 0.f && (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing))
				{
					// Waiting for the player, in their places
					T.Now = Post(T.Slot);
					T.Going = T.Now.X * LedSpeed;
					T.Spin = {};
				}
				else if (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing)
				{
					// Comes up from behind, so that they are first seen going past
					T.Now = Me.Now;
					T.Now.At = Me.Now.Point({-420.f + T.Slot.X, T.Slot.Y * 2.f, 34.f});
					T.Going = Me.Going + Me.Now.X * 130.f;
				}
				Events.push_back({Happening::Cue, Who});
			}
		}
	}

	bool Mission::Target(V3& Out) const
	{
		const Step* S = Doing();
		if (!S || Cross < Crossing)
		{
			return false;
		}
		if (S->Kind == "Land")
		{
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
		if (S->Kind == "Jump")
		{
			Out = Portal.Now.At;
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
		{
			// Thrown out like everything else, and it takes her a long way to slow down
			const float Gone = T.Age;
			T.Now.At = T.Stays[Leg].Now.Point({1250.f * (1.f - std::exp(-Gone * 0.95f)) + T.Speed * Gone, 0.f, 0.f});
			T.Plume = 1.f;
			break;
		}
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
			if (WithWing())
			{
				const Place To = Post(T.Slot);
				Steer(T, To, To.X * LedSpeed, Dt);
				if (const Step* S = Doing(); S->Kind == "Jump" && Portal.Now.Inside(T.Now.At).X < 4.f)
				{
					// Through, and gone
					T.bHere = false;
					Guns.Bursts.push_back({Burst::Kinds::Jump, T.Now.At, 0.f});
					Events.push_back({Happening::Through});
				}
			}
			else if (Shooting() && Range >= 0)
			{
				const Place& Middle = Things[static_cast<size_t>(Range)].Now;
				if (T.bMark && Doing()->Kind == "Duel")
				{
					// Round and about the range, never the same way for long, and slower if nobody is keeping up
					const auto On = [&](float A) { return Middle.At + V3{std::sin(A) * 720.f, std::sin(A * 1.7f + 0.6f) * 520.f, std::sin(A * 2.3f) * 240.f + 60.f}; };
					const float Wide_ = (On(T.Along + 0.01f) - On(T.Along - 0.01f)).Length() * 50.f;
					const float Pace = T.Speed * (1.f - 0.45f * Smooth(500.f, 1400.f, (T.Now.At - Me.Now.At).Length()));
					T.Along += Pace * Dt / std::max(200.f, Wide_);
					Place To = Facing(On(T.Along), On(T.Along + 0.05f) - On(T.Along));
					Steer(T, To, To.X * Pace, Dt);
				}
				else
				{
					// Out of the line of fire, watching
					Place To = Facing(Middle.At + Stand + Middle.Y * (T.Slot.Y * 1.4f), Middle.At - (Middle.At + Stand));
					Steer(T, To, {}, Dt);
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
				Steer(T, To, {}, Dt);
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
		const auto One = [&](float Left, float Now_, float Most) {
			const float Want = Clamp(Left * 2.6f, -Most, Most);
			return Clamp((Want - Now_) * 6.f, -Most * 3.2f, Most * 3.2f);
		};
		const V3 Twist{One(Gone.X, T.Spin.X, Theirs.TurnRate), One(Gone.Y, T.Spin.Y, Theirs.PitchRate), One(Gone.Z, T.Spin.Z, Theirs.RollRate * 0.6f)};
		T.Spin = T.Spin + Twist * Dt;
		T.Now = Turned(T.Now, T.Spin.X * Dt, T.Spin.Y * Dt, T.Spin.Z * Dt);
		T.Twist = Ease(T.Twist, Twist, 20.f, Dt);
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
		if (Clear.Length() < 27.f)
		{
			Want = Want + Clear.Unit() * ((27.f - Clear.Length()) * 16.f);
		}
		constexpr float Top = 420.f;
		if (Want.Length() > Top)
		{
			Want = Want.Unit() * Top;
		}
		// Hard along the nose, where the engine is, and less hard any other way, where there are only jets
		V3 Push = T.Now.InsideWay((Want - T.Going) * 2.4f);
		Push = {Clamp(Push.X, -150.f, 260.f), Clamp(Push.Y, -95.f, 95.f), Clamp(Push.Z, -95.f, 95.f)};
		T.Push = Ease(T.Push, Push, 20.f, Dt);
		T.Going = T.Going + T.Now.Way(Push) * Dt;
		T.Now.At = T.Now.At + T.Going * Dt;
		for (const Thing& Big : Things)
		{
			if (Big.Solid && (Big.Now.At - T.Now.At).Length() < Big.Long)
			{
				if (const Walls::Touch Hit = Big.Solid->Meet(Big.Now.Inside(T.Now.At), 9.f); Hit.bHit)
				{
					const V3 Out = Big.Now.Way(Hit.Out);
					T.Now.At = T.Now.At + Out * Hit.Deep;
					T.Going = T.Going + Out * std::max(0.f, 4.f - Dot(T.Going, Out));
				}
			}
		}
		const float Speed = T.Going.Length();
		// Points where it is going when that matters, and otherwise the way the formation does
		const V3 Way = Lerp(Post_.X, T.Going.Unit(), Smooth(25.f, 140.f, Speed) * Smooth(10.f, 90.f, Gone.Length()));
		Place Face = Facing(T.Now.At, Way, Post_.Z);
		Face = Turned(Face, 0.f, 0.f, Clamp(Dot(Gone, Face.Y) * 0.02f, -0.8f, 0.8f));
		Swing(T, Face, Dt);
		T.Plume = Ease(T.Plume, Clamp(0.14f + Speed / 420.f + Push.X / 130.f, 0.05f, 1.f), 6.f, Dt);
	}

	bool Mission::WithWing() const
	{
		const Step* S = Doing();
		if (S && S->Kind == "Jump")
		{
			return !Path.IsEmpty() && Chief >= 0 && Things[static_cast<size_t>(Chief)].bHere;
		}
		return S && !Path.IsEmpty() && (S->Kind == "Form" || S->Kind == "Follow");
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

	const Track* Mission::Lit(float& Start, float& End, float& Under) const
	{
		const Step* S = Doing();
		if (WithWing())
		{
			// As far as whoever is in front, and on past him, because the path is not only for now
			Start = Path.Nearest(Me.Now.At, Led - Behind, 1600.f);
			End = std::min(Path.Length(), std::max(Led, Start) + 700.f + 3.f * LedSpeed);
			Under = Below;
			return &Path;
		}
		if (S && S->Kind == "Land" && Dock <= 0.f && !Down.IsEmpty())
		{
			Start = Down.Nearest(Me.Now.At, 0.f, 1e6f);
			End = Down.Length();
			Under = 0.f;
			return &Down;
		}
		return nullptr;
	}

	void Mission::Skip()
	{
		while (Cross < Crossing - 0.65f)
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
		// He does not leave anybody behind, but he does not stop for them either until they are a long way back.
		const float Back = Led - Behind - Path.Nearest(Me.Now.At, Led - Behind, 1600.f);
		Want *= 1.f - 0.88f * Smooth(80.f, 650.f, std::max(Back, Off - 100.f));
		LedSpeed += Clamp(Want - LedSpeed, -62.f * Dt, 42.f * Dt);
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
			if (!From_.empty() && Saying < 0 && SinceTold > (Temper > static_cast<int>(From_.size()) ? 22.f : 9.f))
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
				Astray = Off > Warn * 1.6f ? Astray + Dt : 0.f;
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
			else if (Shooting() && Range >= 0)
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
		if (std::fabs(Do.Power) > 0.1f || Do.Set >= 0 || Do.bDrift)
		{
			bMatched = false;
		}
		// The leader's speed, and a bit more or less to close up
		Me.Hold = bMatched ? std::max(0.f, LedSpeed + Clamp(Dot(Mine_.At - Me.Now.At, Me.Now.X) * 0.55f, -60.f, 85.f)) : -1.f;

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
		InWing += Dt;
		InPlace += Off < Near * 1.5f ? Dt : 0.f;
		Astray = Off > Warn ? Astray + Dt : 0.f;
		Lost = Off > Far ? Lost + Dt : 0.f;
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

	void Mission::Bump()
	{
		for (const Thing& T : Things)
		{
			if (!T.Solid || !T.bHere || (T.Now.At - Me.Now.At).Length() > T.Long)
			{
				continue;
			}
			for (int Try = 0; Try < 3; ++Try)
			{
				const Walls::Touch Hit = T.Solid->Meet(T.Now.Inside(Me.Now.At), Mine.Radius);
				if (!Hit.bHit)
				{
					break;
				}
				const V3 Out = T.Now.Way(Hit.Out);
				Me.Now.At = Me.Now.At + Out * (Hit.Deep + 0.01f);
				const float Into = -Dot(Me.Going - T.Going, Out);
				if (Into > 0.f)
				{
					Me.Going = (Me.Going + Out * (Into * 1.35f)) * 0.86f;
					// Shoves the nose away from the wall as well
					Me.Spin.X += Clamp(Dot(Out, Me.Now.Y) * Into * 0.02f, -0.8f, 0.8f);
					Me.Spin.Y += Clamp(Dot(Out, Me.Now.Z) * Into * 0.02f, -0.8f, 0.8f);
					if (Into > 5.f && SinceScrape > 0.6f)
					{
						++Scrapes;
						SinceScrape = 0.f;
						Events.push_back({Happening::Scraped, 0, Into});
					}
				}
			}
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
		if (S.Kind == "Follow")
		{
			return Led - Behind >= Path.Corner(S.Upto - 1) && Off < Far;
		}
		if (S.Kind == "Jump")
		{
			const V3 In = Portal.Now.Inside(Me.Now.At);
			if (Portal.Clock > Gate::Out && In.X < 12.f && In.X > -90.f && std::sqrt(In.Y * In.Y + In.Z * In.Z) < 125.f)
			{
				Jump();
				return true;
			}
			return false;
		}
		if (Shooting())
		{
			for (const int Which : S.Marks)
			{
				if (Things[static_cast<size_t>(Which)].bMark)
				{
					return false;
				}
			}
			return bQuiet;
		}
		return S.Kind == "Land" && Dock >= 1.f;
	}

	void Mission::Land(float Dt)
	{
		const Step* S = Doing();
		const bool bLanding = S && S->Kind == "Land";
		const Place Gate = Door();
		if (Dock <= 0.f)
		{
			const V3 In = Gate.Inside(Me.Now.At);
			const float Aside = std::max(std::fabs(In.Y), std::fabs(In.Z));
			bGuided = bLanding && In.X > -BayWithin && In.X < 6.f && Aside < 20.f + 0.38f * std::fabs(In.X) && Dot(Me.Now.X, Gate.X) > 0.6f;
			bHarbour = Home >= 0 && Leg == 0 && (Me.Now.At - Things[static_cast<size_t>(Home)].Now.At).Length() < HarbourWithin;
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

	void Mission::Radio(float Dt)
	{
		if (Saying >= 0)
		{
			SaidFor += Dt;
			if (SaidFor > Lines[static_cast<size_t>(Saying)].Seconds)
			{
				Events.push_back({Happening::Quiet, Saying});
				Saying = -1;
				Gap = 0.45f;
			}
			return;
		}
		Gap -= Dt;
		if (Gap <= 0.f && !Queue.empty() && Cross > Crossing - 0.6f)
		{
			Saying = Queue.front();
			Queue.erase(Queue.begin());
			SaidFor = 0.f;
			Events.push_back({Happening::Said, Saying});
		}
	}

	void Mission::Fire(float Dt, const Hands& Do)
	{
		Guns.Advance(Dt, Do, Shooting() && HasStick(), Me, Things);
		const Step* S = Doing();
		for (const Arms::Report& R : Guns.Reports)
		{
			Happening What = Happening::Shot;
			switch (R.What)
			{
			case Arms::Did::Shot: What = Happening::Shot; break;
			case Arms::Did::Launched: What = Happening::Launched; break;
			case Arms::Did::Struck: What = Happening::Struck; break;
			case Arms::Did::Blast: What = Happening::Blast; break;
			case Arms::Did::Locked: What = Happening::Locked; break;
			case Arms::Did::Empty: What = Happening::Empty; break;
			}
			Events.push_back({What, R.Which});
			if ((R.What != Arms::Did::Struck && R.What != Arms::Did::Blast) || R.Which < 0)
			{
				continue;
			}
			Thing& T = Things[static_cast<size_t>(R.Which)];
			if (T.bMark && S)
			{
				// Only what this step is about counts
				const int Worth = S->Kind == "Guns" ? (R.bMissile ? 0 : 1) : S->Kind == "Missiles" ? (R.bMissile ? 1 : 0) : R.bMissile ? 4 : 1;
				T.Hits = Within(T.Hits + Worth, 0, T.Need);
				if (Worth > 0)
				{
					++(R.bMissile ? Guns.Landed : Guns.Struck);
				}
				if (T.Hits >= T.Need)
				{
					T.bMark = false;
					Events.push_back({Happening::Tagged, R.Which});
				}
			}
			else if ((T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing || R.Which == Home) && !Careful.empty() && Saying < 0 && SinceTold > 6.f)
			{
				Queue.insert(Queue.begin(), Careful.front());
				Gap = 0.f;
				SinceTold = 0.f;
			}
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
		Clock += Dt;
		Cross += Dt;
		if (Portal.bOpen())
		{
			// Kept open until everybody who is going has gone
			Portal.Clock += Dt;
			if (Portal.bHold && Portal.Clock > 11.8f)
			{
				Portal.Held += Portal.Clock - 11.8f;
				Portal.Clock = 11.8f;
			}
			for (Thing& T : Things)
			{
				if (T.Does == Thing::Ways::Emerge && !T.bHere && T.Stays[Leg].bIn && Portal.Clock >= Gate::Out && (Portal.Now.At - T.Now.At).Length() < 1.f)
				{
					T.bHere = true;
					T.Age = 0.f;
					Guns.Bursts.push_back({Burst::Kinds::Jump, Portal.Now.At, 0.f});
					Events.push_back({Happening::Through, 0, Portal.Size});
				}
			}
		}
		InStep += Dt;
		SinceScrape += Dt;
		if (Before < Gate::Out && Cross >= Gate::Out)
		{
			Events.push_back({Happening::Crossed});
		}
		if (!HasStick())
		{
			Do = Hands();
		}
		Lead(Dt);
		Watch(Dt, Do);
		// Nothing moves until it is all the way through
		if (Dock <= 0.f && Cross >= Gate::Out)
		{
			Me.Fly(Mine, Do, Dt);
			Bump();
		}
		for (Thing& T : Things)
		{
			Move(T, Dt);
		}
		Land(Dt);
		Fire(Dt, Do);
		if (Cross > Crossing)
		{
			Fastest = std::max(Fastest, Me.Speed());
		}
		Radio(Dt);
		if (const Step* S = Doing(); S && !bOver && Done(*S, Dt))
		{
			Events.push_back({Happening::StepDone, Now});
			Begin(Now + 1);
			bOver = Doing() == nullptr;
		}
	}
}
