// Sines and so on that come out the same on every PC. The ones that come with the compiler go by which processor they find, and the last digit
// can differ, and that is enough for two people in the same dungeon to end up in different ones. These only add, multiply and divide.
#pragma once

#include <cmath>
#include <cstdint>

namespace collapse::Exact
{
	inline double SinOf(double X)
	{
		// To within a quarter turn either side of nothing, and then a long enough series.
		const double Turns = X * 0.15915494309189535;
		X -= 6.283185307179586 * static_cast<double>(static_cast<int64_t>(Turns < 0.0 ? Turns - 0.5 : Turns + 0.5));
		X = X > 1.5707963267948966 ? 3.141592653589793 - X : X < -1.5707963267948966 ? -3.141592653589793 - X : X;
		const double S = X * X;
		return X * (1.0 + S * (-1.0 / 6.0 + S * (1.0 / 120.0 + S * (-1.0 / 5040.0 + S * (1.0 / 362880.0 + S * (-1.0 / 39916800.0 + S * (1.0 / 6227020800.0 + S * (-1.0 / 1307674368000.0))))))));
	}

	inline float Sin(float X) { return static_cast<float>(SinOf(static_cast<double>(X))); }
	inline float Cos(float X) { return static_cast<float>(SinOf(static_cast<double>(X) + 1.5707963267948966)); }

	inline double ArcTan(double X)
	{
		// Twice cut in half, so that what is left is small.
		double Times = 1.0;
		for (int I = 0; I < 3; ++I)
		{
			X = X / (1.0 + std::sqrt(1.0 + X * X));
			Times *= 2.0;
		}
		const double S = X * X;
		return Times * X * (1.0 + S * (-1.0 / 3.0 + S * (1.0 / 5.0 + S * (-1.0 / 7.0 + S * (1.0 / 9.0 + S * (-1.0 / 11.0 + S * (1.0 / 13.0)))))));
	}

	inline float Atan2(float Y, float X)
	{
		const double A = Y, B = X;
		if (A == 0.0 && B == 0.0)
		{
			return 0.f;
		}
		const double Up = A < 0.0 ? -A : A, Along = B < 0.0 ? -B : B;
		double Out = Up <= Along ? ArcTan(Up / Along) : 1.5707963267948966 - ArcTan(Along / Up);
		Out = B < 0.0 ? 3.141592653589793 - Out : Out;
		return static_cast<float>(A < 0.0 ? -Out : Out);
	}

	/** Base above 0. */
	inline float Pow(float Base, float Power)
	{
		if (Base <= 0.f)
		{
			return Power == 0.f ? 1.f : 0.f;
		}
		// Whole turns of the exponent are exact, and the rest is a series: log2 first, then back up.
		int Exponent = 0;
		double M = std::frexp(static_cast<double>(Base), &Exponent); // from a half to 1
		if (M < 0.7071067811865476)
		{
			M *= 2.0;
			--Exponent;
		}
		const double Z = (M - 1.0) / (M + 1.0), S = Z * Z;
		const double Ln = 2.0 * Z * (1.0 + S * (1.0 / 3.0 + S * (1.0 / 5.0 + S * (1.0 / 7.0 + S * (1.0 / 9.0 + S * (1.0 / 11.0 + S * (1.0 / 13.0 + S / 15.0))))))) + static_cast<double>(Exponent) * 0.6931471805599453;
		const double All = Ln * static_cast<double>(Power) * 1.4426950408889634;
		const double Whole = std::floor(All + 0.5);
		const double Rest = (All - Whole) * 0.6931471805599453;
		double Sum = 1.0, Term = 1.0;
		for (int I = 1; I < 14; ++I)
		{
			Term *= Rest / static_cast<double>(I);
			Sum += Term;
		}
		return static_cast<float>(std::ldexp(Sum, static_cast<int>(Whole)));
	}
}
