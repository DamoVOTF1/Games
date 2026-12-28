#include "Scenery/Land.h"

#include <cstdlib>

namespace moto
{
	V3 Palette::Hex(const std::string& Text)
	{
		const long Number = std::strtol(Text.c_str(), nullptr, 16);
		const auto Light = [](long Byte) {
			const float C = static_cast<float>(Byte & 255) / 255.f;
			return C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f);
		};
		return {Light(Number >> 16), Light(Number >> 8), Light(Number)};
	}

	Palette::Palette(const Tuning& Tune)
	{
		const auto Of = [&Tune](const char* Key) { return Hex(Tune.Text("World", "Ground", Key)); };
		Grass = Of("Grass");
		Dry = Of("DryGrass");
		Dirt = Of("Dirt");
		RedDirt = Of("RedDirt");
		Sand = Of("Sand");
		PaleSand = Of("PaleSand");
		Rock = Of("Rock");
		RedRock = Of("RedRock");
		RedRockDark = Of("RedRockDark");
		SeaBed = Of("SeaBed");
	}

	Land::Land(const Tuning& Tune, const Track& InOn)
		: On(InOn), Paint(Tune)
	{
	}

	V3 Land::DirtAt(float S) const
	{
		const Place P = On.Middle(S);
		const float Beach = Smooth(-52.f, -26.f, Track::Offshore(P.At.X, P.At.Y));
		return Lerp(Lerp(Paint.Dirt, Paint.RedDirt, On.Canyon(S)), Paint.Sand, Beach * 0.85f);
	}

	V3 Land::Colour(float X, float Y, float Z, float Steep) const
	{
		const float Patch = 0.5f + 0.5f * Fractal(X * 0.021f, Y * 0.021f, 3, 51);
		const float Fleck = Noise(X * 0.23f, Y * 0.23f, 52);
		V3 C = Lerp(Paint.Grass, Paint.Dry, Clamp(Patch * 1.25f - 0.15f + 0.12f * Fleck, 0.f, 1.f));
		const float Sea = Track::Offshore(X, Y);
		// High up there is only rock.
		const float Bare = std::max(Smooth(0.55f, 0.95f, Steep), Smooth(48.f, 95.f, Z + 14.f * Fleck));
		C = Lerp(C, Paint.Rock * (0.85f + 0.25f * Fleck), Bare);
		const Track::Near By = On.Nearest(X, Y);
		if (!By.Chute && By.Away < 95.f)
		{
			// The canyon, in layers.
			float Red = 0.f;
			for (float Off = -30.f; Off <= 30.f; Off += 10.f)
			{
				Red = std::max(Red, On.Canyon(By.S + Off));
			}
			const float Cliff = std::max(Smooth(1.6f, 4.f, Z - On.Middle(By.S).At.Z), Red * (1.f - Smooth(24.f, 60.f, By.Away)));
			Red *= Cliff * (1.f - Smooth(66.f, 92.f, By.Away));
			if (Red > 0.f)
			{
				const float Layer = Z * 0.62f + 0.6f * Noise(X * 0.03f, Y * 0.03f, 53);
				const float Band = 0.5f + 0.5f * std::sin(Layer * 2.1f) * std::cos(Layer * 0.83f + 1.f);
				C = Lerp(C, Lerp(Paint.RedRockDark, Paint.RedRock, Band) * (0.95f + 0.12f * Fleck), Clamp(Red * 1.4f, 0.f, 1.f));
			}
			// Trodden earth beside the track.
			C = Lerp(C, DirtAt(By.S) * 0.92f, 0.75f * (1.f - Smooth(9.f, 21.f, By.Away + 4.f * Fleck)));
		}
		else if (By.Chute)
		{
			C = Lerp(C, Paint.Dirt, 0.75f * (1.f - Smooth(9.f, 24.f, By.Away + 4.f * Fleck)));
		}
		C = Lerp(C, Lerp(Paint.Sand, Paint.PaleSand, 0.5f + 0.5f * Fleck), Smooth(-30.f, -17.f, Sea + 5.f * Fleck));
		return Lerp(C, Paint.SeaBed, Smooth(-1.f, 14.f, Sea));
	}

	float Land::Height(float S, float D) const
	{
		const float Wide = On.Half(S);
		const float Side = std::fabs(D);
		const float Out = Smooth(Wide + 2.5f, Wide + 10.f, Side);
		if (Out <= 0.f)
		{
			return On.Dirt(S, D);
		}
		const V3 P = On.At(S, D, 0.f);
		return Lerp(On.Dirt(S, D), On.Land(P.X, P.Y), Out);
	}

	Mesh Land::Ribbon(float From, float To) const
	{
		// Across the track, as metres past the edge, and as a share of the width inside it.
		std::vector<float> Across;
		const float Past[] = {12.f, 10.f, 8.6f, 7.2f, 5.8f, 4.6f, 3.5f, 2.4f, 1.4f, 0.6f};
		constexpr int Outside = 10;
		constexpr int Inside = 18;
		constexpr int Wide = Outside * 2 + Inside + 1;
		const int Rows = std::max(2, static_cast<int>(std::lround((To - From) / 0.75f)) + 1);
		const bool bChute = To <= 0.f;

		Mesh M;
		for (int Row = 0; Row < Rows; ++Row)
		{
			const float S = From + (To - From) * static_cast<float>(Row) / static_cast<float>(Rows - 1);
			const float Half = On.Half(S);
			const V3 Dirt = DirtAt(S);
			for (int Column = 0; Column < Wide; ++Column)
			{
				float D = 0.f;
				bool bSkirt = false;
				if (Column < Outside)
				{
					D = -Half - Past[Column];
					bSkirt = Column == 0;
				}
				else if (Column >= Wide - Outside)
				{
					D = Half + Past[Wide - 1 - Column];
					bSkirt = Column == Wide - 1;
				}
				else
				{
					D = Half * (2.f * static_cast<float>(Column - Outside) / static_cast<float>(Inside) - 1.f);
				}
				float Z = Height(S, D);
				const float Side = std::fabs(D);
				// Wheels wear grooves, more so where everybody takes the same line.
				const float On_ = 1.f - Smooth(Half - 0.6f, Half + 1.4f, Side);
				const float Groove = Noise(D * 1.35f + 0.25f * Noise(S * 0.05f, 2.f, 61), S * 0.035f, 62);
				Z += On_ * 0.035f * Groove;
				if (!On_)
				{
					Z += 0.10f * Noise(S * 0.4f, D * 0.5f, 63) * Smooth(Half + 1.f, Half + 3.f, Side) * (1.f - Smooth(Half + 7.f, Half + 10.f, Side));
				}
				Z -= bSkirt ? 1.6f : 0.f;
				Z -= bChute ? 0.015f : 0.f;
				const V3 P = On.At(S, D, Z);

				float Worn = 1.f - Smooth(Half + 0.4f, Half + 2.6f, Side + 0.5f * Noise(S * 0.3f, D * 0.3f, 64));
				if (!bChute && S > On.Lap() - 75.f)
				{
					// Where the lap comes in beside the start straight, that is dirt as well.
					const Place Start = On.Middle(0.f);
					const V3 Off = P - Start.At;
					const float Back = Dot(Off, Start.X);
					if (Back < 0.f)
					{
						Worn = std::max(Worn, 1.f - Smooth(On.Half(Back) - 0.5f, On.Half(Back) + 2.f, std::fabs(Dot(Off, Start.Y))));
					}
				}
				const V3 Beside = Colour(P.X, P.Y, Z, 0.f);
				M.Points.push_back(P);
				M.Colours.push_back(Lerp(Beside, Dirt * (0.92f + 0.22f * Groove), Worn));
				M.Worn.push_back(Worn);
				M.U.push_back(D / 14.f + 0.5f);
				M.V.push_back(S / 14.f);
			}
		}
		// Which way everything faces, from what is next to it.
		for (int Row = 0; Row < Rows; ++Row)
		{
			for (int Column = 0; Column < Wide; ++Column)
			{
				const auto At = [&](int R, int C) { return M.Points[static_cast<size_t>(std::clamp(R, 0, Rows - 1) * Wide + std::clamp(C, 1, Wide - 2))]; };
				const V3 Right = At(Row, std::max(Column, 1) + 1) - At(Row, std::min(Column, Wide - 2) - 1);
				const V3 Ahead = At(Row + 1, Column) - At(Row - 1, Column);
				V3 N = Cross(Ahead, Right).Unit();
				N = N.Z < 0.f ? -N : N;
				M.Normals.push_back(N);
				M.Tangents.push_back(Right.Unit());
			}
		}
		for (int Row = 0; Row + 1 < Rows; ++Row)
		{
			for (int Column = 0; Column + 1 < Wide; ++Column)
			{
				const int A = Row * Wide + Column;
				for (const int Corner : {A, A + 1, A + Wide + 1, A, A + Wide + 1, A + Wide})
				{
					M.Corners.push_back(Corner);
				}
			}
		}
		return M;
	}

	std::vector<Mesh> Land::TrackPieces() const
	{
		std::vector<Mesh> All;
		const int Pieces = std::max(1, static_cast<int>(On.Lap() / 60.f));
		for (int I = 0; I < Pieces; ++I)
		{
			All.push_back(Ribbon(On.Lap() * static_cast<float>(I) / static_cast<float>(Pieces), On.Lap() * static_cast<float>(I + 1) / static_cast<float>(Pieces) - (I + 1 == Pieces ? 0.001f : 0.f)));
		}
		const float Back = -On.Chute() - 14.f;
		for (int I = 0; I < 3; ++I)
		{
			All.push_back(Ribbon(Back * static_cast<float>(3 - I) / 3.f, Back * static_cast<float>(2 - I) / 3.f));
		}
		return All;
	}

	std::vector<Mesh> Land::LandPieces() const
	{
		// Small squares near the track, and bigger and bigger ones further out.
		const auto Lines = [](float Low, float High, float Step, float Far) {
			std::vector<float> Out;
			for (float A = Low; A <= High; A += Step)
			{
				Out.push_back(A);
			}
			float Grow = Step;
			while (Out.back() < Far)
			{
				Grow = std::min(Grow * 1.12f, 60.f);
				Out.push_back(Out.back() + Grow);
			}
			Grow = Step;
			while (Out.front() > -Far)
			{
				Grow = std::min(Grow * 1.12f, 60.f);
				Out.insert(Out.begin(), Out.front() - Grow);
			}
			return Out;
		};
		const std::vector<float> Xs = Lines(-190.f, 290.f, 3.f, 1500.f);
		const std::vector<float> Ys = Lines(-330.f, 60.f, 3.f, 1500.f);
		const int Wide = static_cast<int>(Xs.size());
		const int Tall = static_cast<int>(Ys.size());
		std::vector<float> Real(static_cast<size_t>(Wide * Tall));
		std::vector<float> Drawn(Real.size());
		for (int J = 0; J < Tall; ++J)
		{
			for (int I = 0; I < Wide; ++I)
			{
				const float X = Xs[I];
				const float Y = Ys[J];
				const float Z = On.Land(X, Y);
				const Track::Near By = On.Nearest(X, Y);
				Real[J * Wide + I] = Z;
				// Out of the way under the track.
				const float Under = 1.f - Smooth(12.f, 16.2f, By.Away);
				Drawn[J * Wide + I] = Under > 0.f ? Lerp(Z, std::min(Z, On.Middle(By.S).At.Z) - 3.2f, Under) : Z;
			}
		}
		std::vector<Mesh> All;
		constexpr int Piece = 40;
		for (int J0 = 0; J0 + 1 < Tall; J0 += Piece)
		{
			for (int I0 = 0; I0 + 1 < Wide; I0 += Piece)
			{
				const int I1 = std::min(I0 + Piece, Wide - 1);
				const int J1 = std::min(J0 + Piece, Tall - 1);
				Mesh M;
				for (int J = J0; J <= J1; ++J)
				{
					for (int I = I0; I <= I1; ++I)
					{
						const auto Z = [&](int Column, int Line) { return Real[std::clamp(Line, 0, Tall - 1) * Wide + std::clamp(Column, 0, Wide - 1)]; };
						const float Dx = (Z(I + 1, J) - Z(I - 1, J)) / (Xs[std::min(I + 1, Wide - 1)] - Xs[std::max(I - 1, 0)]);
						const float Dy = (Z(I, J + 1) - Z(I, J - 1)) / (Ys[std::min(J + 1, Tall - 1)] - Ys[std::max(J - 1, 0)]);
						M.Points.push_back({Xs[I], Ys[J], Drawn[J * Wide + I]});
						M.Normals.push_back(V3{-Dx, -Dy, 1.f}.Unit());
						M.Tangents.push_back({1.f, 0.f, 0.f});
						M.Colours.push_back(Colour(Xs[I], Ys[J], Z(I, J), std::hypot(Dx, Dy)));
						M.Worn.push_back(0.f);
						M.U.push_back(Xs[I] / 14.f);
						M.V.push_back(Ys[J] / 14.f);
					}
				}
				const int Row = I1 - I0 + 1;
				for (int J = 0; J < J1 - J0; ++J)
				{
					for (int I = 0; I < I1 - I0; ++I)
					{
						const int A = J * Row + I;
						for (const int Corner : {A, A + 1, A + Row + 1, A, A + Row + 1, A + Row})
						{
							M.Corners.push_back(Corner);
						}
					}
				}
				All.push_back(M);
			}
		}
		return All;
	}
}
