#include "Track/Track.h"

#include <algorithm>
#include <limits>

namespace circuit
{
	namespace
	{
		/** Rounds off a list that goes round in a circle. Wide is in entries. */
		template <typename T>
		std::vector<T> Blur(const std::vector<T>& From, float Wide)
		{
			const int N = static_cast<int>(From.size());
			const int Reach = std::max(1, static_cast<int>(std::ceil(Wide * 2.5f)));
			std::vector<float> Weights;
			float Sum = 0.f;
			for (int K = -Reach; K <= Reach; ++K)
			{
				Weights.push_back(std::exp(-0.5f * Square(static_cast<float>(K) / Wide)));
				Sum += Weights.back();
			}
			std::vector<T> Out(From.size());
			for (int I = 0; I < N; ++I)
			{
				T Total{};
				for (int K = -Reach; K <= Reach; ++K)
				{
					Total = Total + From[((I + K) % N + N) % N] * (Weights[K + Reach] / Sum);
				}
				Out[I] = Total;
			}
			return Out;
		}

		/** The same shape with points the same distance apart. */
		std::vector<V2> Even(const std::vector<V2>& From, float Step, float& Length, float& Spacing)
		{
			const int N = static_cast<int>(From.size());
			std::vector<float> Along(N + 1, 0.f);
			for (int I = 0; I < N; ++I)
			{
				Along[I + 1] = Along[I] + (From[(I + 1) % N] - From[I]).Length();
			}
			Length = Along[N];
			const int Count = static_cast<int>(std::lround(Length / Step));
			Spacing = Length / static_cast<float>(Count);
			std::vector<V2> Out;
			int At = 0;
			for (int I = 0; I < Count; ++I)
			{
				const float S = Spacing * static_cast<float>(I);
				while (At + 1 < N && Along[At + 1] < S)
				{
					++At;
				}
				const float Piece = std::max(1e-6f, Along[At + 1] - Along[At]);
				const float T = Clamp((S - Along[At]) / Piece, 0.f, 1.f);
				Out.push_back(From[At] * (1.f - T) + From[(At + 1) % N] * T);
			}
			return Out;
		}
	}

	Track::Track(const Tuning& Tune, const std::string& Area)
	{
		Called = Tune.Text(Area, "Track", "Name");
		HalfWidth = Tune.Number(Area, "Track", "Width") * 0.5f;
		bPaved = Tune.Text(Area, "Track", "RunOff") == "Paved";
		Races = Tune.Text(Area, "Track", "Class");
		GridGap = std::max(2.f, Tune.Number(Area, "Track", "GridGap"));
		const char* const Kinds[] = {"Dust", "SandDust", "Lumps", "SandLumps"};
		for (int I = 0; I < 4; ++I)
		{
			const std::vector<float> C = Tune.Has(Area, "Dirt", Kinds[I]) ? Tune.Numbers(Area, "Dirt", Kinds[I]) : std::vector<float>();
			if (C.size() == 3)
			{
				Loose[I] = {C[0] / 255.f, C[1] / 255.f, C[2] / 255.f};
			}
		}
		std::vector<V2> Corners;
		std::vector<float> Radii;
		std::vector<float> Highs;
		for (int I = 1; Tune.Has(Area, "Layout", "Corner" + std::to_string(I)); ++I)
		{
			const std::vector<float> Three = Tune.Numbers(Area, "Layout", "Corner" + std::to_string(I));
			if (Three.size() == 3 || Three.size() == 4)
			{
				Highs.push_back(Three.size() == 4 ? Three[3] : 0.f);
				Corners.push_back({Three[0], Three[1]});
				Radii.push_back(Three[2]);
			}
		}
		if (Corners.size() < 3)
		{
			// Something to drive round, so that a mistake in the file can be seen rather than crash.
			Corners = {{-60.f, -30.f}, {60.f, -30.f}, {60.f, 30.f}, {-60.f, 30.f}};
			Radii = {20.f, 20.f, 20.f, 20.f};
			Highs = {0.f, 0.f, 0.f, 0.f};
		}
		Lay(Corners, Radii);
		Climb_(Tune, Area, Corners, Highs);
		PutUpWalls(Tune, Area);
		PutInPits(Tune, Area);
		FindLine();
		Raise(Tune, Area);
	}

	void Track::Climb_(const Tuning& Tune, const std::string& Area, const std::vector<V2>& Corners, const std::vector<float>& Highs)
	{
		// Each corner is as high as it says, and it is level past the pits. In between it climbs or falls steadily.
		const int N = Count();
		const bool bPits = Tune.Has(Area, "Pits", "Side");
		const float Opens = bPits ? Tune.Number(Area, "Pits", "Opens") : 0.f;
		const float Closes = bPits ? Tune.Number(Area, "Pits", "Closes") : 0.f;
		std::vector<std::pair<float, float>> Marks_;
		for (size_t I = 0; I < Corners.size(); ++I)
		{
			Marks_.push_back({Find(Corners[I]).S, Highs[I]});
		}
		if (bPits)
		{
			Marks_.push_back({Length + Opens + 2.f, 0.f});
			Marks_.push_back({Closes - 2.f, 0.f});
		}
		std::sort(Marks_.begin(), Marks_.end());
		Heights.assign(N, 0.f);
		for (int I = 0; I < N; ++I)
		{
			const float S = Spacing * static_cast<float>(I);
			size_t Next = 0;
			while (Next < Marks_.size() && Marks_[Next].first <= S)
			{
				++Next;
			}
			const std::pair<float, float>& B = Marks_[Next % Marks_.size()];
			const std::pair<float, float>& A = Marks_[(Next + Marks_.size() - 1) % Marks_.size()];
			const float From = Next == 0 ? A.first - Length : A.first;
			const float To = Next == Marks_.size() ? B.first + Length : B.first;
			Heights[I] = Mix(A.second, B.second, Clamp((S - From) / std::max(0.1f, To - From), 0.f, 1.f));
		}
		Heights = Blur(Heights, 8.f / Spacing);

		// ---- Where it goes over itself: two parts of it in the same place, a long way from each other along the road
		for (int I = 0; I < N; ++I)
		{
			for (int J = I + static_cast<int>(40.f / Spacing); J < N && N - (J - I) > static_cast<int>(40.f / Spacing); ++J)
			{
				const V2 A = Middles[I];
				const V2 B = Middles[Index(I + 1)];
				const V2 C = Middles[J];
				const V2 D = Middles[Index(J + 1)];
				if ((A - C).Dot(A - C) > 4.f || (B - A).Cross(C - A) * (B - A).Cross(D - A) > 0.f || (D - C).Cross(A - C) * (D - C).Cross(B - C) > 0.f)
				{
					continue;
				}
				const int Up = Heights[I] > Heights[J] ? I : J;
				const int Down = Up == I ? J : I;
				Deck One;
				One.Over = Spacing * static_cast<float>(Up);
				One.Below = Spacing * static_cast<float>(Down);
				One.Clear = Heights[Up] - Heights[Down];
				// In the air for as long as it is over the road below and what is beside it
				const auto Reach = [&](int Way_) {
					int K = 0;
					float Least = 0.f;
					while (K < static_cast<int>(40.f / Spacing) && Least < HalfWidth + 7.5f)
					{
						K += 1;
						Least = 1000.f;
						for (int L = -40; L <= 40; ++L)
						{
							Least = std::min(Least, (Middles[Index(Up + K * Way_)] - Middles[Index(Down + L)]).Length());
						}
					}
					return static_cast<float>(K) * Spacing + Deck::Lap;
				};
				One.From = One.Over - Reach(-1);
				One.To = One.Over + Reach(1);
				Bridges.push_back(One);
			}
		}

		// ---- It leans into the bends, or out of the ones that are listed, and not at all where there are pits to get to or on a bridge.
		const float Most = Tune.Has(Area, "Track", "Banking") ? Tune.Number(Area, "Track", "Banking") : 0.f;
		std::vector<float> Share(N, 1.f);
		if (Tune.Has(Area, "Track", "LeansOut"))
		{
			for (const float Which : Tune.Numbers(Area, "Track", "LeansOut"))
			{
				const size_t Corner = static_cast<size_t>(std::max(1.f, Which)) - 1;
				if (Corner < Corners.size())
				{
					const float There = Find(Corners[Corner]).S;
					for (int I = 0; I < N; ++I)
					{
						float Away = std::fabs(Spacing * static_cast<float>(I) - There);
						Away = std::min(Away, Length - Away);
						Share[I] = Mix(-0.75f, Share[I], Smooth(14.f, 22.f, Away));
					}
				}
			}
		}
		Banks.assign(N, 0.f);
		for (int I = 0; I < N; ++I)
		{
			const float S = Spacing * static_cast<float>(I);
			const float Along = FromLine(S);
			float Lets = bPits ? Smooth(Opens - 6.f, Opens - 22.f, Along) + Smooth(Closes + 6.f, Closes + 22.f, Along) : 1.f;
			for (const Deck& One : Bridges)
			{
				Lets *= Smooth(10.f, 18.f, std::fabs(S - One.Over)) * Smooth(8.f, 14.f, std::fabs(S - One.Below));
			}
			Banks[I] = -Clamp(Bends[I] / 0.07f, -1.f, 1.f) * Most * Share[I] * Clamp(Lets, 0.f, 1.f);
		}
		Banks = Blur(Banks, 7.f / Spacing);
	}

	const Deck* Track::DeckAt(float S, bool bInTheAir) const
	{
		const float Inside = bInTheAir ? Deck::Lap : 0.f;
		for (const Deck& One : Bridges)
		{
			float There = S;
			There = There < One.From - 1.f && There + Length <= One.To ? There + Length : There > One.To + 1.f && There - Length >= One.From ? There - Length : There;
			if (There > One.From + Inside && There < One.To - Inside)
			{
				return &One;
			}
		}
		return nullptr;
	}

	bool Track::IsUnder(const V2& P, float S) const
	{
		if (Bridges.empty() || DeckAt(S))
		{
			return false;
		}
		for (const Deck& One : Bridges)
		{
			float Along = std::fabs(S - One.Below);
			Along = std::min(Along, Length - Along);
			// On the bit of road that goes under it, and not further along the same line
			if (Along < 14.f)
			{
				const V2 Away = P - Middle(One.Over);
				const V2 Way_ = Way(One.Over);
				if (std::fabs(Away.Dot(Way_.Right())) < HalfWidth + 1.4f && std::fabs(Away.Dot(Way_)) < 14.f)
				{
					return true;
				}
			}
		}
		return false;
	}

	float Track::High(const V2& P, float S) const
	{
		if (DeckAt(S))
		{
			const Spot There = Find(P, S);
			if (const Deck* One = DeckAt(There.S))
			{
				const auto Road = [this, &There](float At_) { return Read(Heights, At_) + Read(Banks, At_) * There.D; };
				const bool bStart = There.S < One->Over;
				const float In = bStart ? There.S - One->From : One->To - There.S;
				constexpr float Lies = 2.f;
				if (In < Lies)
				{
					// Its ends lie on the ground.
					return Ground_.Height(P) + 0.01f * Clamp(In, 0.f, Lies);
				}
				if (In >= 11.f)
				{
					return Road(There.S);
				}
				// The ground isn't quite as high as the road was meant to be, so it starts from there and gets it right on the way.
				const float Edge = bStart ? One->From + Lies : One->To - Lies;
				const float Off = Ground_.Height(At(Edge, There.D)) + 0.01f * Lies - Road(Edge);
				return Road(There.S) + Off * (1.f - Smooth(Lies, 11.f, In));
			}
		}
		return Ground_.Height(P);
	}

	V2 Track::SlopeOf(const V2& P, float S) const
	{
		if (!DeckAt(S))
		{
			return Ground_.Slope(P);
		}
		constexpr float Step_ = 0.4f;
		return {(High(P + V2{Step_, 0.f}, S) - High(P - V2{Step_, 0.f}, S)) / (2.f * Step_), (High(P + V2{0.f, Step_}, S) - High(P - V2{0.f, Step_}, S)) / (2.f * Step_)};
	}

	void Track::Raise(const Tuning& Tune, const std::string& Area)
	{
		const int N = Count();
		std::vector<RoadPoint> Road;
		for (int I = 0; I < N; I += 3)
		{
			// The ground goes where the road does, but for the bridges, where it follows the road below.
			if (!DeckAt(Spacing * static_cast<float>(I), true))
			{
				Road.push_back({Middles[I], Ways[I].Right(), Walls[0][I] + 0.9f, Walls[1][I] + 0.9f, Heights[I], Banks[I]});
			}
		}
		Ground_ = Land(Tune, Area, Road);
		// Where a bridge has left the ground, there is no ground left to come up through it.
		for (const Deck& One : Bridges)
		{
			constexpr float Often = 0.3f;
			for (float S = One.From + Deck::Lap + 0.8f; S < One.To - Deck::Lap - 0.8f; S += Often)
			{
				const float There = S < 0.f ? S + Length : S >= Length ? S - Length : S;
				const float In = std::min(S - One.From, One.To - S) - Deck::Lap;
				for (float D = -HalfWidth - 2.4f; D <= HalfWidth + 2.4f; D += Often)
				{
					Ground_.Lower(At(There, D), Read(Heights, There) + Read(Banks, There) * D - 0.2f - 0.8f * std::min(In, 2.2f));
				}
			}
		}

		std::vector<float> High_(N);
		for (int I = 0; I < N; ++I)
		{
			const float S = Spacing * static_cast<float>(I);
			High_[I] = High(At(S, Best[I]), S);
		}
		for (int I = 0; I < N; ++I)
		{
			const float There = Spacing * static_cast<float>(I);
			Climbs.push_back((High_[Index(I + 2)] - High_[Index(I - 2)]) / (4.f * Spacing));
			Leans.push_back((High(At(There, Best[I] - 1.f), There) - High(At(There, Best[I] + 1.f), There)) * 0.5f * Sign(BestBend[I]));
			Dips.push_back((High_[Index(I + 6)] - 2.f * High_[I] + High_[Index(I - 6)]) / Square(6.f * Spacing));
		}
	}

	void Track::Lay(const std::vector<V2>& Corners, const std::vector<float>& Radii)
	{
		// Straight lines between the corners, with each corner rounded off by a part of a circle.
		const int N = static_cast<int>(Corners.size());
		std::vector<V2> Rough;
		for (int I = 0; I < N; ++I)
		{
			const V2 Here = Corners[I];
			const V2 In = (Here - Corners[(I + N - 1) % N]).Unit();
			const V2 Out = (Corners[(I + 1) % N] - Here).Unit();
			const float Turn = std::atan2(In.Cross(Out), In.Dot(Out));
			const float Back = Radii[I] * std::tan(std::fabs(Turn) * 0.5f);
			const V2 From = Here - In * Back;
			const V2 Centre = From + In.Right() * (Radii[I] * Sign(Turn));
			const int Pieces = std::max(2, static_cast<int>(std::fabs(Turn) * Radii[I] / 0.4f));
			for (int K = 0; K <= Pieces; ++K)
			{
				const float A = Turn * static_cast<float>(K) / static_cast<float>(Pieces);
				const V2 Arm = From - Centre;
				Rough.push_back(Centre + V2{Arm.X * std::cos(A) - Arm.Y * std::sin(A), Arm.X * std::sin(A) + Arm.Y * std::cos(A)});
			}
		}
		// The start line is half way along the first straight, which is from the last corner to the first.
		const V2 Start = (Rough.back() + Rough.front()) * 0.5f;
		Rough.insert(Rough.begin(), Start);

		// Then softened, so that nobody has to turn the wheel all at once.
		Middles = Even(Rough, Step, Length, Spacing);
		Middles = Even(Blur(Middles, 5.f), Step, Length, Spacing);
		const int Count_ = Count();
		for (int I = 0; I < Count_; ++I)
		{
			Ways.push_back((Middles[(I + 1) % Count_] - Middles[(I + Count_ - 1) % Count_]).Unit());
		}
		for (int I = 0; I < Count_; ++I)
		{
			const V2 A = Ways[(I + Count_ - 1) % Count_];
			const V2 B = Ways[(I + 1) % Count_];
			Bends.push_back(std::atan2(A.Cross(B), A.Dot(B)) / (2.f * Spacing));
		}
		Bends = Blur(Bends, 2.f);
	}

	void Track::PutUpWalls(const Tuning& Tune, const std::string& Area)
	{
		const int N = Count();
		const float Usual = Tune.Number(Area, "Track", "RunOffWidth");
		const float Outside = Tune.Number(Area, "Track", "RunOffOutside");
		// How hard a corner is over the last few metres and the next few.
		const std::vector<float> Soft = Blur(Bends, 10.f / Spacing);
		for (int Side = 0; Side < 2; ++Side)
		{
			const float Which = Side == 0 ? -1.f : 1.f;
			std::vector<float>& Wall_ = Walls[Side];
			Wall_.assign(N, 0.f);
			Kerbs[Side].assign(N, 0.f);
			Gravel[Side].assign(N, 0.f);
			for (int I = 0; I < N; ++I)
			{
				// Bending away from this side makes it the outside, where people go off.
				const float Away = -Soft[I] * Which;
				Wall_[I] = HalfWidth + Usual + Outside * Smooth(0.010f, 0.045f, Away);
				if (!bPaved)
				{
					Gravel[Side][I] = Smooth(0.018f, 0.024f, Away);
				}
				// Kerbs go on the inside of a corner, and on the outside where people run wide coming out.
				const float Inside = Bends[I] * Which;
				const float Before = -Bends[Index(I - static_cast<int>(9.f / Spacing))] * Which;
				Kerbs[Side][I] = std::max(Smooth(0.012f, 0.020f, Inside), Smooth(0.022f, 0.032f, Before) * Smooth(0.02f, 0.f, std::fabs(Inside) - 0.03f));
				// The wall on the inside must not get to the middle of the circle.
				if (Bends[I] * Which > 0.f)
				{
					Wall_[I] = std::min(Wall_[I], std::max(HalfWidth + 1.0f, 0.80f / (Bends[I] * Which)));
				}
			}
			// Leave room for the other parts of the track, which want their own walls. A bridge has nobody beside it.
			std::vector<char> Air(N, 0);
			for (int I = 0; I < N; ++I)
			{
				Air[I] = DeckAt(Spacing * static_cast<float>(I)) ? 1 : 0;
				if (Air[I])
				{
					Wall_[I] = HalfWidth + 1.0f;
					Kerbs[Side][I] = 0.f;
					Gravel[Side][I] = 0.f;
				}
			}
			for (int I = 0; I < N; ++I)
			{
				for (int J = 0; J < N && !Air[I]; J += 2)
				{
					if (Air[J])
					{
						continue;
					}
					const int Apart = std::min(std::abs(I - J), N - std::abs(I - J));
					if (static_cast<float>(Apart) * Spacing < 32.f)
					{
						continue;
					}
					const V2 To = Middles[J] - Middles[I];
					const float Far = To.Length();
					if (Far < 40.f && To.Dot(Ways[I].Right()) * Which > Far * 0.35f)
					{
						Wall_[I] = std::min(Wall_[I], std::max(HalfWidth + 1.0f, Far * 0.5f - 0.35f));
					}
				}
			}
			std::vector<float> Least = Wall_;
			const int Reach = static_cast<int>(2.5f / Spacing);
			for (int I = 0; I < N; ++I)
			{
				for (int K = -Reach; K <= Reach; ++K)
				{
					Least[I] = std::min(Least[I], Wall_[Index(I + K)]);
				}
			}
			Wall_ = Blur(Least, 1.6f / Spacing);
			Kerbs[Side] = Blur(Kerbs[Side], 1.f);
		}
	}

	void Track::PutInPits(const Tuning& Tune, const std::string& Area)
	{
		if (!Tune.Has(Area, "Pits", "Side"))
		{
			return;
		}
		const auto Number = [&](const char* Key) { return Tune.Number(Area, "Pits", Key); };
		Lane.bThere = true;
		Lane.Side = Sign(Number("Side"));
		Lane.Opens = Number("Opens");
		Lane.Closes = Number("Closes");
		const float Gap = Number("Gap");
		Lane.WallFrom = Lane.Opens + Gap;
		Lane.WallTo = Lane.Closes - Gap;
		Lane.WallNear = HalfWidth + 0.85f;
		Lane.WallFar = Lane.WallNear + 0.36f;
		const float Wide = Number("Lane");
		const float Deep = Number("Boxes");
		Lane.Lane = Lane.WallFar + Wide * 0.5f;
		Lane.Boxes = Lane.WallFar + Wide + Deep * 0.5f;
		Lane.Outer = Lane.WallFar + Wide + Deep;
		Lane.Limit = Number("Limit") / 3.6f;
		Lane.BoxApart = Number("BoxApart");
		// In the middle of the lane, along it
		Lane.BoxFrom = (Lane.WallFrom + Lane.WallTo - Lane.BoxApart * static_cast<float>(PitLane::Many - 1)) * 0.5f;

		std::vector<float>& Wall_ = Walls[Lane.Side < 0.f ? 0 : 1];
		std::vector<float>& Kerb_ = Kerbs[Lane.Side < 0.f ? 0 : 1];
		std::vector<float>& Gravel_ = Gravel[Lane.Side < 0.f ? 0 : 1];
		for (int I = 0; I < Count(); ++I)
		{
			const float At = FromLine(Spacing * static_cast<float>(I));
			const float Share = Smooth(Lane.Opens, Lane.WallFrom - 1.f, At) * Smooth(Lane.Closes, Lane.WallTo + 1.f, At);
			if (Share > 0.f)
			{
				Wall_[I] = Mix(Wall_[I], Lane.Outer, Share);
				Kerb_[I] = 0.f;
				Gravel_[I] = 0.f;
			}
		}
	}

	bool Track::InPits(const Spot& At) const
	{
		const float Along = FromLine(At.S);
		return Lane.bThere && Along > Lane.Opens && Along < Lane.Closes && At.D * Lane.Side > Lane.WallNear;
	}

	Spot Track::PitBox(int Which) const
	{
		const float Along = Lane.BoxFrom + Lane.BoxApart * static_cast<float>(Which % PitLane::Many);
		return {Along < 0.f ? Along + Length : Along, Lane.Boxes * Lane.Side};
	}

	void Track::FindLine()
	{
		// The line that bends least. Each point slides across the track until the bends either side of it are shared out,
		// first with points far apart and then closer and closer, because long bends settle slowly otherwise.
		const float Room = HalfWidth - 1.25f;
		const int N = Count();
		std::vector<float> Offsets(N, 0.f);
		for (int Skip : {32, 16, 8, 4})
		{
			const int M = N / Skip;
			const float Real = static_cast<float>(N) / static_cast<float>(M);
			const auto Where = [&](int K) { return static_cast<int>(std::lround(static_cast<float>(K) * Real)) % N; };
			std::vector<V2> C(M);
			std::vector<V2> R(M);
			std::vector<float> O(M);
			for (int K = 0; K < M; ++K)
			{
				C[K] = Middles[Where(K)];
				R[K] = Ways[Where(K)].Right();
				O[K] = Offsets[Where(K)];
			}
			const auto P = [&](int K) { K = (K % M + M) % M; return C[K] + R[K] * O[K]; };
			const auto Q = [&](int K) { return P(K - 1) - P(K) * 2.f + P(K + 1); };
			for (int Pass = 0; Pass < 700; ++Pass)
			{
				for (int K = 0; K < M; ++K)
				{
					const float Pull = (Q(K - 1).Dot(R[K]) - 2.f * Q(K).Dot(R[K]) + Q(K + 1).Dot(R[K])) / 6.f;
					O[K] = Clamp(O[K] - 1.4f * Pull, -Room, Room);
				}
			}
			for (int I = 0; I < N; ++I)
			{
				const float At = static_cast<float>(I) / Real;
				const int K = static_cast<int>(At);
				Offsets[I] = Mix(O[K % M], O[(K + 1) % M], At - static_cast<float>(K));
			}
		}
		Best = Blur(Offsets, 3.f);
		BestBend.assign(N, 0.f);
		const int Gap = 4;
		for (int I = 0; I < N; ++I)
		{
			const auto P = [&](int K) { K = Index(K); return Middles[K] + Ways[K].Right() * Best[K]; };
			const V2 A = P(I) - P(I - Gap);
			const V2 B = P(I + Gap) - P(I);
			BestBend[I] = std::atan2(A.Cross(B), A.Dot(B)) / std::max(0.1f, 0.5f * (A.Length() + B.Length()));
		}
		BestBend = Blur(BestBend, 3.f);
	}

	int Track::Index(int I) const
	{
		const int N = Count();
		return ((I % N) + N) % N;
	}

	float Track::Read(const std::vector<float>& From, float S) const
	{
		const float At = S / Spacing;
		const float Whole = std::floor(At);
		const int I = static_cast<int>(Whole);
		return Mix(From[Index(I)], From[Index(I + 1)], At - Whole);
	}

	V2 Track::Middle(float S) const
	{
		const float At = S / Spacing;
		const float Whole = std::floor(At);
		const int I = static_cast<int>(Whole);
		const float T = At - Whole;
		return Middles[Index(I)] * (1.f - T) + Middles[Index(I + 1)] * T;
	}

	V2 Track::Way(float S) const
	{
		const float At = S / Spacing;
		const float Whole = std::floor(At);
		const int I = static_cast<int>(Whole);
		const float T = At - Whole;
		return (Ways[Index(I)] * (1.f - T) + Ways[Index(I + 1)] * T).Unit();
	}

	float Track::Bend(float S) const { return Read(Bends, S); }
	V2 Track::At(float S, float D) const { return Middle(S) + Way(S).Right() * D; }
	float Track::Wall(float S, float Side) const { return Read(Walls[Side < 0.f ? 0 : 1], S); }
	float Track::Kerb(float S, float Side) const { return Read(Kerbs[Side < 0.f ? 0 : 1], S); }
	bool Track::IsGravel(float S, float Side) const { return Read(Gravel[Side < 0.f ? 0 : 1], S) > 0.5f; }

	Spot Track::Find(const V2& P, float Near) const
	{
		const int N = Count();
		int From = 0;
		int To = N;
		if (Near >= 0.f)
		{
			const int Here = static_cast<int>(Near / Spacing);
			From = Here - 14;
			To = Here + 15;
		}
		int Closest = 0;
		float Least = std::numeric_limits<float>::max();
		for (int I = From; I < To; ++I)
		{
			const V2 Away = P - Middles[Index(I)];
			const float Far = Away.Dot(Away);
			if (Far < Least)
			{
				Least = Far;
				Closest = Index(I);
			}
		}
		const V2 Away = P - Middles[Closest];
		// Between the points, along the way the track goes there. Bends make the outside longer than the middle.
		const float D = Away.Dot(Ways[Closest].Right());
		const float Along = Away.Dot(Ways[Closest]) / std::max(0.2f, 1.f - D * Bends[Closest]);
		Spot Out;
		Out.S = static_cast<float>(Closest) * Spacing + Clamp(Along, -Spacing, Spacing);
		Out.S = Out.S < 0.f ? Out.S + Length : Out.S >= Length ? Out.S - Length : Out.S;
		Out.D = D;
		return Out;
	}

	Surface Track::Under(const Spot& At) const
	{
		const float Far = std::fabs(At.D);
		if (Far <= HalfWidth)
		{
			return {};
		}
		if (Lane.bThere && At.D * Lane.Side > 0.f)
		{
			const float Along = FromLine(At.S);
			if (Along > Lane.Opens && Along < Lane.Closes)
			{
				return {};
			}
		}
		if (!Bridges.empty() && DeckAt(At.S))
		{
			return {Ground::Paved, 0.95f, 0.005f, 0.002f};
		}
		if (Far <= HalfWidth + KerbWide && Kerb(At.S, At.D) > 0.5f)
		{
			return {Ground::Kerb, 0.95f, 0.004f, 0.014f};
		}
		if (bPaved)
		{
			return {Ground::Paved, 0.86f, 0.012f, 0.003f};
		}
		if (IsGravel(At.S, At.D))
		{
			return {Ground::Gravel, 0.55f, 0.26f, 0.018f};
		}
		return {Ground::Grass, 0.52f, 0.075f, 0.012f};
	}

	Spot Track::Grid(int Place) const
	{
		Spot Out;
		Out.S = Length - 1.2f - GridGap * (static_cast<float>(Place) + 0.75f);
		Out.D = (Place % 2 == 0 ? -1.f : 1.f) * HalfWidth * 0.46f;
		return Out;
	}
}
