#include "Cars/Car.h"

namespace circuit
{
	namespace
	{
		constexpr float Air = 1.225f;
		/** Slip where a tyre holds hardest: along as a share of the speed, across as an angle. */
		constexpr float BestAlong = 0.095f;
		constexpr float BestAcross = 0.125f;
		/** How far out the back comes in a drift, in radians. */
		constexpr float DriftAngle = 0.24f;
		/** What is left once it is properly sliding. */
		constexpr float Sliding = 0.80f;
		/** Metres a tyre rolls before it is pushing as hard as it is going to. */
		constexpr float SettleAlong = 0.14f;
		constexpr float SettleAcross = 0.32f;
		/** Slip is worked out as though going at least this fast, because it makes no sense near a standstill. */
		constexpr float Crawl = 4.f;

		/** How much of its grip a tyre gives at this much slip. 1 is all of it. */
		float Hold(float Slip)
		{
			const float Curve = 2.f * Slip / (1.f + Slip * Slip);
			return Slip <= 1.f ? Curve : Sliding + (1.f - Sliding) * Curve;
		}

		/** Part of the engine's power it makes at this part of its redline. */
		float PowerAt(float Share, bool bKart)
		{
			if (bKart)
			{
				// Small engines pull well from low down.
				return Share > 1.f ? 0.f : Clamp(Share * (1.75f - 0.75f * Share * Share), 0.f, 1.03f);
			}
			return Share > 1.f ? 0.f : Clamp(1.16f * Share + 0.42f * Share * Share - 0.60f * Share * Share * Share * Share, 0.f, 1.f);
		}

		/** The number for a part this good, in tenths, between the ones that are written down. */
		float Level(const Tuning& Tune, const std::string& Class, const char* Part, const char* Key, int Tenths)
		{
			const std::vector<float> All = Tune.Numbers(Class, Part, Key);
			const std::vector<float> At = Tune.Numbers(Class, "Scale", "At");
			if (All.empty() || All.size() != At.size())
			{
				return All.empty() ? 0.f : All.front();
			}
			const float Rating = Clamp(static_cast<float>(Tenths) * 0.1f, At.front(), At.back());
			size_t I = 1;
			while (I + 1 < At.size() && At[I] < Rating)
			{
				++I;
			}
			return I >= At.size() ? All.front() : Mix(All[I - 1], All[I], Clamp((Rating - At[I - 1]) / std::max(0.01f, At[I] - At[I - 1]), 0.f, 1.f));
		}
	}

	League League::Read(const Tuning& Tune, int Which)
	{
		const size_t At = static_cast<size_t>(std::clamp(Which, 0, Many - 1));
		const std::vector<std::string> Names = Tune.List("Karts", "Leagues", "Names");
		const std::vector<float> Lows = Tune.Numbers("Karts", "Leagues", "Lowest");
		const std::vector<float> Highs = Tune.Numbers("Karts", "Leagues", "Highest");
		League Out;
		if (At < Names.size() && At < Lows.size() && At < Highs.size())
		{
			Out.Name = Names[At];
			Out.Low = static_cast<int>(std::lround(Lows[At] * 10.f));
			Out.High = static_cast<int>(std::lround(Highs[At] * 10.f));
		}
		return Out;
	}

	Spec::Spec(const Tuning& Tune, const Parts& Fitted, float Ballast, const std::string& Class)
	{
		const auto Chassis = [&](const char* Key) { return Tune.Number(Class, "Chassis", Key); };
		Dry = Chassis("Weight") + Chassis("Driver") + Ballast;
		Dry += Level(Tune, Class, "Engine", "Weight", Fitted.Engine) + Level(Tune, Class, "Tyres", "Weight", Fitted.Tyres);
		Dry += Level(Tune, Class, "Wings", "Weight", Fitted.Wings) + Level(Tune, Class, "Suspension", "Weight", Fitted.Suspension) + Level(Tune, Class, "Gears", "Weight", Fitted.Gearbox);
		Dry = std::max(Dry, 50.f);
		Fuel = Chassis("Fuel");
		FuelPerLap = Chassis("FuelPerLap");
		const float Base = std::max(1.f, Chassis("Wheelbase"));
		ToRear = Base * Chassis("FrontShare");
		ToFront = Base - ToRear;
		Side = Chassis("WheelsApart") * 0.5f;
		Length = Chassis("Length");
		Width = Chassis("Width");
		Model = Tune.Text(Class, "Chassis", "Model");
		WheelRadius = std::max(0.05f, Chassis("WheelRadius"));
		WheelInertia = std::max(0.02f, Chassis("WheelInertia"));
		AxleInertia = std::max(0.f, Chassis("AxleInertia"));
		AxleLock = Chassis("AxleLock");
		TyreLife = std::max(1.f, Level(Tune, Class, "Tyres", "Life", Fitted.Tyres)) * 1000.f;
		const auto Broken = [&](const char* Key) { return Tune.Number(Class, "Damage", Key); };
		HurtFrom = Broken("From");
		HurtBy = Broken("HowMuch");
		HurtPower = Broken("Power");
		HurtFront = Broken("FrontGrip");
		HurtSide = Broken("SideGrip");
		HurtDrag = Broken("SideDrag");
		HurtPull = Broken("Pull") * Pi / 180.f;
		Spread = std::max(0.3f, Chassis("Spread"));
		RollSpread = std::max(0.1f, Chassis("RollSpread"));
		PitchSpread = std::max(0.2f, Chassis("PitchSpread"));
		Unsprung = Chassis("UnsprungCorner");
		Power = Level(Tune, Class, "Engine", "Power", Fitted.Engine) * 1000.f;
		ClutchBite = Level(Tune, Class, "Gears", "ClutchBite", Fitted.Gearbox);
		FromRest = ClutchBite > 0.f ? Level(Tune, Class, "Gears", "FromRest", Fitted.Gearbox) : 1.f;
		FullBy = ClutchBite > 0.f ? std::max(1.f, Level(Tune, Class, "Gears", "FullBy", Fitted.Gearbox) / 3.6f) : 1.f;
		Rolling = Chassis("Rolling");
		Redline = std::max(1000.f, Tune.Number(Class, "Engine", "Redline"));
		Grip = Level(Tune, Class, "Tyres", "Grip", Fitted.Tyres);
		LoadLoss = Level(Tune, Class, "Tyres", "LoadLoss", Fitted.Tyres);
		UsualLoad = std::max(100.f, Tune.Number(Class, "Tyres", "UsualLoad"));
		WiderBack = Tune.Number(Class, "Tyres", "WiderBack");
		FrontBite = Tune.Number(Class, "Tyres", "FrontBite");
		Down = Level(Tune, Class, "Wings", "Down", Fitted.Wings);
		Drag = Level(Tune, Class, "Wings", "Drag", Fitted.Wings);
		Draft = Level(Tune, Class, "Wings", "Draft", Fitted.Wings);
		Spring = Level(Tune, Class, "Suspension", "Spring", Fitted.Suspension);
		Damping = Level(Tune, Class, "Suspension", "Damping", Fitted.Suspension);
		High = Level(Tune, Class, "Suspension", "WeightHeight", Fitted.Suspension);
		LeanLoss = Level(Tune, Class, "Suspension", "LeanLoss", Fitted.Suspension);
		// The top gear is for as fast as the engine can take it, and the others are the same step apart down from there.
		const int Many = std::max(1, static_cast<int>(Level(Tune, Class, "Gears", "Many", Fitted.Gearbox) + 0.01f));
		const float Apart = Clamp(Level(Tune, Class, "Gears", "Apart", Fitted.Gearbox), 0.3f, 0.95f);
		const float Fastest = std::max(3.f, Level(Tune, Class, "Engine", "GearedFor", Fitted.Engine) / 3.6f);
		for (int I = 0; I < Many; ++I)
		{
			Gears.push_back(Redline * 2.f * Pi / 60.f * WheelRadius / (Fastest * std::pow(Apart, static_cast<float>(Many - 1 - I))));
		}
		Shift = Level(Tune, Class, "Gears", "Shift", Fitted.Gearbox);
		Holds = Level(Tune, Class, "Gears", "Holds", Fitted.Gearbox);
		BrakeTorque = Tune.Number(Class, "Brakes", "Torque");
		BrakeFront = Tune.Number(Class, "Brakes", "FrontShare");
		Traction = Tune.Number(Class, "Driving", "TractionControl");
		AntiLock = Tune.Number(Class, "Driving", "AntiLock");
		Catch = Tune.Number(Class, "Driving", "CatchSlides");
		FullLock = Tune.Number(Class, "Driving", "FullLock");
		Turns = Tune.Number(Class, "Driving", "WheelsTurn") * Pi / 180.f;
		Steady = Tune.Number(Class, "Driving", "Steady");
		SteerSpeed = Tune.Number(Class, "Driving", "SteerSpeed") * Pi / 180.f;
		Bounce = Tune.Number(Class, "Bodies", "Bounce");
		SideBounce = Tune.Number(Class, "Bodies", "SideBounce");
		KnockTwist = Tune.Number(Class, "Bodies", "KnockTwist");
		Jolts = std::max(0.5f, Tune.Number(Class, "Bodies", "Jolts"));
		Scrape = Tune.Number(Class, "Bodies", "Scrape");
		WallBounce = Tune.Number(Class, "Bodies", "WallBounce");
		WallScrape = Tune.Number(Class, "Bodies", "WallScrape");
		Twist = Tune.Number(Class, "Bodies", "Twist");
		TopAlone = TopWith(0.f);
	}

	float Spec::TopWith(float Tow) const
	{
		// Where all the push it has is only just enough for the air and the rolling
		const float Weight = Dry + Fuel * 0.5f;
		float Low = 5.f;
		float High_ = Redline * 2.f * Pi / 60.f * WheelRadius / Gears.back();
		for (int I = 0; I < 24; ++I)
		{
			const float V = 0.5f * (Low + High_);
			const float Against = 0.5f * Air * V * V * Drag * (1.f - Draft * Tow) + Rolling * (Weight * Gravity + 0.5f * Air * V * V * Down);
			(PushAt(V) > Against ? Low : High_) = V;
		}
		return Low;
	}

	float Spec::PushAt(float Speed) const
	{
		const float V = std::max(0.f, Speed);
		const float ToRevs = 60.f / (2.f * Pi) / WheelRadius;
		float Most = 0.f;
		for (size_t I = 0; I < Gears.size(); ++I)
		{
			const float Share = V * ToRevs * Gears[I] / Redline;
			const float Pulling = I == 0 ? std::max(Share, 0.55f) : Share;
			if (Share < 1.f && Pulling > 0.2f)
			{
				Most = std::max(Most, Power * Holds * PowerAt(Pulling, ClutchBite > 0.f) / (Pulling * Redline / (ToRevs * Gears[I])));
			}
		}
		return Most * Mix(FromRest, 1.f, Smooth(0.f, FullBy, V));
	}

	void Car::Place(const Track& On, const Spot& To)
	{
		At = To;
		Where = On.At(To.S, To.D);
		Level = On.High(Where, To.S);
		Slope = On.SlopeOf(Where, To.S);
		Lift = Loose = Jolt = 0.f;
		Pushed = {};
		const V2 Way = On.Way(To.S);
		Yaw = std::atan2(Way.Y, Way.X);
		Going = {};
		YawRate = Heave = Roll = Pitch = HeaveRate = RollRate = PitchRate = 0.f;
		Steered = 0.f;
		Gear = 0;
		ShiftLeft = 0.f;
		Clutch = 0.f;
		bReverse = false;
		for (Wheel& W : Wheels)
		{
			// Being put back on the track does not mend anything.
			const float Wear = W.Wear;
			W = Wheel();
			W.Wear = Wear;
		}
	}

	V2 Car::PointSpeed(const V2& Point) const
	{
		return Going + (Point - Where).Right() * YawRate;
	}

	void Car::Push(const V2& Point, const V2& Impulse)
	{
		Going += Impulse * (1.f / Mass());
		YawRate += Made.Twist * (Point - Where).Cross(Impulse) / Turning();
	}

	void Car::Shove(const V2& Point, const V2& Impulse)
	{
		const V2 Kick = Impulse * (1.f / Mass());
		Going += Kick;
		YawRate += Made.KnockTwist * (Point - Where).Cross(Impulse) / Turning();
		Jolt = std::max(Jolt, std::min(1.f, Kick.Length() / Made.Jolts));
		// Thrown back in the seat, or over to one side
		const V2 Ahead = Facing(Yaw);
		PitchRate -= Clamp(Kick.Dot(Ahead) * 0.35f, -1.6f, 1.6f);
		RollRate -= Clamp(Kick.Dot(Ahead.Right()) * 0.45f, -2.f, 2.f);
		HeaveRate += std::min(1.2f, Kick.Length() * 0.12f);
		// The wheels are carried along with it.
		for (Wheel& W : Wheels)
		{
			W.Spin += Kick.Dot(Ahead) / Made.WheelRadius * 0.8f;
		}
	}

	float Car::GripLeft(float Wear)
	{
		// Goes slowly at first, and then all at once.
		return 1.f - 0.09f * Wear - 0.21f * Smooth(0.72f, 1.f, Wear);
	}

	float Car::Hurt(const V2& Point, float Speed, float Soft)
	{
		const float Over = Speed * Soft - Made.HurtFrom;
		if (Over <= 0.f)
		{
			return 0.f;
		}
		const V2 To = Point - Where;
		const float Along = To.Dot(Facing(Yaw)) / (Made.Length * 0.5f);
		const float Across = To.Dot(Facing(Yaw).Right()) / (Made.Width * 0.5f);
		// Corners break a bit of both.
		const float Ends = Smooth(0.45f, 0.95f, std::fabs(Along));
		const float Worse = Made.HurtBy * std::pow(Over, 1.6f);
		float& End = Damage[static_cast<size_t>(Along > 0.f ? Zone::Front : Zone::Rear)];
		float& Beside = Damage[static_cast<size_t>(Across > 0.f ? Zone::Right : Zone::Left)];
		End = std::min(1.f, End + Worse * Ends);
		Beside = std::min(1.f, Beside + Worse * (1.f - 0.75f * Ends) * Smooth(0.3f, 0.8f, std::fabs(Across)));
		return Worse;
	}

	float Car::Broken() const
	{
		float Sum = 0.f;
		for (const float One : Damage)
		{
			Sum += One;
		}
		return Sum / static_cast<float>(Damage.size());
	}

	float Car::Worn() const
	{
		float Most = 0.f;
		for (const Wheel& W : Wheels)
		{
			Most = std::max(Most, W.Wear);
		}
		return Most;
	}

	void Car::Mend()
	{
		Damage.fill(0.f);
		for (Wheel& W : Wheels)
		{
			W.Wear = 0.f;
		}
	}

	float Car::MostSteer() const
	{
		const float V = std::max(3.f, std::fabs(Forward()));
		return std::min(Made.Turns, (Made.ToFront + Made.ToRear) * MostSideways() / (V * V) + BestAcross * Made.FullLock);
	}

	float Car::MostSideways() const
	{
		// Heavier, and pressed down harder, both make the tyres give up a little sooner.
		const float Pressing = Gravity + Lift + Downforce / Mass();
		const float Load = Mass() * Pressing * 0.25f / Made.UsualLoad;
		const float Worst = GripLeft(Worn()) * (1.f - Made.HurtFront * HurtAt(Zone::Front));
		return Worst * Made.Grip * std::min(Made.FrontBite, Made.WiderBack) * (1.f - Made.LoadLoss * (Load * 1.25f - 1.f)) * Pressing * 0.93f;
	}

	void Car::Step(float Dt, const Controls& Asked, const Track& On)
	{
		Clock += Dt;
		Jolt = Towards(Jolt, 0.f, Dt * 1.9f);
		const V2 Ahead = Facing(Yaw);
		const V2 Right = Ahead.Right();
		const float U = Going.Dot(Ahead);
		const float V = Going.Dot(Right);
		const float Weight = Mass();
		const float Sprung = Weight - 4.f * Made.Unsprung;

		// ---- The hill. It is far smoother than everything else, so it does not have to be asked about every time.
		HillDue -= Dt;
		if (HillDue <= 0.f)
		{
			HillDue = 1.f / 120.f;
			Level = On.High(Where, At.S);
			Slope = On.SlopeOf(Where, At.S);
			// The ground ahead and behind says whether this is a crest or a dip.
			const float Fast = Going.Length();
			constexpr float Reach = 2.5f;
			const V2 Along = Fast > 1.f ? Going * (Reach / Fast) : Ahead * Reach;
			const float Curve = (On.High(Where + Along, At.S) - 2.f * Level + On.High(Where - Along, At.S)) / (Reach * Reach);
			// A corner that leans in presses it down while it turns, and one that leans out lifts it. A crest can take most of the weight off, but nobody
			// leaves the ground.
			const float Leaning = Clamp(-Slope.Dot(Pushed), -0.35f * Gravity, 0.5f * Gravity);
			Lift = Ease(Lift, Clamp(Fast * Fast * Curve + Leaning, -0.80f * Gravity, 1.2f * Gravity), 25.f, 1.f / 120.f);
		}

		// ---- What the driver wants
		float WantGas = Clamp(Asked.Gas, 0.f, 1.f);
		float WantBrake = Clamp(Asked.Brake, 0.f, 1.f);
		// Standing still with the brake on means backing up, and then the two pedals change places.
		if (U < 0.6f && WantBrake > 0.1f && WantGas < 0.1f)
		{
			bReverse = true;
		}
		else if (U > 1.f || (WantGas > 0.1f && U > -0.5f) || (WantBrake < 0.1f && WantGas < 0.1f && U > -0.3f))
		{
			bReverse = false;
		}
		if (bReverse)
		{
			std::swap(WantGas, WantBrake);
		}
		Braking = Towards(Braking, WantBrake, 12.f * Dt);

		// ---- Whether the back lets go. Asking for more than there is and keeping on asking does it, and sooner on the brakes, on a crest, on a corner that
		// leans out, downhill or on worn tyres. Letting the wheel come back gathers it up.
		const float Turn = std::fabs(Asked.Steer);
		const float Limit = MostSideways();
		const float Pushing = Clamp(std::fabs(U * YawRate) / std::max(1.f, Limit), 0.f, 1.2f);
		if (!Asked.bTidy && Turn > 0.85f && U > 6.f && Asked.Steer * YawRate > 0.f)
		{
			const float Light = Clamp((Gravity * 1.02f - Gravity - Lift) / Gravity * 2.5f, 0.f, 1.5f);
			const float Falling = Clamp(-Slope.Dot(Ahead) * 5.f, 0.f, 0.8f);
			const float Keen = Smooth(0.62f, 0.95f, Pushing) * (0.45f + 3.5f * WantBrake + 0.35f * WantGas + Light + Falling + 0.5f * Worn());
			Loose = std::min(1.f, Loose + Keen * Smooth(5.f, 9.f, U) * Dt * 1.5f);
		}
		else
		{
			Loose = Towards(Loose, 0.f, (Turn < 0.5f || Asked.bTidy ? 2.6f : 0.9f) * Dt);
		}

		// The wheels point where the driver asks, and a little into a slide if the back is coming round.
		float Point = Clamp(Asked.Steer, -1.f, 1.f) * MostSteer();
		const float RearSlide = std::atan2(V - YawRate * Made.ToRear, std::max(3.f, std::fabs(U)));
		const float TooFar = std::max(0.f, std::fabs(RearSlide) - Mix(BestAcross * 0.75f, 0.55f, Loose)) * Sign(RearSlide);
		if (U > 2.f)
		{
			// Turned further than this from the way they are going, the front tyres only scrub and hold on less.
			const float Rolling = std::atan2(V + YawRate * Made.ToFront, U);
			const float Bite = BestAcross * Mix(2.2f, 1.12f, Smooth(3.f, 9.f, U));
			Point = Clamp(Point, Rolling - Bite, Rolling + Bite);
		}
		if (U > 4.f)
		{
			Point += Made.Catch * TooFar * 1.15f;
		}
		// Bent steering pulls towards whichever side was hit.
		Point += Made.HurtPull * (HurtAt(Zone::Right) - HurtAt(Zone::Left)) * Clamp(U * 0.2f, 0.f, 1.f);
		Steered = Towards(Steered, Clamp(Point, -Made.Turns - 0.08f, Made.Turns + 0.08f), Made.SteerSpeed * Dt);

		// ---- Air
		const float Push_ = 0.5f * Air * U * std::fabs(U);
		// Leaning and diving spoil the wings, and so does following somebody closely.
		const float Level_ = Clamp(1.f - 4.f * std::fabs(Roll) - 5.f * std::fabs(Pitch), 0.5f, 1.f);
		Downforce = std::max(0.f, Push_) * Made.Down * Level_ * (1.f - 0.18f * Tow);
		const float Holding = Push_ * Made.Drag * (1.f - Made.Draft * Tow);
		const float Base = Made.ToFront + Made.ToRear;
		const float DownFront = Downforce * (Made.ToRear / Base - 0.015f);
		const float DownRear = Downforce - DownFront;

		// ---- Springs, which decide how much weight is on each tyre
		const float Px[4] = {Made.ToFront, Made.ToFront, -Made.ToRear, -Made.ToRear};
		const float Py[4] = {-Made.Side, Made.Side, -Made.Side, Made.Side};
		const float Corner = Sprung * 0.25f;
		const float Damper = 2.f * Made.Damping * std::sqrt(Made.Spring * Corner);
		const V2 Wide = Right * Made.Side;
		float Pushes[4];
		float Up = 0.f;
		float Lean = 0.f;
		float Dive = 0.f;
		Surface Under[4];
		for (int I = 0; I < 4; ++I)
		{
			Wheel& W = Wheels[I];
			const V2 Contact = Where + Ahead * Px[I] + (I % 2 == 0 ? Wide * -1.f : Wide);
			Under[I] = On.Under(On.Find(Contact, At.S));
			W.On = Under[I].Kind;
			// Bumps go by the distance along, so they come faster the faster you go.
			const float Rolled = W.Turned * Made.WheelRadius;
			const float Bump = Under[I].Rough * (0.6f * std::sin(Rolled * 4.2f + static_cast<float>(I) * 1.7f) + 0.4f * std::sin(Rolled * 7.9f + static_cast<float>(I)));
			const float Before = W.Travel;
			W.Rough = Ease(W.Rough, Bump, 60.f, Dt);
			W.Travel = -Heave + Roll * Py[I] + Pitch * Px[I] + W.Rough;
			const float Rest = Sprung * Gravity * 0.5f * (I < 2 ? Made.ToRear : Made.ToFront) / Base;
			Pushes[I] = std::max(0.f, Rest + Made.Spring * W.Travel + Damper * Clamp((W.Travel - Before) / Dt, -2.5f, 2.5f));
			W.Load = Pushes[I] + Made.Unsprung * Gravity;
			Up += Pushes[I];
			Lean -= Pushes[I] * Py[I];
			Dive -= Pushes[I] * Px[I];
		}

		// ---- Engine and gears
		const float Driven = 0.5f * (Wheels[2].Spin + Wheels[3].Spin);
		const float ToRevs = 60.f / (2.f * Pi);
		ShiftLeft = std::max(0.f, ShiftLeft - Dt);
		const int Top = static_cast<int>(Made.Gears.size()) - 1;
		if (ShiftLeft <= 0.f && !bReverse)
		{
			// Changes by the speed of the car and not of the wheels, or spinning them would run through the gears.
			const float Rolling = std::max(0.f, U) / Made.WheelRadius * ToRevs;
			if (Gear < Top && Rolling * Made.Gears[Gear] > Made.Redline * 0.965f)
			{
				++Gear;
				ShiftLeft = Made.Shift;
			}
			else if (Gear > 0 && Rolling * Made.Gears[Gear - 1] < Made.Redline * 0.80f)
			{
				--Gear;
				ShiftLeft = Made.Shift * 0.5f;
			}
		}
		const float Ratio = Made.Gears[Gear];
		const float Turning_ = std::fabs(Driven) * Ratio * ToRevs;
		// The clutch slips when setting off, so that the engine can pull.
		const float Pulling = Gear == 0 ? std::max(Turning_, Made.Redline * (0.35f + 0.2f * WantGas)) : Turning_;
		if (Made.ClutchBite > 0.f)
		{
			// The clutch lets it sing as soon as there is gas, and from there it climbs all the way up with the speed.
			const float Share = Clamp(Turning_ / Made.Redline, 0.f, 1.f);
			Revs = Ease(Revs, Made.Redline * Mix(0.22f + 0.62f * Share, 0.33f + 0.68f * std::pow(Share, 0.72f), WantGas), WantGas > 0.5f ? 11.f : 6.f, Dt);
		}
		else
		{
			Revs = Ease(Revs, Clamp(Pulling, 3200.f, Made.Redline * 1.02f), 40.f, Dt);
		}
		float Slipping = 0.f;
		for (int I = 2; I < 4; ++I)
		{
			Slipping = std::max(Slipping, std::fabs(Wheels[I].Along) / BestAlong);
		}
		const float Eased = 1.f - Made.Traction * Clamp((Slipping - 0.85f) * 1.6f, 0.f, 0.92f);
		Gas = WantGas * Eased;
		float Drive = 0.f;
		if (ShiftLeft <= 0.f)
		{
			const float Share = Pulling / Made.Redline;
			const float Healthy = 1.f - Made.HurtPower * HurtAt(Zone::Rear);
			// A kart bogs down off the line while the clutch takes up and the revs are low, and then comes alive.
			float Awake = 1.f;
			if (Made.ClutchBite > 0.f)
			{
				Clutch = Towards(Clutch, WantGas > 0.05f ? 1.f : 0.f, Dt / Made.ClutchBite);
				const float Fast = std::fabs(U);
				Awake = Mix(Made.FromRest, 1.f, Smooth(0.f, Made.FullBy, Fast)) * Mix(Clutch, 1.f, Smooth(1.f, 5.f, Fast));
			}
			Drive = Gas * Awake * Made.Power * Made.Holds * Healthy * PowerAt(Share, Made.ClutchBite > 0.f) / std::max(100.f, Pulling / ToRevs) * Ratio;
			// Lifting off slows it down as well.
			Drive -= (1.f - WantGas) * 0.038f * Weight * Share * Ratio * Clamp(std::fabs(U) * 0.3f, 0.f, 1.f);
			if (bReverse)
			{
				Drive = U > -5.f ? -Gas * 1.4f * Weight : 0.f;
			}
		}
		// Ties the back wheels together a little, so that the one with less weight on it cannot just spin.
		const float Tied = Clamp((Wheels[2].Spin - Wheels[3].Spin) * Made.AxleLock * Weight / 680.f, -0.62f * Weight, 0.62f * Weight);

		// ---- Tyres
		V2 Total; // along and across the car
		float Twisting = 0.f;
		const float Tidy = std::max(0.4f, 1.f - Made.LeanLoss * std::fabs(Roll) * 180.f / Pi);
		for (int I = 0; I < 4; ++I)
		{
			Wheel& W = Wheels[I];
			const float Turned = I < 2 ? Steered : 0.f;
			const float Cos = std::cos(Turned);
			const float Sin = std::sin(Turned);
			const float Vx = U - YawRate * Py[I];
			const float Vy = V + YawRate * Px[I];
			const float Along = Vx * Cos + Vy * Sin;
			const float Across = Vy * Cos - Vx * Sin;
			const float Fast = std::max(Crawl, std::fabs(Along));
			W.Along += ((W.Spin * Made.WheelRadius - Along) / Fast - W.Along) * std::min(1.f, Dt * Fast / SettleAlong);
			W.Across += (-std::atan2(Across, Fast) - W.Across) * std::min(1.f, Dt * Fast / SettleAcross);

			// Along and across share the same grip, so braking hard leaves less for turning.
			const float A = W.Along / BestAlong;
			const float B = W.Across / BestAcross;
			W.Slip = std::sqrt(A * A + B * B);
			const float Pressed = std::max(0.45f, 1.f - Made.LoadLoss * (W.Load / Made.UsualLoad - 1.f));
			const float Bent = HurtAt(I % 2 == 0 ? Zone::Left : Zone::Right);
			const float Whole = (I < 2 ? Made.FrontBite * (1.f - Made.HurtFront * HurtAt(Zone::Front)) : Made.WiderBack) * (1.f - Made.HurtSide * Bent) * GripLeft(W.Wear);
			const float Kept = (I < 2 ? 1.f : 1.f - 0.27f * Loose) * (1.f - 0.50f * Jolt);
			const float Most = Made.Grip * Whole * Kept * Under[I].Grip * Pressed * Tidy * W.Load;
			const float Give = W.Slip > 1e-4f ? Most * Hold(W.Slip) / W.Slip : 0.f;
			const float Fx = Give * A;
			const float Fy = Give * B;

			// Rolling, and ploughing through whatever is off the track.
			const float Stuck = (Made.Rolling + Under[I].Drag + Made.HurtDrag * Bent) * W.Load * Clamp(Along / 2.f, -1.f, 1.f);

			// The wheel is turned by the engine and held back by the road.
			const bool bBack = I >= 2;
			const float Inertia = Made.WheelInertia + (bBack ? Made.AxleInertia : 0.f);
			float Torque = -Fx * Made.WheelRadius;
			if (bBack)
			{
				Torque += Drive * 0.5f + (I == 2 ? -Tied : Tied);
			}
			W.Spin += Torque / Inertia * Dt;
			float Squeeze = Braking * Made.BrakeTorque * 0.5f * (bBack ? 1.f - Made.BrakeFront : Made.BrakeFront);
			if (std::fabs(Along) > 2.f)
			{
				Squeeze *= 1.f - Made.AntiLock * Clamp((std::fabs(W.Along) / BestAlong - 0.8f) * 1.8f, 0.f, 0.95f);
			}
			W.Spin = Towards(W.Spin, 0.f, Squeeze / Inertia * Dt);
			W.Turned += W.Spin * Dt;

			// Rubber goes by how hard it is pushed and how much it is slipping while it is.
			const float Slipped = std::sqrt(Square(W.Along * Fast) + Square(W.Across * Fast));
			const float Shoved = std::sqrt(Fx * Fx + Fy * Fy);
			W.Wear = std::min(1.f, W.Wear + (Shoved * Slipped + 0.012f * W.Load * std::fabs(Along)) * Dt / Made.TyreLife);

			const float Lx = (Fx - Stuck) * Cos - Fy * Sin;
			const float Ly = (Fx - Stuck) * Sin + Fy * Cos;
			Total += V2{Lx, Ly};
			Twisting += Px[I] * Ly - Py[I] * Lx;
		}

		// Braking one side a touch keeps it from swinging round faster than the corner it can actually make.
		// Once the back has let go it may swing round faster, until it is as far out as a drift goes, and then it is held there.
		const float Sideways = std::atan2(-V * Sign(YawRate), std::max(3.f, U));
		const float Swing = Clamp(1.f + 2.2f * (DriftAngle - Sideways) * 2.f, 0.50f, 1.30f);
		const float Rate = MostSideways() / std::max(5.f, std::fabs(U)) * Mix(1.08f, Swing, Loose);
		const float Excess = std::max(0.f, std::fabs(YawRate) - Rate) * Sign(YawRate);
		Twisting -= Made.Steady * (1.f - 0.8f * Jolt) * Clamp(Excess * Turning() * 9.f, -6.2f * Weight, 6.2f * Weight);

		// ---- The body on its springs, pushed over by the tyres because the weight is above the ground
		HeaveRate += (Up / Sprung - Gravity - Lift - Downforce / Sprung) * Dt;
		RollRate += (Lean - Total.Y * Made.High) / (Sprung * Square(Made.RollSpread)) * Dt;
		PitchRate += (Dive - Total.X * Made.High + DownFront * Made.ToFront - DownRear * Made.ToRear) / (Sprung * Square(Made.PitchSpread)) * Dt;
		Heave = Clamp(Heave + HeaveRate * Dt, -0.12f, 0.12f);
		Roll = Clamp(Roll + RollRate * Dt, -0.16f, 0.16f);
		Pitch = Clamp(Pitch + PitchRate * Dt, -0.10f, 0.10f);

		// ---- And where all that takes it
		Total.X -= Holding;
		Going += (Ahead * Total.X + Right * Total.Y) * (Dt / Weight);
		// Downhill is that way.
		Going += Slope * (-(Gravity + Lift) / (1.f + Slope.Dot(Slope)) * Dt);
		const V2 Hard = (Ahead * Total.X + Right * Total.Y) * (1.f / Weight);
		Pushed += (Hard - Pushed) * std::min(1.f, 14.f * Dt);
		YawRate += Twisting / Turning() * Dt;
		YawRate -= YawRate * std::min(1.f, 0.35f * Dt);
		Where += Going * Dt;
		Yaw = Wrap(Yaw + YawRate * Dt);
		At = On.Find(Where, At.S);
		Pull = {Ease(Pull.X, Total.X / (Weight * Gravity), 12.f, Dt), Ease(Pull.Y, Total.Y / (Weight * Gravity), 12.f, Dt)};
		if (Fuel > 0.f)
		{
			Fuel = std::max(0.f, Fuel - Made.FuelPerLap * std::max(0.f, U) * Dt / std::max(100.f, On.Lap()));
		}
	}
}
