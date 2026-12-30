#include "Flight/Walls.h"

#include <cstring>

namespace fp
{
	uint64_t Walls::Key(int X, int Y, int Z)
	{
		return (static_cast<uint64_t>(X + 4096) << 32) | (static_cast<uint64_t>(Y + 4096) << 16) | static_cast<uint64_t>(Z + 4096);
	}

	bool Walls::Read(const uint8_t* Bytes, size_t Count)
	{
		Sides.clear();
		Cells.clear();
		uint32_t Many = 0;
		if (Count < 8 || std::memcmp(Bytes, "FPW1", 4) != 0)
		{
			return false;
		}
		std::memcpy(&Many, Bytes + 4, 4);
		if (Count != 8 + static_cast<size_t>(Many) * 36)
		{
			return false;
		}
		Sides.resize(Many);
		std::memcpy(Sides.data(), Bytes + 8, static_cast<size_t>(Many) * 36);
		for (int I = 0; I < static_cast<int>(Many); ++I)
		{
			const Side& S = Sides[I];
			int Low[3], High[3];
			const auto Range = [&](int Axis, float A, float B, float C) {
				Low[Axis] = static_cast<int>(std::floor(std::min({A, B, C}) / Cell));
				High[Axis] = static_cast<int>(std::floor(std::max({A, B, C}) / Cell));
			};
			Range(0, S[0].X, S[1].X, S[2].X);
			Range(1, S[0].Y, S[1].Y, S[2].Y);
			Range(2, S[0].Z, S[1].Z, S[2].Z);
			for (int X = Low[0]; X <= High[0]; ++X)
			{
				for (int Y = Low[1]; Y <= High[1]; ++Y)
				{
					for (int Z = Low[2]; Z <= High[2]; ++Z)
					{
						Cells[Key(X, Y, Z)].push_back(I);
					}
				}
			}
		}
		return true;
	}

	V3 Walls::Nearest(const Side& S, const V3& P)
	{
		const V3 Ab = S[1] - S[0], Ac = S[2] - S[0], Ap = P - S[0];
		const float D1 = Dot(Ab, Ap), D2 = Dot(Ac, Ap);
		if (D1 <= 0.f && D2 <= 0.f)
		{
			return S[0];
		}
		const V3 Bp = P - S[1];
		const float D3 = Dot(Ab, Bp), D4 = Dot(Ac, Bp);
		if (D3 >= 0.f && D4 <= D3)
		{
			return S[1];
		}
		const float Vc = D1 * D4 - D3 * D2;
		if (Vc <= 0.f && D1 >= 0.f && D3 <= 0.f)
		{
			return S[0] + Ab * (D1 / (D1 - D3));
		}
		const V3 Cp = P - S[2];
		const float D5 = Dot(Ab, Cp), D6 = Dot(Ac, Cp);
		if (D6 >= 0.f && D5 <= D6)
		{
			return S[2];
		}
		const float Vb = D5 * D2 - D1 * D6;
		if (Vb <= 0.f && D2 >= 0.f && D6 <= 0.f)
		{
			return S[0] + Ac * (D2 / (D2 - D6));
		}
		const float Va = D3 * D6 - D5 * D4;
		if (Va <= 0.f && D4 - D3 >= 0.f && D5 - D6 >= 0.f)
		{
			return S[1] + (S[2] - S[1]) * ((D4 - D3) / ((D4 - D3) + (D5 - D6)));
		}
		const float All = 1.f / (Va + Vb + Vc);
		return S[0] + Ab * (Vb * All) + Ac * (Vc * All);
	}

	template <typename F>
	void Walls::Around(const V3& At, float Radius, F&& Do) const
	{
		const auto Of = [](float A) { return static_cast<int>(std::floor(A / Cell)); };
		for (int X = Of(At.X - Radius); X <= Of(At.X + Radius); ++X)
		{
			for (int Y = Of(At.Y - Radius); Y <= Of(At.Y + Radius); ++Y)
			{
				for (int Z = Of(At.Z - Radius); Z <= Of(At.Z + Radius); ++Z)
				{
					const auto Found = Cells.find(Key(X, Y, Z));
					if (Found != Cells.end())
					{
						for (const int I : Found->second)
						{
							Do(Sides[I]);
						}
					}
				}
			}
		}
	}

	Walls::Touch Walls::Meet(const V3& At, float Radius) const
	{
		Touch Out;
		Around(At, Radius, [&](const Side& S) {
			const V3 Away = At - Nearest(S, At);
			const float Far = Away.Length();
			if (Far >= Radius || Radius - Far <= Out.Deep)
			{
				return;
			}
			const V3 Front = Cross(S[1] - S[0], S[2] - S[0]).Unit();
			// Even from a little way inside, the way out is through the front.
			const bool bBehind = Dot(Away, Front) < 0.f;
			Out.bHit = true;
			Out.Deep = bBehind ? Radius + Far : Radius - Far;
			Out.Out = Far < 1e-3f || bBehind ? Front : Away.Unit();
		});
		return Out;
	}

	float Walls::Room(const V3& At, float Far) const
	{
		float Out = Far;
		Around(At, Far, [&](const Side& S) { Out = std::min(Out, (At - Nearest(S, At)).Length()); });
		return Out;
	}
}
