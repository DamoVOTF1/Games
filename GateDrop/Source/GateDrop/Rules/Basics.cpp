#include "Rules/Basics.h"

namespace moto
{
	static float Corner(int X, int Y, uint32_t Seed)
	{
		uint32_t H = static_cast<uint32_t>(X) * 374761393u + static_cast<uint32_t>(Y) * 668265263u + Seed * 1274126177u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return static_cast<float>((H ^ (H >> 16)) & 0xFFFFu) / 32767.5f - 1.f;
	}

	float Noise(float X, float Y, uint32_t Seed)
	{
		const float Fx = std::floor(X);
		const float Fy = std::floor(Y);
		const int Ix = static_cast<int>(Fx);
		const int Iy = static_cast<int>(Fy);
		const float U = Smooth(0.f, 1.f, X - Fx);
		const float V = Smooth(0.f, 1.f, Y - Fy);
		return Lerp(Lerp(Corner(Ix, Iy, Seed), Corner(Ix + 1, Iy, Seed), U), Lerp(Corner(Ix, Iy + 1, Seed), Corner(Ix + 1, Iy + 1, Seed), U), V);
	}

	float Fractal(float X, float Y, int Octaves, uint32_t Seed)
	{
		float Total = 0.f;
		float Size = 0.5f;
		for (int I = 0; I < Octaves; ++I)
		{
			Total += Noise(X, Y, Seed + static_cast<uint32_t>(I)) * Size;
			X = X * 2.03f + 17.1f;
			Y = Y * 2.03f - 9.7f;
			Size *= 0.5f;
		}
		return Total;
	}
}
