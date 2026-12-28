#include "Race/Race.h"

#include <cstdlib>

namespace moto
{
	Race::Race(const Tuning& InTune, const Track& InWhere)
		: Tune(InTune), Where(InWhere)
	{
		const auto Of = [&](const char* Section, const char* Key) { return Tune.Number("Bike", Section, Key); };
		Is.Top = Of("Engine", "TopSpeed");
		Is.Pull = Of("Engine", "Pull");
		Is.Brake = Of("Engine", "Brake");
		Is.Drag = Of("Engine", "Drag");
		Is.BoostTop = Of("Engine", "BoostTopSpeed");
		Is.BoostPull = Of("Engine", "BoostPull");
		Is.BoostUse = Of("Engine", "BoostUse");
		Is.Grip = Of("Handling", "Grip");
		Is.BermGrip = Of("Handling", "BermGrip");
		Is.Turn = Of("Handling", "Turn");
		Is.TurnFast = Of("Handling", "TurnFast");
		Is.Straighten = Of("Handling", "Straighten");
		Is.CornerHelp = Of("Handling", "CornerHelp");
		Is.OffTrack = Of("Handling", "OffTrack");
		Is.Gravity = Of("Air", "Gravity");
		Is.Preload = Of("Air", "Preload");
		Is.PreloadTime = Of("Air", "PreloadTime");
		Is.Tip = Of("Air", "Tip");
		Is.GasTip = Of("Air", "GasTip");
		Is.BrakeTip = Of("Air", "BrakeTip");
		Is.Steer = Of("Air", "Steer");
		Is.FlipTime = Of("Air", "FlipTime");
		Is.Clean = Of("Landing", "Clean");
		Is.Rough = Of("Landing", "Rough");
		Is.Crash = Of("Landing", "Crash");
		Is.SoftDrop = Of("Landing", "SoftDrop");
		Is.HardDrop = Of("Landing", "HardDrop");
		Is.Kick = Of("Landing", "Kick");
		Is.Down = Of("Landing", "Down");
		Is.BoostStart = Of("Boost", "Start");
		Is.BoostClean = Of("Boost", "CleanLanding");
		Is.BoostTrick = Of("Boost", "Trick");
		Is.BoostPass = Of("Boost", "Overtake");
		const auto Skill = [&](const char* Key) { return Tune.Number("Riders", "Skill", Key); };
		Is.Slowest = Skill("Slowest");
		Is.Fastest = Skill("Fastest");
		Is.CatchUp = Skill("CatchUp");
		Is.Mistake = Skill("Mistake");
		Is.Reaction = Skill("Reaction");
		Line(1, "Pro");
	}

	void Race::Line(uint32_t Seed, const std::string& Level)
	{
		Dice = Random(Seed);
		LevelPace = Tune.Number("Riders", "Level." + Level, "Pace");
		LevelBoost = Tune.Number("Riders", "Level." + Level, "Boost");
		Laps = std::max(1, static_cast<int>(Tune.Number("Riders", "Race", "Laps")));
		const int Many = std::max(2, static_cast<int>(Tune.Number("Riders", "Race", "Riders")));
		const std::vector<std::string> Names = Tune.List("Riders", "Names", "List");
		Riders.assign(static_cast<size_t>(Many), Rider{});
		Events.clear();
		Order.clear();
		Now = Stage::Gate;
		Clock = -1.f;
		Taken = false;
		BestPlace = Many;

		// Who gets which gate. The player always has one near the middle.
		std::vector<int> Gates;
		for (int I = 0; I < Many; ++I)
		{
			Gates.push_back(I);
		}
		for (int I = Many - 1; I > 0; --I)
		{
			std::swap(Gates[I], Gates[Dice.Pick(I + 1)]);
		}
		const int Mine = static_cast<int>(std::find(Gates.begin(), Gates.end(), Many / 2 + Dice.Pick(5) - 2) - Gates.begin());
		std::swap(Gates[0], Gates[Mine]);
		const float Gap = 2.f * (Tune.Number("Track", "Circuit", "GateHalfWidth") - 2.f) / static_cast<float>(Many - 1);
		for (int I = 0; I < Many; ++I)
		{
			Rider& R = Riders[I];
			R.Id = I;
			const std::string& Label = Names.empty() ? std::string("0 Rider") : Names[static_cast<size_t>(I) % Names.size()];
			char* Rest = nullptr;
			R.Number = static_cast<int>(std::strtol(Label.c_str(), &Rest, 10));
			R.Name = *Rest == ' ' ? Rest + 1 : Rest;
			R.Skill = static_cast<float>(Many - I) / static_cast<float>(Many - 1); // the list is best first
			R.Skill = Clamp(R.Skill + Dice.In(-0.18f, 0.18f), 0.f, 1.f);
			R.Lane = Dice.In(-0.8f, 0.8f);
			R.S = -Where.Chute() + 4.f;
			R.D = (static_cast<float>(Gates[I]) - 0.5f * static_cast<float>(Many - 1)) * Gap;
			R.Z = Where.Ground(R.S, R.D);
			R.Boost = Is.BoostStart;
			R.Reaction = 0.06f + Is.Reaction * (1.f - R.Skill * 0.7f) * Dice.Share();
			Order.push_back(I);
		}
		Sort();
	}

	// ---- Riding -------------------------------------------------------------------------

	Place Race::BikeAt(const Rider& R) const
	{
		const Place Here = Where.Middle(R.S);
		const float Way = std::atan2(Here.X.Y, Here.X.X) + R.Heading + R.Yaw;
		Place P = Turned(Way, R.Pitch + R.Flipped, R.Lean);
		P.At = Where.At(R.S, R.D, R.Z);
		return P;
	}

	void Race::Fall(Rider& R, float Bang)
	{
		if (R.IsDown())
		{
			return;
		}
		R.DownFor = Is.Down;
		R.DownSince = 0.f;
		const Place P = BikeAt(R);
		R.Thrown = P.Point({0.f, 0.f, 1.1f});
		const Place Here = Where.Middle(R.S);
		const float Away = std::atan2(Here.X.Y, Here.X.X) + R.Heading;
		R.ThrownSpeed = V3{std::cos(Away), std::sin(Away), 0.f} * (R.Speed * 0.72f) + V3{0.f, 0.f, 2.5f + 0.15f * Bang};
		R.ThrownSpin = 0.f;
		R.Doing = Trick::None;
		R.TrickAmount = 0.f;
		R.Boosting = false;
		Say(Happening::Crashed, R, Bang);
	}

	void Race::Tumble(Rider& R, float Dt)
	{
		R.DownFor -= Dt;
		R.DownSince += Dt;
		// The rider rolls to a stop.
		R.ThrownSpeed.Z -= Is.Gravity * Dt;
		R.Thrown = R.Thrown + R.ThrownSpeed * Dt;
		const float Fast = std::hypot(R.ThrownSpeed.X, R.ThrownSpeed.Y);
		R.ThrownSpin += (1.f + Fast * 0.55f) * Dt;
		const float Floor = Where.Ground(R.S, R.D) + 0.22f;
		if (R.Thrown.Z < Floor)
		{
			R.Thrown.Z = Floor;
			R.ThrownSpeed.Z = std::max(0.f, -R.ThrownSpeed.Z * 0.35f);
			const float Keep = std::exp(-3.2f * Dt);
			R.ThrownSpeed.X *= Keep;
			R.ThrownSpeed.Y *= Keep;
		}
		// The bike slides along on its side.
		R.Speed = std::max(0.f, R.Speed - 14.f * Dt);
		R.S += R.Speed * std::cos(R.Heading) * Dt;
		R.D = Clamp(R.D + R.Speed * std::sin(R.Heading) * Dt, -Where.Half(R.S) - 3.f, Where.Half(R.S) + 3.f);
		const float Ground = Where.Ground(R.S, R.D);
		R.Rising -= Is.Gravity * Dt;
		R.Z = std::max(Ground, R.Z + R.Rising * Dt);
		if (R.Z <= Ground)
		{
			R.Rising = 0.f;
			R.InAir = false;
		}
		R.Lean = Ease(R.Lean, R.Id % 2 ? 1.42f : -1.42f, 7.f, Dt);
		R.Pitch = Ease(R.Pitch, 0.f, 5.f, Dt);
		R.Flipped = Ease(R.Flipped, 0.f, 6.f, Dt);
		R.Yaw = Ease(R.Yaw, R.Id % 2 ? 1.1f : -1.1f, 2.5f, Dt);
		if (R.DownFor <= 0.f)
		{
			// Back on, pointing the right way, somewhere near the middle.
			R.DownFor = 0.f;
			R.GhostFor = 1.6f;
			R.Speed = 7.f;
			R.Heading = R.Yaw = R.Lean = R.Pitch = R.Flipped = 0.f;
			R.D = Clamp(R.D, -Where.Half(R.S) * 0.7f, Where.Half(R.S) * 0.7f);
			R.Z = Where.Ground(R.S, R.D);
			R.InAir = false;
			Say(Happening::BackOn, R);
		}
	}

	void Race::Land(Rider& R, float Slope, float Drop)
	{
		const float Off = std::fabs(Wrap(R.Pitch + R.Flipped - std::atan(Slope)));
		const bool bBig = R.AirTime > 0.45f;
		R.SquashRate += Clamp(Drop * 0.9f, 0.f, 13.f);
		const bool bBadTrick = R.TrickAmount > 0.45f && R.Doing != Trick::Backflip;
		if (bBig && (Off > Is.Crash || bBadTrick || Drop > Is.HardDrop * 1.55f))
		{
			Fall(R, Drop);
			return;
		}
		Say(Happening::Landed, R, Drop);
		if (bBig)
		{
			// Somebody who rides into the back of a jump finds out about it.
			const float Loss = 0.10f * Smooth(Is.Clean, Is.Rough, Off) + 0.24f * Smooth(Is.Rough, Is.Crash, Off) + 0.45f * Smooth(Is.SoftDrop, Is.HardDrop * 1.4f, Drop);
			R.Speed *= 1.f - Loss;
			const bool bTrick = R.TrickHeld > 0.22f || R.Flips > 0;
			if (bTrick)
			{
				const float Worth = 0.6f + std::min(0.8f, R.TrickHeld) + 0.7f * static_cast<float>(R.Flips);
				R.Boost = std::min(1.f, R.Boost + Is.BoostTrick * Worth);
				Say(Happening::TrickDone, R, Worth, R.Flips > 0 ? Trick::Backflip : R.Doing);
			}
			if (Off < Is.Clean && Drop < Is.SoftDrop)
			{
				R.Boost = std::min(1.f, R.Boost + Is.BoostClean * std::min(R.AirTime, 1.8f));
				R.Speed = std::max(R.Speed, std::min(Is.Top * 1.08f, R.Speed + Is.Kick));
				Say(Happening::CleanLanding, R, R.AirTime);
			}
			else if (Loss > 0.15f)
			{
				Say(Happening::HardLanding, R, Loss);
			}
		}
		R.Flipped = 0.f;
		R.Flips = 0;
		R.TrickHeld = 0.f;
		R.Doing = Trick::None;
	}

	void Race::Ride(Rider& R, const Controls& C, float Dt)
	{
		R.Doing_ = C;
		R.GhostFor = std::max(0.f, R.GhostFor - Dt);
		R.SaidBump = std::max(0.f, R.SaidBump - Dt);
		if (R.IsDown())
		{
			Tumble(R, Dt);
			return;
		}
		const float Wide = Where.Half(R.S);
		const float Turn = Where.Bend(R.S);
		const float Cos = std::cos(R.Heading);
		const float Sin = std::sin(R.Heading);

		// The slope they are on, looking back a little so that the lip of a jump counts until they have left it.
		const float Ground = Where.Ground(R.S, R.D);
		const float Behind = Where.Ground(R.S - 0.45f * Cos, R.D - 0.45f * Sin);
		const float Slope = (Ground - Behind) / 0.45f;
		R.Slope = Slope;
		R.SideSlope = Ease(R.SideSlope, (Where.Ground(R.S, R.D + 0.3f) - Where.Ground(R.S, R.D - 0.3f)) / 0.6f, 14.f, Dt);
		const bool bGround = !R.InAir;

		// ---- Going and stopping
		R.Boosting = C.Boost && R.Boost > 0.01f && C.Gas > 0.1f;
		if (R.Boosting)
		{
			R.Boost = std::max(0.f, R.Boost - Is.BoostUse * Dt);
		}
		if (bGround)
		{
			const float Top = R.Boosting ? Is.BoostTop : Is.Top;
			const float Pull = R.Boosting ? Is.BoostPull : Is.Pull;
			const float Share = R.Speed / Top;
			float Push = C.Gas * Pull * std::max(-0.6f, 1.f - Share * Share);
			Push -= C.Brake * Is.Brake * Clamp(R.Speed, 0.f, 1.f);
			Push -= Is.Drag * Clamp(R.Speed, 0.f, 1.f);
			Push -= Is.Gravity * 0.42f * Clamp(Slope, -0.8f, 0.8f);
			const float Rough = Smooth(Wide - 0.2f, Wide + 1.6f, std::fabs(R.D));
			Push -= Rough * Is.OffTrack * Clamp((R.Speed - 9.f) * 0.2f, 0.f, 1.6f);
			R.Speed = std::max(0.f, R.Speed + Push * Dt);
			R.Spin = Ease(R.Spin, C.Gas * (1.2f - Share) + (R.Boosting ? 0.6f : 0.f) + std::fabs(R.Yaw) * 1.6f, 9.f, Dt);
		}
		else
		{
			R.Speed = std::max(0.f, R.Speed - 0.25f * Dt);
			R.Spin = Ease(R.Spin, 0.f, 6.f, Dt);
		}

		// ---- Steering
		const float Quick = Lerp(Is.Turn, Is.TurnFast, Clamp(R.Speed / Is.Top, 0.f, 1.f)) * Clamp(R.Speed / 4.f, 0.f, 1.f);
		const float Out = Turn > 0.f ? -R.D : R.D;
		const float Up = Where.Berm(R.S) * Smooth(0.1f * Wide, Wide, Out);
		const float Grip = Is.Grip + Is.BermGrip * Up;
		if (bGround)
		{
			float Rate = C.Steer * Quick + Is.CornerHelp * Turn * R.Speed;
			Rate -= R.Heading * Is.Straighten * (1.f - std::fabs(C.Steer));
			// Ask for more than there is grip for, and the back comes round instead.
			const float Most = Grip * (1.f + 0.25f * C.Brake) / std::max(R.Speed, 3.f);
			const float Real = Clamp(Rate, -Most, Most);
			const float Slip = Rate - Real;
			R.Heading += (Real - Turn * R.Speed * Cos / std::max(0.35f, 1.f - Turn * R.D)) * Dt;
			const float Slide = Clamp(Slip * 0.55f + Real * 0.10f * C.Gas, -0.75f, 0.75f);
			R.Yaw = Ease(R.Yaw, Slide, 7.f, Dt);
			R.Speed = std::max(0.f, R.Speed - std::fabs(Slip) * R.Speed * 0.42f * Dt);
			// Leans into the corner, and lies against the berm.
			const float Want = std::atan(Real * R.Speed / Is.Gravity) * 0.92f;
			R.Lean = Ease(R.Lean, Clamp(Want, -1.02f, 1.02f), 8.f, Dt);
			R.Turning = Ease(R.Turning, Clamp(Real * 1.9f / std::max(R.Speed * 0.35f, 2.f) - R.Yaw * 0.9f, -0.6f, 0.6f), 10.f, Dt);
		}
		else
		{
			R.Heading += (C.Steer * Is.Steer - R.Heading * 0.3f - Turn * R.Speed) * Dt;
			// The bike is thrown sideways for show, and comes back by itself when the stick is let go.
			const float Whip = R.AirTime > 0.12f && R.Doing != Trick::Backflip ? C.Steer * 0.85f : 0.f;
			R.Yaw = Ease(R.Yaw, Whip, Whip != 0.f ? 3.2f : 6.f, Dt);
			R.Lean = Ease(R.Lean, -Whip * 0.75f, 4.f, Dt);
			R.Turning = Ease(R.Turning, -Whip * 0.55f, 6.f, Dt);
		}
		R.Heading = Clamp(R.Heading, -1.05f, 1.05f);

		// ---- Moving
		const float Along = R.Speed * std::cos(R.Heading) / std::max(0.35f, 1.f - Turn * R.D);
		R.S += Along * Dt;
		R.D += R.Speed * std::sin(R.Heading) * Dt;
		R.Wheel += R.Speed * Dt / 0.34f;
		const float Edge = Where.Half(R.S) + 3.4f;
		if (std::fabs(R.D) > Edge)
		{
			// Hay bales.
			R.D = Clamp(R.D, -Edge, Edge);
			if (R.Heading * R.D > 0.f)
			{
				if (R.Heading * (R.D > 0.f ? 1.f : -1.f) > 0.15f)
				{
					Knock(R, R.Speed * std::fabs(R.Heading));
				}
				R.Speed *= 1.f - 0.5f * std::fabs(R.Heading);
				R.Heading *= -0.25f;
			}
		}

		// ---- Up and down
		const float Below = Where.Ground(R.S, R.D);
		if (bGround)
		{
			// Crouch before a jump and let go, or just keep crouching, for more height off it.
			const float Was = R.Crouched;
			R.Crouched = C.Crouch ? std::min(1.f, R.Crouched + Dt / Is.PreloadTime) : std::max(0.f, R.Crouched - Dt / 0.18f);
			// The suspension takes most of the whoops, though not all of it.
			const bool bSkim = Where.Whoops(R.S);
			R.Rising = Slope * R.Speed * (bSkim ? 0.22f : 1.f);
			R.SquashRate += bSkim ? Slope * R.Speed * 5.f * Dt * 12.f : 0.f;
			const float Next = R.Z + (R.Rising - Is.Gravity * Dt) * Dt;
			if (Next > Below + 0.004f)
			{
				const float Pop = std::max(Was, R.Crouched) * Smooth(0.10f, 0.25f, Slope) * Is.Preload;
				R.Rising += Pop - Is.Gravity * Dt;
				R.Z += R.Rising * Dt;
				R.InAir = true;
				R.AirTime = 0.f;
				if (Pop > 0.3f)
				{
					R.Crouched = 0.f;
				}
			}
			else
			{
				R.Z = Below;
				const float Ahead = Where.Ground(R.S + 0.7f * Cos, R.D + 0.7f * Sin);
				const float Lie = std::atan((Ahead - Where.Ground(R.S - 0.7f * Cos, R.D - 0.7f * Sin)) / 1.4f);
				const float Wheelie = C.Gas * (R.Boosting ? 0.17f : 0.10f) * Clamp(1.f - R.Speed / 16.f, 0.f, 1.f) * Clamp(R.Speed / 3.f, 0.f, 1.f) - 0.05f * C.Brake;
				R.Pitch = Ease(R.Pitch, Lie + Wheelie, 16.f, Dt);
			}
		}
		else
		{
			R.AirTime += Dt;
			R.Rising -= Is.Gravity * Dt;
			R.Z += R.Rising * Dt;
			const float Fast = std::max(R.Speed, 4.f);
			const float Want = std::atan(R.Rising / Fast) * 0.85f + C.Gas * Is.GasTip * (1.f - C.Brake) - C.Brake * Is.BrakeTip;
			R.Pitch = Ease(R.Pitch, Want, R.AirTime < 0.12f ? 0.8f : Is.Tip, Dt);
			// Tricks start once they are properly off the ground.
			const bool bWants = C.Crouch && R.AirTime > 0.16f && R.Crouched <= 0.f;
			if (!C.Crouch)
			{
				R.Crouched = 0.f;
			}
			if (bWants && R.Doing == Trick::None)
			{
				R.Doing = C.Brake > 0.5f ? Trick::Backflip : C.Steer > 0.4f ? Trick::LegOver : C.Steer < -0.4f ? Trick::NoHander : Trick::Superman;
				if (R.Doing == Trick::Backflip)
				{
					R.Flipped = 0.0001f;
				}
			}
			if (R.Doing == Trick::Backflip)
			{
				R.TrickAmount = Ease(R.TrickAmount, 1.f, 8.f, Dt);
				if (R.Flipped > 0.f)
				{
					R.Flipped += 2.f * Pi / Is.FlipTime * Dt;
					if (R.Flipped >= 2.f * Pi)
					{
						R.Flipped = bWants ? R.Flipped - 2.f * Pi + 0.0001f : 0.f;
						++R.Flips;
					}
				}
			}
			else
			{
				R.TrickAmount = Clamp(R.TrickAmount + (bWants ? Dt / 0.28f : -Dt / 0.22f), 0.f, 1.f);
				R.TrickHeld += R.TrickAmount > 0.75f ? Dt : 0.f;
			}
			if (R.Z <= Below)
			{
				const float There = (Below - Where.Ground(R.S - 0.45f * Cos, R.D - 0.45f * Sin)) / 0.45f;
				const float Drop = There * R.Speed - R.Rising;
				R.Z = Below;
				R.InAir = false;
				Land(R, There, Drop);
				R.Rising = There * R.Speed;
			}
		}
		if (!R.InAir)
		{
			R.TrickAmount = std::max(0.f, R.TrickAmount - Dt / 0.15f);
		}

		// ---- The suspension: a spring with a rider on it
		const float Rest = R.InAir ? 0.f : 0.32f + 0.4f * R.Crouched + 0.10f * std::fabs(R.Lean);
		R.SquashRate += ((Rest - R.Squash) * 190.f - R.SquashRate * 15.f) * Dt;
		R.Squash += R.SquashRate * Dt;
		if (R.Squash > 1.f || R.Squash < 0.f)
		{
			R.Squash = Clamp(R.Squash, 0.f, 1.f);
			R.SquashRate = 0.f;
		}
	}

	// ---- The other riders ----------------------------------------------------------------

	Controls Race::Think(Rider& R, float Dt)
	{
		Controls C;
		if (Now == Stage::Gate || Clock < R.Reaction)
		{
			return C;
		}
		const float Wide = Where.Half(R.S);
		const float Ahead = R.S + 3.f + R.Speed * 0.55f;
		const float Turn = Where.Bend(R.S + 4.f + R.Speed * 0.9f);
		// Across the track: where they like to be, pulled towards the outside where there is a berm to lean on.
		const float Berm = Where.Berm(Ahead);
		const float Side = Turn > 0.f ? -1.f : 1.f;
		float Want = R.Lane * (Where.Half(Ahead) - 1.f) * (1.f - 0.45f * Berm) + Side * Berm * (R.Id % 3 == 0 ? -0.25f : 0.35f) * Wide;
		if (R.S < -20.f)
		{
			// Holds a straight line out of the gate, then funnels in.
			Want = R.D * Clamp((Where.Half(Ahead) - 1.f) / std::max(std::fabs(R.D), Where.Half(Ahead) - 1.f), 0.f, 1.f);
		}

		// Anybody in the way?
		R.SwerveFor -= Dt;
		if (R.SwerveFor <= 0.f)
		{
			R.SwerveFor = 0.12f;
			float Nearest = 5.f + R.Speed * 0.4f;
			float Dodge = 0.f;
			for (const Rider& O : Riders)
			{
				const float Gap = O.S - R.S;
				if (O.Id == R.Id || Gap < 0.3f || Gap > Nearest || std::fabs(O.D - R.D) > 1.5f)
				{
					continue;
				}
				if (R.Speed > O.Speed - 0.8f)
				{
					Nearest = Gap;
					const float Way = std::fabs(O.D) > Wide - 2.2f ? (O.D > 0.f ? -1.f : 1.f) : R.D >= O.D ? 1.f : -1.f;
					Dodge = O.D + Way * 1.9f - Want;
				}
			}
			R.Swerve = Dodge;
		}
		Want = Clamp(Want + R.Swerve, -Wide + 0.6f, Wide - 0.6f);

		const float Aim = Clamp((Want - R.D) * 0.16f, -0.38f, 0.38f);
		const float Rate = (Aim - R.Heading) * 4.2f + Where.Bend(R.S) * R.Speed * (1.f - Is.CornerHelp);
		const float Quick = Lerp(Is.Turn, Is.TurnFast, Clamp(R.Speed / Is.Top, 0.f, 1.f));
		C.Steer = Clamp(Rate / Quick, -1.f, 1.f);
		if (R.InAir)
		{
			C.Steer = 0.f;
		}

		// How fast to go.
		float Pace = LevelPace * Lerp(Is.Slowest, Is.Fastest, R.Skill);
		if (!Watching && R.Id != 0)
		{
			Pace *= 1.f + Is.CatchUp * Clamp((Riders[0].S - R.S) / 140.f, -1.f, 1.f);
		}
		if (R.HasFinished())
		{
			Pace *= 0.72f;
		}
		// The good ones save it up and use it where there is nothing in the way.
		C.Boost = R.Skill > 1.f - LevelBoost && R.Boost > (R.Boosting ? 0.02f : 0.5f) && Where.Pace(R.S + 12.f) > Is.Top && Where.Pace(R.S + 38.f) > Is.Top * 0.96f;
		const float Limit = std::min(Where.Pace(R.S + R.Speed * 0.12f) * Lerp(Pace, 1.f, 0.35f), (C.Boost ? Is.BoostTop : Is.Top) * Pace);
		C.Gas = R.Speed < Limit ? 1.f : R.Speed < Limit + 0.6f ? 0.35f : 0.f;
		C.Brake = R.Speed > Limit + 1.2f ? Clamp((R.Speed - Limit) * 0.3f, 0.f, 1.f) : 0.f;
		if (R.InAir)
		{
			// Lets the nose drop to meet the landing.
			C.Gas = R.Rising > 0.f ? 1.f : 0.f;
			C.Brake = 0.f;
			// Some of them like to show off.
			const bool bShow = R.Id % 7 == 3 && R.Skill > 0.3f;
			C.Steer = bShow && R.AirTime < 0.6f && R.Rising > 0.f ? (R.Id % 2 ? 0.9f : -0.9f) : 0.f;
		}

		// Now and then it goes wrong.
		const std::vector<Jump>& All = Where.Jumps();
		const float LapS = R.S - Where.Lap() * std::floor(R.S / Where.Lap());
		for (size_t I = 0; R.S > 0.f && I < All.size(); ++I)
		{
			const float Past = LapS - (All[I].At + All[I].Up);
			if (Past > 0.f && Past < 3.f && R.NextJump != static_cast<int>(I) + 1)
			{
				R.NextJump = static_cast<int>(I) + 1;
				if (!R.HasFinished() && Dice.Share() < Is.Mistake * (1.6f - R.Skill))
				{
					Fall(R, 6.f);
				}
			}
		}
		return C;
	}

	void Race::Knock(Rider& R, float How)
	{
		if (R.SaidBump <= 0.f)
		{
			R.SaidBump = 0.35f;
			Say(Happening::Bumped, R, How);
		}
	}

	void Race::Jostle(float Dt)
	{
		// Only bikes next to each other in the order along the track can touch.
		static thread_local std::vector<int> Line;
		Line.clear();
		for (const Rider& R : Riders)
		{
			Line.push_back(R.Id);
		}
		std::sort(Line.begin(), Line.end(), [this](int A, int B) { return Riders[A].S < Riders[B].S; });
		for (size_t I = 0; I < Line.size(); ++I)
		{
			for (size_t K = I + 1; K < Line.size(); ++K)
			{
				Rider& A = Riders[Line[I]];
				Rider& B = Riders[Line[K]];
				const float Gap = B.S - A.S;
				if (Gap > 1.9f)
				{
					break;
				}
				const float Across = B.D - A.D;
				if (std::fabs(Across) > 0.78f || std::fabs(B.Z - A.Z) > 1.1f || A.IsDown() || B.IsDown() || A.GhostFor > 0.f || B.GhostFor > 0.f || Clock < 0.f)
				{
					continue;
				}
				const float Way = Across >= 0.f ? 1.f : -1.f;
				const float Push = (0.78f - std::fabs(Across)) * 7.f * Dt;
				A.D -= Way * Push;
				B.D += Way * Push;
				const float Closing = A.Speed - B.Speed;
				if (Gap > 1.f && Closing > 0.f)
				{
					// Ran into the back of somebody.
					A.Speed -= Closing * std::min(1.f, 5.f * Dt);
					B.Speed += Closing * std::min(1.f, 1.6f * Dt);
					const bool bPlayer = A.Id == 0 || B.Id == 0;
					if (Closing > 5.f)
					{
						Knock(bPlayer ? Riders[0] : A, Closing);
					}
					if (Closing > (A.Id == 0 && !Watching ? 13.f : 10.f))
					{
						Fall(A, Closing);
					}
				}
				else
				{
					const float Hit = std::fabs(A.Heading - B.Heading) * std::max(A.Speed, B.Speed);
					if ((A.Id == 0 || B.Id == 0) && Hit > 2.5f)
					{
						Knock(Riders[0], Hit);
					}
					A.Heading -= Way * 0.35f * Dt;
					B.Heading += Way * 0.35f * Dt;
				}
			}
		}
	}

	// ---- The race --------------------------------------------------------------------------

	void Race::CountLaps(Rider& R)
	{
		if (R.HasFinished())
		{
			return;
		}
		const float Line = Where.Finish() + static_cast<float>(R.Lap - 1) * Where.Lap();
		if (R.S < Line)
		{
			return;
		}
		R.LastLap = Clock - R.LapStart;
		R.LapStart = Clock;
		if (R.Lap > 1 && (R.BestLap <= 0.f || R.LastLap < R.BestLap))
		{
			R.BestLap = R.LastLap; // the first is longer than the others, so it does not count
		}
		if (R.Lap >= Laps)
		{
			R.FinishTime = Clock;
			Say(Happening::Finished, R, Clock);
			return;
		}
		++R.Lap;
		Say(R.Lap == Laps ? Happening::LastLap : Happening::Lap, R, R.LastLap);
	}

	void Race::Sort()
	{
		std::stable_sort(Order.begin(), Order.end(), [this](int A, int B) {
			const Rider& X = Riders[A];
			const Rider& Y = Riders[B];
			if (X.HasFinished() != Y.HasFinished())
			{
				return X.HasFinished();
			}
			return X.HasFinished() ? X.FinishTime < Y.FinishTime : X.S > Y.S;
		});
		for (size_t I = 0; I < Order.size(); ++I)
		{
			Riders[Order[I]].Place = static_cast<int>(I) + 1;
		}
	}

	void Race::Step(float Dt, const Controls& Player)
	{
		const float Was = Clock;
		if (Now != Stage::Gate)
		{
			Clock += Dt;
			if (Was < 0.f && Clock >= 0.f)
			{
				Say(Happening::GateDrop, Riders[0]);
			}
		}
		for (Rider& R : Riders)
		{
			const bool bMine = R.Id == 0 && !Watching && !R.HasFinished();
			Controls C = bMine ? Player : Think(R, Dt);
			if (Clock < 0.f)
			{
				// Behind the gate the engine can scream, but nobody goes anywhere.
				C.Brake = 1.f;
				R.Doing_ = C;
				R.Squash = Ease(R.Squash, 0.32f, 6.f, Dt);
				continue;
			}
			Ride(R, C, Dt);
			CountLaps(R);
			if (!Taken && R.S > 24.f)
			{
				Taken = true;
				Say(Happening::Holeshot, R);
			}
		}
		Jostle(Dt);
		Sort();
		if (!Watching && Clock > 6.f && Riders[0].Place < BestPlace && !Riders[0].HasFinished())
		{
			Riders[0].Boost = std::min(1.f, Riders[0].Boost + Is.BoostPass * static_cast<float>(BestPlace - Riders[0].Place));
			BestPlace = Riders[0].Place;
			Say(Happening::PlaceGained, Riders[0], static_cast<float>(BestPlace));
		}
		else if (Clock <= 6.f)
		{
			BestPlace = Riders[0].Place;
		}
		if (Now == Stage::Racing && Riders[0].HasFinished())
		{
			Now = Stage::Over;
		}
	}

	void Race::Advance(float Seconds, const Controls& Player)
	{
		// In however many small steps fit exactly, so that nothing is left over to make the picture jerk.
		Seconds = std::min(Seconds, 0.06f);
		const int Steps = std::max(1, static_cast<int>(std::ceil(Seconds * 125.f)));
		for (int I = 0; I < Steps && Seconds > 0.f; ++I)
		{
			Step(Seconds / static_cast<float>(Steps), Player);
		}
	}
}
