#include "Race/Race.h"

#include <numeric>

namespace circuit
{
	namespace
	{
		constexpr int ThinkEvery = 10; // steps between the drivers making up their minds
		constexpr int KnockEvery = 4; // steps between looking for cars touching
		constexpr int SplitsInLap = 160;

		V3 Colour(const Tuning& Tune, const std::string& Key)
		{
			const std::vector<float> C = Tune.Numbers("Race", "Colours", Key);
			return C.size() == 3 ? V3{C[0] / 255.f, C[1] / 255.f, C[2] / 255.f} : V3{0.8f, 0.8f, 0.8f};
		}

		/** The corners of a car, going round. */
		void Corners(const Car& C, V2 (&Out)[4])
		{
			const V2 Long = Facing(C.Yaw) * (C.Made.Length * 0.5f);
			const V2 Wide = Facing(C.Yaw).Right() * (C.Made.Width * 0.5f);
			Out[0] = C.Where + Long + Wide;
			Out[1] = C.Where - Long + Wide;
			Out[2] = C.Where - Long - Wide;
			Out[3] = C.Where + Long - Wide;
		}

		bool Inside(const Car& C, const V2& P)
		{
			const V2 Way = Facing(C.Yaw);
			const V2 To = P - C.Where;
			return std::fabs(To.Dot(Way)) < C.Made.Length * 0.5f && std::fabs(To.Dot(Way.Right())) < C.Made.Width * 0.5f;
		}
	}

	Race::Race(const Tuning& Tune_, const std::string& Area_, const Track& On_) : Walls(Tune_, Area_, On_), Tune(Tune_), Area(Area_), Road(On_)
	{
		StuckAfter = Tune.Number("Race", "Race", "StuckAfter");
	}

	void Race::Line(const std::string& Level, int Laps_, uint32_t Seed, const Parts& Fitted)
	{
		LineUp Same;
		Same.Fitted.push_back(Fitted);
		Line(Level, Laps_, Seed, Same);
	}

	void Race::Line(const std::string& Level, int Laps_, uint32_t Seed, const LineUp& Who)
	{
		CrewMends = Who.CrewMends;
		Dice = Random(Seed);
		Cars.clear();
		Events.clear();
		Walls = Barriers(Tune, Area, Road);
		for (int I = 0; I < static_cast<int>(Walls.Pieces.size()); ++I)
		{
			Walls.Changed.push_back(I);
		}
		Now = Stage::Grid;
		Clock = Spare = Wait = Quickest = 0.f;
		Lights = Ticks = Done = 0;
		Laps = std::max(1, Laps_);
		Knocks.clear();
		bFollows = false;
		const int Many = std::clamp(Who.Many > 0 ? Who.Many : static_cast<int>(Tune.Number("Race", "Race", "Cars")), 1, 12);
		const std::vector<std::string> Names = Tune.List("Race", "Names", "Names");
		const std::vector<std::string> Shorts = Tune.List("Race", "Names", "Short");
		std::vector<float> Pace = Tune.Numbers("Race", Level, "Pace");
		Pace.resize(2, 0.9f);
		// Rivals from slowest to quickest, shuffled over the names.
		std::vector<int> Ranks(static_cast<size_t>(Many));
		std::iota(Ranks.begin(), Ranks.end(), 0);
		for (int I = Many - 1; I > 1; --I)
		{
			std::swap(Ranks[I], Ranks[1 + static_cast<int>(Dice.Next() * static_cast<float>(I))]);
		}
		const bool bKnown = static_cast<int>(Who.Pace.size()) >= Many;
		if (bKnown)
		{
			// The quickest are the quickest, give or take the sort of day they are having.
			std::vector<float> Form(static_cast<size_t>(Many));
			std::vector<int> Slowest(static_cast<size_t>(Many));
			std::iota(Slowest.begin(), Slowest.end(), 0);
			for (int I = 1; I < Many; ++I)
			{
				Form[I] = Who.Pace[I] + Dice.In(-0.03f, 0.03f);
			}
			std::sort(Slowest.begin() + 1, Slowest.end(), [&Form](int A, int B) { return Form[A] < Form[B]; });
			for (int I = 1; I < Many; ++I)
			{
				Ranks[Slowest[I]] = I;
			}
		}
		for (int I = 0; I < Many; ++I)
		{
			const Parts Fitted = Who.Fitted.empty() ? Parts() : Who.Fitted[std::min(static_cast<size_t>(I), Who.Fitted.size() - 1)];
			const Spec Made(Tune, Fitted, 0.f, Road.Class());
			const float Good = I == 0 ? 0.5f : static_cast<float>(Ranks[I] - 1) / static_cast<float>(std::max(1, Many - 2));
			const auto NameOf = [I](const std::vector<std::string>& From) { return I < static_cast<int>(From.size()) ? From[I] : std::to_string(I + 1); };
			const int Paint = I % 8 + 1;
			Cars.push_back(Entrant{NameOf(Names), NameOf(Shorts), Colour(Tune, "Body" + std::to_string(Paint)), Colour(Tune, "Wing" + std::to_string(Paint)),
				Car(Made), Driver(Road, Made, bKnown && I > 0 ? Who.Pace[I] : Mix(Pace[0], Pace[1], Good), Tune.Number("Race", Level, "Wander"), Seed * 31u + static_cast<uint32_t>(I))});
			if (static_cast<int>(Who.Looks.size()) > I)
			{
				const LineUp::Look& Seen = Who.Looks[static_cast<size_t>(I)];
				Cars.back().Name = Seen.Name;
				Cars.back().Short = Seen.Short;
				Cars.back().Body = Seen.Body;
				Cars.back().Wing = Seen.Wing;
			}
			Cars.back().Brain.Box = I == 0 ? Who.Box : I == Who.Box ? 0 : I;
			Cars.back().bFar = std::find(Who.Far.begin(), Who.Far.end(), I) != Who.Far.end();
			Cars.back().Brain.RoomForYou = static_cast<int>(Who.Room.size()) > I ? Who.Room[I] : 1.f;
			Cars.back().Late = Tune.Number("Race", Level, "Reaction") * Dice.In(0.5f, 1.3f);
		}
		// The quickest rivals start at the front. You start in the middle.
		std::vector<int> Start(static_cast<size_t>(Many));
		std::iota(Start.begin(), Start.end(), 0);
		std::sort(Start.begin(), Start.end(), [&](int A, int B) {
			const auto Key = [&](int I) { return I == 0 ? static_cast<float>(Many) * 0.42f : static_cast<float>(Ranks[I]); };
			return Key(A) > Key(B);
		});
		if (static_cast<int>(Who.Start.size()) == Many)
		{
			Start = Who.Start;
		}
		for (int I = 0; I < Many; ++I)
		{
			Entrant& E = Cars[Start[I]];
			const Spot At = Road.Grid(I);
			E.Machine.Place(Road, At);
			E.Gone = At.S - Road.Lap();
			E.Place = I + 1;
		}
		Car& Yours = Cars[0].Machine;
		Yours.Damage = Who.Damage;
		for (size_t I = 0; I < 4; ++I)
		{
			Yours.Wheels[I].Wear = Who.Wear[I];
		}
		Order = Start;
		Hands.assign(static_cast<size_t>(Many), Controls());
		Quiet.assign(static_cast<size_t>(Many), 0.f);
	}

	void Race::Begin()
	{
		Now = Stage::Lights;
		Lights = 0;
		Wait = Tune.Number("Race", "Race", "LightEvery");
	}

	void Race::Advance(float Seconds, const Controls& Yours)
	{
		Spare = std::min(Spare + Seconds, 0.25f);
		while (Spare >= Tick)
		{
			Spare -= Tick;
			Step(Yours);
		}
	}

	void Race::PutBack(int Who)
	{
		Entrant& E = Cars[Who];
		Spot At = E.Machine.At;
		At.D = Clamp(Road.LineAt(At.S), -Road.Half() + 1.5f, Road.Half() - 1.5f);
		// Not on top of anybody.
		for (int Try = 0; Try < 12; ++Try)
		{
			const V2 P = Road.At(At.S, At.D);
			bool bFree = true;
			for (int I = 0; I < static_cast<int>(Cars.size()); ++I)
			{
				bFree = bFree && (I == Who || (Cars[I].Machine.Where - P).Length() > E.Machine.Made.Length + 0.8f);
			}
			if (bFree)
			{
				break;
			}
			At.S = At.S - 3.f < 0.f ? At.S - 3.f + Road.Lap() : At.S - 3.f;
			E.Gone -= 3.f;
		}
		const float Fuel = E.Machine.Fuel;
		E.Machine.Place(Road, At);
		E.Machine.Fuel = Fuel;
		E.Stuck = 0.f;
		E.PitLeft = 0.f;
		Events.push_back({Happening::PutBack, Who, 0.f, E.Machine.Where});
	}

	void Race::Step(const Controls& Yours)
	{
		const int Many = static_cast<int>(Cars.size());
		++Ticks;

		// ---- The start
		if (Now == Stage::Lights)
		{
			Wait -= Tick;
			if (Wait <= 0.f && (!bFollows || Wait > -1.f))
			{
				if (Lights < 5)
				{
					++Lights;
					Events.push_back({Happening::Light, 0, static_cast<float>(Lights), {}});
					Wait = Lights < 5 ? Tune.Number("Race", "Race", "LightEvery") : Dice.In(Tune.Number("Race", "Race", "LightsOutFrom"), Tune.Number("Race", "Race", "LightsOutTo"));
				}
				else
				{
					Lights = 0;
					Now = Stage::Racing;
					Events.push_back({Happening::Go, 0, 0.f, {}});
				}
			}
		}
		const bool bGoing = Now == Stage::Racing;
		if (bGoing)
		{
			Clock += Tick;
		}

		// ---- Everybody decides what to do
		if (Ticks % ThinkEvery == 0)
		{
			std::vector<Driver::Other> Others;
			for (int I = 0; I < Many; ++I)
			{
				Entrant& E = Cars[I];
				E.Machine.Tow = 0.f;
				Others.clear();
				for (int J = 0; J < Many; ++J)
				{
					if (J == I)
					{
						continue;
					}
					float Ahead = Cars[J].Machine.At.S - E.Machine.At.S;
					Ahead -= Road.Lap() * std::round(Ahead / Road.Lap());
					if (std::fabs(Ahead) > 60.f)
					{
						continue;
					}
					Others.push_back({Ahead, Cars[J].Machine.At.D, Cars[J].Machine.Speed(), J == 0 ? E.Brain.RoomForYou : 1.f});
					// Air that somebody has already pushed out of the way
					if (Ahead > 3.f && Ahead < 26.f)
					{
						const float Beside = std::fabs(Cars[J].Machine.At.D - E.Machine.At.D);
						E.Machine.Tow = std::max(E.Machine.Tow, (1.f - Smooth(6.f, 26.f, Ahead)) * (1.f - Smooth(1.0f, 2.6f, Beside)) * Clamp(Cars[J].Machine.Speed() / 25.f, 0.f, 1.f));
					}
				}
				if (!E.bFar && (I != 0 || bWatching || E.HasFinished()))
				{
					E.Brain.bCruising = E.HasFinished();
					Hands[I] = E.Brain.Drive(E.Machine, Road, Others, Tick * ThinkEvery);
					if (Clock < E.Late)
					{
						Hands[I].Gas = 0.f;
					}
				}
			}
		}
		if (!bWatching && !Cars[0].HasFinished())
		{
			Hands[0] = Yours;
		}

		// ---- And the cars do it
		for (int I = 0; I < Many; ++I)
		{
			Entrant& E = Cars[I];
			Quiet[I] = std::max(0.f, Quiet[I] - Tick);
			if (!bGoing)
			{
				// Held until the lights go out, but the engine may be revved and the wheels turned.
				Car& C = E.Machine;
				const V2 Held = C.Where;
				const float Way = C.Yaw;
				Controls Still = Hands[I];
				const float Revving = I == 0 && !bWatching ? Still.Gas : 0.45f + 0.35f * std::sin(static_cast<float>(Ticks) * Tick * (7.f + static_cast<float>(I)) + static_cast<float>(I));
				Still.Gas = 0.f;
				Still.Brake = 0.f;
				C.Step(Tick, Still, Road);
				C.Where = Held;
				C.Yaw = Way;
				C.Going = {};
				C.YawRate = 0.f;
				C.Revs = Ease(C.Revs, C.Made.Redline * (0.30f + 0.55f * Revving * (Now == Stage::Lights ? 1.f : 0.25f)), 9.f, Tick);
				continue;
			}
			if (E.bFar)
			{
				Coast(E);
				continue;
			}
			const float Before = E.Machine.At.S;
			const int Gear = E.Machine.Gear;
			Controls Doing = Hands[I];
			Pit(I, Doing);
			E.Machine.Step(Tick, Doing, Road);
			HitWalls(I);
			HitPitWall(I);
			Count(I, Before);
			if (E.Machine.Gear > Gear)
			{
				Events.push_back({Happening::ShiftUp, I, 0.f, E.Machine.Where});
			}
			// Rivals that have got themselves into a corner
			const bool bComputer = I != 0 || bWatching;
			E.Stuck = bComputer && E.PitLeft <= 0.f && E.Machine.Speed() < 1.0f && Clock > 4.f ? E.Stuck + Tick : 0.f;
			if (E.Stuck > StuckAfter)
			{
				PutBack(I);
			}
		}
		if (bGoing && Ticks % KnockEvery == 0)
		{
			for (int A = 0; A < Many; ++A)
			{
				for (int B = A + 1; B < Many; ++B)
				{
					HitEachOther(A, B);
				}
			}
		}
		if (Ticks % 30 == 0)
		{
			Rank();
		}
	}

	void Race::Bump(int Who, const V2& Point, const V2& Out, const V2& Way, float Bounce, float Scrape)
	{
		Car& C = Cars[Who].Machine;
		const V2 Speed = C.PointSpeed(Point);
		const float In = -Speed.Dot(Out);
		if (In <= 0.f)
		{
			return;
		}
		const float Arm = (Point - C.Where).Cross(Out);
		const float Ease_ = 1.f / C.Mass() + C.Made.Twist * Arm * Arm / C.Turning();
		const float Hit = (1.f + Bounce) * In / Ease_;
		const float Rub = Clamp(-Speed.Dot(Way) / Ease_, -Scrape * Hit, Scrape * Hit);
		C.Push(Point, Out * Hit + Way * Rub);
	}

	void Race::HitWalls(int Who)
	{
		Car& C = Cars[Who].Machine;
		// Most of the time it is nowhere near one.
		if (std::fabs(C.At.D) + C.Made.Length * 0.6f + 0.4f < Road.Wall(C.At.S, C.At.D))
		{
			return;
		}
		V2 P[4];
		Corners(C, P);
		float Hardest = 0.f;
		float Gave = 0.f;
		V2 Place;
		for (const V2& Corner : P)
		{
			const Spot At = Road.Find(Corner, C.At.S);
			if (std::fabs(At.D) <= Walls.Wall(At.S, At.D))
			{
				continue;
			}
			const V2 Way = Road.Way(At.S);
			const V2 Out = Way.Right() * -Sign(At.D); // away from the wall
			const float In = -C.PointSpeed(Corner).Dot(Out);
			const WallKind Kind = Walls.KindAt(At.S, At.D);
			if (In > 0.f)
			{
				const float Heavy = std::sqrt(C.Mass() / 170.f);
				Gave = std::max(Gave, Walls.Hit(At.S, At.D, In, Heavy));
				if (In > 0.8f && Knocks.size() < 64)
				{
					Knocks.push_back({At.S, At.D, In, Heavy});
				}
				// Whatever went into bending the wall does not come back.
				Bump(Who, Corner, Out, Way, C.Made.WallBounce * (Kind == WallKind::Tyres ? 0.5f : 1.f), C.Made.WallScrape * (Kind == WallKind::Tyres ? 1.6f : 1.f));
				if (In > Hardest)
				{
					Hardest = In;
					Place = Corner;
				}
			}
			const float Over = std::fabs(At.D) - Walls.Wall(At.S, At.D);
			if (Over > 0.f)
			{
				C.Where += Out * Over;
			}
		}
		if (Hardest > 0.f && !Cars[Who].HasFinished())
		{
			C.Hurt(Place, Hardest, Walls.Hard(Walls.KindAt(C.At.S, C.At.D)));
		}
		if (Hardest > 0.8f && (Quiet[Who] <= 0.f || Gave > 0.05f))
		{
			Quiet[Who] = 0.18f;
			Events.push_back({Happening::Wall, Who, Hardest, Place, Gave});
		}
	}

	void Race::HitPitWall(int Who)
	{
		const PitLane& Lane = Road.Pits();
		Car& C = Cars[Who].Machine;
		const float Along = Road.FromLine(C.At.S);
		if (!Lane.bThere || Along < Lane.WallFrom - 3.f || Along > Lane.WallTo + 3.f || std::fabs(C.At.D * Lane.Side - Lane.WallNear) > 3.f)
		{
			return;
		}
		V2 P[4];
		Corners(C, P);
		const V2 Way = Road.Way(C.At.S);
		const V2 Pits = Way.Right() * Lane.Side;
		const bool bInside = C.At.D * Lane.Side > (Lane.WallNear + Lane.WallFar) * 0.5f;
		const bool bBeside = Along > Lane.WallFrom && Along < Lane.WallTo;
		float Hardest = 0.f;
		V2 Place;
		for (const V2& Corner : P)
		{
			const Spot At = Road.Find(Corner, C.At.S);
			const float S = Road.FromLine(At.S);
			const float D = At.D * Lane.Side;
			if (S < Lane.WallFrom || S > Lane.WallTo || (bInside ? D > Lane.WallFar : D < Lane.WallNear))
			{
				continue;
			}
			V2 Out;
			float Over = 0.f;
			const bool bGlancing = std::fabs(C.At.D * Lane.Side - (Lane.WallNear + Lane.WallFar) * 0.5f) > C.Made.Width * 0.22f;
			if (bBeside || bGlancing)
			{
				Out = bInside ? Pits : Pits * -1.f;
				Over = bInside ? Lane.WallFar - D : D - Lane.WallNear;
			}
			else
			{
				// Straight into the end of it
				Out = Along < 0.f ? Way * -1.f : Way;
				Over = Along < 0.f ? S - Lane.WallFrom : Lane.WallTo - S;
			}
			const float In = -C.PointSpeed(Corner).Dot(Out);
			if (In > Hardest)
			{
				Hardest = In;
				Place = Corner;
			}
			Bump(Who, Corner, Out, Out.Right(), C.Made.WallBounce, C.Made.WallScrape);
			C.Where += Out * Over;
		}
		if (Hardest > 0.8f)
		{
			C.Hurt(Place, Hardest);
			if (Quiet[Who] <= 0.f)
			{
				Quiet[Who] = 0.18f;
				Events.push_back({Happening::Wall, Who, Hardest, Place, 0.f});
			}
		}
	}

	void Race::Pit(int Who, Controls& Doing)
	{
		const PitLane& Lane = Road.Pits();
		Entrant& E = Cars[Who];
		Car& C = E.Machine;
		if (!Lane.bThere)
		{
			return;
		}
		const bool bComputer = Who != 0 || bWatching;
		const float Along = Road.FromLine(C.At.S);
		if (bComputer && !E.HasFinished() && !E.Brain.bPitting && Along < Lane.Opens - 30.f && Along > Lane.Opens - 45.f && E.Lap < Laps - 1)
		{
			// Going past the last place to decide
			float Worst = 0.f;
			for (const float One : C.Damage)
			{
				Worst = std::max(Worst, One);
			}
			if (C.Worn() > Tune.Number("Race", "Pits", "RivalTyres") || Worst > Tune.Number("Race", "Pits", "RivalDamage"))
			{
				E.Brain.bPitting = true;
				E.Brain.bServed = false;
			}
		}
		if (!Road.InPits(C.At))
		{
			if (E.Brain.bPitting && E.Brain.bServed && Along > Lane.Closes && Along < Lane.Closes + 40.f)
			{
				E.Brain.bPitting = false;
			}
			E.Brain.bServed = E.Brain.bServed && Along > Lane.Opens && Along < Lane.Closes + 40.f;
			E.PitLeft = 0.f;
			return;
		}

		// Nobody goes faster than the limit in here, whatever they are pressing.
		const float V = C.Forward();
		if (V > Lane.Limit - 0.4f)
		{
			Doing.Gas = std::min(Doing.Gas, Clamp((Lane.Limit - V) * 1.2f, 0.f, 1.f));
			Doing.Brake = std::max(Doing.Brake, Clamp((V - Lane.Limit) * 0.5f, 0.f, 1.f));
		}
		const Spot Box = Road.PitBox(E.Brain.Box);
		const bool bAtBox = std::fabs(Road.FromLine(Box.S) - Along) < 2.6f && C.At.D * Lane.Side > Lane.Lane - 0.6f;
		if (E.PitLeft <= 0.f && !E.Brain.bServed && bAtBox && C.Speed() < 0.9f)
		{
			float Worst = 0.f;
			for (const float One : C.Damage)
			{
				Worst = std::max(Worst, One);
			}
			E.PitLong = E.PitLeft = Tune.Number("Race", "Pits", "Tyres") + Tune.Number("Race", "Pits", "Mend") * Worst;
			Events.push_back({Happening::PitStop, Who, E.PitLong, C.Where});
		}
		if (E.PitLeft > 0.f)
		{
			E.PitLeft -= Tick;
			Doing = {0.f, 0.f, 0.f};
			C.Going = {};
			C.YawRate = 0.f;
			if (E.PitLeft <= 0.f)
			{
				E.PitLeft = 0.f;
				E.Brain.bServed = true;
				++E.Stops;
				const std::array<float, 4> Was = C.Damage;
				C.Mend();
				for (size_t K = 0; Who == 0 && K < Was.size(); ++K)
				{
					C.Damage[K] = Was[K] * (1.f - CrewMends);
				}
				Events.push_back({Happening::PitDone, Who, E.PitLong, C.Where});
			}
		}
	}

	void Race::HitEachOther(int A, int B)
	{
		Car& One = Cars[A].Machine;
		Car& Two = Cars[B].Machine;
		const bool bFarOne = Cars[A].bFar;
		const bool bFarTwo = Cars[B].bFar;
		if (bFarOne && bFarTwo)
		{
			return;
		}
		if (std::fabs(One.Level - Two.Level) > 2.f)
		{
			// One of them is on a bridge.
			return;
		}
		if (Road.InPits(One.At) || Road.InPits(Two.At))
		{
			// Everybody looks where they are going in there.
			return;
		}
		const V2 Between = Two.Where - One.Where;
		if (Between.Dot(Between) > Square(One.Made.Length + 0.6f))
		{
			return;
		}
		// Two boxes touch unless there is a direction in which there is a gap between them. The smallest overlap says
		// which way they are pushing each other.
		const V2 Ways[4] = {Facing(One.Yaw), Facing(One.Yaw).Right(), Facing(Two.Yaw), Facing(Two.Yaw).Right()};
		float Least = 1e9f;
		V2 Out;
		for (const V2& Way : Ways)
		{
			const auto Reach = [&Way](const Car& C) {
				return std::fabs(Facing(C.Yaw).Dot(Way)) * C.Made.Length * 0.5f + std::fabs(Facing(C.Yaw).Right().Dot(Way)) * C.Made.Width * 0.5f;
			};
			const float Overlap = Reach(One) + Reach(Two) - std::fabs(Between.Dot(Way));
			if (Overlap <= 0.f)
			{
				return;
			}
			if (Overlap < Least)
			{
				Least = Overlap;
				Out = Way * Sign(Between.Dot(Way)); // from the first to the second
			}
		}
		V2 P[4];
		V2 Q[4];
		Corners(One, P);
		Corners(Two, Q);
		V2 Sum;
		int Found = 0;
		for (int I = 0; I < 4; ++I)
		{
			if (Inside(Two, P[I]))
			{
				Sum += P[I];
				++Found;
			}
			if (Inside(One, Q[I]))
			{
				Sum += Q[I];
				++Found;
			}
		}
		const V2 At = Found > 0 ? Sum * (1.f / static_cast<float>(Found)) : (One.Where + Two.Where) * 0.5f;

		// The lighter one gets moved more.
		const float Share = Two.Mass() / (One.Mass() + Two.Mass());
		// One that is driven on another computer gets moved there, when it finds out for itself.
		One.Where -= Out * (bFarOne ? 0.f : Least * Share);
		Two.Where += Out * (bFarTwo ? 0.f : Least * (1.f - Share));
		const V2 Speed = One.PointSpeed(At) - Two.PointSpeed(At);
		const float In = Speed.Dot(Out);
		if (In <= 0.f)
		{
			return;
		}
		// Whoever was driving into the other one, and not the one who happened to be there
		const float ByOne = std::max(0.f, One.PointSpeed(At).Dot(Out));
		const float ByTwo = std::max(0.f, -Two.PointSpeed(At).Dot(Out));
		const float ArmOne = (At - One.Where).Cross(Out);
		const float ArmTwo = (At - Two.Where).Cross(Out);
		const float Ease_ = 1.f / One.Mass() + 1.f / Two.Mass() + One.Made.Twist * ArmOne * ArmOne / One.Turning() + Two.Made.Twist * ArmTwo * ArmTwo / Two.Turning();
		const float Hit = (1.f + One.Made.Bounce) * In / Ease_;
		const V2 Along = Out.Right();
		const float Rub = Clamp(Speed.Dot(Along) / Ease_, -One.Made.Scrape * Hit, One.Made.Scrape * Hit);
		const V2 Knock = Out * Hit + Along * Rub;
		if (!bFarOne)
		{
			One.Push(At, Knock * -1.f);
		}
		if (!bFarTwo)
		{
			Two.Push(At, Knock);
		}
		// Half of the blow each, near enough
		const float WorseOne = bFarOne || Cars[A].HasFinished() ? 0.f : std::min(1.f, One.Hurt(At, In * 0.75f));
		const float WorseTwo = bFarTwo || Cars[A].HasFinished() || Cars[B].HasFinished() ? 0.f : std::min(1.f, Two.Hurt(At, In * 0.75f));
		if (A == 0 && !bWatching && ByOne + ByTwo > 0.f)
		{
			const float Yours = ByOne / (ByOne + ByTwo);
			Cars[B].Harmed += WorseTwo * Yours;
			Cars[B].HarmedYou += WorseOne * (1.f - Yours);
			if (std::max(WorseOne, WorseTwo) > 0.04f)
			{
				Events.push_back({Yours >= 0.5f ? Happening::YouHurt : Happening::HurtYou, B, Yours >= 0.5f ? WorseTwo : WorseOne, At});
			}
		}
		if (In > 0.7f && (Quiet[A] <= 0.f || Quiet[B] <= 0.f))
		{
			Quiet[A] = Quiet[B] = 0.15f;
			Events.push_back({Happening::Hit, A, In, At});
		}
	}

	void Race::Count(int Who, float Before)
	{
		Entrant& E = Cars[Who];
		float Moved = E.Machine.At.S - Before;
		Moved -= Road.Lap() * std::round(Moved / Road.Lap());
		E.Gone += Moved;
		Split(E);
		if (E.HasFinished() || E.Gone < Road.Lap() * static_cast<float>(E.Lap + 1))
		{
			return;
		}
		++E.Lap;
		E.LastLap = Clock - E.LapStart;
		E.LapStart = Clock;
		E.Better = E.BestLap > 0.f ? E.LastLap - E.BestLap : 0.f;
		E.BestLap = E.BestLap <= 0.f ? E.LastLap : std::min(E.BestLap, E.LastLap);
		Events.push_back({Happening::Lap, Who, E.LastLap, E.Machine.Where});
		if (Quickest <= 0.f || E.LastLap < Quickest)
		{
			Quickest = E.LastLap;
			Events.push_back({Happening::BestLap, Who, E.LastLap, E.Machine.Where});
		}
		if (E.Lap >= Laps)
		{
			E.FinishTime = Clock;
			E.Place = ++Done;
			Events.push_back({Happening::Finished, Who, Clock, E.Machine.Where});
		}
		else if (E.Lap == Laps - 1)
		{
			Events.push_back({Happening::LastLap, Who, E.LastLap, E.Machine.Where});
		}
	}

	void Race::Split(Entrant& E)
	{
		const float Part = Road.Lap() / static_cast<float>(SplitsInLap);
		while (E.Gone >= Part * static_cast<float>(E.Splits.size()))
		{
			E.Splits.push_back(Clock);
		}
	}

	// ---- With somebody on another computer -------------------------------------------------------

	void Race::Keep(const Timing& Theirs, float Ago)
	{
		bFollows = true;
		if (Theirs.Now == Stage::Racing)
		{
			if (Now != Stage::Racing)
			{
				Lights = 0;
				Now = Stage::Racing;
				Clock = Theirs.Clock + Ago;
				Events.push_back({Happening::Go, 0, 0.f, {}});
			}
			// A little at a time, so that nobody sees it
			const float Out = Theirs.Clock + Ago - Clock;
			Clock = std::fabs(Out) > 0.25f ? Theirs.Clock + Ago : Clock + Out * 0.05f;
			return;
		}
		if (Now == Stage::Racing)
		{
			return; // Said just before the lights went out
		}
		while (Theirs.Now == Stage::Lights && Lights < Theirs.Lights)
		{
			++Lights;
			Events.push_back({Happening::Light, 0, static_cast<float>(Lights), {}});
		}
		Now = Theirs.Now;
		if (Lights == Theirs.Lights)
		{
			Wait = Theirs.Wait - Ago;
		}
	}

	void Race::Heard(int Who, const Word& What, float Ago)
	{
		if (Who < 0 || Who >= static_cast<int>(Cars.size()) || !Cars[static_cast<size_t>(Who)].bFar)
		{
			return;
		}
		Entrant& E = Cars[static_cast<size_t>(Who)];
		Car& C = E.Machine;
		const bool bFirst = Now != Stage::Racing;
		// It has carried on since that was said, round whatever corner it was in.
		E.Unheard = 0.f;
		const V2 Seen = C.Where;
		const float Faced = C.Yaw;
		C.Yaw = Wrap(What.Yaw + What.YawRate * Ago);
		C.YawRate = What.YawRate;
		const float Turned = What.Loose > 0.05f ? 0.f : What.YawRate * Ago;
		C.Going = {What.Going.X * std::cos(Turned) - What.Going.Y * std::sin(Turned), What.Going.X * std::sin(Turned) + What.Going.Y * std::cos(Turned)};
		C.Where = What.Where + (What.Going + C.Going) * (0.5f * Ago);
		C.At = Road.Find(C.Where, What.S >= 0.f && What.S < Road.Lap() ? What.S : -1.f);
		C.At = Road.Find(C.Where, C.At.S);
		// It is shown where it was, and slides across to where it should be.
		E.Astray = Seen - C.Where;
		E.Twisted = Wrap(Faced - C.Yaw);
		if (bFirst || E.Astray.Length() > 6.f)
		{
			E.Astray = {};
			E.Twisted = 0.f;
		}
		C.Where += E.Astray;
		C.Yaw = Wrap(C.Yaw + E.Twisted);
		E.Gone = What.Gone + What.Going.Length() * Ago;
		const int Gear = C.Gear;
		C.Gear = What.Gear;
		C.Revs = What.Revs;
		C.Steered = What.Steered;
		C.Roll = What.Roll;
		C.Pitch = What.Pitch;
		C.Heave = What.Heave;
		C.Gas = What.Gas;
		C.Braking = What.Braking;
		C.Loose = What.Loose;
		C.bReverse = What.bReverse;
		C.Damage = What.Damage;
		for (size_t I = 0; I < 4; ++I)
		{
			C.Wheels[I].Wear = What.Wear[I];
			C.Wheels[I].Slip = What.Slip[I];
		}
		if (C.Gear > Gear)
		{
			Events.push_back({Happening::ShiftUp, Who, 0.f, C.Where});
		}
		if (E.PitLeft <= 0.f && What.PitLeft > 0.f)
		{
			Events.push_back({Happening::PitStop, Who, What.PitLong, C.Where});
		}
		if (What.Stops > E.Stops)
		{
			Events.push_back({Happening::PitDone, Who, What.PitLong, C.Where});
		}
		E.PitLeft = What.PitLeft;
		E.PitLong = What.PitLong;
		E.Stops = What.Stops;
		if (What.Lap > E.Lap)
		{
			E.Lap = What.Lap;
			E.Better = E.BestLap > 0.f ? What.LastLap - E.BestLap : 0.f;
			E.LastLap = What.LastLap;
			E.BestLap = What.BestLap;
			Events.push_back({Happening::Lap, Who, E.LastLap, C.Where});
			if (Quickest <= 0.f || E.LastLap < Quickest)
			{
				Quickest = E.LastLap;
				Events.push_back({Happening::BestLap, Who, E.LastLap, C.Where});
			}
		}
		E.LapStart = What.LapStart;
		if (What.FinishTime > 0.f && !E.HasFinished())
		{
			E.FinishTime = What.FinishTime;
			++Done;
			Events.push_back({Happening::Finished, Who, E.FinishTime, C.Where});
		}
	}

	void Race::Coast(Entrant& E)
	{
		Car& C = E.Machine;
		// On from where it was said to be, but not for ever
		E.Unheard += Tick;
		if (E.Unheard > 0.6f)
		{
			C.Going = C.Going * (1.f - Tick * 2.f);
			C.YawRate *= 1.f - Tick * 2.f;
		}
		if (E.PitLeft > 0.f)
		{
			E.PitLeft = std::max(0.001f, E.PitLeft - Tick);
		}
		const float Turn = C.Loose > 0.05f ? 0.f : C.YawRate * Tick;
		C.Going = {C.Going.X - C.Going.Y * Turn, C.Going.Y + C.Going.X * Turn};
		C.Yaw = Wrap(C.Yaw + C.YawRate * Tick);
		C.Where += C.Going * Tick;
		// Part of the way back from where it was shown
		const float Back = 1.f - std::exp(-Tick * 9.f);
		const V2 Slid = E.Astray * Back;
		E.Astray -= Slid;
		C.Where -= Slid;
		C.Yaw = Wrap(C.Yaw - E.Twisted * Back);
		E.Twisted *= 1.f - Back;
		C.At = Road.Find(C.Where, C.At.S);
		// Whatever it is doing, it is not doing it on the other side of a wall.
		const float Most = Walls.Wall(C.At.S, C.At.D) - C.Made.Width * 0.4f;
		if (std::fabs(C.At.D) > Most && !Road.InPits(C.At))
		{
			C.Where = Road.At(C.At.S, Sign(C.At.D) * Most);
			C.At.D = Sign(C.At.D) * Most;
		}
		if (Ticks % 5 == 0)
		{
			C.Level = Road.High(C.Where, C.At.S);
			C.Slope = Road.SlopeOf(C.Where, C.At.S);
			const V2 Ahead = Facing(C.Yaw);
			for (size_t I = 0; I < 4; ++I)
			{
				const V2 Contact = C.Where + Ahead * (I < 2 ? C.Made.ToFront : -C.Made.ToRear) + Ahead.Right() * (I % 2 == 0 ? -C.Made.Side : C.Made.Side);
				C.Wheels[I].On = Road.Under(Road.Find(Contact, C.At.S)).Kind;
			}
		}
		const float V = C.Forward();
		for (size_t I = 0; I < 4; ++I)
		{
			Wheel& W = C.Wheels[I];
			W.Spin = V / std::max(0.05f, C.Made.WheelRadius);
			W.Turned = std::fmod(W.Turned + W.Spin * Tick, 2.f * Pi);
			W.Load = C.Mass() * Gravity * 0.25f;
		}
		E.Gone += C.Going.Dot(Road.Way(C.At.S)) * Tick;
		Split(E);
	}

	void Race::TakeOver()
	{
		bFollows = false;
		for (Entrant& E : Cars)
		{
			if (E.bFar)
			{
				E.bFar = false;
				E.Astray = {};
				E.Twisted = 0.f;
				E.Machine.At = Road.Find(E.Machine.Where, E.Machine.At.S);
			}
		}
		if (Now == Stage::Lights)
		{
			Wait = std::max(Wait, 0.3f);
		}
	}

	void Race::Rank()
	{
		std::sort(Order.begin(), Order.end(), [this](int A, int B) {
			const Entrant& One = Cars[A];
			const Entrant& Two = Cars[B];
			if (One.HasFinished() || Two.HasFinished())
			{
				return One.HasFinished() && (!Two.HasFinished() || One.FinishTime < Two.FinishTime);
			}
			return One.Gone > Two.Gone;
		});
		const Entrant& First = Cars[Order[0]];
		for (int I = 0; I < static_cast<int>(Order.size()); ++I)
		{
			Entrant& E = Cars[Order[I]];
			E.Place = I + 1;
			const Entrant& Next = Cars[Order[std::max(0, I - 1)]];
			if (E.HasFinished())
			{
				E.Behind = E.FinishTime - First.FinishTime;
				E.Gap = E.FinishTime - Next.FinishTime;
			}
			else if (I > 0 && E.Gone > 0.f)
			{
				E.Behind = std::max(0.f, Clock - WhenAt(First, E.Gone));
				E.Gap = std::max(0.f, Clock - WhenAt(Next, E.Gone));
			}
			else
			{
				E.Behind = E.Gap = 0.f;
			}
		}
	}

	float Race::WhenAt(const Entrant& E, float Gone) const
	{
		if (E.Splits.empty())
		{
			return Clock;
		}
		const float At = Gone / (Road.Lap() / static_cast<float>(SplitsInLap));
		const size_t I = static_cast<size_t>(std::max(0.f, At));
		if (I + 1 >= E.Splits.size())
		{
			return E.Splits.back();
		}
		return Mix(E.Splits[I], E.Splits[I + 1], At - static_cast<float>(I));
	}
}
