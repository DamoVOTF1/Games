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
		System = Text("Mission", "System");
		for (const char* Key : {"Brief1", "Brief2", "Brief3", "Brief4"})
		{
			Brief.push_back(Text("Mission", Key));
		}
		Mine.Read(Tune, "Chiron");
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
			const std::string Does = Text(S, "Does");
			T.Does = Does == "Drift" ? Thing::Ways::Drift : Does == "Route" ? Thing::Ways::Route : Does == "Lead" ? Thing::Ways::Lead : Does == "Wing" ? Thing::Ways::Wing : Does == "Round" ? Thing::Ways::Round
				: Does == "Parked" ? Thing::Ways::Parked : Does == "Turning" ? Thing::Ways::Turning : Thing::Ways::Still;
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
			if (T.Does == Thing::Ways::Wing || T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Drift)
			{
				T.bHere = T.Does == Thing::Ways::Drift;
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
			if (One.Kind == "Wait")
			{
				One.Seconds = Number(S, "Seconds");
			}
			Steps.push_back(One);
		}
		Home = Find("Warthog");
		Chief = Find(Text("Formation", "Leader"));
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
		Missed = Lines_("SayLand");
		std::vector<Track::Point> Points;
		const auto Add = [&](const char* Key, const Place& Base) {
			const std::vector<std::string> All = List("Path", Key);
			for (size_t I = 0; I + 3 < All.size(); I += 4)
			{
				Points.push_back({Base.Point(Three(All, I)), std::strtof(All[I + 3].c_str(), nullptr)});
			}
		};
		Add("Out", Place());
		Add("Pattern", Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place());
		Path.Build(Points);
		Points.clear();
		Add("Land", Home >= 0 ? Things[static_cast<size_t>(Home)].Now : Place());
		Down.Build(Points);
		Me.Now = Facing({}, {1.f, 0.f, 0.f});
		Me.Throttle = 0.35f;
		Me.Going = Me.Now.X * 320.f; // thrown out, and slowing down
		Begin(0);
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
			for (const std::string& Cue : S->Cues)
			{
				const int Who = Find(Cue);
				if (Who < 0)
				{
					continue;
				}
				Thing& T = Things[static_cast<size_t>(Who)];
				T.bHere = true;
				T.Age = 0.f;
				if (T.Does == Thing::Ways::Lead)
				{
					Led = Path.Nearest(Me.Now.At, 0.f, 1e6f) + Behind + 160.f;
					LedSpeed = 45.f;
				}
				if (T.Does == Thing::Ways::Lead || T.Does == Thing::Ways::Wing)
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
		if (!S || Clock < Crossing)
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
			Place To = Facing(At, On(T.Along + 0.02f) - At, V3{0.f, 0.f, 1.f});
			// Leans into the turn
			T.Now = Turned(To, 0.f, 0.f, 0.75f);
			T.Now.At = At;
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
			T.Going = (T.Now.At - Was) * (1.f / Dt);
		}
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
		T.Going = Ease(T.Going, Want, 2.4f, Dt);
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
		const V3 At = T.Now.At;
		T.Now = Blend(T.Now, Face, 1.f - std::exp(-3.f * Dt));
		T.Now.At = At;
		T.Plume = Ease(T.Plume, Clamp(0.25f + Speed / 300.f, 0.f, 1.f), 3.f, Dt);
	}

	bool Mission::WithWing() const
	{
		const Step* S = Doing();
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
		while (Clock < Crossing - 0.65f)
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
		const auto Tell = [&](const std::vector<int>& From_) {
			if (!From_.empty() && Saying < 0 && SinceTold > 9.f)
			{
				Queue.insert(Queue.begin(), From_[static_cast<size_t>(Told++) % From_.size()]);
				Gap = 0.f;
				SinceTold = 0.f;
			}
		};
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

		if (Doing()->Kind != "Follow")
		{
			// Still joining. He only says something if it is taking a long time.
			Strayed = 0;
			if (InStep > 40.f && Off > Warn)
			{
				if (SinceTold > 16.f)
				{
					Tell(Mild);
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
			Tell(Strayed == 2 ? Firm : Mild);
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
			return InStep >= S.Seconds && bQuiet && Clock > Crossing;
		}
		if (S.Kind == "Throttle")
		{
			return Clock > Crossing + 1.f && Me.Speed() >= S.Speed && Me.Throttle > 0.6f;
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
			bHarbour = Home >= 0 && (Me.Now.At - Things[static_cast<size_t>(Home)].Now.At).Length() < HarbourWithin;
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
		if (Gap <= 0.f && !Queue.empty() && Clock > Crossing - 0.6f)
		{
			Saying = Queue.front();
			Queue.erase(Queue.begin());
			SaidFor = 0.f;
			Events.push_back({Happening::Said, Saying});
		}
	}

	void Mission::Advance(float Dt, Hands Do)
	{
		Events.clear();
		if (Dt <= 0.f)
		{
			return;
		}
		const float Before = Clock;
		Clock += Dt;
		InStep += Dt;
		SinceScrape += Dt;
		if (Before < Gate::Out && Clock >= Gate::Out)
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
		if (Dock <= 0.f && Clock >= Gate::Out)
		{
			Me.Fly(Mine, Do, Dt);
			Bump();
		}
		for (Thing& T : Things)
		{
			Move(T, Dt);
		}
		Land(Dt);
		if (Clock > Crossing)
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
