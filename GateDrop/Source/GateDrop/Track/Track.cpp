#include "Track/Track.h"

#include <cstdlib>

namespace moto
{
	// ---- Jumps ------------------------------------------------------------------------

	float Jump::Long() const
	{
		if (Kind == "Whoops")
		{
			return Up * Count;
		}
		return Up + Down + (Kind == "Triple" ? 2.f : 1.f) * Flat;
	}

	float Jump::Shape(float T, bool bBare) const
	{
		if (T <= 0.f || T >= Long())
		{
			return 0.f;
		}
		if (Kind == "Whoops")
		{
			const float Fade = Smooth(0.f, Up, T) * Smooth(0.f, Up, Long() - T);
			return Height * (0.5f - 0.5f * std::cos(2.f * Pi * T / Up)) * (0.5f + 0.5f * Fade);
		}
		if (T < Up)
		{
			// The face curves upwards, and is steepest where the wheels leave it.
			const float U = T / Up;
			return Height * (0.4f * U + 0.6f * U * U);
		}
		T -= Up;
		const float Gaps = Kind == "Table" ? 0.f : Kind == "Triple" ? 2.f : 1.f;
		const float Top = Flat * std::max(1.f, Gaps);
		if (T < Top)
		{
			if (Gaps == 0.f)
			{
				return Height;
			}
			// Down into a dip and up the back of the next one.
			const float U = T / Flat - std::floor(T / Flat);
			const float Dip = Smooth(0.f, 0.22f, U) * Smooth(0.f, 0.3f, 1.f - U);
			return Height * (1.f - (Buses == 0 ? 0.8f : bBare ? 0.96f : 0.14f) * Dip);
		}
		const float U = (T - Top) / Down;
		return Height * (1.f - (0.45f * U + 0.55f * U * U * (3.f - 2.f * U)));
	}

	// ---- The land ---------------------------------------------------------------------

	float Track::Offshore(float X, float Y)
	{
		const float North = -Y;
		const float Coast = Lerp(-232.f, -139.f, Smooth(40.f, 120.f, North)) + 7.f * Noise(North * 0.021f, 3.f, 5) + 2.5f * Noise(North * 0.09f, 8.f, 6);
		// Curves away past the headland where the lighthouse is.
		return Coast - 30.f * Smooth(300.f, 345.f, North) + 60.f * Smooth(360.f, 480.f, North) - X;
	}

	float Track::BareLand(float X, float Y) const
	{
		const float North = -Y;
		const auto Hill = [X, North](float Hx, float Hn, float Rx, float Rn) {
			const float A = (X - Hx) / Rx;
			const float B = (North - Hn) / Rn;
			return std::exp(-(A * A + B * B));
		};
		float Z = 13.f * Hill(205.f, 112.f, 62.f, 55.f);
		Z += 9.f * Hill(158.f, 292.f, 48.f, 36.f);
		Z += 7.f * Hill(100.f, 226.f, 55.f, 15.f);
		Z += 5.f * Hill(-20.f, 225.f, 38.f, 26.f);
		// Flat where the stadium is.
		const float Arena = 1.f - Smooth(0.f, 45.f, std::max(std::max(-235.f - X, X - 150.f), std::max(-70.f - North, North - 42.f)));
		Z += (1.f - Arena) * 2.2f * Fractal(X * 0.018f, North * 0.018f, 3, 11);
		// Mountains, a good way back.
		const float Dx = (X - 50.f) / 1.15f;
		const float Dn = North - 130.f;
		const float Out = std::sqrt(Dx * Dx + Dn * Dn);
		const float Ridge = 1.f - std::fabs(Fractal(X * 0.0042f, North * 0.0042f, 4, 21)) * 1.7f;
		Z += Smooth(250.f, 760.f, Out) * (28.f + 150.f * Ridge * Ridge) * (1.f - Smooth(-80.f, -20.f, Offshore(X, Y)));
		// Down a beach and under the sea.
		const float Sea = Offshore(X, Y);
		Z = Lerp(Z, 0.4f, Smooth(-24.f, -4.f, Sea));
		return Z - 7.f * Smooth(-6.f, 40.f, Sea);
	}

	float Track::Canyon(float S) const
	{
		return S < 0.f ? 0.f : Smooth(CanyonFrom, CanyonFrom + 26.f, S) * (1.f - Smooth(CanyonTo - 26.f, CanyonTo, S));
	}

	float Track::WallAt(float X, float Y, float Low) const
	{
		const Near By = Nearest(X, Y);
		if (By.Chute || By.Away > 78.f)
		{
			return Low;
		}
		// Leaves room for the rest of the track.
		float Wall = 0.f;
		for (float S = CanyonFrom; S <= CanyonTo; S += 6.f)
		{
			const Place P = Middle(S);
			const float Dx = X - P.At.X;
			const float Dy = Y - P.At.Y;
			const float Away = std::sqrt(Dx * Dx + Dy * Dy);
			Wall = std::max(Wall, Canyon(S) * (1.f - Smooth(34.f, 62.f, Away)));
		}
		if (Wall <= 0.f)
		{
			return Low;
		}
		const float Wobble = 2.2f * Noise(X * 0.12f, Y * 0.12f, 31) + 1.2f * Noise(X * 0.31f, Y * 0.31f, 32);
		const float Rise = Smooth(Usual + 5.f, Usual + 13.f, By.Away + Wobble);
		const bool bIn = By.S > CanyonFrom - 8.f && By.S < CanyonTo + 8.f;
		const float Room = bIn ? Rise : Smooth(Usual + 8.f, Usual + 30.f, By.Away + Wobble);
		float High = CanyonHeight * (1.f + 0.35f * Noise(X * 0.035f, Y * 0.035f, 33)) * Wall * Room;
		// In steps, the way layers of rock wear.
		const float Layer = 3.4f;
		const float Steps = High / Layer;
		High = Layer * (std::floor(Steps) + Smooth(0.35f, 0.95f, Steps - std::floor(Steps)));
		return Low + High;
	}

	float Track::Land(float X, float Y) const
	{
		return WallAt(X, Y, BareLand(X, Y));
	}

	// ---- The line it takes ------------------------------------------------------------

	namespace
	{
		struct P2
		{
			float X, Y;
		};

		/** A smooth curve through B and C that does not swing wide between them. */
		P2 Through(const P2& A, const P2& B, const P2& C, const P2& D, float T)
		{
			const auto Gap = [](const P2& P, const P2& Q) { return std::sqrt(std::sqrt((P.X - Q.X) * (P.X - Q.X) + (P.Y - Q.Y) * (P.Y - Q.Y))); };
			const float T1 = Gap(A, B);
			const float T2 = T1 + Gap(B, C);
			const float T3 = T2 + Gap(C, D);
			const float U = Lerp(T1, T2, T);
			const auto Mix = [U](const P2& P, const P2& Q, float From, float To) {
				const float W = (U - From) / (To - From);
				return P2{Lerp(P.X, Q.X, W), Lerp(P.Y, Q.Y, W)};
			};
			const P2 L = Mix(A, B, 0.f, T1);
			const P2 M = Mix(B, C, T1, T2);
			const P2 N = Mix(C, D, T2, T3);
			return Mix(Mix(L, M, 0.f, T2), Mix(M, N, T1, T3), T1, T2);
		}
	}

	Track::Track(const Tuning& Tune)
	{
		const auto Number = [&Tune](const char* Key) { return Tune.Number("Track", "Circuit", Key); };
		ChuteLength = Number("StartStraight");
		ChuteHalf = Number("GateHalfWidth");
		Usual = Number("HalfWidth");
		BermHeight = Number("BermHeight");
		CanyonFrom = Number("CanyonFrom");
		CanyonTo = Number("CanyonTo");
		CanyonHeight = Number("CanyonHeight");
		FinishAt = Number("Finish");

		std::vector<P2> Points;
		for (const std::string& Pair : Tune.List("Track", "Circuit", "Path"))
		{
			char* Rest = nullptr;
			const float X = std::strtof(Pair.c_str(), &Rest);
			Points.push_back({X, -std::strtof(Rest, nullptr)});
		}
		const int Count = static_cast<int>(Points.size());
		std::vector<P2> Dense;
		std::vector<float> Along;
		constexpr int Fine = 400;
		float Far = 0.f;
		for (int I = 0; I < Count; ++I)
		{
			for (int K = 0; K < Fine; ++K)
			{
				const P2 P = Through(Points[(I + Count - 1) % Count], Points[I], Points[(I + 1) % Count], Points[(I + 2) % Count], static_cast<float>(K) / Fine);
				if (!Dense.empty())
				{
					Far += std::hypot(P.X - Dense.back().X, P.Y - Dense.back().Y);
				}
				Dense.push_back(P);
				Along.push_back(Far);
			}
		}
		Far += std::hypot(Dense.front().X - Dense.back().X, Dense.front().Y - Dense.back().Y);
		const int Total = static_cast<int>(Far / Step);
		Length = static_cast<float>(Total) * Step;
		Samples.resize(static_cast<size_t>(Total));
		size_t J = 0;
		for (int I = 0; I < Total; ++I)
		{
			const float Want = static_cast<float>(I) * Far / static_cast<float>(Total);
			while (J + 1 < Along.size() && Along[J + 1] < Want)
			{
				++J;
			}
			const P2& A = Dense[J];
			const P2& B = Dense[(J + 1) % Dense.size()];
			const float To = J + 1 < Along.size() ? Along[J + 1] : Far;
			const float T = Clamp((Want - Along[J]) / std::max(To - Along[J], 1e-5f), 0.f, 1.f);
			Samples[I] = Sample{};
			Samples[I].X = Lerp(A.X, B.X, T);
			Samples[I].Y = Lerp(A.Y, B.Y, T);
		}
		// Rounds off the joins between one curve and the next.
		const auto Soften = [Total](std::vector<float>& Values, int Reach, int Times) {
			for (int Time = 0; Time < Times; ++Time)
			{
				double Sum = 0.0;
				for (int K = -Reach; K <= Reach; ++K)
				{
					Sum += Values[(K + Total) % Total];
				}
				std::vector<float> Out(Values.size());
				for (int I = 0; I < Total; ++I)
				{
					Out[I] = static_cast<float>(Sum / (2 * Reach + 1));
					Sum += Values[(I + Reach + 1) % Total] - Values[(I - Reach + Total) % Total];
				}
				Values.swap(Out);
			}
		};
		std::vector<float> Xs(Samples.size()), Ys(Samples.size()), Bends(Samples.size()), Lows(Samples.size());
		for (int I = 0; I < Total; ++I)
		{
			Xs[I] = Samples[I].X;
			Ys[I] = Samples[I].Y;
		}
		Soften(Xs, 22, 2);
		Soften(Ys, 22, 2);
		for (int I = 0; I < Total; ++I)
		{
			Samples[I].X = Xs[I];
			Samples[I].Y = Ys[I];
		}
		const int Look = 6;
		for (int I = 0; I < Total; ++I)
		{
			const Sample& A = Samples[(I - Look + Total) % Total];
			const Sample& B = Samples[(I + Look) % Total];
			const float L = std::hypot(B.X - A.X, B.Y - A.Y);
			Samples[I].Tx = (B.X - A.X) / L;
			Samples[I].Ty = (B.Y - A.Y) / L;
		}
		for (int I = 0; I < Total; ++I)
		{
			const Sample& A = Samples[(I - Look + Total) % Total];
			const Sample& B = Samples[(I + Look) % Total];
			Bends[I] = std::asin(Clamp(A.Tx * B.Ty - A.Ty * B.Tx, -1.f, 1.f)) / (2.f * Look * Step);
		}
		Soften(Bends, 12, 2);

		LowX = LowY = 1e9f;
		float HighX = -1e9f;
		float HighY = -1e9f;
		for (const Sample& P : Samples)
		{
			LowX = std::min(LowX, P.X), HighX = std::max(HighX, P.X);
			LowY = std::min(LowY, P.Y), HighY = std::max(HighY, P.Y);
		}
		LowX -= Cell, LowY -= Cell;
		CellsX = static_cast<int>((HighX - LowX) / Cell) + 2;
		CellsY = static_cast<int>((HighY - LowY) / Cell) + 2;
		Grid.assign(static_cast<size_t>(CellsX * CellsY), {});
		for (int I = 0; I < Total; I += 4)
		{
			Grid[static_cast<int>((Samples[I].Y - LowY) / Cell) * CellsX + static_cast<int>((Samples[I].X - LowX) / Cell)].push_back(I);
		}

		for (const std::string& Section : Tune.Sections("Track", "Jump."))
		{
			const auto Of = [&](const char* Key) { return Tune.Number("Track", Section, Key); };
			Jump One;
			One.Name = Section.substr(5);
			One.Kind = Tune.Text("Track", Section, "Kind");
			One.At = Of("At");
			One.Height = Of("Height");
			One.Up = Of("Up");
			One.Flat = One.Kind == "Whoops" ? 0.f : Of("Flat");
			One.Down = One.Kind == "Whoops" ? 0.f : Of("Down");
			One.Count = One.Kind == "Whoops" ? Of("Count") : 1.f;
			One.Buses = One.Kind == "Double" ? static_cast<int>(Of("Buses")) : 0;
			AllJumps.push_back(One);
		}

		// Follows the land, but smoothly.
		for (int I = 0; I < Total; ++I)
		{
			Lows[I] = BareLand(Samples[I].X, Samples[I].Y);
		}
		Soften(Lows, 48, 3);
		std::vector<float> Berms(Samples.size());
		for (int I = 0; I < Total; ++I)
		{
			Berms[I] = Smooth(0.012f, 0.034f, std::fabs(Bends[I]));
		}
		Soften(Berms, 20, 2);
		for (int I = 0; I < Total; ++I)
		{
			const float S = static_cast<float>(I) * Step;
			Sample& P = Samples[I];
			// Level where the start straight comes in, so that the two lie flat on each other.
			const float Join = std::max(Smooth(Length - 105.f, Length - 70.f, S), 1.f - Smooth(12.f, 40.f, S));
			P.Bend = Bends[I];
			P.Base = Lerp(Lows[I], 0.f, Join);
			P.Berm = Berms[I] * (1.f - Join);
			P.Half = Usual + 1.5f * std::max(1.f - Smooth(20.f, 150.f, S), Smooth(Length - 60.f, Length, S));
			P.Jump = JumpAt(S, false);
			P.Bare = JumpAt(S, true);
		}
		FindPace(Tune);
	}

	float Track::JumpAt(float S, bool bBare) const
	{
		float Z = 0.f;
		for (const Jump& One : AllJumps)
		{
			Z = std::max(Z, One.Shape(S - One.At, bBare));
		}
		return Z;
	}

	bool Track::Whoops(float S) const
	{
		const float T = S - Length * std::floor(S / Length);
		for (const Jump& One : AllJumps)
		{
			if (One.Kind == "Whoops" && S > 0.f && T > One.At - 1.f && T < One.At + One.Long() + 1.f)
			{
				return true;
			}
		}
		return false;
	}

	float Track::Read(float S, float Sample::*What) const
	{
		const int Total = static_cast<int>(Samples.size());
		S = S - Length * std::floor(S / Length);
		const float F = S / Step;
		const int I = static_cast<int>(F) % Total;
		return Lerp(Samples[I].*What, Samples[(I + 1) % Total].*What, F - std::floor(F));
	}

	Place Track::Middle(float S) const
	{
		if (S < 0.f)
		{
			const Sample& P = Samples[0];
			return Facing({P.X + P.Tx * S, P.Y + P.Ty * S, 0.f}, {P.Tx, P.Ty, 0.f});
		}
		return Facing({Read(S, &Sample::X), Read(S, &Sample::Y), Read(S, &Sample::Base)}, {Read(S, &Sample::Tx), Read(S, &Sample::Ty), 0.f});
	}

	float Track::Half(float S) const
	{
		if (S < 0.f)
		{
			// Forty gates side by side, squeezing in to an ordinary track.
			return Lerp(Read(0.f, &Sample::Half), ChuteHalf, Smooth(0.f, 0.72f, -S / ChuteLength));
		}
		return Read(S, &Sample::Half);
	}

	float Track::Bend(float S) const { return S < 0.f ? 0.f : Read(S, &Sample::Bend); }
	float Track::Berm(float S) const { return S < 0.f ? 0.f : Read(S, &Sample::Berm); }
	float Track::Pace(float S) const { return S < 0.f ? 99.f : Read(S, &Sample::Pace); }

	float Track::Ground(float S, float D) const { return Surface(S, D, &Sample::Jump); }
	float Track::Dirt(float S, float D) const { return Surface(S, D, &Sample::Bare); }

	float Track::Surface(float S, float D, float Sample::*Which) const
	{
		if (S < 0.f)
		{
			return 0.f;
		}
		const float Wide = Read(S, &Sample::Half);
		const float Side = std::fabs(D);
		float Z = Read(S, &Sample::Base) + Read(S, Which) * (1.f - Smooth(Wide + 0.5f, Wide + 6.f, Side));
		const float Turn = Read(S, &Sample::Bend);
		const float Out = Turn > 0.f ? -D : D;
		if (Out > 0.f)
		{
			const float U = Smooth(0.1f * Wide, Wide + 0.6f, Out);
			Z += Read(S, &Sample::Berm) * BermHeight * U * U * (1.f - 0.85f * Smooth(Wide + 1.2f, Wide + 7.f, Out));
		}
		return Z;
	}

	V3 Track::At(float S, float D, float Z) const
	{
		const Place P = Middle(S);
		return {P.At.X + P.Y.X * D, P.At.Y + P.Y.Y * D, Z};
	}

	Track::Near Track::Nearest(float X, float Y, float Except, float Skip) const
	{
		Near Best;
		const Sample& First = Samples[0];
		const float Back = (X - First.X) * First.Tx + (Y - First.Y) * First.Ty;
		if (Back < 0.f && Skip <= 0.f)
		{
			const float S = std::max(Back, -ChuteLength - 12.f);
			// Counted from the edge of an ordinary track, because this one is so much wider.
			Best = {S, std::max(0.f, std::hypot(X - First.X - First.Tx * S, Y - First.Y - First.Ty * S) - (Half(std::max(S, -ChuteLength)) - Usual)), true};
		}
		const int Cx = static_cast<int>(std::floor((X - LowX) / Cell));
		const int Cy = static_cast<int>(std::floor((Y - LowY) / Cell));
		const int Most = std::max(std::max(std::abs(Cx), std::abs(Cx - CellsX)), std::max(std::abs(Cy), std::abs(Cy - CellsY))) + 1;
		int Found = -1;
		float Closest = Best.Away * Best.Away;
		for (int Ring = 0; Ring <= Most; ++Ring)
		{
			if ((Ring - 1) * Cell > std::sqrt(Closest))
			{
				break;
			}
			for (int Gy = Cy - Ring; Gy <= Cy + Ring; ++Gy)
			{
				for (int Gx = Cx - Ring; Gx <= Cx + Ring; ++Gx)
				{
					if (Gx < 0 || Gy < 0 || Gx >= CellsX || Gy >= CellsY || (std::abs(Gx - Cx) != Ring && std::abs(Gy - Cy) != Ring))
					{
						continue;
					}
					for (const int I : Grid[Gy * CellsX + Gx])
					{
						if (Skip > 0.f)
						{
							const float Gap = std::fabs(static_cast<float>(I) * Step - Except);
							if (std::min(Gap, Length - Gap) < Skip)
							{
								continue;
							}
						}
						const float Dx = Samples[I].X - X;
						const float Dy = Samples[I].Y - Y;
						const float Away = Dx * Dx + Dy * Dy;
						if (Away < Closest)
						{
							Closest = Away;
							Found = I;
						}
					}
				}
			}
		}
		return Found < 0 ? Best : Near{static_cast<float>(Found) * Step, std::sqrt(Closest), false};
	}

	void Track::FindPace(const Tuning& Tune)
	{
		const float Grip = Tune.Number("Bike", "Handling", "Grip");
		const float BermGrip = Tune.Number("Bike", "Handling", "BermGrip");
		const float Top = Tune.Number("Bike", "Engine", "TopSpeed");
		const float Gravity = Tune.Number("Bike", "Air", "Gravity");
		const float Brake = Tune.Number("Riders", "Skill", "Braking");
		const float Soft = Tune.Number("Riders", "Skill", "SoftLanding");
		const int Total = static_cast<int>(Samples.size());
		for (int I = 0; I < Total; ++I)
		{
			const float Turn = std::max(std::fabs(Samples[I].Bend), 1e-4f);
			Samples[I].Pace = std::min(Top * 1.25f, std::sqrt((Grip + 0.55f * BermGrip * Samples[I].Berm) / Turn));
		}
		// The fastest way over each jump that does not come down with a bang.
		for (const Jump& One : AllJumps)
		{
			if (One.Kind == "Whoops")
			{
				continue;
			}
			const float Lip = One.At + One.Up;
			const float From = Ground(Lip, 0.f);
			const float Rise = (Ground(Lip - 0.1f, 0.f) - Ground(Lip - 0.6f, 0.f)) / 0.5f;
			float Best = 8.f;
			float Least = 1e9f;
			for (float V = 8.f; V <= Top; V += 0.25f)
			{
				float X = 0.f;
				float Z = From;
				float Vz = Rise * V;
				for (int Tick = 0; Tick < 600; ++Tick)
				{
					Vz -= Gravity * 0.01f;
					Z += Vz * 0.01f;
					X += V * 0.01f;
					if (X > 0.4f && Z <= Ground(Lip + X, 0.f))
					{
						break;
					}
				}
				const float Bang = (Ground(Lip + X, 0.f) - Ground(Lip + X - 0.5f, 0.f)) / 0.5f * V - Vz;
				if (Bang < Soft || Bang < Least)
				{
					Best = V;
					Least = std::min(Least, Bang);
				}
			}
			for (float S = Lip - 1.f; S <= Lip; S += Step)
			{
				float& Pace = Samples[static_cast<size_t>(S / Step) % Samples.size()].Pace;
				Pace = std::min(Pace, Best);
			}
		}
		// Slowing down starts before the corner does.
		for (int I = 2 * Total; I >= 0; --I)
		{
			const float Next = Samples[(I + 1) % Total].Pace;
			Samples[I % Total].Pace = std::min(Samples[I % Total].Pace, std::sqrt(Next * Next + 2.f * Brake * Step));
		}
	}
}
