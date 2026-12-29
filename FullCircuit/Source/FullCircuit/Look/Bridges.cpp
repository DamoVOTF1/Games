#include "Look/Bridges.h"

#include <algorithm>
#include <cmath>

namespace circuit
{
	namespace
	{
		constexpr float Clear = 0.02f; // so that the ground doesn't show through where the ends lie on it
		constexpr float Thick = 0.75f; // from the road to the bottom of the beams
		const V3 Asphalt{0.330f, 0.330f, 0.340f};
		const V3 White{0.93f, 0.93f, 0.91f};
		const V3 Concrete{0.66f, 0.65f, 0.62f};
		const V3 Shade{0.44f, 0.43f, 0.42f};

		V3 Shaded(const V3& C, float By) { return {C.X * By, C.Y * By, C.Z * By}; }

		class Builder
		{
		public:
			Builder(const Track& On_, std::vector<Slab>& Out_) : On(On_), Out(Out_) {}

			/** A place on the bridge, and this much below or above the road. */
			V3 At(float S, float D, float Up) const
			{
				const float Round = S < 0.f ? S + On.Lap() : S >= On.Lap() ? S - On.Lap() : S;
				// Not so far to the inside of a bend that it comes out on the other side of it
				const float Bend = On.Bend(Round);
				const float Most = std::fabs(Bend) > 0.001f && Bend * D > 0.f ? 0.85f / std::fabs(Bend) : 1000.f;
				const V2 P = On.At(Round, Clamp(D, -Most, Most));
				return {P.X, P.Y, On.High(P, Round) + Clear + Up};
			}
			/** A strip along the top, from one side to the other. */
			void Along(float From, float To, float D0, float D1, float Up, const V3& Colour, float Rough = 0.9f)
			{
				Out.push_back({{At(From, D0, Up), At(To, D0, Up), At(To, D1, Up), At(From, D1, Up)}, Colour, Rough});
			}
			/** A strip along the side, facing away from the middle. */
			void Side(float From, float To, float D, float High, float Low, const V3& Colour)
			{
				if (D > 0.f)
				{
					Out.push_back({{At(From, D, High), At(To, D, High), At(To, D, Low), At(From, D, Low)}, Colour, 0.9f});
				}
				else
				{
					Out.push_back({{At(To, D, High), At(From, D, High), At(From, D, Low), At(To, D, Low)}, Colour, 0.9f});
				}
			}
			void Box(const V2& Middle, const V2& Way, float Long, float Wide, float Low, float High, const V3& Colour)
			{
				const V2 A = Way * (Long * 0.5f);
				const V2 B = Way.Right() * (Wide * 0.5f);
				const V2 C[4] = {Middle - A - B, Middle + A - B, Middle + A + B, Middle - A + B};
				for (int I = 0; I < 4; ++I)
				{
					const V2& P = C[I];
					const V2& Q = C[(I + 1) % 4];
					Out.push_back({{V3{Q.X, Q.Y, High}, V3{P.X, P.Y, High}, V3{P.X, P.Y, Low}, V3{Q.X, Q.Y, Low}}, Colour, 0.9f});
				}
				Out.push_back({{V3{C[0].X, C[0].Y, High}, V3{C[1].X, C[1].Y, High}, V3{C[2].X, C[2].Y, High}, V3{C[3].X, C[3].Y, High}}, Colour, 0.9f});
			}

		private:
			const Track& On;
			std::vector<Slab>& Out;
		};
	}

	std::vector<Slab> BuildBridges(const Track& On, const V3& Paint)
	{
		std::vector<Slab> Out;
		Builder Make(On, Out);
		const float Half = On.Half();
		const float Edge = Half + 1.45f;
		for (const Deck& One : On.Decks())
		{
			const int Many = std::max(4, static_cast<int>(std::ceil((One.To - One.From) / 1.2f)));
			const float Step = (One.To - One.From) / static_cast<float>(Many);
			for (int I = 0; I < Many; ++I)
			{
				const float A = One.From + Step * static_cast<float>(I);
				const float B = A + Step;
				// Across the road in a few pieces, because it can bend and lean
				constexpr int Across = 6;
				for (int K = 0; K < Across; ++K)
				{
					const auto Of = [Half](int J) { return Mix(-Half, Half, static_cast<float>(J) / static_cast<float>(Across)); };
					Make.Along(A, B, Of(K), Of(K + 1), 0.f, Shaded(Asphalt, 0.97f + 0.05f * static_cast<float>((I * 7 + K * 3) % 4) / 3.f), 0.86f);
				}
				for (const float S : {-1.f, 1.f})
				{
					Make.Along(A, B, S > 0.f ? Half - 0.16f : -Half, S > 0.f ? Half : -Half + 0.16f, 0.008f, White, 0.6f);
					Make.Along(A, B, S > 0.f ? Half : -Edge, S > 0.f ? Edge : -Half, 0.f, Concrete);
					Make.Side(A, B, Edge * S, 0.f, -0.28f, Paint);
					Make.Side(A, B, Edge * S, -0.28f, -Thick, Concrete);
				}
				Out.push_back({{Make.At(A, Edge, -Thick), Make.At(B, Edge, -Thick), Make.At(B, -Edge, -Thick), Make.At(A, -Edge, -Thick)}, Shade, 0.95f});
			}
			// Where one part of the deck meets the next
			for (const float At : {One.From + Deck::Lap, One.To - Deck::Lap})
			{
				Make.Along(At - 0.12f, At + 0.12f, -Half, Half, 0.010f, {0.10f, 0.10f, 0.11f});
			}

			// ---- Columns each side of the road below, and a beam across the top of them
			const float Lap = On.Lap();
			const auto Round = [Lap](float S) { return S < 0.f ? S + Lap : S >= Lap ? S - Lap : S; };
			const V2 Way = On.Way(Round(One.Over));
			for (const float S : {-1.f, 1.f})
			{
				// As close as it can be to the wall of the road below
				const float Out_ = On.Wall(One.Below, S) + 1.5f;
				const V2 Line = On.At(One.Below, Out_ * S);
				const V2 BelowWay = On.Way(One.Below);
				for (const float T : {-0.72f, 0.f, 0.72f})
				{
					// Along the road below until it is this far across the one on top
					const V2 Origin = On.Middle(Round(One.Over));
					const float Slant = BelowWay.Dot(Way.Right());
					const float Need = (Edge * T - (Line - Origin).Dot(Way.Right())) / (std::fabs(Slant) < 0.2f ? 0.2f : Slant);
					const V2 Foot = Line + BelowWay * Need;
					const Spot There = On.Find(Foot, Round(One.Over));
					const float Top = On.High(Foot, There.S) - Thick + 0.05f;
					const float Low = On.Hills().Height(Foot) - 0.6f;
					if (Top - Low > 1.2f)
					{
						Make.Box(Foot, BelowWay, 0.95f, 0.75f, Low, Top - 0.45f, Concrete);
						Make.Box(Foot, BelowWay, 1.9f, 1.05f, Top - 0.55f, Top, Shade);
					}
				}
			}

			// ---- The walls at each end that hold the bank back
			for (const float End : {-1.f, 1.f})
			{
				const float S = End < 0.f ? One.From + Deck::Lap - 0.4f : One.To - Deck::Lap + 0.4f;
				const float Deep = 9.f;
				for (int K = 0; K < 8; ++K)
				{
					const float D0 = Mix(-Edge - 1.6f, Edge + 1.6f, static_cast<float>(K) / 8.f);
					const float D1 = Mix(-Edge - 1.6f, Edge + 1.6f, static_cast<float>(K + 1) / 8.f);
					const V3 P = Make.At(S, D0, -0.05f);
					const V3 Q = Make.At(S, D1, -0.05f);
					const V3 A = End < 0.f ? Q : P;
					const V3 B = End < 0.f ? P : Q;
					Out.push_back({{A, B, V3{B.X, B.Y, B.Z - Deep}, V3{A.X, A.Y, A.Z - Deep}}, K % 2 ? Concrete : Shaded(Concrete, 0.95f), 0.95f});
				}
			}
		}
		return Out;
	}
}
