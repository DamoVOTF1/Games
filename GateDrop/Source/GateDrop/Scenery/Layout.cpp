#include "Scenery/Layout.h"

namespace moto
{
	enum MoverKind { Balloon, Wheel, Cabin, Boat, Helicopter, Blades, StartGate };

	Batch& Layout::For(const std::string& Model, Stuff Made, bool bShadow, float Far)
	{
		for (Batch& B : Batches)
		{
			if (B.Model == Model)
			{
				return B;
			}
		}
		Batches.push_back({Model, Made, bShadow, Far, {}});
		return Batches.back();
	}

	Copy Layout::Bright()
	{
		Copy C;
		C.Main = Colours[static_cast<size_t>(Dice.Pick(static_cast<int>(Colours.size())))];
		C.Second = Colours[static_cast<size_t>(Dice.Pick(static_cast<int>(Colours.size())))];
		return C;
	}

	Layout::Layout(const Tuning& Tune, const Track& On, const Land& Ground)
	{
		for (const std::string& One : Tune.List("World", "Colours", "Bright"))
		{
			Colours.push_back(Palette::Hex(One));
		}
		Stands(On, Ground);
		People(On, Ground);
		Edges(On, Ground);
		Plants(Tune, On);
		Landmarks(On, Ground);
	}

	// ---- People and where they sit -----------------------------------------------------------

	void Layout::Seat(const Place& Stand)
	{
		static const V3 Jeans[] = {{0.05f, 0.07f, 0.14f}, {0.03f, 0.03f, 0.04f}, {0.28f, 0.22f, 0.15f}, {0.10f, 0.11f, 0.12f}};
		for (int Row = 0; Row < 8; ++Row)
		{
			for (int Seat = 0; Seat < 21; ++Seat)
			{
				if (Dice.Share() < 0.14f)
				{
					continue;
				}
				Copy C = Bright();
				C.Second = Jeans[Dice.Pick(4)];
				C.At = Stand * Turned(Dice.In(-0.35f, 0.35f), 0.f, 0.f, {-0.95f * static_cast<float>(Row) - 0.45f, -5.6f + 0.56f * static_cast<float>(Seat) + Dice.In(-0.1f, 0.1f), 1.20f + 0.52f * static_cast<float>(Row)});
				C.Size = Dice.In(0.92f, 1.06f);
				For("Person_" + std::to_string(Dice.Pick(3)), Stuff::People, false, 260.f).Copies.push_back(C);
			}
		}
	}

	void Layout::Stands(const Track& On, const Land& Ground)
	{
		const auto Put = [&](const Place& P, const V3& Main) {
			Copy C;
			C.At = P;
			C.Main = Main;
			C.Second = {0.86f, 0.87f, 0.86f};
			For("Stand", Stuff::Solid, true, 0.f).Copies.push_back(C);
			Seat(P);
		};
		const V3 Coral = Colours[0];
		const V3 Teal = Colours[1 % Colours.size()];
		// All the way down the start straight and past the first jump.
		int Count = 0;
		for (float S = -On.Chute() + 6.f; S < 118.f; S += 12.4f)
		{
			const float Off = S < 0.f ? 34.5f : Lerp(34.5f, 19.f, Smooth(0.f, 40.f, S));
			const Place Middle = On.Middle(S);
			Place P = Facing(On.At(S, Off, 0.f), Middle.Y * -1.f);
			P.At.Z = On.Land(P.At.X, P.At.Y) - 0.1f;
			Put(P, ++Count % 2 ? Coral : Teal);
		}
		// Beside the finish, and at the big jump.
		const float Places[][2] = {{1452.f, 1.f}, {1465.f, 1.f}, {1478.f, 1.f}, {1491.f, 1.f}, {1504.f, 1.f}, {1046.f, 1.f}, {1059.f, 1.f}, {1072.f, 1.f}, {1085.f, 1.f}, {1098.f, 1.f}};
		for (const float* One : Places)
		{
			Place P = Facing(On.At(One[0], One[1] * 20.5f, 0.f), On.Middle(One[0]).Y * -One[1]);
			P.At.Z = std::max(On.Land(P.At.X, P.At.Y), Ground.Height(One[0], One[1] * 16.f)) - 0.1f;
			Put(P, ++Count % 2 ? Coral : Teal);
		}
	}

	void Layout::People(const Track& On, const Land& Ground)
	{
		// Standing about along the fences.
		const float Ranges[][3] = {{2.f, 130.f, -1.f}, {170.f, 330.f, 1.f}, {330.f, 400.f, -1.f}, {640.f, 760.f, -1.f}, {660.f, 840.f, 1.f}, {860.f, 1000.f, 1.f}, {1030.f, 1110.f, -1.f}, {1115.f, 1230.f, 1.f}, {1250.f, 1340.f, 1.f}, {1395.f, 1445.f, 1.f}, {1430.f, 1530.f, -1.f}};
		static const V3 Jeans[] = {{0.05f, 0.07f, 0.14f}, {0.03f, 0.03f, 0.04f}, {0.28f, 0.22f, 0.15f}, {0.10f, 0.11f, 0.12f}};
		for (const float* Range : Ranges)
		{
			for (float S = Range[0]; S < Range[1]; S += Dice.In(0.25f, 0.85f))
			{
				if (Noise(S * 0.06f, Range[2], 71) < -0.25f)
				{
					continue;
				}
				const float D = Range[2] * (On.Half(S) + 6.2f + 3.2f * Dice.Share() * Dice.Share());
				Copy C = Bright();
				C.Second = Jeans[Dice.Pick(4)];
				C.At = Facing(On.At(S, D, Ground.Height(S, D)), On.Middle(S).Y * -Range[2] + On.Middle(S).X * Dice.In(-0.6f, 0.6f));
				C.Size = Dice.In(0.90f, 1.06f);
				For("Person_" + std::to_string(Dice.Pick(3)), Stuff::People, false, 260.f).Copies.push_back(C);
			}
		}
	}

	// ---- The edges of the track ----------------------------------------------------------------

	void Layout::Edges(const Track& On, const Land& Ground)
	{
		const V3 White{0.86f, 0.86f, 0.84f};
		float NextBoard[2] = {4.f, 4.f};
		for (float S = 2.f; S < On.Lap() - 8.f; S += 1.62f)
		{
			const bool bJoin = S > On.Lap() - 130.f;
			const float Bend = On.Bend(S);
			for (int Side = 0; Side < 2; ++Side)
			{
				const float Y = Side ? 1.f : -1.f;
				const bool bOuter = Bend * Y < 0.f;
				const float D = Y * (On.Half(S) + 4.15f);
				const Place Middle = On.Middle(S);
				if (bJoin)
				{
					// Leaves the way open where the start straight comes in.
					const Place Start = On.Middle(0.f);
					const V3 Off = On.At(S, D, 0.f) - Start.At;
					const float Back = Dot(Off, Start.X);
					if (Back < 2.f && std::fabs(Dot(Off, Start.Y)) < On.Half(Back) + 4.f)
					{
						continue;
					}
				}
				if (std::fabs(Bend) > (bOuter ? 0.017f : 0.024f))
				{
					// Bales in the corners, in two colours turn about.
					Copy C;
					C.At = Facing(On.At(S, D, Ground.Height(S, D) - 0.05f), Middle.Y * -Y);
					C.Main = static_cast<int>(S / 1.62f) % 6 < 3 ? Colours[0] : White;
					For("Bale", Stuff::Solid, true, 170.f).Copies.push_back(C);
					NextBoard[Side] = S + 4.f;
				}
				else if (S >= NextBoard[Side] && On.Canyon(S) < 0.5f)
				{
					NextBoard[Side] = S + 3.15f;
					if (static_cast<int>(S / 32.f) % 5 == 4)
					{
						continue;
					}
					Copy C;
					C.At = Facing(On.At(S, D + 0.3f * Y, Ground.Height(S, D + 0.3f * Y) - 0.02f), Middle.Y * -Y);
					C.Picture = (static_cast<int>(S / 32.f) + Side * 3) % 8;
					For("Sign_Board", Stuff::Sign, true, 260.f).Copies.push_back(C);
				}
			}
		}
		// Barriers beside the start straight.
		for (float S = -On.Chute() - 4.f; S < -14.f; S += 3.05f)
		{
			for (const float Y : {-1.f, 1.f})
			{
				const float D = Y * (On.Half(S) + 4.2f);
				const V3 Here = On.At(S, D, 0.f);
				bool bOpen = false;
				for (float Lap = On.Lap() - 140.f; Lap < On.Lap(); Lap += 3.f)
				{
					bOpen = bOpen || (On.Middle(Lap).At - Here).Length() < On.Half(Lap) + 4.6f;
				}
				if (bOpen)
				{
					continue; // the lap comes in here
				}
				Copy C;
				C.At = Facing(On.At(S, D, -0.02f), On.Middle(S).Y * -Y);
				C.Picture = (static_cast<int>((S + 400.f) / 15.2f) + (Y > 0.f ? 0 : 4)) % 8;
				For("Sign_Board", Stuff::Sign, true, 260.f).Copies.push_back(C);
			}
		}
		// Flags
		for (float S = 8.f; S < On.Lap() - 70.f; S += 13.f)
		{
			if (On.Canyon(S) > 0.3f)
			{
				continue;
			}
			const float Y = static_cast<int>(S / 13.f) % 2 ? 1.f : -1.f;
			const float D = Y * (On.Half(S) + 5.4f);
			Copy C = Bright();
			C.At = Turned(1.9f + Dice.In(-0.2f, 0.2f), 0.f, 0.f, On.At(S, D, Ground.Height(S, D)));
			C.Main = Colours[static_cast<size_t>(static_cast<int>(S / 13.f)) % Colours.size()];
			For("Flag", Stuff::Cloth, true, 300.f).Copies.push_back(C);
		}
		// Tyres where a corner tightens
		for (float S = 100.f; S < On.Lap() - 80.f; S += 1.05f)
		{
			if (std::fabs(On.Bend(S)) > 0.034f)
			{
				const float Y = On.Bend(S) > 0.f ? 1.f : -1.f;
				const float D = Y * (On.Half(S) + 3.5f);
				Copy C;
				C.At = Turned(Dice.In(0.f, 6.f), 0.f, 0.f, On.At(S, D, Ground.Height(S, D)));
				C.Second = static_cast<int>(S) % 2 ? Colours[0] : White;
				For("Tyres", Stuff::Solid, true, 150.f).Copies.push_back(C);
			}
		}
	}

	// ---- Plants and rocks -------------------------------------------------------------------------

	void Layout::Plants(const Tuning& Tune, const Track& On)
	{
		const auto Number = [&Tune](const char* Key) { return static_cast<int>(Tune.Number("World", "Plants", Key)); };
		const V3 Grey = Palette::Hex(Tune.Text("World", "Ground", "Rock"));
		const V3 Red = Palette::Hex(Tune.Text("World", "Ground", "RedRock"));
		const auto Slope = [&On](float X, float Y) { return std::hypot(On.Land(X + 1.f, Y) - On.Land(X - 1.f, Y), On.Land(X, Y + 1.f) - On.Land(X, Y - 1.f)) * 0.5f; };
		const auto IsStadium = [](float X, float Y) { return X > -240.f && X < 150.f && Y > -36.f && Y < 72.f; };
		const auto RedAt = [&On](float X, float Y) {
			const Track::Near By = On.Nearest(X, Y);
			return By.Chute || By.Away > 70.f ? 0.f : On.Canyon(By.S);
		};

		for (int I = 0, Tries = 0; I < Number("Pines") && Tries < 200000; ++Tries)
		{
			// Most of them near enough to matter.
			const float Reach = Dice.Share() < 0.62f ? 1.f : 2.2f;
			const float X = 50.f + Dice.In(-260.f, 300.f) * Reach;
			const float Y = -135.f + Dice.In(-260.f, 220.f) * Reach;
			const float Wood = Fractal(X * 0.014f, Y * 0.014f, 2, 81) + 0.55f * std::exp(-((X - 205.f) * (X - 205.f) + (Y + 112.f) * (Y + 112.f)) / 7000.f);
			const float Z = On.Land(X, Y);
			if (Wood < 0.02f || Track::Offshore(X, Y) > -46.f || IsStadium(X, Y) || On.Nearest(X, Y).Away < 17.5f || Z > 70.f || RedAt(X, Y) > 0.02f || Slope(X, Y) > 0.8f || On.Nearest(X, Y).S < 0.f)
			{
				continue;
			}
			Copy C;
			C.At = Turned(Dice.In(0.f, 6.28f), 0.f, 0.f, {X, Y, Z});
			C.Size = Dice.In(0.75f, 1.25f);
			For("Pine_" + std::to_string(Dice.Pick(3)), Stuff::Leaves, true, 0.f).Copies.push_back(C);
			++I;
		}
		for (int I = 0, Tries = 0; I < Number("Palms") && Tries < 60000; ++Tries)
		{
			const float X = Dice.In(-240.f, -70.f);
			const float Y = Dice.In(-400.f, 60.f);
			const float Sea = Track::Offshore(X, Y);
			if (Sea > -7.f || Sea < -60.f || On.Nearest(X, Y).Away < 13.5f || IsStadium(X, Y))
			{
				continue;
			}
			Copy C;
			C.At = Turned(Dice.In(0.f, 6.28f), 0.f, 0.f, {X, Y, On.Land(X, Y)});
			C.Size = Dice.In(0.8f, 1.35f);
			For("Palm_" + std::to_string(Dice.Pick(2)), Stuff::Leaves, true, 0.f).Copies.push_back(C);
			++I;
		}
		for (int I = 0, Tries = 0; I < Number("Rocks") && Tries < 60000; ++Tries)
		{
			const float X = Dice.In(-150.f, 300.f);
			const float Y = Dice.In(-340.f, 10.f);
			const Track::Near By = On.Nearest(X, Y);
			const float InCanyon = RedAt(X, Y);
			if (By.Away < 13.f || By.Chute || (InCanyon < 0.4f && Dice.Share() < 0.55f) || IsStadium(X, Y) || Track::Offshore(X, Y) > 3.f)
			{
				continue;
			}
			Copy C;
			C.At = Turned(Dice.In(0.f, 6.28f), Dice.In(-0.2f, 0.2f), Dice.In(-0.2f, 0.2f), {X, Y, On.Land(X, Y) - 0.15f});
			C.Size = Dice.In(0.5f, 1.3f) * (InCanyon > 0.4f ? 1.4f : 1.f) * (Dice.Share() < 0.1f ? 2.2f : 1.f);
			C.Main = Lerp(Grey, Red, InCanyon) * Dice.In(0.85f, 1.15f);
			For("Rock_" + std::to_string(Dice.Pick(3)), Stuff::Solid, true, 420.f).Copies.push_back(C);
			++I;
		}
		for (int I = 0, Tries = 0; I < Number("Bushes") && Tries < 60000; ++Tries)
		{
			const float X = Dice.In(-170.f, 320.f);
			const float Y = Dice.In(-350.f, 90.f);
			if (On.Nearest(X, Y).Away < 14.5f || Track::Offshore(X, Y) > -12.f || IsStadium(X, Y) || RedAt(X, Y) > 0.5f || Slope(X, Y) > 0.9f)
			{
				continue;
			}
			Copy C;
			C.At = Turned(Dice.In(0.f, 6.28f), 0.f, 0.f, {X, Y, On.Land(X, Y) - 0.1f});
			C.Size = Dice.In(0.5f, 1.5f);
			For("Bush", Stuff::Leaves, true, 300.f).Copies.push_back(C);
			++I;
		}
		// Grass, only beside the track, where it is close enough to see.
		for (int I = 0, Tries = 0; I < Number("Grass") && Tries < 400000; ++Tries)
		{
			const float S = Dice.In(0.f, On.Lap() - 70.f);
			const float Y = Dice.Pick(2) ? 1.f : -1.f;
			const float Off = 11.f + 24.f * Dice.Share() * Dice.Share();
			const V3 P = On.At(S, Y * (On.Half(S) + Off - 7.f), 0.f);
			const float Clump = Fractal(P.X * 0.09f, P.Y * 0.09f, 2, 82);
			const Track::Near By = On.Nearest(P.X, P.Y);
			if (Clump < -0.12f || On.Canyon(By.S) > 0.25f || By.Away < 10.4f || Track::Offshore(P.X, P.Y) > -20.f || IsStadium(P.X, P.Y))
			{
				continue;
			}
			const bool bDry = Fractal(P.X * 0.021f, P.Y * 0.021f, 3, 51) + Dice.In(-0.2f, 0.2f) > 0.12f;
			Copy C;
			C.At = Turned(Dice.In(0.f, 6.28f), 0.f, 0.f, {P.X, P.Y, 0.f});
			// The shoulder of the track is not quite the land there.
			const float Wide = On.Half(By.S);
			const float Blend = Smooth(Wide + 2.5f, Wide + 10.f, By.Away);
			C.At.At.Z = Lerp(On.Dirt(By.S, Dot(P - On.Middle(By.S).At, On.Middle(By.S).Y)), On.Land(P.X, P.Y), Blend) - 0.03f;
			C.Size = Dice.In(0.7f, 1.5f);
			For(bDry ? "Grass_1" : "Grass_0", Stuff::Leaves, false, 95.f).Copies.push_back(C);
			++I;
		}
	}

	// ---- Landmarks and things that move ---------------------------------------------------------------

	void Layout::Landmarks(const Track& On, const Land& Ground)
	{
		const auto Stand = [&On](float X, float North, float Turn) { return Turned(Turn, 0.f, 0.f, {X, -North, On.Land(X, -North)}); };
		const auto Put = [this](const char* Model, Stuff Made, const Place& P, const V3& Main, const V3& Second, float Size = 1.f, int Picture = 0) {
			Copy C;
			C.At = P;
			C.Main = Main;
			C.Second = Second;
			C.Size = Size;
			C.Picture = Picture;
			For(Model, Made, true, 0.f).Copies.push_back(C);
		};
		const V3 White{0.86f, 0.86f, 0.84f};
		const auto Shade = [this](int I) { return Colours[static_cast<size_t>(I) % Colours.size()]; };

		// Over the start, and the arches.
		const float Gantry = -On.Chute() + 34.f;
		Place Over = On.Middle(Gantry);
		Put("StartGantry", Stuff::Solid, Over, White, White);
		Place Board = Facing(On.At(Gantry - 0.7f, 0.f, 8.0f), On.Middle(Gantry).X * -1.f);
		Put("Sign_Board", Stuff::Sign, Board, White, White, 4.6f, 8);
		const auto ArchAt = [&](float S, int A, int B, float Size) {
			Place P = On.Middle(S);
			P.At.Z = std::min(Ground.Height(S, 11.f), Ground.Height(S, -11.f)) - 0.2f;
			Put("Arch", Stuff::Solid, P, Shade(A), Shade(B), Size);
			return P;
		};
		ArchAt(150.f, 1, 3, 1.f);
		ArchAt(842.f, 0, 2, 1.f);
		ArchAt(1236.f, 3, 1, 1.f);
		Place Line = ArchAt(On.Finish(), 0, 5, 1.22f);
		Line.At = On.At(On.Finish() - 1.5f, 0.f, Line.At.Z + 8.6f);
		Line.X = -Line.X;
		Line.Y = -Line.Y;
		Put("Sign_Board", Stuff::Sign, Line, White, White, 3.2f, 9);

		// A bridge of rock in the canyon.
		const V3 Red{0.80f, 0.29f, 0.13f};
		Place Bridge = On.Middle(536.f);
		Bridge.At.Z -= 0.5f;
		Put("RockArch", Stuff::Solid, Bridge, Red, Red);

		// Buses to jump over.
		for (const Jump& One : On.Jumps())
		{
			for (int I = 0; I < One.Buses; ++I)
			{
				const float S = One.At + One.Up + One.Flat * (static_cast<float>(I) + 0.5f) / static_cast<float>(One.Buses);
				Place P = Facing(On.At(S, 0.f, On.Dirt(S, 0.f) - 0.1f), On.Middle(S).Y * (I % 2 ? 1.f : -1.f));
				P.At = P.At - P.X * 0.6f;
				Put("Bus", Stuff::Solid, P, White, White, 1.12f);
			}
			if (One.Name == "BigOne" || One.Name == "FinishLine" || One.Name == "Holeshot")
			{
				for (const float Y : {-1.f, 1.f})
				{
					const float S = One.At + One.Up;
					const float D = Y * (On.Half(S) + 2.6f);
					Flames.push_back({S, On.At(S, D, Ground.Height(S, D))});
				}
			}
		}

		// Floodlights, on alternate sides.
		int Count = 0;
		for (float S = -120.f; S < On.Lap() - 60.f; S += 88.f)
		{
			if (S > -62.f && S < 8.f)
			{
				continue; // the lap comes in here
			}
			const float Y = Count++ % 2 ? 1.f : -1.f;
			float D = Y * (On.Half(S) + 12.5f);
			if (S < 130.f)
			{
				D = -(On.Half(S) + 11.f); // the other side is all seats
			}
			if (On.Canyon(S) > 0.2f)
			{
				D = Y * (On.Half(S) + 15.f);
			}
			const V3 Foot = On.At(S, D, 0.f);
			const Place Mid = On.Middle(S);
			Place P = Facing({Foot.X, Foot.Y, On.Land(Foot.X, Foot.Y) - 0.2f}, Mid.Y * (D > 0.f ? -1.f : 1.f));
			Put("Tower", Stuff::Solid, P, White, White);
			Put("TowerLamps", Stuff::Light, P, White, White);
			const V3 Head = P.Point({0.6f, 0.f, 17.9f});
			Lamps.push_back({Head, (Mid.At + Mid.X * 6.f - Head).Unit()});
		}

		// Where the teams are.
		for (int I = 0; I < 8; ++I)
		{
			Put("Truck", Stuff::Solid, Stand(-158.f + 7.5f * static_cast<float>(I), 60.f, 1.45f), Shade(I), Shade(I + 2));
			Put("Tent", Stuff::Solid, Stand(-157.f + 7.5f * static_cast<float>(I), 76.f, 1.45f), Shade(I), White);
		}
		LightHouse = Stand(-155.f, 352.f, 0.f).At;
		Put("Lighthouse", Stuff::Solid, Stand(-155.f, 352.f, 0.6f), White, White);
		LightHouse.Z += 22.9f;
		Place Fair = Stand(-34.f, -84.f, 0.35f);
		Put("FairFrame", Stuff::Solid, Fair, Shade(1), White);
		Fireworks = On.At(On.Finish(), -48.f, 0.f);

		// ---- What moves
		const auto Mover = [&](const char* Model, Stuff Made, int Kind, const V3& At, float Turn, float Phase, const V3& Main, const V3& Second) {
			Batch B{Model, Made, true, 0.f, {}};
			Copy C;
			C.Main = Main;
			C.Second = Second;
			B.Copies.push_back(C);
			Movers.push_back(B);
			Ways.push_back({Kind, At, Turn, Phase});
		};
		const float Sky[][3] = {{-60.f, 330.f, 62.f}, {60.f, 390.f, 90.f}, {150.f, 360.f, 48.f}, {300.f, 250.f, 70.f}, {330.f, 90.f, 96.f}, {250.f, -20.f, 58.f}, {90.f, -110.f, 80.f}, {-110.f, -120.f, 66.f}, {-230.f, 180.f, 74.f}, {-260.f, 330.f, 100.f}};
		for (int I = 0; I < 10; ++I)
		{
			Mover("Balloon", Stuff::Solid, Balloon, {Sky[I][0], -Sky[I][1], Sky[I][2]}, static_cast<float>(I) * 0.7f, static_cast<float>(I) * 1.7f, Shade(I), Shade(I + 3));
		}
		const V3 Hub = Fair.Point({0.f, 0.f, 17.2f});
		Mover("FairWheel", Stuff::Solid, Wheel, Hub, 0.35f, 0.f, Shade(0), Shade(1));
		Mover("FairBulbs", Stuff::Light, Wheel, Hub, 0.35f, 0.f, Shade(2), White);
		for (int I = 0; I < 12; ++I)
		{
			Mover("FairCabin", Stuff::Solid, Cabin, Hub, 0.35f, static_cast<float>(I) / 12.f * 2.f * Pi, Shade(I), White);
		}
		for (int I = 0; I < 9; ++I)
		{
			const float North = 20.f + 48.f * static_cast<float>(I);
			Mover("Boat", Stuff::Solid, Boat, {-250.f - Dice.In(0.f, 190.f), -North, -2.6f}, Dice.In(0.f, 6.f), Dice.In(0.f, 6.f), I % 3 ? White : Shade(I), Shade(I + 1));
		}
		Mover("Copter", Stuff::Solid, Helicopter, {}, 0.f, 0.f, Shade(0), White);
		Mover("Rotor", Stuff::Solid, Blades, {}, 0.f, 0.f, White, White);
		// One gate each.
		constexpr int Many = 40;
		const float Wide = 2.f * (On.Half(-On.Chute()) - 2.f) / static_cast<float>(Many - 1);
		for (int I = 0; I < Many; ++I)
		{
			Place P = On.Middle(-On.Chute() + 5.35f);
			P.At = On.At(-On.Chute() + 5.35f, (static_cast<float>(I) - 0.5f * static_cast<float>(Many - 1)) * Wide, 0.01f);
			Gates.push_back(P);
			Mover("Gate", Stuff::Solid, StartGate, P.At, 0.f, static_cast<float>(I), I % 2 ? Shade(0) : White, White);
		}
		Move(0.f, On.Middle(0.f).At, 0.f);
	}

	void Layout::Move(float Seconds, const V3& Leader, float GateDown)
	{
		constexpr float FairSpeed = 0.13f;
		// The helicopter keeps up with whoever is winning.
		const V3 Goal = Leader + V3{26.f * std::sin(Seconds * 0.17f), 26.f * std::cos(Seconds * 0.17f), 24.f + 3.f * std::sin(Seconds * 0.4f)};
		const V3 Off = Goal - Copter;
		Copter = bCopter && Off.Length() < 200.f ? Copter + Off * 0.03f : Goal;
		bCopter = true;
		if (std::hypot(Off.X, Off.Y) > 3.f)
		{
			CopterTurn += Wrap(std::atan2(Off.Y, Off.X) - CopterTurn) * 0.03f;
		}
		const Place Heli = Turned(CopterTurn, Clamp(-0.012f * std::hypot(Off.X, Off.Y), -0.3f, 0.f), 0.f, Copter);
		for (size_t I = 0; I < Movers.size(); ++I)
		{
			const Way& W = Ways[I];
			Place& P = Movers[I].Copies[0].At;
			const float T = Seconds + W.Phase * 9.f;
			switch (W.Kind)
			{
			case Balloon:
				P = Turned(W.Turn + 0.02f * T, 0.015f * std::sin(T * 0.4f), 0.02f * std::sin(T * 0.31f), W.At + V3{5.f * std::sin(T * 0.05f), 4.f * std::cos(T * 0.041f), 4.f * std::sin(T * 0.07f)});
				break;
			case Wheel: P = Turned(W.Turn, FairSpeed * Seconds, 0.f, W.At); break;
			case Cabin:
			{
				const Place Hub = Turned(W.Turn, 0.f, 0.f, W.At);
				const float A = FairSpeed * Seconds + W.Phase;
				P = Hub;
				P.At = Hub.Point({15.f * std::cos(A), 0.f, 15.f * std::sin(A)});
				break;
			}
			case Boat:
				P = Turned(W.Turn + 0.05f * std::sin(T * 0.1f), 0.03f * std::sin(T * 0.9f), 0.09f + 0.05f * std::sin(T * 0.7f), W.At + V3{std::cos(W.Turn), std::sin(W.Turn), 0.f} * (14.f * std::sin(T * 0.03f)) + V3{0.f, 0.f, 0.12f * std::sin(T * 0.8f)});
				break;
			case Helicopter: P = Heli; break;
			case Blades: P = Heli * Turned(std::fmod(Seconds * 31.f, 2.f * Pi), 0.f, 0.f, {0.10f, 0.f, 1.42f}); break;
			case StartGate: P = Gates[static_cast<size_t>(W.Phase)] * Turned(0.f, 1.5f * GateDown, 0.f); break;
			default: break;
			}
		}
	}
}
