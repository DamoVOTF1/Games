#include "Mission/Track.h"

namespace fp
{
	void Track::Build(const std::vector<Point>& Points)
	{
		Bits.clear();
		Corners.clear();
		if (Points.size() < 2)
		{
			return;
		}
		const int N = static_cast<int>(Points.size());
		const auto P = [&Points, N](int I) -> const Point& { return Points[static_cast<size_t>(Within(I, 0, N - 1))]; };
		float Gone = 0.f, Next = 0.f;
		V3 Was = Points[0].At;
		for (int I = 0; I + 1 < N; ++I)
		{
			Corners.push_back(Gone);
			const V3 A = P(I - 1).At, B = P(I).At, C = P(I + 1).At, D = P(I + 2).At;
			// Points are not evenly spaced, so each side pulls by how near it is, or the line would loop.
			const float L0 = std::max(1.f, std::sqrt((B - A).Length())), L1 = std::max(1.f, std::sqrt((C - B).Length())), L2 = std::max(1.f, std::sqrt((D - C).Length()));
			const V3 M1 = I == 0 ? C - B : ((B - A) * (1.f / L0) - (C - A) * (1.f / (L0 + L1)) + (C - B) * (1.f / L1)) * L1;
			const V3 M2 = I + 2 >= N ? C - B : ((C - B) * (1.f / L1) - (D - B) * (1.f / (L1 + L2)) + (D - C) * (1.f / L2)) * L1;
			const int Cuts = std::max(8, static_cast<int>((C - B).Length() / 2.f));
			for (int K = 0; K < Cuts; ++K)
			{
				const float F = static_cast<float>(K + 1) / static_cast<float>(Cuts), F2 = F * F, F3 = F2 * F;
				const V3 Now = B * (2.f * F3 - 3.f * F2 + 1.f) + M1 * (F3 - 2.f * F2 + F) + C * (3.f * F2 - 2.f * F3) + M2 * (F3 - F2);
				const float Long = (Now - Was).Length();
				while (Next <= Gone + Long)
				{
					const float T = Long > 1e-5f ? (Next - Gone) / Long : 0.f;
					Bits.push_back({Lerp(Was, Now, T), Lerp(P(I).Speed, P(I + 1).Speed, F)});
					Next += Step;
				}
				Gone += Long;
				Was = Now;
			}
		}
		Corners.push_back(Gone);
	}

	V3 Track::Spot(float Along) const
	{
		const float U = Along / Step;
		const int Last = static_cast<int>(Bits.size()) - 1;
		if (U <= 0.f)
		{
			return Bits[0].At + (Bits[1].At - Bits[0].At) * U;
		}
		const int I = std::min(Last - 1, static_cast<int>(U));
		const V3 A = Bits[static_cast<size_t>(I)].At, B = Bits[static_cast<size_t>(I + 1)].At;
		return A + (B - A) * (U - static_cast<float>(I));
	}

	Place Track::At(float Along) const
	{
		if (IsEmpty())
		{
			return Place();
		}
		const V3 Here = Spot(Along);
		const V3 Way = (Spot(Along + 12.f) - Spot(Along - 12.f)).Unit();
		const V3 Bend = (Spot(Along + 48.f) - Here).Unit() - (Here - Spot(Along - 48.f)).Unit();
		V3 Lean = Bend * 2.2f;
		if (Lean.Length() > 0.8f)
		{
			Lean = Lean.Unit() * 0.8f;
		}
		return Facing(Here, Way, V3{0.f, 0.f, 1.f} + Lean);
	}

	float Track::Speed(float Along) const
	{
		if (IsEmpty())
		{
			return 0.f;
		}
		const int I = static_cast<int>(Clamp(Along / Step, 0.f, static_cast<float>(Bits.size() - 1)));
		return Bits[static_cast<size_t>(I)].Speed;
	}

	float Track::Nearest(const V3& To, float Guess, float Far) const
	{
		if (IsEmpty())
		{
			return 0.f;
		}
		const int Last = static_cast<int>(Bits.size()) - 1;
		const int Low = Within(static_cast<int>((Guess - Far) / Step), 0, Last), High = Within(static_cast<int>((Guess + Far) / Step), 0, Last);
		int Best = std::min(Low, Last);
		float Close = 1e18f;
		for (int I = Low; I <= High; ++I)
		{
			const V3 Off = Bits[static_cast<size_t>(I)].At - To;
			if (const float D = Dot(Off, Off); D < Close)
			{
				Close = D;
				Best = I;
			}
		}
		const float Along = static_cast<float>(Best) * Step;
		return Along + Clamp(Dot(To - Spot(Along), At(Along).X), -Step, Step);
	}

	float Track::Corner(int Which) const
	{
		return Corners.empty() ? 0.f : Corners[static_cast<size_t>(Within(Which, 0, static_cast<int>(Corners.size()) - 1))];
	}
}
