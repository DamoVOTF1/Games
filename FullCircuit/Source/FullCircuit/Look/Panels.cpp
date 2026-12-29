#include "Look/Panels.h"

namespace circuit
{
	std::array<Panel, static_cast<size_t>(Zone::Count)> Panels(const Car& Which, float Clock)
	{
		std::array<Panel, static_cast<size_t>(Zone::Count)> Out;
		for (size_t I = 0; I < Out.size(); ++I)
		{
			Panel& P = Out[I];
			const float D = Which.Damage[I];
			const float Bent = Smooth(0.f, 0.85f, D);
			// Held on by less and less, so it shakes when moving.
			const float Shake = Smooth(0.35f, 0.85f, D) * std::min(1.f, Which.Speed() * 0.08f) * std::sin(Clock * (31.f + 5.f * static_cast<float>(I)));
			P.Shade = 1.f - 0.62f * Smooth(0.f, 0.8f, D);
			P.bGone = D >= Car::FallsOff;
			switch (static_cast<Zone>(I))
			{
			case Zone::Front:
				P.Pivot = {1.05f, -0.30f, 0.20f};
				P.Move = {-0.12f * Bent, 0.05f * Bent, -0.03f * Bent};
				P.Yaw = 0.24f * Bent + 0.03f * Shake;
				P.Pitch = -0.06f * Bent;
				P.Roll = 0.10f * Bent + 0.05f * Shake;
				break;
			case Zone::Rear:
				P.Pivot = {-1.05f, 0.35f, 0.22f};
				P.Move = {0.07f * Bent, 0.f, -0.02f * Bent};
				P.Yaw = 0.20f * Bent + 0.02f * Shake;
				P.Pitch = 0.05f * Bent;
				P.Roll = -0.09f * Bent + 0.04f * Shake;
				break;
			case Zone::Left:
				P.Pivot = {-0.20f, -0.45f, 0.15f};
				P.Move = {-0.04f * Bent, 0.09f * Bent, 0.f};
				P.Yaw = -0.22f * Bent + 0.02f * Shake;
				P.Roll = -0.22f * Bent + 0.04f * Shake;
				break;
			default:
				P.Pivot = {-0.20f, 0.45f, 0.15f};
				P.Move = {-0.04f * Bent, -0.09f * Bent, 0.f};
				P.Yaw = 0.22f * Bent + 0.02f * Shake;
				P.Roll = 0.22f * Bent + 0.04f * Shake;
				break;
			}
		}
		return Out;
	}
}
