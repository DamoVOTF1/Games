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
		Random Dice(Seed);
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

	Controls Driver::Drive(const Car& Me, const Track& On, const std::vector<Other>& Others, float Dt)
	{
		Clock += Dt;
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

		// ---- Other cars
		const float Ideal = On.LineAt(Me.At.S + Look);
		float Want = 0.f;
		float Limit = 200.f;
		float Nearest = 1000.f;
		for (const Other& O : Others)
		{
			const float Gap = O.Ahead;
			const float Beside = O.D - Me.At.D;
			if (std::fabs(Gap) < Body + 0.5f)
			{
				// Alongside: leave room for them.
				if (std::fabs(Beside) < 3.0f * O.Room)
				{
					Want += -Sign(Beside) * (3.0f * O.Room - std::fabs(Beside)) * 1.1f + (Aside - Want) * 0.6f;
				}
				continue;
			}
			if (Gap < 0.f || Gap > Body + 2.f + V * 0.75f)
			{
				continue;
			}
			const float Closing = V - O.Speed;
			const float Across = O.D - (Ideal + Aside);
			if (std::fabs(Across) < 2.5f && Gap < Nearest && (Closing > -0.5f || Gap < Body + 4.f))
			{
				Nearest = Gap;
				// Go for whichever side has more room, but do not change your mind at the last moment.
				const float RoomRight = Room - O.D;
				const float RoomLeft = Room + O.D;
				const float Turn = On.LineBend(Me.At.S + Look * 1.5f);
				const float Side = RoomRight + Turn * 60.f + (Aside > 0.3f ? 1.5f : 0.f) > RoomLeft - Turn * 60.f + (Aside < -0.3f ? 1.5f : 0.f) ? 1.f : -1.f;
				Want = O.D + Side * 2.6f * Mix(1.f, O.Room, 0.5f) - Ideal;
				// Nowhere to go yet, so do not run into the back of them.
				if (std::fabs(Beside) < 1.9f && Gap < Body + 1.1f + std::max(0.f, Closing) * 0.75f)
				{
					Limit = std::min(Limit, O.Speed + (Gap - Body - 1.3f) * 1.6f);
				}
			}
		}
		Aside = Towards(Aside, Want, (std::fabs(Want) > std::fabs(Aside) ? 4.2f : 2.4f) * Dt * Clamp(V / 12.f, 0.f, 1.f));
		const float Drift = Wander * (std::sin(Clock * 0.43f + Phase) + 0.6f * std::sin(Clock * 1.13f + Phase * 2.f)) * 0.6f;
		Aim = Clamp(Ideal + Aside + Drift, -Room, Room);

		float PitD = 0.f;
		float PitSpeed = 0.f;
		const bool bPits = bPitting && PitPlan(On, Me, Me.At.S + Look * 0.8f, PitD, PitSpeed);
		if (bPits)
		{
			Aim = PitD;
			Aside = Me.At.D - On.LineAt(Me.At.S);
		}

		// ---- Steering: at a place a little way ahead
		const V2 To = On.At(Me.At.S + (bPits ? Look * 0.8f : Look), Aim) - Me.Where;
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
		Out.bTidy = true;
		const float Short = Target - V;
		Out.Gas = Clamp(0.35f + Short * 0.9f, 0.f, 1.f);
		Out.Brake = Clamp(-Short * 0.45f - 0.12f, 0.f, 1.f);
		if (Out.Brake > 0.f)
		{
			Out.Gas = 0.f;
		}
		return Out;
	}
}
