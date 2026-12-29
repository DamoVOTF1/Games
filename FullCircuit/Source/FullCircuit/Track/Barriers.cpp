#include "Track/Barriers.h"

namespace circuit
{
	Barriers::Barriers(const Tuning& Tune, const std::string& Area, const Track& On) : Road(&On)
	{
		const char* const Names[] = {"Steel", "Tyres", "Concrete"};
		for (size_t K = 0; K < 3; ++K)
		{
			Gives[K] = Tune.Number("Race", "Barriers", std::string(Names[K]) + "Gives");
			Hards[K] = Tune.Number("Race", "Barriers", std::string(Names[K]) + "Hard");
		}
		From = Tune.Number("Race", "Barriers", "From");
		const bool bConcrete = Tune.Text(Area, "Scenery", "Wall") == "Wall_Concrete";

		const int N = On.Count();
		const float Step = On.Lap() / static_cast<float>(N);
		for (int K = 0; K < 2; ++K)
		{
			const float Side = K == 0 ? -1.f : 1.f;
			Dents[K].assign(static_cast<size_t>(N), 0.f);
			Room[K].assign(static_cast<size_t>(N), 0.f);
			for (int I = 0; I < N; ++I)
			{
				const float S = Step * static_cast<float>(I);
				while (Room[K][I] < 1.6f)
				{
					const Spot Beyond = On.Find(On.At(S, Side * (On.Wall(S, Side) + Room[K][I] + 0.75f)));
					if (std::fabs(Beyond.D) < On.Wall(Beyond.S, Beyond.D) - 0.05f)
					{
						break;
					}
					Room[K][I] += 0.2f;
				}
			}

			// Follows the wall in small steps, and then cuts that into pieces two metres long, give or take.
			std::vector<V2> Line;
			std::vector<float> Along;
			std::vector<float> Where;
			for (float S = 0.f; S < On.Lap(); S += 0.2f)
			{
				const V2 P = On.At(S, Side * On.Wall(S, Side));
				Along.push_back(Line.empty() ? 0.f : Along.back() + (P - Line.back()).Length());
				Line.push_back(P);
				Where.push_back(S);
			}
			const float Long = Along.back() + (Line.front() - Line.back()).Length();
			const int Many = static_cast<int>(std::lround(Long / 2.f));
			size_t At = 0;
			for (int I = 0; I < Many; ++I)
			{
				const float Far = Long * static_cast<float>(I) / static_cast<float>(Many);
				while (At + 1 < Along.size() && Along[At + 1] < Far)
				{
					++At;
				}
				const size_t Next = At + 1 < Line.size() ? At + 1 : 0;
				const float End = Next > 0 ? Along[Next] : Long;
				const float T = Clamp((Far - Along[At]) / std::max(1e-4f, End - Along[At]), 0.f, 1.f);
				Posts[K].push_back({Line[At] + (Line[Next] - Line[At]) * T, On.Way(Where[At]).Right() * Side, Where[At]});
			}
			First[K] = static_cast<int>(Pieces.size());
			for (int I = 0; I < Many; ++I)
			{
				const float S = Posts[K][static_cast<size_t>(I)].S;
				WallPiece One;
				const bool bOutside = On.Bend(S - 3.f) * Side < -0.022f && On.Bend(S + 3.f) * Side < -0.022f;
				const bool bRoom = Read(Room[K], S) > 0.7f;
				One.Kind = bOutside && bRoom ? WallKind::Tyres : bConcrete ? WallKind::Concrete : WallKind::Steel;
				One.Paint = I;
				Pieces.push_back(One);
				Shape(static_cast<int>(Pieces.size()) - 1);
			}
		}
		Changed.clear();
	}

	float Barriers::Read(const std::vector<float>& List, float S) const
	{
		const int N = static_cast<int>(List.size());
		const float At = S / Road->Lap() * static_cast<float>(N);
		const float Whole = std::floor(At);
		const int I = ((static_cast<int>(Whole) % N) + N) % N;
		return Mix(List[I], List[(I + 1) % N], At - Whole);
	}

	void Barriers::Shape(int Piece)
	{
		// Each piece runs from its own post to the next one, wherever the posts have been pushed to.
		const int K = Piece >= First[1] && First[1] > 0 ? 1 : 0;
		const int I = Piece - First[K];
		const std::vector<Post>& All = Posts[K];
		const Post& A = All[static_cast<size_t>(I)];
		const Post& B = All[static_cast<size_t>(I + 1) % All.size()];
		const float DentA = Read(Dents[K], A.S);
		const float DentB = Read(Dents[K], B.S);
		const V2 P = A.At + A.Out * DentA;
		const V2 Q = B.At + B.Out * DentB;
		WallPiece& One = Pieces[static_cast<size_t>(Piece)];
		One.At = (P + Q) * 0.5f;
		One.Long = (Q - P).Length();
		// The models have the track on their left, so the ones on the left of the track go the other way round.
		One.Yaw = std::atan2((Q - P).Y, (Q - P).X) + (K == 0 ? Pi : 0.f);
		const float FromHigh = Road->High(P, A.S);
		const float ToHigh = Road->High(Q, B.S);
		One.High = (FromHigh + ToHigh) * 0.5f;
		One.Climb = std::atan2(ToHigh - FromHigh, std::max(0.1f, One.Long)) * (K == 0 ? -1.f : 1.f);
		One.Long /= std::cos(One.Climb);
		One.Bent = std::max(DentA, DentB);
	}

	WallKind Barriers::KindAt(float S, float Side) const
	{
		const int K = Side < 0.f ? 0 : 1;
		const std::vector<Post>& All = Posts[K];
		// They are in order, and nearly evenly spread.
		size_t I = static_cast<size_t>(Clamp(S / Road->Lap(), 0.f, 0.9999f) * static_cast<float>(All.size()));
		while (I > 0 && All[I].S > S)
		{
			--I;
		}
		while (I + 1 < All.size() && All[I + 1].S <= S)
		{
			++I;
		}
		return Pieces[static_cast<size_t>(First[K]) + I].Kind;
	}

	float Barriers::Hit(float S, float Side, float Speed, float Heavy)
	{
		if (Speed <= From)
		{
			return 0.f;
		}
		const int K = Side < 0.f ? 0 : 1;
		const WallKind Kind = KindAt(S, Side);
		const float Most = std::min(Gives[static_cast<size_t>(Kind)], Read(Room[K], S));
		// Twice the speed has four times the energy to get rid of.
		const float Force = Heavy * Square((Speed - From) / 10.f);
		const float Before = Read(Dents[K], S);
		const float Push = (Most - Before) * (1.f - std::exp(-1.5f * Force));
		const float Wide = 0.9f + 1.1f * std::min(1.f, Force);
		const int N = static_cast<int>(Dents[K].size());
		const float Step = Road->Lap() / static_cast<float>(N);
		const int Middle = static_cast<int>(S / Step);
		const int Reach = static_cast<int>(Wide * 3.f / Step);
		for (int J = -Reach; J <= Reach; ++J)
		{
			float& Dent = Dents[K][static_cast<size_t>(((Middle + J) % N + N) % N)];
			Dent = std::min(Most, Dent + std::max(0.f, Push) * std::exp(-0.5f * Square(static_cast<float>(J) * Step / Wide)));
		}
		const std::vector<Post>& All = Posts[K];
		for (size_t I = 0; I < All.size(); ++I)
		{
			const float Next = I + 1 < All.size() ? All[I + 1].S : Road->Lap();
			float Away = (All[I].S + Next) * 0.5f - S;
			Away -= Road->Lap() * std::round(Away / Road->Lap());
			if (std::fabs(Away) < Wide * 3.f + 1.2f)
			{
				const int Piece = First[K] + static_cast<int>(I);
				WallPiece& One = Pieces[static_cast<size_t>(Piece)];
				One.Scar = std::min(1.f, One.Scar + std::min(1.f, 0.25f + Force) * std::exp(-0.5f * Square(Away / 1.1f)));
				Shape(Piece);
				Changed.push_back(Piece);
			}
		}
		return Read(Dents[K], S) - Before;
	}
}
