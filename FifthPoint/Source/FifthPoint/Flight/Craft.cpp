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
			Spin = Ease(Spin, Want, Is.Answer, T);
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
				Going = Now.X * Better + Ease(Side, V3{}, Is.Grip, T);
			}
			Now.At = Now.At + Going * T;
		}
	}
}
