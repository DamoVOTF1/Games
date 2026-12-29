#include "Look/Framing.h"

namespace circuit
{
	Framing::Framing(float Shape_, float Lens, float Tilt_) : Tilt(Tilt_ * Pi / 180.f), Shape(std::max(0.5f, Shape_))
	{
		// The same height is seen on every screen, and a wider one sees more at the sides.
		const float Tall = std::tan(Clamp(Lens, 5.f, 90.f) * Pi / 360.f) * 9.f / 16.f;
		Zoom = 1.f / (Tall * Shape);
		FieldOfView = 2.f * std::atan(Tall * Shape) * 180.f / Pi;
		// Goes up until all four corners fit, and across until there is as much spare above as below.
		float Up = 40.f;
		float Back = 0.f;
		for (int Try = 0; Try < 60; ++Try)
		{
			Eye = {0.f, Back, Up};
			float Most = 0.f;
			float Top = 1.f;
			float Bottom = 0.f;
			for (const float X : {-0.5f, 0.5f})
			{
				for (const float Y : {-0.5f, 0.5f})
				{
					const V2 Seen = Look({X * Wide, Y * High, 0.f});
					Most = std::max(Most, std::fabs(Seen.X - 0.5f) * 2.f);
					Top = std::min(Top, Seen.Y);
					Bottom = std::max(Bottom, Seen.Y);
				}
			}
			Most = std::max(Most, Bottom - Top);
			Back += ((Top + Bottom) * 0.5f - 0.5f) * High;
			Up *= Clamp(Most, 0.5f, 2.f);
		}
		Eye = {0.f, Back, Up};
	}

	V2 Framing::Look(const V3& P) const
	{
		// It faces the top of the screen, which is towards less Y, and down.
		const float Dy = P.Y - Eye.Y;
		const float Dz = P.Z - Eye.Z;
		const float Ahead = -Dz * std::cos(Tilt) - Dy * std::sin(Tilt);
		const float Upward = Dz * std::sin(Tilt) - Dy * std::cos(Tilt);
		const float Far = std::max(0.01f, Ahead);
		return {0.5f + 0.5f * (P.X - Eye.X) / Far * Zoom, 0.5f - 0.5f * Upward / Far * Zoom * Shape};
	}

	bool Framing::InDisplay(const V2& P)
	{
		// The three boxes in UI/CircuitHUD, which are drawn for a screen of 1920 by 1080
		const float X = P.X * 1920.f;
		const float Y = P.Y * 1080.f;
		const bool bTimes = X < 306.f && Y < 316.f;
		const bool bGaps = std::fabs(X - 960.f) < 292.f && Y < 53.f;
		const bool bKart = X > 1590.f && Y > 902.f;
		return bTimes || bGaps || bKart;
	}
}
