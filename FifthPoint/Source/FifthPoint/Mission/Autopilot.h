// Somebody to fly a mission when nobody is there: the tests, and the tour that takes pictures of the game (Tools/Tour.bat).
#pragma once

#include "Mission/Mission.h"

namespace fp
{
	/** Flies the way a careful beginner would, with the same controls: keeps on the lit path, and looks a little way ahead. */
	inline Hands Pilot(const Mission& M)
	{
		Hands Do;
		V3 To;
		const Step* S = M.Doing();
		if (M.Striking() && M.Guns.Target < 0)
		{
			// Back to where they are all going to
			const Place Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))].Now;
			To = Ship.Point({200.f, 700.f, 220.f});
			const V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
			Do.Right = Clamp(std::atan2(In.Y, In.X) * 2.2f, -1.f, 1.f);
			Do.Up = Clamp(std::atan2(In.Z, std::sqrt(In.X * In.X + In.Y * In.Y)) * 2.2f, -1.f, 1.f);
			Do.Set = In.Length() > 900.f ? 10 : In.Length() > 250.f ? 4 : 0;
			return Do;
		}
		if (!M.Target(To))
		{
			Do.Set = M.bFought ? 3 : 5;
			return Do;
		}
		float Along = 0.f;
		if (M.Shooting())
		{
			const Thing& T = M.Things[static_cast<size_t>(M.Guns.Target)];
			const float Far = (T.Now.At - M.Me.Now.At).Length();
			V3 Aim, There;
			if (M.Guns.Lead(M.Me, T, Aim)) { To = Aim; }
			// Something that runs has to be cut off, and not followed
			if (M.Striking() && Far > 1500.f)
			{
				// Out along the way that it has to come, and then wait for it nose on
				const V3 Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))].Now.At, Out = (T.Now.At - Ship).Unit();
				To = Arms::Lead(M.Me.Now.At, {}, T.Now.At, T.Going, M.Mine.Burn, 0.f, Aim) ? Aim : Ship + Out * 900.f;
			}
			Do.bNear = M.Striking() && std::fmod(M.Clock, 6.f) < 0.02f;
			const bool bOn = Dot((To - M.Me.Now.At).Unit(), M.Me.Now.X) > 0.9950f;
			Do.bGun = bOn && Far < (M.Striking() ? 1900.f : 900.f) && std::fmod(M.Clock, 1.3f) < 0.8f;
			// No help with these at all: they go where the nose points
			const bool bThere = Far > 120.f && Far < 380.f && M.Guns.Lead(M.Me, T, There, true) && Dot((There - M.Me.Now.At).Unit(), M.Me.Now.X) > 0.9988f;
			Do.bMissile = bThere && M.Guns.Reload <= 0.f && std::fmod(M.Clock, 0.2f) < 0.1f;
			Do.Set = Dot((T.Now.At - M.Me.Now.At).Unit(), M.Me.Now.X) < 0.75f ? 5 : Far > 420.f ? 10 : Far > 220.f ? 9 : 5;
			Do.bBurn = Far > 550.f && Dot((To - M.Me.Now.At).Unit(), M.Me.Now.X) > 0.9f;
			// Round the rocks, and not into them
			for (const Thing& Rock : M.Things)
			{
				const V3 Gone = Rock.Now.At - M.Me.Now.At;
				if (Rock.bHere && Rock.Solid && Rock.Long < 2000.f && Gone.Length() < Rock.Long * 0.9f + 120.f && Dot(Gone, M.Me.Going) > 0.f)
				{
					const V3 Way = M.Me.Going.Unit();
					To = M.Me.Now.At + (Way * 0.5f - (Gone - Way * Dot(Gone, Way)).Unit()) * 300.f;
					Do.bGun = false;
				}
			}
		}
		if (M.WithWing())
		{
			// Aims past the slot, so as not to go round and round it
			const Place Slot = M.Slot();
			Along = Dot(Slot.At - M.Me.Now.At, Slot.X);
			To = Along < -400.f ? Slot.At : Slot.Point({80.f + M.LedSpeed * 0.7f + std::max(0.f, -Along), 0.f, 0.f});
			Do.bBurn = Along > 400.f;
		}
		if (M.Shooting())
		{
			// Quicker on the stick than anybody flying in formation
			const V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
			Do.Right = Clamp(std::atan2(In.Y, In.X) * 5.f - M.Me.Spin.X * 0.5f, -1.f, 1.f);
			Do.Up = Clamp(std::atan2(In.Z, std::sqrt(In.X * In.X + In.Y * In.Y)) * 5.f - M.Me.Spin.Y * 0.5f, -1.f, 1.f);
			return Do;
		}
		const V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
		const float Right = std::atan2(In.Y, In.X), Up = std::atan2(In.Z, std::sqrt(In.X * In.X + In.Y * In.Y));
		Do.Right = Clamp(Right * 2.2f - M.Me.Spin.X * 0.25f, -1.f, 1.f);
		Do.Up = Clamp(Up * 2.2f - M.Me.Spin.Y * 0.25f, -1.f, 1.f);
		Do.Lean = Clamp(M.Me.Now.Y.Z * 1.2f, -1.f, 1.f);
		const bool bAhead = std::fabs(Right) < 0.35f && std::fabs(Up) < 0.35f;
		if (S->Kind == "Land")
		{
			Do.Set = bAhead ? 6 : 4;
		}
		else if (!M.bMatched && !M.Shooting())
		{
			Do.Set = static_cast<int>(Clamp((M.LedSpeed + Along * 0.6f) / (M.Mine.Cruise * 0.1f) + 0.5f, 0.f, 10.f));
		}
		return Do;
	}
}
