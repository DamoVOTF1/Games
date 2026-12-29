#include "Race/Race.h"

#include <numeric>

namespace circuit
{
	namespace
	{
		constexpr int ThinkEvery = 10; // steps between the drivers making up their minds
		constexpr int KnockEvery = 3; // steps between looking for cars touching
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
	}

	Race::Race(const Tuning& Tune_, const std::string& Area_, const Track& On_) : Walls(Tune_, Area_, On_), Crew(Tune_, Area_, On_), Tune(Tune_), Area(Area_), Road(On_)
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
		Shoves.clear();
		Fallen.clear();
		Crew.Reset();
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
			// The good ones defend harder, and somebody who does not like you more than most.
			Cars.back().Brain.Bold = Clamp(0.25f + 0.5f * Good + Dice.In(-0.15f, 0.15f) + (1.f - Cars.back().Brain.RoomForYou) * 0.8f, 0.05f, 1.f);
			Cars.back().Brain.Slips = Tune.Number("Race", Level, "Mistakes") * (1.3f - 0.6f * Good);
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
		for (Entrant& E : Cars)
		{
			E.WasHurt = E.Machine.Damage;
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
			std::vector<Driver::Hazard> Hazards;
			Crew.Step(Tick * ThinkEvery, Cars, bGoing, Clock);
			for (int I = 0; I < Many; ++I)
			{
				Entrant& E = Cars[I];
				E.Machine.Tow = 0.f;
				Others.clear();
				Hazards.clear();
				const float Here = E.Machine.At.S;
				const auto FromHere = [&](float S) {
					const float Far = S - Here;
					return Far - Road.Lap() * std::round(Far / Road.Lap());
				};
				for (const Litter& L : Crew.Lying)
				{
					const float Far = FromHere(L.Place.S);
					if (!L.bCarried && L.Up < 0.3f && Far > 0.f && Far < 60.f)
					{
						Hazards.push_back({Far, L.Place.D, L.Size()});
					}
				}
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
					const Car& O = Cars[J].Machine;
					const V2 Goes = Road.Way(O.At.S);
					if (Ahead > 2.f && (O.Speed() < 3.5f || Facing(O.Yaw).Dot(Goes) < 0.2f) && bGoing && Clock > 5.f)
					{
						// Stopped, or facing the wrong way: something to go round and not somebody to race
						Hazards.push_back({Ahead - 1.f, O.At.D, 1.35f});
						continue;
					}
					Others.push_back({Ahead, O.At.D, O.Going.Dot(Goes), J == 0 ? E.Brain.RoomForYou : 1.f, O.Going.Dot(Goes.Right())});
					// Air that somebody has already pushed out of the way
					const float Reach = Tune.Number("Race", "Draft", "Reach");
					if (Ahead > 2.2f && Ahead < Reach && std::fabs(O.Level - E.Machine.Level) < 2.f)
					{
						const float Beside = std::fabs(O.At.D - E.Machine.At.D);
						E.Machine.Tow = std::max(E.Machine.Tow, (1.f - Smooth(5.5f, Reach, Ahead)) * (1.f - Smooth(0.9f, 2.4f, Beside)) * Smooth(8.f, 14.f, O.Speed()));
					}
				}
				if (!E.bFar && (I != 0 || bWatching || E.HasFinished()))
				{
					E.Brain.bCruising = E.HasFinished();
					E.Brain.bYellow = bGoing && Crew.IsYellow(Here);
					E.Brain.bBlue = Crew.IsBlue(I);
					Hands[I] = E.Brain.Drive(E.Machine, Road, Others, Tick * ThinkEvery, Hazards);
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
			RunOver(I);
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
			for (int I = 0; I < Many; ++I)
			{
				Drops(I);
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
		// Two boxes touch unless there is a direction in which there is a gap between them. The smallest overlap says which way they push each other.
		const V2 Ways[4] = {Facing(One.Yaw), Facing(One.Yaw).Right(), Facing(Two.Yaw), Facing(Two.Yaw).Right()};
		float Least = 1e9f;
		int Which = 0;
		V2 Out;
		for (int W = 0; W < 4; ++W)
		{
			const V2& Way = Ways[W];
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
				Which = W;
				Out = Way * Sign(Between.Dot(Way)); // from the first to the second
			}
		}

		// ---- Where they touch: the edge of one of them, cut down to the bit that is up against the other. Flat on, that is a line with two ends, and pushing at
		// both of them sends a kart straight on. Off to one side it turns it as well.
		const bool bFlatIsOne = Which < 2;
		const Car& Flat = bFlatIsOne ? One : Two;
		const Car& Other = bFlatIsOne ? Two : One;
		const V2 To = bFlatIsOne ? Out : Out * -1.f; // from the flat one to the other
		const bool bEnd = Which % 2 == 0; // its nose or its tail, and not a side
		const float Far = (bEnd ? Flat.Made.Length : Flat.Made.Width) * 0.5f;
		const float Along = (bEnd ? Flat.Made.Width : Flat.Made.Length) * 0.5f;
		const V2 Edge = To.Right();
		V2 Q[4];
		Corners(Other, Q);
		int Nearest = 0;
		for (int I = 1; I < 4; ++I)
		{
			Nearest = (Q[I] - Other.Where).Dot(To) < (Q[Nearest] - Other.Where).Dot(To) ? I : Nearest;
		}
		const V2& Before = Q[(Nearest + 3) % 4];
		const V2& After = Q[(Nearest + 1) % 4];
		V2 Ends[2] = {Q[Nearest], (Before - Other.Where).Dot(To) < (After - Other.Where).Dot(To) ? Before : After};
		const float From = Clamp((Ends[0] - Flat.Where).Dot(Edge), -Along, Along);
		const float Until = Clamp((Ends[1] - Flat.Where).Dot(Edge), -Along, Along);
		const float Whole = (Ends[1] - Ends[0]).Dot(Edge);
		const auto Cut = [&](float E) { return std::fabs(Whole) < 1e-4f ? Ends[0] : Ends[0] + (Ends[1] - Ends[0]) * Clamp((E - (Ends[0] - Flat.Where).Dot(Edge)) / Whole, 0.f, 1.f); };
		const V2 Touch[2] = {Cut(From), Cut(Until)};
		V2 P[2];
		int Points = 0;
		for (const V2& T : Touch)
		{
			// A little to spare, so that being a hair off square does not turn a shove into a spin
			if ((T - Flat.Where).Dot(To) < Far + 0.10f && (Points == 0 || (T - P[0]).Length() > 0.05f))
			{
				P[Points++] = T;
			}
		}
		if (Points == 0)
		{
			P[Points++] = Ends[0];
		}
		const V2 At = Points == 2 ? (P[0] + P[1]) * 0.5f : P[0];

		// ---- Whoever was driving into the other one, and not the one who happened to be there
		const float ByOne = std::max(0.f, One.PointSpeed(At).Dot(Out));
		const float ByTwo = std::max(0.f, -Two.PointSpeed(At).Dot(Out));

		// The lighter one gets moved more. One that is driven on another computer gets moved there, when it finds out for itself.
		const float Share = Two.Mass() / (One.Mass() + Two.Mass());
		One.Where -= Out * (bFarOne ? 0.f : Least * Share);
		Two.Where += Out * (bFarTwo ? 0.f : Least * (1.f - Share));
		const float In = (One.PointSpeed(At) - Two.PointSpeed(At)).Dot(Out);
		if (In <= 0.02f)
		{
			return;
		}
		if ((bFarOne && ByOne > ByTwo) || (bFarTwo && ByTwo >= ByOne))
		{
			// Theirs drove into yours, so what comes of it is worked out there, and they will say.
			return;
		}

		// ---- The push. Bumpers spring more than sides do, and hardly at all when they only nudge.
		const V2 WayOne = Facing(One.Yaw);
		const V2 WayTwo = Facing(Two.Yaw);
		const float Ended = std::min(std::fabs(WayOne.Dot(Out)), std::fabs(WayTwo.Dot(Out)));
		const float Springs = Mix(One.Made.SideBounce, One.Made.Bounce, Smooth(0.5f, 0.9f, Ended)) * Smooth(0.2f, 1.5f, In);
		const V2 Rubs = Out.Right();
		V2 GoOne = One.Going;
		V2 GoTwo = Two.Going;
		float TurnOne = One.YawRate;
		float TurnTwo = Two.YawRate;
		float Hit[2] = {0.f, 0.f};
		float Rub[2] = {0.f, 0.f};
		float Leaves[2] = {0.f, 0.f};
		const auto Meets = [&](const V2& T) { return (GoOne + (T - One.Where).Right() * TurnOne) - (GoTwo + (T - Two.Where).Right() * TurnTwo); };
		for (int I = 0; I < Points; ++I)
		{
			Leaves[I] = Springs * std::max(0.f, Meets(P[I]).Dot(Out));
		}
		const auto Give = [&](const V2& T, const V2& Way) {
			return 1.f / One.Mass() + 1.f / Two.Mass() + One.Made.KnockTwist * Square((T - One.Where).Cross(Way)) / One.Turning() + Two.Made.KnockTwist * Square((T - Two.Where).Cross(Way)) / Two.Turning();
		};
		const auto Apply = [&](const V2& T, const V2& Knock_) {
			GoOne -= Knock_ * (1.f / One.Mass());
			GoTwo += Knock_ * (1.f / Two.Mass());
			TurnOne -= One.Made.KnockTwist * (T - One.Where).Cross(Knock_) / One.Turning();
			TurnTwo += Two.Made.KnockTwist * (T - Two.Where).Cross(Knock_) / Two.Turning();
		};
		for (int Try = 0; Try < 6; ++Try)
		{
			for (int I = 0; I < Points; ++I)
			{
				const float More = (Meets(P[I]).Dot(Out) + Leaves[I]) / Give(P[I], Out);
				const float Was = Hit[I];
				Hit[I] = std::max(0.f, Hit[I] + More);
				Apply(P[I], Out * (Hit[I] - Was));
				const float Drags = Meets(P[I]).Dot(Rubs) / Give(P[I], Rubs);
				const float Had = Rub[I];
				Rub[I] = Clamp(Rub[I] + Drags, -One.Made.Scrape * Hit[I], One.Made.Scrape * Hit[I]);
				Apply(P[I], Rubs * (Rub[I] - Had));
			}
		}
		// All of it as one push at one place
		const float All = Hit[0] + Hit[1];
		if (All <= 0.f)
		{
			return;
		}
		const V2 Knock_ = Out * All + Rubs * (Rub[0] + Rub[1]);
		const V2 Middle = (P[0] * Hit[0] + P[1] * Hit[1]) * (1.f / All);
		const V2 LocalOne{(Middle - One.Where).Dot(WayOne), (Middle - One.Where).Dot(WayOne.Right())};
		const V2 LocalTwo{(Middle - Two.Where).Dot(WayTwo), (Middle - Two.Where).Dot(WayTwo.Right())};
		const float WorseOne = Shoved(A, LocalOne, Knock_ * -1.f, In);
		const float WorseTwo = Shoved(B, LocalTwo, Knock_, In);
		if (A == 0 && !bWatching && ByOne + ByTwo > 0.f)
		{
			const float Yours = ByOne / (ByOne + ByTwo);
			Cars[B].Harmed += WorseTwo * Yours;
			Cars[B].HarmedYou += WorseOne * (1.f - Yours);
			if (std::max(WorseOne, WorseTwo) > 0.04f)
			{
				Events.push_back({Yours >= 0.5f ? Happening::YouHurt : Happening::HurtYou, B, Yours >= 0.5f ? WorseTwo : WorseOne, Middle});
			}
		}
		if (In > 0.7f && (Quiet[A] <= 0.f || Quiet[B] <= 0.f))
		{
			Quiet[A] = Quiet[B] = 0.15f;
			Events.push_back({Happening::Hit, A, In, Middle});
		}
	}

	float Race::Shoved(int Who, const V2& Local, const V2& Impulse, float In)
	{
		Entrant& E = Cars[static_cast<size_t>(Who)];
		if (E.bFar)
		{
			// Not yours to push, so tell them.
			if (Shoves.size() < 64)
			{
				Shoves.push_back({Who, Local, Impulse, In});
			}
			return 0.f;
		}
		Car& C = E.Machine;
		const V2 Ahead = Facing(C.Yaw);
		const V2 At = C.Where + Ahead * Local.X + Ahead.Right() * Local.Y;
		C.Shove(At, Impulse);
		// Half of the blow each, near enough
		return E.HasFinished() ? 0.f : std::min(1.f, C.Hurt(At, In * 0.75f));
	}

	// ---- What falls off, and what happens to whoever finds it ------------------------------------------

	void Race::Drops(int Who)
	{
		Entrant& E = Cars[static_cast<size_t>(Who)];
		Car& C = E.Machine;
		const V2 Ahead = Facing(C.Yaw);
		const V2 Places[] = {Ahead * (C.Made.Length * 0.45f), Ahead * (C.Made.Length * -0.42f), Ahead.Right() * (C.Made.Width * -0.45f), Ahead.Right() * (C.Made.Width * 0.45f)};
		for (size_t Z = 0; Z < E.WasHurt.size(); ++Z)
		{
			const float Was = E.WasHurt[Z];
			const float Is = C.Damage[Z];
			E.WasHurt[Z] = Is;
			const bool bPanel = Was < Car::FallsOff && Is >= Car::FallsOff;
			if (E.bFar || Now != Stage::Racing || (!bPanel && Is - Was < 0.03f))
			{
				continue;
			}
			Litter L;
			L.Which = bPanel ? static_cast<int>(Z) : Litter::Chunk;
			L.Of = Who;
			L.Main = E.Body;
			L.Second = E.Wing;
			L.At = C.Where + Places[Z];
			L.Place = C.At;
			// Carries on the way it was going, and off to the side it was on
			const V2 Off = Places[Z].Unit() * Dice.In(0.5f, 2.f);
			L.Going = C.Going * Dice.In(0.35f, 0.7f) + Off;
			L.Up = 0.25f;
			L.Rise = Dice.In(1.5f, 3.5f);
			L.Yaw = C.Yaw + Dice.In(-0.4f, 0.4f);
			L.Spin = Dice.In(-9.f, 9.f);
			L.Hidden = 0.9f;
			Crew.Drop(L);
			if (Fallen.size() < 32)
			{
				Fallen.push_back(L);
			}
			Events.push_back({Happening::Fell, Who, bPanel ? 1.f : 0.f, L.At});
		}
	}

	void Race::HeardLitter(Litter What)
	{
		if (What.Of < 0 || What.Of >= static_cast<int>(Cars.size()) || What.Which < 0 || What.Which > Litter::Chunk || !Cars[static_cast<size_t>(What.Of)].bFar)
		{
			return;
		}
		What.Main = Cars[static_cast<size_t>(What.Of)].Body;
		What.Second = Cars[static_cast<size_t>(What.Of)].Wing;
		What.Place = Road.Find(What.At, Cars[static_cast<size_t>(What.Of)].Machine.At.S);
		Crew.Drop(What);
		Events.push_back({Happening::Fell, What.Of, What.Which == Litter::Chunk ? 0.f : 1.f, What.At});
	}

	void Race::RunOver(int Who)
	{
		Car& C = Cars[static_cast<size_t>(Who)].Machine;
		if (Crew.Lying.empty() || C.Speed() < 2.f)
		{
			return;
		}
		const V2 Way = Facing(C.Yaw);
		for (Litter& L : Crew.Lying)
		{
			const V2 To = L.At - C.Where;
			if (L.bCarried || L.Hidden > 0.f || L.Up > 0.35f || std::fabs(To.Dot(Way)) > C.Made.Length * 0.5f || std::fabs(To.Dot(Way.Right())) > C.Made.Width * 0.5f || std::fabs(C.Level - Road.High(L.At, L.Place.S)) > 1.5f)
			{
				continue;
			}
			const bool bPanel = L.Which != Litter::Chunk;
			const float Fast = C.Speed();
			// It costs some speed, unsettles it and gets thrown out of the way.
			C.Going = C.Going * (bPanel ? 0.93f : 0.97f);
			C.Jolt = std::max(C.Jolt, (bPanel ? 0.55f : 0.30f) * Smooth(4.f, 14.f, Fast));
			const float Off = To.Dot(Way.Right()) >= 0.f ? 1.f : -1.f;
			C.YawRate += Off * (bPanel ? 0.45f : 0.22f) * Smooth(4.f, 14.f, Fast);
			C.HeaveRate += bPanel ? 0.9f : 0.5f;
			L.Going = C.Going * 0.55f + Way.Right() * (Off * Dice.In(2.f, 5.f));
			L.Rise = Dice.In(1.5f, 3.f);
			L.Up = 0.12f;
			L.Spin = Dice.In(-11.f, 11.f);
			L.Hidden = 0.7f;
			Events.push_back({Happening::RanOver, Who, bPanel ? 1.f : 0.5f, L.At});
		}
	}

	void Race::HeardShove(const Shove& What)
	{
		if (What.Who < 0 || What.Who >= static_cast<int>(Cars.size()) || Cars[static_cast<size_t>(What.Who)].bFar || Now != Stage::Racing)
		{
			return;
		}
		Car& C = Cars[static_cast<size_t>(What.Who)].Machine;
		if (What.Impulse.Length() > C.Mass() * 25.f || What.Local.Length() > C.Made.Length)
		{
			return;
		}
		Shoved(What.Who, What.Local, What.Impulse, What.In);
		if (What.In > 0.7f)
		{
			const V2 Ahead = Facing(C.Yaw);
			Events.push_back({Happening::Hit, What.Who, What.In, C.Where + Ahead * What.Local.X + Ahead.Right() * What.Local.Y});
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
		for (int I = 0; I < static_cast<int>(Cars.size()); ++I)
		{
			TakeOver(I);
		}
		Lead();
	}

	void Race::TakeOver(int Who)
	{
		Entrant& E = Cars[static_cast<size_t>(Who)];
		if (E.bFar)
		{
			E.bFar = false;
			E.Astray = {};
			E.Twisted = 0.f;
			E.Machine.At = Road.Find(E.Machine.Where, E.Machine.At.S);
		}
	}

	void Race::Lead()
	{
		if (bFollows && Now == Stage::Lights)
		{
			Wait = std::max(Wait, 0.3f);
		}
		bFollows = false;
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
