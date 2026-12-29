#include "Track/Land.h"

#include <array>

namespace circuit
{
	namespace
	{
		constexpr int Row = 2 * Land::Across + 1;
		constexpr int Rows = 2 * Land::Deep + 1;

		/** How much each of the four nearest counts, for a curve with no corners in it, and how fast that changes. */
		std::array<float, 4> Weights(float T)
		{
			const float A = 1.f - T;
			return {A * A * A / 6.f, (3.f * T * T * T - 6.f * T * T + 4.f) / 6.f, (-3.f * T * T * T + 3.f * T * T + 3.f * T + 1.f) / 6.f, T * T * T / 6.f};
		}
		std::array<float, 4> Changes(float T)
		{
			const float A = 1.f - T;
			return {-A * A * 0.5f, 1.5f * T * T - 2.f * T, -1.5f * T * T + T + 0.5f, T * T * 0.5f};
		}

		float Outside(const V2& P, const std::vector<float>& R)
		{
			const float X = std::max({R[0] - P.X, P.X - R[2], 0.f});
			const float Y = std::max({R[1] - P.Y, P.Y - R[3], 0.f});
			return std::sqrt(X * X + Y * Y);
		}
	}

	Land::Land(const Tuning& Tune, const std::string& Area, const std::vector<RoadPoint>& Road)
	{
		std::vector<std::vector<float>> Hills;
		std::vector<std::vector<float>> Flats;
		for (int I = 1; Tune.Has(Area, "Hills", "Hill" + std::to_string(I)); ++I)
		{
			const std::vector<float> Five = Tune.Numbers(Area, "Hills", "Hill" + std::to_string(I));
			if (Five.size() == 5)
			{
				Hills.push_back(Five);
			}
		}
		for (int I = 1; Tune.Has(Area, "Hills", "Flat" + std::to_string(I)); ++I)
		{
			const std::vector<float> Five = Tune.Numbers(Area, "Hills", "Flat" + std::to_string(I));
			if (Five.size() == 5)
			{
				Flats.push_back(Five);
			}
		}
		// The sea is level, and so is the quay round it.
		for (int I = 1; Tune.Has(Area, "Water", "Pool" + std::to_string(I)); ++I)
		{
			const std::vector<float> Four = Tune.Numbers(Area, "Water", "Pool" + std::to_string(I));
			if (Four.size() == 4)
			{
				Flats.push_back({Four[0] - 1.8f, Four[1] - 1.8f, Four[2] + 1.8f, Four[3] + 1.8f, 0.f});
			}
		}
		bool bLevel = Hills.empty();
		for (const RoadPoint& P : Road)
		{
			bLevel = bLevel && std::fabs(P.High) < 0.01f && std::fabs(P.Bank) < 0.001f;
		}
		if (bLevel)
		{
			return;
		}

		Grid.resize(static_cast<size_t>(Row) * Rows);
		for (int J = 0; J < Rows; ++J)
		{
			for (int I = 0; I < Row; ++I)
			{
				const V2 P{static_cast<float>(I - Across), static_cast<float>(J - Deep)};
				// The hills all round, which have their way far from the road
				float Wild = 0.f;
				for (const std::vector<float>& H : Hills)
				{
					Wild += H[2] * std::exp(-0.5f * (Square((P.X - H[0]) / H[3]) + Square((P.Y - H[1]) / H[4])));
				}
				float Weight = 1.f / Square(Square(17.f));
				float Sum = Wild * Weight;
				const auto Pull = [&](float Away, float High, float Strength) {
					const float One = Strength / Square(Away * Away + 0.35f);
					Sum += High * One;
					Weight += One;
				};
				for (const RoadPoint& R : Road)
				{
					const V2 To = P - R.At;
					const float Far = To.Dot(To);
					if (Far > 80.f * 80.f)
					{
						continue;
					}
					const float D = To.Dot(R.Right);
					const float Reach = D < 0.f ? R.Left : R.Rightward;
					const float Away = std::max(0.f, std::sqrt(Far) - Reach);
					Pull(Away, R.High + R.Bank * Clamp(D, -R.Left, R.Rightward), 0.25f);
				}
				for (const std::vector<float>& F : Flats)
				{
					Pull(Outside(P, F), F[4], 1.f);
				}
				Grid[static_cast<size_t>(J) * Row + static_cast<size_t>(I)] = Sum / Weight;
			}
		}
	}

	void Land::Lower(const V2& P, float Most)
	{
		const int I = static_cast<int>(std::lround(P.X)) + Across;
		const int J = static_cast<int>(std::lround(P.Y)) + Deep;
		if (!Grid.empty() && I >= 0 && I < Row && J >= 0 && J < Rows)
		{
			float& Here = Grid[static_cast<size_t>(J) * Row + static_cast<size_t>(I)];
			Here = std::min(Here, Most);
		}
	}

	float Land::At(int X, int Y) const
	{
		return Grid[static_cast<size_t>(std::clamp(Y, 0, Rows - 1)) * Row + static_cast<size_t>(std::clamp(X, 0, Row - 1))];
	}

	float Land::Height(const V2& P) const
	{
		if (Grid.empty())
		{
			return 0.f;
		}
		const float X = P.X + static_cast<float>(Across);
		const float Y = P.Y + static_cast<float>(Deep);
		const int I = static_cast<int>(std::floor(X));
		const int J = static_cast<int>(std::floor(Y));
		const std::array<float, 4> A = Weights(X - std::floor(X));
		const std::array<float, 4> B = Weights(Y - std::floor(Y));
		float Sum = 0.f;
		for (int K = 0; K < 4; ++K)
		{
			for (int L = 0; L < 4; ++L)
			{
				Sum += At(I + L - 1, J + K - 1) * A[L] * B[K];
			}
		}
		return Sum;
	}

	V2 Land::Slope(const V2& P) const
	{
		if (Grid.empty())
		{
			return {};
		}
		const float X = P.X + static_cast<float>(Across);
		const float Y = P.Y + static_cast<float>(Deep);
		const int I = static_cast<int>(std::floor(X));
		const int J = static_cast<int>(std::floor(Y));
		const std::array<float, 4> A = Weights(X - std::floor(X));
		const std::array<float, 4> B = Weights(Y - std::floor(Y));
		const std::array<float, 4> Da = Changes(X - std::floor(X));
		const std::array<float, 4> Db = Changes(Y - std::floor(Y));
		V2 Sum;
		for (int K = 0; K < 4; ++K)
		{
			for (int L = 0; L < 4; ++L)
			{
				const float High = At(I + L - 1, J + K - 1);
				Sum.X += High * Da[L] * B[K];
				Sum.Y += High * A[L] * Db[K];
			}
		}
		return Sum;
	}

	float Land::Lowest(const V2& P, float Yaw, float HalfLong, float HalfWide) const
	{
		const V2 Along = Facing(Yaw);
		float Least = Height(P);
		for (const float X : {-1.f, 0.f, 1.f})
		{
			for (const float Y : {-1.f, 0.f, 1.f})
			{
				Least = std::min(Least, Height(P + Along * (X * HalfLong) + Along.Right() * (Y * HalfWide)));
			}
		}
		return Least;
	}
}
