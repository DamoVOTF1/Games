#include "Flight/Craft.h"

namespace fp
{
	void Handling::Read(const Tuning& Tune, const std::string& Ship)
	{
		const auto Of = [&](const char* Key) { return Tune.Number("Flight", Ship, Key); };
		Cruise = Of("Cruise");
		Burn = Of("Burner");
		Gain = Of("Gain");
		BurnGain = Of("BurnerGain");
		Grip = Of("Grip");
		TurnRate = Of("Turn") * Pi / 180.f;
		PitchRate = Of("Pitch") * Pi / 180.f;
		RollRate = Of("Roll") * Pi / 180.f;
		Answer = Of("Answer");
		Slide = Of("Sideways");
		SlideGain = Of("SidewaysGain");
		Jets = Of("Jets");
		BurnFor = Of("BurnerSeconds");
		BurnBack = Of("BurnerRefill");
		Radius = Of("Radius");
	}

	void Craft::Fly(const Handling& Is, const Hands& Do, float Dt)
	{
		// Small steps, so that it flies the same at any frame rate
		const int Steps = std::max(1, static_cast<int>(std::ceil(Dt / 0.02f)));
		const float T = Dt / static_cast<float>(Steps);
		if (Do.Set >= 0)
		{
			Throttle = static_cast<float>(Do.Set) * 0.1f;
		}
		for (int I = 0; I < Steps; ++I)
		{
			Throttle = Clamp(Throttle + Do.Power * 0.55f * T, 0.f, 1.f);
			bDry = bDry ? Fuel < 0.2f : Fuel <= 0.f;
			const bool bHeld = Hold >= 0.f && !Do.bBurn;
			const float Kept = std::min(Hold, Is.Burn);
			bBurning = !Do.bDrift && Limit > Is.Cruise && (bHeld ? Kept > Is.Cruise * 1.05f : Do.bBurn && !bDry);
			// Somebody else worked out the fuel for a burn that the whole wing makes together.
			Fuel = Clamp(Fuel + (bBurning && !bHeld ? -T / Is.BurnFor : T / Is.BurnBack), 0.f, 1.f);

			const V3 Want{Do.Right * Is.TurnRate, Do.Up * Is.PitchRate, Do.Lean * Is.RollRate};
			// The jets are only so strong, so a turn takes a moment to start and as long again to stop
			const auto Turn = [&](float Now_, float To, float Rate) {
				const float Most = Rate * Is.Answer * 0.62f;
				return Clamp((Ease(Now_, To, Is.Answer * 1.25f, T) - Now_) / T, -Most, Most);
			};
			const V3 Twist_{Turn(Spin.X, Want.X, Is.TurnRate), Turn(Spin.Y, Want.Y, Is.PitchRate), Turn(Spin.Z, Want.Z, Is.RollRate)};
			Spin = Spin + Twist_ * T;
			Twist = Ease(Twist, Twist_, 25.f, T);
			const V3 Was = Going;
			Now = Turned(Now, Spin.X * T, Spin.Y * T, Spin.Z * T);

			if (!Do.bDrift)
			{
				// Speed along the nose builds up by itself. Whatever goes sideways is bled off by the small jets.
				const float Along = Dot(Going, Now.X);
				const V3 Side = Going - Now.X * Along;
				const float Aim = std::min(Limit, bHeld ? Kept : bBurning ? Is.Burn : Throttle * Is.Cruise);
				const float Better = Ease(Along, Aim, bHeld ? Is.BurnGain * 1.8f : bBurning ? Is.BurnGain : Is.Gain, T);
				if (bHeld)
				{
					Throttle = Clamp(Aim / Is.Cruise, 0.f, 1.f);
				}
				const bool bPushed = std::fabs(Do.Side) > 0.02f;
				// Sideways there are only the jets, so at speed it skids round a corner until they have caught up
				V3 Shove = Ease(Side, Now.Y * (Do.Side * Is.Slide), bPushed ? std::max(Is.SlideGain, Is.Grip) : Is.Grip, T) - Side;
				if (const float Hard = Shove.Length(); Hard > Is.Jets * T)
				{
					Shove = Shove * (Is.Jets * T / Hard);
				}
				Going = Now.X * Better + Side + Shove;
			}
			else
			{
				// The engines are off, but the small jets still push
				Going = Going + Now.Y * (Do.Side * Is.Slide * 1.2f * T);
			}
			Push = Ease(Push, Now.InsideWay((Going - Was) * (1.f / T)), 25.f, T);
			Now.At = Now.At + Going * T;
		}
	}
}
