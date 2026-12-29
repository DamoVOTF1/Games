#include "Cars/Driver.h"

namespace circuit
{
	namespace
	{
		/** How much of what the tyres have can be used all the way round a corner. */
		constexpr float Use = 0.97f;
	}

	Plan::Plan(const Track& On, const Spec& Made, float Fuel, float Pace)
	{
		Lap = On.Lap();
		const int N = std::max(8, static_cast<int>(Lap));
		const float Step = Lap / static_cast<float>(N);
		const float Weight = Made.Dry + Fuel;
		// Weight moving to the outside wheels, being heavy, and leaning all cost some of what the tyres could do.
		// A bend that leans in holds you there, and one that leans out lets go of you.
		const auto Most = [&](float V, float Dip = 0.f, float Lean = 0.f) {
			const float Pressing = std::max(0.25f * Gravity, Gravity * (1.f + 1.1f * Lean) + 0.85f * V * V * Dip) + 0.5f * 1.225f * V * V * Made.Down / Weight;
			const float Load = Weight * Pressing * 0.25f / Made.UsualLoad;
			const float Moved = std::min(1.f, Made.High / Made.Side * Made.Grip * 0.9f);
			return Made.Grip * std::min(Made.FrontBite, Made.WiderBack) * (1.f - Made.LoadLoss * (Load * (1.f + Moved * Moved) - 1.f)) * (1.f - Made.LeanLoss * 1.2f) * Pressing * Use * Pace + Gravity * Lean * 0.9f;
		};
		Speeds.assign(N, 70.f);
		std::vector<float> Bends(N);
		std::vector<float> Climbs(N);
		std::vector<float> Dips(N);
		std::vector<float> Leans(N);
		for (int I = 0; I < N; ++I)
		{
			Bends[I] = std::fabs(On.LineBend(Step * static_cast<float>(I)));
			Climbs[I] = On.Climb(Step * static_cast<float>(I));
			Dips[I] = On.Dip(Step * static_cast<float>(I));
			Leans[I] = On.Lean(Step * static_cast<float>(I)) * Smooth(0.f, 0.02f, Bends[I]);
			float V = 20.f;
			for (int K = 0; K < 12; ++K)
			{
				V = 0.5f * (V + std::min(70.f, std::sqrt(Most(V, Dips[I], Leans[I]) / std::max(1e-4f, Bends[I]))));
			}
			Speeds[I] = V;
		}
		const auto Left = [&](int I, float V) {
			const float Turning = V * V * Bends[I] / Most(V, Dips[I], Leans[I]);
			return Most(V, Dips[I]) * std::sqrt(std::max(0.02f, 1.f - Turning * Turning));
		};
		// Backwards for where to brake, and forwards for how quickly it picks up. Twice round, so that the ends meet.
		for (int K = 2 * N - 1; K >= 0; --K)
		{
			const int I = K % N;
			const float Next = Speeds[(I + 1) % N];
			const float Slow = Left(I, Next) * 0.80f + 0.6f * Made.Drag * Next * Next / Weight + Gravity * Climbs[I];
			Speeds[I] = std::min(Speeds[I], std::sqrt(std::max(1.f, Next * Next + 2.f * std::max(0.5f, Slow) * Step)));
		}
		for (int K = 0; K < 2 * N; ++K)
		{
			const int I = K % N;
			const float V = std::max(3.f, Speeds[I]);
			const float Push = std::min(Left(I, V) * 0.62f, Made.PushAt(V) * 0.94f / Weight) - Gravity * Made.Rolling - 0.6125f * Made.Drag * V * V / Weight - Gravity * Climbs[I];
			float& Next = Speeds[(I + 1) % N];
			Next = std::min(Next, std::sqrt(std::max(4.f, V * V + 2.f * Push * Step)));
		}
		for (const float V : Speeds)
		{
			Time += Step / std::max(1.f, V);
		}
	}

	float Plan::SpeedAt(float S) const
	{
		const int N = static_cast<int>(Speeds.size());
		const float At = S / Lap * static_cast<float>(N);
		const float Whole = std::floor(At);
		const int I = ((static_cast<int>(Whole) % N) + N) % N;
		return Mix(Speeds[I], Speeds[(I + 1) % N], At - Whole);
	}

	Driver::Driver(const Track& On, const Spec& Made, float Pace, float Wander_, uint32_t Seed)
		: Fast(On, Made, Made.Fuel * 0.6f, Pace), Wander(Wander_)
	{
		Dice = Random(Seed);
		Skill = std::sqrt(std::max(0.2f, Pace));
		Phase = Dice.In(0.f, 100.f);
	}

	bool Driver::PitPlan(const Track& On, const Car& Me, float S, float& D, float& Speed) const
	{
		const PitLane& P = On.Pits();
		const float At = On.FromLine(S);
		if (!P.bThere || At < P.Opens - 26.f || At > P.Closes + 4.f)
		{
			return false;
		}
		if (On.FromLine(Me.At.S) > P.WallFrom - 2.f && On.FromLine(Me.At.S) < P.WallTo && !On.InPits(Me.At))
		{
			// Missed the way in, so it will have to be next time round.
			return false;
		}
		const float Line = On.LineAt(S);
		const float Beside = On.Half() * 0.62f * P.Side;
		const float Lane = P.Lane * P.Side;
		const float Box_ = On.FromLine(On.PitBox(Box).S);
		// Across to the pit side of the track, into the lane, out to the box and back, and on to the track again.
		D = Mix(Line, Beside, Smooth(P.Opens - 22.f, P.Opens - 4.f, At));
		D = Mix(D, Lane, Smooth(P.Opens, P.WallFrom - 1.f, At));
		if (!bServed)
		{
			D = Mix(D, P.Boxes * P.Side, Smooth(Box_ - 6.5f, Box_ - 1.6f, At) * (1.f - Smooth(Box_ + 1.6f, Box_ + 6.5f, At)));
		}
		D = Mix(D, Beside, Smooth(P.WallTo + 1.5f, P.Closes + 1.f, At));
		const float Now = On.FromLine(Me.At.S);
		Speed = P.Limit * 0.97f;
		if (Now < P.Opens)
		{
			// Slow enough by the time it gets there
			Speed = std::sqrt(Square(P.Limit) + 2.f * 6.5f * (P.Opens - Now));
		}
		if (!bServed && Now < Box_ + 2.f)
		{
			Speed = std::min(Speed, std::sqrt(2.f * 3.2f * std::max(0.f, Box_ - 0.2f - Now)));
		}
		return true;
	}

	Controls Driver::Drive(const Car& Me, const Track& On, const std::vector<Other>& Others, float Dt, const std::vector<Hazard>& Hazards)
	{
		Clock += Dt;
		Kept += Dt;
		Controls Out;
		const float V = std::max(0.f, Me.Forward());
		const float Look = 3.6f + 0.30f * V;
		const float Room = On.Half() - 1.15f;
		if (!bStarted)
		{
			// Off the line from wherever it was put, and on to the best one over the next few seconds.
			bStarted = true;
			Aside = Me.At.D - On.LineAt(Me.At.S);
		}
		const float Body = Me.Made.Length;
		const float Wide = Me.Made.Width;
		const float Mine = Me.At.D;
		const float Ideal = On.LineAt(Me.At.S + Look);

		// ---- The next corner: how far off it is, and which side is the inside of it
		float ToCorner = 1000.f;
		float Inside = 0.f;
		for (float Far = 2.f; Far < 75.f; Far += 4.f)
		{
			const float Bend = On.Bend(Me.At.S + Far < On.Lap() ? Me.At.S + Far : Me.At.S + Far - On.Lap());
			if (std::fabs(Bend) > 0.035f)
			{
				ToCorner = Far;
				Inside = Sign(Bend);
				break;
			}
		}
		if (ToCorner > 60.f)
		{
			bShut = false;
		}
		const float Plain = ToCorner; // before anything is made of it

		// ---- How much of the track is its own. Somebody alongside has the bit that they are on and a little more, whatever happens, and that goes for
		// somebody whose nose is about to be there as well.
		float Low = -Room;
		float High = Room;
		bool bBeside = false;
		for (const Other& O : Others)
		{
			const float Beside = O.D - Mine;
			const float Gains = std::max(0.f, O.Speed - V);
			const bool bThere = O.Ahead < Body + 0.4f && O.Ahead > -(Body + 0.9f + Gains * 0.55f);
			if (!bThere || (O.Ahead > Body - 0.3f && std::fabs(Beside) < Wide * 0.75f) || (O.Ahead < -(Body - 0.3f) && std::fabs(Beside) < Wide * 0.75f))
			{
				continue;
			}
			bBeside = true;
			// Where they will be in a moment, if they are coming this way
			const float Theirs = O.D + (O.Drift * Beside < 0.f ? O.Drift * 0.25f : 0.f);
			const float Leaves = Wide + 0.55f * O.Room;
			if (Beside > 0.f)
			{
				High = std::min(High, Theirs - Leaves);
			}
			else
			{
				Low = std::max(Low, Theirs + Leaves);
			}
		}

		// ---- Whoever is in front of it and behind it
		const Other* Front = nullptr;
		const Other* Back = nullptr;
		for (const Other& O : Others)
		{
			const float Across = std::fabs(O.D - Mine);
			if (O.Ahead > Body - 0.3f && O.Ahead < Body + 6.f + V * 1.0f && Across < Wide * 1.6f && (!Front || O.Ahead < Front->Ahead))
			{
				Front = &O;
			}
			if (O.Ahead < -(Body - 0.3f) && O.Ahead > -(Body + 2.f + V * 0.75f) && (!Back || O.Ahead > Back->Ahead))
			{
				Back = &O;
			}
		}

		float Want = 0.f; // from the best line
		float Limit = 200.f;
		float Late = 1.f; // how much faster than usual it gets to the corner
		const bool bStraight = ToCorner > 24.f;
		Mind Next = Mind::Free;

		// ---- Getting past
		if (bYellow || !Front)
		{
			Side = Front ? 0.f : Side;
		}
		if (!Front)
		{
			// Still going by until its tail is clear of them.
			bool bGoingBy = false;
			for (const Other& O : Others)
			{
				bGoingBy = bGoingBy || (std::fabs(O.Ahead) < Body + 0.6f && (O.D - Mine) * Side < 0.f);
			}
			Side = bGoingBy ? Side : 0.f;
			if (Side != 0.f)
			{
				Next = Mind::Passes;
				// Where it is, or on its own line if that is further over
				Want = (Mine - On.LineAt(Me.At.S)) * 0.9f;
				Late = 1.f + 0.025f * Bold;
			}
		}
		else
		{
			const float Closing = V - Front->Speed;
			const float Gap = Front->Ahead - Body;
			const auto Space = [&](float Way) { return Way > 0.f ? std::min(Room, High) - Front->D : Front->D - std::max(-Room, Low); };
			const float Needs = Wide + 0.35f * Front->Room;
			if (!bYellow && !bBlue)
			{
				const bool bKeen = Closing > 0.25f || (Gap < 5.f && Fast.SpeedAt(Me.At.S) > Front->Speed + 0.3f) || (Gap < 7.f && Me.Tow > 0.45f && ToCorner > 12.f && ToCorner < 45.f);
				const auto Likes = [&](float Way) {
					float Score = std::min(Space(Way) - Needs, 2.5f);
					// Down the inside, as long as there is time to get alongside before the corner. Round the outside is the long way.
					Score += Way * Inside * (ToCorner < 40.f ? 1.6f : 0.4f);
					Score -= Way * Front->Drift * 1.2f; // they are going that way themselves
					Score += Way * (Mine - Front->D) * 0.6f; // already over there
					for (const Other& O : Others)
					{
						const float Lane = Front->D + Way * Needs;
						if (&O != Front && O.Ahead > Front->Ahead - Body && O.Ahead < Front->Ahead + 14.f && std::fabs(O.D - Lane) < Wide)
						{
							Score -= 4.f;
						}
					}
					return Score;
				};
				if (Side == 0.f && bKeen && Gap < 4.f + std::max(0.f, Closing) * 2.2f + 2.f * Bold)
				{
					const float Right = Space(1.f) > Needs ? Likes(1.f) : -100.f;
					const float Left = Space(-1.f) > Needs ? Likes(-1.f) : -100.f;
					if (std::max(Right, Left) > -0.6f)
					{
						Side = Right > Left ? 1.f : -1.f;
						Kept = 0.f;
					}
				}
				else if (Side != 0.f && (Space(Side) < Needs - 0.15f || (Kept > 3.5f && Closing < 0.1f)))
				{
					// The door has been shut, so back in behind them and think again.
					Side = 0.f;
					Kept = 0.f;
				}
			}
			if (Side != 0.f)
			{
				Next = Mind::Passes;
				Want = Front->D + Side * (Needs + 0.15f) - Ideal;
				Late = 1.f + 0.03f * Bold;
			}
			else if (bStraight && Gap > 0.8f && Gap < 14.f && V > 9.f)
			{
				// Out of the wind behind them
				Next = Mind::Follows;
				Want = Clamp(Front->D - Ideal, -3.f, 3.f) * 0.85f;
			}
			// Nobody runs into the back of somebody on purpose: slow enough to stop closing by the time it gets there.
			const float Across = std::fabs(Front->D + Front->Drift * 0.2f - Mine);
			if (Across < Wide * 0.96f)
			{
				const float Brakes = Side != 0.f ? 9.f : 7.f;
				const float Spare = std::max(0.f, Gap - (Side != 0.f ? 0.15f : 0.45f));
				Limit = std::min(Limit, Front->Speed + std::sqrt(2.f * Brakes * Spare) * 0.55f);
				if (bYellow)
				{
					Limit = std::min(Limit, Front->Speed + (Gap - 2.f) * 0.8f);
				}
			}
		}

		// ---- Shutting the door: one move, early, to the inside of the corner coming up, and never across somebody who is already on the way through
		if (Back && !bYellow && !bBlue && !bBeside && Side == 0.f)
		{
			const float Gap = -Back->Ahead - Body;
			const float Gains = Back->Speed - V;
			const bool bThreat = Gains > -0.8f && Gap < 3.f + 8.f * Bold + std::max(0.f, Gains) * 1.2f;
			if (!bShut && bThreat && Gap > 0.8f + std::max(0.f, Gains) * 0.5f && ToCorner > 7.f && ToCorner < 50.f && (Back->D - Mine) * Inside > -1.2f)
			{
				bShut = true;
				// Far enough over that there is no kart's width left on the inside of it, for those who dare
				const float Left = Wide * Mix(1.35f, 0.72f, Bold);
				Shut = Inside * std::max(0.f, On.Half() - 0.3f - Left - Wide * 0.5f);
				Kept = 0.f;
			}
		}
		if (bShut && !bBlue && !bYellow && Side == 0.f && ToCorner > 5.f && ToCorner < 58.f && Kept < 4.5f)
		{
			Next = Mind::Defends;
			// Only ever further in than it would have been
			Want = Inside > 0.f ? std::max(0.f, Shut - Ideal) : std::min(0.f, Shut - Ideal);
		}

		// ---- A lap down with somebody coming: off the line, and let them have it
		if (bBlue)
		{
			Next = Mind::Yields;
			Side = 0.f;
			Want = Ideal > 0.f ? -(Ideal + 2.6f) : 2.6f - Ideal;
		}

		// ---- Whatever is lying in the way, round whichever side of it is nearer and open
		float Goal = Ideal + Want;
		for (const Hazard& H : Hazards)
		{
			if (H.Ahead < 0.f || H.Ahead > 8.f + V * 2.f)
			{
				continue;
			}
			const float Clear = H.Half + Wide * 0.5f + 0.35f;
			if (std::fabs(Goal - H.D) > Clear && std::fabs(Mine - H.D) > Clear)
			{
				continue;
			}
			const float Right = H.D + Clear;
			const float Left = H.D - Clear;
			const bool bRight = Right < High + 0.3f;
			const bool bLeft = Left > Low - 0.3f;
			const float To = bRight && (!bLeft || std::fabs(Right - Mine) < std::fabs(Left - Mine)) ? Right : bLeft ? Left : Goal;
			Goal = To;
			// Not enough time to get over there at this speed
			const float Moves = std::fabs(To - Mine);
			if (H.Half > 0.8f && Moves > 0.4f)
			{
				Limit = std::min(Limit, std::max(5.f, (H.Ahead - 2.f) / (0.35f + Moves / 3.2f)));
			}
		}
		Thinks = Next;

		// ---- Everybody gets one wrong now and then: in too deep, and out wide
		WrongFor = std::max(0.f, WrongFor - Dt);
		if (Plain < 14.f && WasTo >= 14.f && !bCruising && !bYellow)
		{
			const bool bPressed = Back && -Back->Ahead - Body < 4.f;
			if (Dice.Next() < Slips * (bPressed ? 2.2f : 1.f) * (Next == Mind::Passes ? 1.8f : 1.f))
			{
				// Faster than there is grip for
				Wrong = Dice.In(1.04f, 1.24f) / Skill - 1.f;
				WrongFor = 2.4f;
				Runs = -Inside;
				bSpins = Dice.Next() < 0.28f && !bBeside;
			}
		}
		WasTo = Plain;
		// Going across takes time, more of it to leave the line than to get out of somebody's way.
		const float Quick = bBeside ? 5.0f : Next == Mind::Passes ? 4.6f : Next == Mind::Defends ? 3.2f : Hazards.empty() ? 2.8f : 5.f;
		Aside = Towards(Aside, Goal - Ideal, Quick * Dt * Clamp(V / 12.f, 0.f, 1.f));
		const float Drift = Wander * (std::sin(Clock * 0.43f + Phase) + 0.6f * std::sin(Clock * 1.13f + Phase * 2.f)) * (bBeside ? 0.15f : 0.6f);
		float Aim = Ideal + Aside + Drift;
		// Squeezed between two, or against the edge: down the middle of what there is, and out of the gas.
		const bool bTight = Low > High;
		Aim = bTight ? (Low + High) * 0.5f : Clamp(Aim, Low, High);
		Aim = Clamp(Aim, -Room - 0.5f, Room + 0.5f);
		if (WrongFor > 0.f && WrongFor < 1.7f && !bSpins && !bBeside)
		{
			Aim = Runs * (On.Half() + 1.2f);
		}
		if (bBeside && !bTight)
		{
			Aside = Aim - Ideal - Drift;
		}
		if (bTight)
		{
			Limit = std::min(Limit, std::max(4.f, V - 1.5f));
		}
		// Steering at somewhere ahead cuts corners, which is no good with somebody on the inside. Closer to them than that is already too close.
		if (bBeside && !bTight)
		{
			Aim -= Clamp(Mine - High, 0.f, 1.2f) * 1.1f;
			Aim += Clamp(Low - Mine, 0.f, 1.2f) * 1.1f;
		}
		const float Reaches = bBeside ? Look * 0.68f : Look;

		float PitD = 0.f;
		float PitSpeed = 0.f;
		const bool bPits = bPitting && PitPlan(On, Me, Me.At.S + Look * 0.8f, PitD, PitSpeed);
		if (bPits)
		{
			Aim = PitD;
			Aside = Me.At.D - On.LineAt(Me.At.S);
		}

		// ---- Steering: at a place a little way ahead
		const V2 To = On.At(Me.At.S + (bPits ? Look * 0.8f : Reaches), Aim) - Me.Where;
		const V2 Way = Facing(Me.Yaw);
		const float Off = std::atan2(Way.Cross(To), Way.Dot(To));
		const float Curve = 2.f * std::sin(Off) / std::max(2.f, To.Length());
		const float Base = Me.Made.ToFront + Me.Made.ToRear;
		const float Needs = Base * Curve * (1.f + 0.0016f * V * V) + 0.16f * (Curve * V - Me.YawRate);
		Out.Steer = Clamp(Needs / Me.MostSteer(), -1.f, 1.f);

		// ---- Speed
		float Target = std::min(Fast.SpeedAt(Me.At.S + V * 0.05f), Fast.SpeedAt(Me.At.S + V * 0.16f));
		// It can feel what its tyres have left, and what is broken.
		Target *= std::sqrt(Me.GripLeft(Me.Worn()) * (1.f - Me.Made.HurtFront * Me.HurtAt(Zone::Front)));
		Target *= 1.f - 0.018f * std::min(3.f, std::fabs(Aside));
		Target *= Late * (WrongFor > 0.f ? 1.f + Wrong : 1.f);
		if (bYellow)
		{
			Target *= 0.80f;
		}
		if (bBlue)
		{
			Target *= 0.93f;
		}
		if (std::fabs(Me.At.D) > On.Half() && !bPits)
		{
			Target = std::min(Target, 15.f);
		}
		// Pointing the wrong way round after a spin
		if (std::fabs(Off) > 0.9f)
		{
			Target = std::min(Target, 6.f);
		}
		Target = std::min(Target, bCruising ? 12.f : std::max(Limit, 3.f));
		if (bPits)
		{
			// Tidily round the last corner, because there is not much room to get across after it.
			Target = std::min(Target * 0.88f, PitSpeed);
		}
		Out.bTidy = WrongFor <= 0.f || Wrong * Skill < 1.f - Skill + 0.14f;
		if (bSpins && WrongFor > 0.9f && WrongFor < 1.7f && V > 7.f && !bBeside)
		{
			// Too much of everything at once
			Out.Steer = -Runs;
			Out.bTidy = false;
			Out.Gas = 0.f;
			Out.Brake = 0.85f;
			return Out;
		}
		const float Short = Target - V;
		Out.Gas = Clamp(0.35f + Short * 0.9f, 0.f, 1.f);
		Out.Brake = Clamp(-Short * 0.45f - 0.12f, 0.f, 1.f);
		if (Me.Jolt > 0.25f && Limit > V - 4.f)
		{
			// Shoved along: hang on, and do not stand on the brakes
			Out.Brake *= 0.3f;
		}
		if (Out.Brake > 0.f)
		{
			Out.Gas = 0.f;
		}
		return Out;
	}
}
