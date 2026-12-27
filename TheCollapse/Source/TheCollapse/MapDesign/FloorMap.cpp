#include "MapDesign/FloorMap.h"

#include <algorithm>
#include <cstdlib>

namespace collapse
{
	namespace
	{
		/** The sides of the exit: how far each is from the middle, and how thick. In blocks, to match its model. */
		constexpr float DoorSide = 0.6f;
		constexpr float DoorPost = 0.12f;

		bool OnEdge(const FloorMap& Map, int CellIndex)
		{
			const int Column = CellIndex % Map.Columns;
			const int Row = CellIndex / Map.Columns;
			return Column == 0 || Row == 0 || Column == Map.Columns - 1 || Row == Map.Rows - 1;
		}

		/** P is at least Margin blocks inside the map. */
		bool WellInside(const FloorMap& Map, Vec P, float Margin)
		{
			const float Deep = static_cast<float>(Map.Rows) * Hex::RowStep;
			return P.X > Margin && P.Y > Margin && P.X < Map.Extent() - Margin && P.Y < Deep - Margin;
		}

		void ClearDisc(FloorMap& Map, Vec Center, float Radius)
		{
			for (const int I : Map.Near(Center, Radius))
			{
				Cell& C = Map.Cells[I];
				if (C.Kind != Tile::Bedrock && C.Arena < 0 && !OnEdge(Map, I))
				{
					C.Kind = Tile::Floor;
				}
			}
		}

		void CarveCaves(FloorMap& Map, const Tuning& Tune, Random& Rng)
		{
			const float Open = Tune.Number("MapDesign", "Caves", "OpenChance");
			const int Passes = Tune.Whole("MapDesign", "Caves", "Smoothing");
			for (int I = 0; I < Map.Count(); ++I)
			{
				if (!OnEdge(Map, I))
				{
					Map.Cells[I].Kind = Rng.Chance(Open) ? Tile::Floor : Tile::Rock;
				}
			}
			for (int Pass = 0; Pass < Passes; ++Pass)
			{
				// Each tile goes along with most of its surroundings: first out to two tiles away,
				// which gathers the noise into caverns, then just its neighbours, to round them off.
				const std::vector<Cell> Before = Map.Cells;
				const float Reach = Hex::Width * (Pass < Passes / 2 ? 2.1f : 1.1f);
				for (int I = 0; I < Map.Count(); ++I)
				{
					if (OnEdge(Map, I))
					{
						continue;
					}
					int Walls = 0;
					int Total = 0;
					for (const int Other : Map.Near(Map.CenterOf(I), Reach))
					{
						Walls += Before[Other].Kind != Tile::Floor ? 1 : 0;
						++Total;
					}
					Map.Cells[I].Kind = Walls * 2 > Total ? Tile::Rock : Tile::Floor;
				}
			}
		}

		void PlaceArenas(FloorMap& Map, const Tuning& Tune, int Wanted, Random& Rng)
		{
			const float R = Tune.Number("MapDesign", "Arena", "Radius");
			const float Uneven = Tune.Number("MapDesign", "Arena", "Unevenness");
			const float HalfPassage = Hex::Width * 1.05f;
			for (int Try = 0; Try < 400 && static_cast<int>(Map.Arenas.size()) < Wanted; ++Try)
			{
				Arena A;
				A.Middle = Rng.Int(0, Map.Count() - 1);
				A.Center = Map.CenterOf(A.Middle);
				A.Radius = R;
				bool Clash = !WellInside(Map, A.Center, R + 6.f);
				for (const Arena& Other : Map.Arenas)
				{
					Clash = Clash || (A.Center - Other.Center).Length() < 2.f * R + 9.f;
				}
				if (Clash)
				{
					continue;
				}
				const int8_t Id = static_cast<int8_t>(Map.Arenas.size());
				// An uneven floor, with a straight passage out to the gateway on one side.
				const Vec Way = Hex::SideNormal(Rng.Int(0, 5));
				const float Turn = Rng.Range(0.f, 6.28f);
				const std::vector<int> Around = Map.Near(A.Center, R + 0.01f);
				for (const int I : Around)
				{
					const Vec Offset = Map.CenterOf(I) - A.Center;
					const float Angle = std::atan2(Offset.Y, Offset.X);
					const float Wave = 0.5f + 0.3f * std::sin(3.f * Angle + Turn) + 0.2f * std::sin(5.f * Angle + 2.f * Turn);
					const float Out = Offset.Dot(Way);
					const float Across = std::fabs(Offset.X * Way.Y - Offset.Y * Way.X);
					if ((Out > 0.f && Across <= HalfPassage) || Offset.Length() <= R * (1.f - Uneven * Wave))
					{
						Map.Cells[I].Arena = Id;
						Map.Cells[I].Kind = Tile::Floor;
					}
				}
				// Undiggable rock all round it, except across the end of the passage.
				for (const int I : Around)
				{
					if (Map.Cells[I].Arena != Id || Map.Cells[I].Kind != Tile::Floor)
					{
						continue;
					}
					for (int Side = 0; Side < 6; ++Side)
					{
						const int Next = Map.Neighbour(I, Side);
						if (Map.Cells[Next].Arena == Id)
						{
							continue;
						}
						const Vec Offset = Map.CenterOf(Next) - A.Center;
						const float Across = std::fabs(Offset.X * Way.Y - Offset.Y * Way.X);
						const bool Gateway = Offset.Dot(Way) > R * 0.8f && Across <= HalfPassage;
						Map.Cells[Next].Arena = Id;
						Map.Cells[Next].Kind = Gateway ? Tile::Gate : Tile::Bedrock;
						if (Gateway)
						{
							A.GateCells.push_back(Next);
						}
					}
				}
				ClearDisc(Map, A.Center + Way * (R + 2.4f), 2.4f);
				Map.Arenas.push_back(A);
			}
		}

		/** Any rooms past the first Wanted turn out to be caves after all. Returns where they are. */
		std::vector<Vec> EmptySpares(FloorMap& Map, int Wanted)
		{
			std::vector<Vec> Spares;
			for (size_t Room = static_cast<size_t>(Wanted); Room < Map.Arenas.size(); ++Room)
			{
				Spares.push_back(Map.Arenas[Room].Center);
			}
			for (Cell& C : Map.Cells)
			{
				if (C.Arena >= Wanted)
				{
					C.Arena = -1;
					C.Kind = C.Kind == Tile::Gate ? Tile::Floor : C.Kind;
				}
			}
			Map.Arenas.resize(std::min(Map.Arenas.size(), static_cast<size_t>(Wanted)));
			return Spares;
		}

		bool FreeSpot(const FloorMap& Map, Vec P, float Clearance)
		{
			if (!WellInside(Map, P, Clearance + 1.5f * Hex::Width))
			{
				return false;
			}
			const std::vector<int> Around = Map.Near(P, Clearance + Hex::Width);
			return std::none_of(Around.begin(), Around.end(), [&Map](int I) { return Map.Cells[I].Arena >= 0 || Map.Cells[I].Chamber >= 0; });
		}

		/** Room is the boss room to put the exit in, or -1 for somewhere of its own. */
		void PlaceStartAndExit(FloorMap& Map, const Tuning& Tune, int Room, Random& Rng)
		{
			// Against the wall at the top of the screen, so that its front looks out over the room.
			const int Inside = Room >= 0 ? Map.IndexAt(Map.Arenas[Room].Center + FloorMap::Inwards * 3.4f) : -1;
			const float Clearing = Tune.Number("MapDesign", "Placement", "StartClearing");
			const float Wanted = Tune.Number("MapDesign", "Placement", "ExitDistance") * Map.Extent();
			int Start = Map.Count() / 2 + Map.Columns / 2;
			int Exit = 3 * Map.Columns + 3;
			float Best = -1.f;
			// Random pairs; the first far enough apart wins, otherwise the furthest pair found.
			for (int Try = 0; Try < 3000 && Best < Wanted; ++Try)
			{
				const int A = Rng.Int(0, Map.Count() - 1);
				const int B = Inside >= 0 ? Inside : Rng.Int(0, Map.Count() - 1);
				const float D = (Map.CenterOf(A) - Map.CenterOf(B)).Length();
				if (D > Best && FreeSpot(Map, Map.CenterOf(A), Clearing) && (Inside >= 0 || FreeSpot(Map, Map.CenterOf(B), Hex::Width)))
				{
					Best = D;
					Start = A;
					Exit = B;
				}
			}
			Map.Start = Map.CenterOf(Start);
			Map.Exit = Map.CenterOf(Exit);
			ClearDisc(Map, Map.Start, Clearing);
			ClearDisc(Map, Map.Exit, Hex::Width * 1.1f);
			Map.Cells[Exit].Kind = Tile::Exit;
		}

		void PlaceVeins(FloorMap& Map, float Share, int Length, Tile Ore, Random& Rng)
		{
			int Solid = 0;
			for (const Cell& C : Map.Cells)
			{
				Solid += C.Kind == Tile::Rock ? 1 : 0;
			}
			int Left = static_cast<int>(static_cast<float>(Solid) * Share);
			for (int Try = 0; Try < 20000 && Left > 0; ++Try)
			{
				int I = Rng.Int(0, Map.Count() - 1);
				for (int Step = 0; Step < Length && Left > 0 && I >= 0 && Map.Cells[I].Kind == Tile::Rock; ++Step)
				{
					Map.Cells[I].Kind = Ore;
					--Left;
					I = Map.Neighbour(I, Rng.Int(0, 5));
				}
			}
		}

		/** A few more seams close to the exit, so that getting there early is worth something. */
		void PlaceSeams(FloorMap& Map, float Reach, int Tiles, int Length, Tile Ore, Random& Rng)
		{
			const std::vector<int> Around = Map.Near(Map.Exit, Reach);
			for (int Try = 0; Try < 400 && Tiles > 0; ++Try)
			{
				int I = Around[Rng.Int(0, static_cast<int>(Around.size()) - 1)];
				for (int Step = 0; Step < Length && Tiles > 0 && I >= 0 && Map.Cells[I].Kind == Tile::Rock; ++Step)
				{
					Map.Cells[I].Kind = Ore;
					--Tiles;
					I = Map.Neighbour(I, Rng.Int(0, 5));
				}
			}
		}

		/** Pockets of something softer in the plain rock. Size is how far across they are, in blocks. */
		void PlaceSoil(FloorMap& Map, const Tuning& Tune, const char* Section, Soil Made, Random& Rng)
		{
			int Plain = 0;
			for (const Cell& C : Map.Cells)
			{
				Plain += C.Kind == Tile::Rock ? 1 : 0;
			}
			int Left = static_cast<int>(static_cast<float>(Plain) * Tune.Number("MapDesign", Section, "Share"));
			const float Size = Tune.Number("MapDesign", Section, "Size");
			for (int Try = 0; Try < 4000 && Left > 0; ++Try)
			{
				const int Middle = Rng.Int(0, Map.Count() - 1);
				if (Map.Cells[Middle].Kind != Tile::Rock)
				{
					continue;
				}
				const Vec Center = Map.CenterOf(Middle);
				const float Radius = Size * 0.5f * Rng.Range(0.6f, 1.3f);
				for (const int I : Map.Near(Center, Radius))
				{
					Cell& C = Map.Cells[I];
					// Ragged round the outside.
					if (Left > 0 && C.Kind == Tile::Rock && C.Made == Soil::Firm && (Map.CenterOf(I) - Center).Length() < Radius * Rng.Range(0.7f, 1.2f))
					{
						C.Made = Made;
						--Left;
					}
				}
			}
		}

		/** Rooms with brick walls, out of everybody's way, with a bit of a clearing in front so that they can be found. */
		void PlaceChambers(FloorMap& Map, const Tuning& Tune, int Wanted, Random& Rng)
		{
			for (int Try = 0; Try < 1500 && static_cast<int>(Map.Chambers.size()) < Wanted; ++Try)
			{
				Chamber Room;
				Room.Radius = Rng.Range(Tune.Number("Rooms", "Rooms", "Smallest"), Tune.Number("Rooms", "Rooms", "Largest"));
				Room.Center = Map.CenterOf(Rng.Int(0, Map.Count() - 1));
				Room.Way = static_cast<WayIn>(Rng.Int(0, 2));
				// The front is always on a side that you can see from where you are looking.
				do
				{
					Room.Front = Hex::SideNormal(Rng.Int(0, 5));
				}
				while (Room.Front.Dot(FloorMap::Inwards) > -0.2f);
				const float Outside = Room.Radius + 2.2f;
				if ((Room.Center - Map.Start).Length() < Outside + 7.f || (Room.Center - Map.Exit).Length() < Outside + 3.f || !FreeSpot(Map, Room.Center, Outside + 1.5f))
				{
					continue;
				}
				const std::vector<Cell> Before = Map.Cells;
				const int8_t Id = static_cast<int8_t>(Map.Chambers.size());
				const std::vector<int> Inside = Map.Near(Room.Center, Room.Radius);
				for (const int I : Inside)
				{
					Map.Cells[I] = Cell();
					Map.Cells[I].Kind = Tile::Floor;
					Map.Cells[I].Chamber = Id;
				}
				float Best = -1.f;
				for (const int I : Inside)
				{
					for (int Side = 0; Side < 6; ++Side)
					{
						const int Next = Map.Neighbour(I, Side);
						if (Map.Cells[Next].Chamber == Id)
						{
							continue;
						}
						Map.Cells[Next] = Cell();
						Map.Cells[Next].Kind = Tile::Brick;
						Map.Cells[Next].Chamber = Id;
					}
				}
				for (const int I : Map.Near(Room.Center, Outside))
				{
					// The door is wherever the wall faces the clearing most squarely.
					const float Faces = Map.Cells[I].Kind == Tile::Brick && Map.Cells[I].Chamber == Id ? (Map.CenterOf(I) - Room.Center).Unit().Dot(Room.Front) : -1.f;
					if (Faces > Best)
					{
						Best = Faces;
						Room.Door = I;
					}
				}
				const Vec Step = Map.CenterOf(Room.Door) + Room.Front * Hex::Width;
				for (const int I : Map.Near(Step + Room.Front * 0.6f, 1.7f))
				{
					if (Map.Cells[I].Chamber < 0 && Map.Cells[I].Arena < 0)
					{
						Map.Cells[I].Kind = Tile::Floor;
					}
				}
				if (!Map.Reachable(Map.IndexAt(Step)) || !Map.ExitReachable())
				{
					Map.Cells = Before;
					continue;
				}
				Room.Face = Room.Door;
				Room.Door = Room.Way == WayIn::Lock ? Room.Door : -1;
				Map.Chambers.push_back(Room);
			}
		}

		void PlacePools(FloorMap& Map, float Share, Random& Rng)
		{
			int Open = 0;
			for (const Cell& C : Map.Cells)
			{
				Open += C.Kind == Tile::Floor && C.Arena < 0 ? 1 : 0;
			}
			int Left = static_cast<int>(static_cast<float>(Open) * Share);
			for (int Try = 0; Try < 20000 && Left > 0; ++Try)
			{
				const int I = Rng.Int(0, Map.Count() - 1);
				const Vec P = Map.CenterOf(I);
				if ((P - Map.Start).Length() < 5.f || (P - Map.Exit).Length() < 4.f || !FreeSpot(Map, P, 4.f))
				{
					continue;
				}
				const int Side = Rng.Int(0, 5);
				for (const int Part : {I, Map.Neighbour(I, Side), Map.Neighbour(I, (Side + 1) % 6)})
				{
					if (Map.Cells[Part].Kind == Tile::Floor)
					{
						Map.Cells[Part].Kind = Tile::Pool;
						--Left;
					}
				}
			}
		}
	}

	Biome BiomeFromName(const std::string& Name)
	{
		return Name == "Ice" ? Biome::Ice : Name == "Lava" ? Biome::Lava : Biome::Stone;
	}

	const char* BiomeName(Biome Theme)
	{
		return Theme == Biome::Ice ? "Ice" : Theme == Biome::Lava ? "Lava" : "Stone";
	}

	int FloorPlan::Count(const Tuning& Tune)
	{
		return static_cast<int>(Tune.Sections("Floors", "Floor").size());
	}

	FloorPlan FloorPlan::Read(const Tuning& Tune, int Number)
	{
		const std::string Section = "Floor" + std::to_string(Number);
		FloorPlan P;
		P.Number = Number;
		P.Theme = BiomeFromName(Tune.Text("Floors", Section, "Biome"));
		// Below about 40 there is no room for a boss arena, a start and an exit.
		P.Size = std::max(40, Tune.Whole("Floors", Section, "Size"));
		P.TimeLimit = Tune.Number("Floors", Section, "TimeLimit");
		P.Arenas = Tune.Whole("Floors", Section, "Arenas");
		P.Enemies = Tune.Whole("Floors", Section, "Enemies");
		P.Rooms = Tune.Whole("Floors", Section, "Rooms");
		P.Mobs = Tune.Has("Floors", Section, "Mobs") ? Tune.Text("Floors", Section, "Mobs") : "";
		P.EnemyPower = Tune.Number("Floors", Section, "EnemyPower");
		P.ExitLocked = Tune.Whole("Floors", Section, "ExitLocked") != 0;
		P.Shop = Tune.Whole("Floors", Section, "Shop") != 0;
		P.BossDoor = Number >= Tune.Whole("MapDesign", "Arena", "DoorFromFloor") ? Tune.Number("MapDesign", "Arena", "DoorChance") : 0.f;
		return P;
	}

	// ---- Hexagons -------------------------------------------------------------------

	Vec FloorMap::CenterOf(int CellIndex) const
	{
		const int Column = CellIndex % Columns;
		const int Row = CellIndex / Columns;
		return {(static_cast<float>(Column) + (Row % 2 == 0 ? 0.5f : 1.f)) * Hex::Width, static_cast<float>(Row) * Hex::RowStep + Hex::Side};
	}

	int FloorMap::IndexAt(Vec P) const
	{
		// The nearest centre, which can only be in this row or one beside it.
		const int Guess = static_cast<int>(std::lround((P.Y - Hex::Side) / Hex::RowStep));
		int Best = 0;
		float BestDistance = 1e18f;
		for (int Near = Guess - 1; Near <= Guess + 1; ++Near)
		{
			const int Row = std::max(0, std::min(Rows - 1, Near));
			const float Shift = Row % 2 == 0 ? 0.5f : 1.f;
			const int Column = std::max(0, std::min(Columns - 1, static_cast<int>(std::lround(P.X / Hex::Width - Shift))));
			const int Candidate = Row * Columns + Column;
			const Vec Offset = CenterOf(Candidate) - P;
			if (Offset.Dot(Offset) < BestDistance)
			{
				BestDistance = Offset.Dot(Offset);
				Best = Candidate;
			}
		}
		return Best;
	}

	int FloorMap::Find(Vec P) const
	{
		const int Nearest = IndexAt(P);
		Vec Away;
		return Hex::Gap(P - CenterOf(Nearest), Away) <= 1e-3f ? Nearest : -1;
	}

	int FloorMap::Neighbour(int CellIndex, int Side) const
	{
		const int Column = CellIndex % Columns;
		const int Row = CellIndex / Columns;
		const int Odd = Row % 2;
		// Sides in the order of Hex::SideNormal: right, then round by sixths.
		const int StepColumn[6] = {1, Odd, Odd - 1, -1, Odd - 1, Odd};
		const int StepRow[6] = {0, 1, 1, 0, -1, -1};
		const int NewColumn = Column + StepColumn[Side];
		const int NewRow = Row + StepRow[Side];
		return NewColumn < 0 || NewRow < 0 || NewColumn >= Columns || NewRow >= Rows ? -1 : NewRow * Columns + NewColumn;
	}

	std::vector<int> FloorMap::Near(Vec P, float Radius) const
	{
		std::vector<int> Out;
		const int Low = std::max(0, static_cast<int>(std::floor((P.Y - Hex::Side - Radius) / Hex::RowStep)));
		const int High = std::min(Rows - 1, static_cast<int>(std::ceil((P.Y - Hex::Side + Radius) / Hex::RowStep)));
		const int Left = std::max(0, static_cast<int>(std::floor((P.X - Radius) / Hex::Width - 1.f)));
		const int Right = std::min(Columns - 1, static_cast<int>(std::ceil((P.X + Radius) / Hex::Width)));
		for (int Row = Low; Row <= High; ++Row)
		{
			for (int Column = Left; Column <= Right; ++Column)
			{
				const Vec Offset = CenterOf(Row * Columns + Column) - P;
				if (Offset.Dot(Offset) <= Radius * Radius)
				{
					Out.push_back(Row * Columns + Column);
				}
			}
		}
		return Out;
	}

	bool FloorMap::Solid(int CellIndex) const
	{
		if (CellIndex < 0)
		{
			return true;
		}
		const Cell& C = Cells[CellIndex];
		switch (C.Kind)
		{
		case Tile::Rock:
		case Tile::Gold:
		case Tile::Gem:
		case Tile::Bedrock:
		case Tile::Brick:
			return true;
		case Tile::Gate:
			return Arenas[C.Arena].State == ArenaState::Sealed || Arenas[C.Arena].State == ArenaState::Closing;
		default:
			return false;
		}
	}

	bool FloorMap::SolidAt(Vec P) const
	{
		return Solid(Find(P));
	}

	float FloorMap::Overlap(Vec P, float Radius, Vec& Away) const
	{
		float Worst = 0.f;
		// This runs for every body on every step, so it looks at rows directly instead of using Near.
		const float Reach = Radius + Hex::Side;
		const int Low = std::max(0, static_cast<int>(std::floor((P.Y - Hex::Side - Reach) / Hex::RowStep)));
		const int High = std::min(Rows - 1, static_cast<int>(std::ceil((P.Y - Hex::Side + Reach) / Hex::RowStep)));
		const int Left = std::max(0, static_cast<int>(std::floor((P.X - Reach) / Hex::Width - 1.f)));
		const int Right = std::min(Columns - 1, static_cast<int>(std::ceil((P.X + Reach) / Hex::Width)));
		for (int Row = Low; Row <= High; ++Row)
		{
			for (int Column = Left; Column <= Right; ++Column)
			{
				const int I = Row * Columns + Column;
				const Vec Offset = P - CenterOf(I);
				if (Offset.Dot(Offset) > Reach * Reach || !Solid(I))
				{
					continue;
				}
				Vec Out;
				const float Deep = Radius - Hex::Gap(Offset, Out);
				if (Deep > Worst)
				{
					Worst = Deep;
					Away = Out;
				}
			}
		}
		for (const Post& Thing : Posts)
		{
			const Vec Offset = P - Thing.Pos;
			const float Deep = Radius + Thing.Radius - Offset.Length();
			if (Deep > Worst)
			{
				Worst = Deep;
				Away = Offset.Length() > 1e-3f ? Offset.Unit() : Vec{1.f, 0.f};
			}
		}
		return Worst;
	}

	bool FloorMap::Diggable(int CellIndex) const
	{
		const Cell& C = Cells[CellIndex];
		return C.Kind == Tile::Rock || C.Kind == Tile::Gold || C.Kind == Tile::Gem || (C.Kind == Tile::Brick && Chambers[C.Chamber].Way == WayIn::Strength);
	}

	int FloorMap::ArenaAt(Vec P) const
	{
		const Cell& C = Cells[IndexAt(P)];
		return C.Kind == Tile::Gate ? -1 : C.Arena;
	}

	int FloorMap::ChamberAt(Vec P) const
	{
		const int I = Find(P);
		if (I < 0 || Cells[I].Chamber < 0)
		{
			return -1;
		}
		const int Room = Cells[I].Chamber;
		return (CenterOf(I) - Chambers[Room].Center).Length() <= Chambers[Room].Radius ? Room : -1;
	}

	bool FloorMap::ClearLine(Vec From, Vec To) const
	{
		const Vec Delta = To - From;
		const int Steps = std::max(1, static_cast<int>(Delta.Length() / 0.2f));
		for (int Step = 1; Step < Steps; ++Step)
		{
			if (Solid(IndexAt(From + Delta * (static_cast<float>(Step) / static_cast<float>(Steps)))))
			{
				return false;
			}
		}
		return true;
	}

	std::vector<int> FloorMap::WalkDistances(const std::vector<Vec>& Sources) const
	{
		std::vector<int> Distance(Cells.size(), -1);
		std::vector<int> Queue;
		for (const Vec& P : Sources)
		{
			const int I = IndexAt(P);
			if (Distance[I] < 0)
			{
				Distance[I] = 0;
				Queue.push_back(I);
			}
		}
		for (size_t Head = 0; Head < Queue.size(); ++Head)
		{
			for (int Side = 0; Side < 6; ++Side)
			{
				const int Next = Neighbour(Queue[Head], Side);
				if (Next >= 0 && Distance[Next] < 0 && !Solid(Next) && Cells[Next].Kind != Tile::Pool)
				{
					Distance[Next] = Distance[Queue[Head]] + 1;
					Queue.push_back(Next);
				}
			}
		}
		return Distance;
	}

	bool FloorMap::Reachable(int Goal) const
	{
		std::vector<char> Visited(Cells.size(), 0);
		std::vector<int> Queue{IndexAt(Start)};
		Visited[Queue[0]] = 1;
		const int Room = Cells[Goal].Arena; // the one it is in, if it is in one
		for (size_t Head = 0; Head < Queue.size(); ++Head)
		{
			if (Queue[Head] == Goal)
			{
				return true;
			}
			for (int Side = 0; Side < 6; ++Side)
			{
				const int Next = Neighbour(Queue[Head], Side);
				if (Next < 0 || Visited[Next])
				{
					continue;
				}
				const Cell& C = Cells[Next];
				if (C.Kind != Tile::Bedrock && C.Kind != Tile::Pool && C.Kind != Tile::Brick && (C.Arena < 0 || C.Arena == Room))
				{
					Visited[Next] = 1;
					Queue.push_back(Next);
				}
			}
		}
		return false;
	}

	void FloorMap::StandDoor()
	{
		const Vec Across{Inwards.Y, -Inwards.X};
		for (const float Side : {-1.f, 1.f})
		{
			Posts.push_back({Furniture::Space, Exit + Across * (Side * DoorSide), Inwards, DoorPost});
		}
	}

	int FloorMap::ThroughDoor(Vec From, Vec To) const
	{
		const float Before = (From - Exit).Dot(Inwards);
		const float After = (To - Exit).Dot(Inwards);
		const Vec Across{Inwards.Y, -Inwards.X};
		// Nobody walks further than this in one go, so anything longer was magic.
		if (std::fabs((To - Exit).Dot(Across)) > DoorSide || (To - From).Length() > 0.5f)
		{
			return 0;
		}
		return Before < 0.f && After >= 0.f ? 1 : Before >= 0.f && After < 0.f ? -1 : 0;
	}

	std::vector<int> FloorMap::BuriedIn(int Room) const
	{
		std::vector<int> Out;
		for (int I = 0; I < Count(); ++I)
		{
			if (Cells[I].Buried && Cells[I].Arena == Room)
			{
				Out.push_back(I);
			}
		}
		return Out;
	}

	int FloorMap::Bury(int Room, int Count, int Loose, float Tough, Random& Rng)
	{
		std::vector<int> Walls;
		for (int I = 0; I < this->Count(); ++I)
		{
			if (Cells[I].Arena == Room && Cells[I].Kind == Tile::Bedrock)
			{
				Walls.insert(Walls.begin() + Rng.Int(0, static_cast<int>(Walls.size())), I);
			}
		}
		std::vector<int> Chosen;
		for (const int Wall : Walls)
		{
			const bool Home = static_cast<int>(Chosen.size()) < Count;
			if (!Home && static_cast<int>(Chosen.size()) >= Loose)
			{
				break;
			}
			// Digging this out must not open a way out of the room, so whatever is behind it becomes solid too.
			bool Fits = std::none_of(Chosen.begin(), Chosen.end(), [&](int Other) { return Other == Wall || (Home && (CenterOf(Other) - CenterOf(Wall)).Length() < 3.5f); });
			std::vector<int> Behind;
			for (int Side = 0; Side < 6 && Fits; ++Side)
			{
				const int Next = Neighbour(Wall, Side);
				Fits = Next >= 0 && Cells[Next].Kind != Tile::Gate && Cells[Next].Kind != Tile::Exit && Cells[Next].Kind != Tile::Pool &&
					(Cells[Next].Arena < 0 || Cells[Next].Arena == Room) && Next != IndexAt(Start) &&
					std::none_of(EnemySpawns.begin(), EnemySpawns.end(), [&](Vec P) { return IndexAt(P) == Next; });
				if (Fits && Cells[Next].Arena < 0)
				{
					Behind.push_back(Next);
				}
			}
			if (!Fits)
			{
				continue;
			}
			const std::vector<Cell> Before = Cells;
			for (const int Next : Behind)
			{
				Cells[Next].Kind = Tile::Bedrock;
				Cells[Next].Arena = static_cast<int8_t>(Room);
			}
			if (!ExitReachable())
			{
				Cells = Before;
				continue;
			}
			Cells[Wall].Kind = Tile::Rock;
			Cells[Wall].Made = Soil::Firm;
			Cells[Wall].Buried = Home;
			Cells[Wall].Health = Tough;
			Chosen.push_back(Wall);
		}
		return std::min(Count, static_cast<int>(Chosen.size()));
	}

	bool FloorMap::FindShop(float Near, float Far, Vec& Center, Random& Rng)
	{
		constexpr float Room = 3.3f;
		for (int Try = 0; Try < 4000; ++Try)
		{
			const Vec P = CenterOf(Rng.Int(0, Count() - 1));
			const float Away = (P - Start).Length();
			if (Away < Near || Away > Far || (P - Exit).Length() < 6.f || !FreeSpot(*this, P, Room))
			{
				continue;
			}
			for (const int I : this->Near(P, Room))
			{
				Cells[I].Kind = Tile::Floor;
				Cells[I].Health = 0.f;
			}
			EnemySpawns.erase(std::remove_if(EnemySpawns.begin(), EnemySpawns.end(), [P](Vec Spawn) { return (Spawn - P).Length() < 7.f; }), EnemySpawns.end());
			Center = P;
			return true;
		}
		return false;
	}

	FloorMap FloorMap::Rest(Vec& Center)
	{
		FloorMap Map;
		Map.Columns = 24;
		Map.Rows = static_cast<int>(std::lround(24.f * Hex::Width / Hex::RowStep));
		Map.Cells.assign(static_cast<size_t>(Map.Columns) * static_cast<size_t>(Map.Rows), Cell());
		Center = Map.CenterOf(Map.IndexAt({Map.Extent() * 0.5f, Map.Extent() * 0.5f}));
		for (int I = 0; I < Map.Count(); ++I)
		{
			const Vec Off = Map.CenterOf(I) - Center;
			const float Angle = std::atan2(Off.Y, Off.X);
			const bool Open = Off.Length() < 6.6f + 0.7f * std::sin(3.f * Angle + 1.f) + 0.4f * std::sin(7.f * Angle);
			Map.Cells[I].Kind = Open ? Tile::Floor : Tile::Bedrock;
			Map.Cells[I].Seen = Off.Length() < 9.f;
		}
		// In at one side of the screen and out at the other.
		const Vec Right{-0.707f, 0.707f};
		Map.Start = Map.CenterOf(Map.IndexAt(Center - Right * 4.6f));
		Map.Exit = Map.CenterOf(Map.IndexAt(Center + Right * 4.8f));
		Map.Cells[Map.IndexAt(Map.Exit)].Kind = Tile::Exit;
		return Map;
	}

	FloorMap FloorMap::Training(const Tuning& Tune, Vec& Center)
	{
		FloorMap Map = Rest(Center);
		const Vec Up{0.707f, 0.707f};
		const Vec Right{-0.707f, 0.707f};
		const float Tough = Tune.Number("MapDesign", BiomeName(Biome::Stone), "BlockHealth");
		for (int I = 0; I < Map.Count(); ++I)
		{
			Cell& C = Map.Cells[I];
			const Vec Off = Map.CenterOf(I) - Center;
			C.Seen = Off.Length() < 11.f;
			const float High = Off.Dot(Up);
			const float Across = Off.Dot(Right);
			if (C.Kind != Tile::Bedrock || Off.Length() > 8.4f || High < 1.f)
			{
				continue;
			}
			// Along the back, where they can be seen: plain rock, then gold, and then what cannot be dug.
			if (Across < 0.6f)
			{
				C.Kind = Tile::Rock;
				C.Health = Tough;
			}
			else if (Across < 2.8f)
			{
				C.Kind = Tile::Gold;
				C.Health = Tough * Tune.Number("MapDesign", "Ore", "Toughness");
			}
		}
		return Map;
	}

	// ---- Building a floor -------------------------------------------------------------

	int FloorMap::HitsToBreak(const Tuning& Tune, const FloorPlan& Plan, float Digging)
	{
		return Digging <= 0.f ? 999 : static_cast<int>(std::ceil(Tune.Number("MapDesign", BiomeName(Plan.Theme), "BlockHealth") / Digging - 1e-4f));
	}

	FloorMap FloorMap::Generate(const Tuning& Tune, const FloorPlan& Plan, Random& Rng)
	{
		const std::string Theme = BiomeName(Plan.Theme);
		FloorMap Map;
		std::vector<Vec> Spares;
		Random Luck = Rng;
		const bool Through = Plan.Arenas > 0 && Luck.Chance(Plan.BossDoor);
		for (int Attempt = 0; Attempt < 20; ++Attempt)
		{
			Map = FloorMap();
			Map.Columns = Plan.Size;
			Map.Rows = static_cast<int>(std::lround(static_cast<float>(Plan.Size) * Hex::Width / Hex::RowStep));
			Map.Cells.assign(static_cast<size_t>(Map.Columns) * static_cast<size_t>(Map.Rows), Cell());
			for (int I = 0; I < Map.Count(); ++I)
			{
				Map.Cells[I].Kind = OnEdge(Map, I) ? Tile::Bedrock : Tile::Rock;
			}
			CarveCaves(Map, Tune, Rng);
			PlaceArenas(Map, Tune, Plan.Arenas + Tune.Whole("MapDesign", "Obsidian", "Decoys"), Rng);
			PlaceStartAndExit(Map, Tune, Through && !Map.Arenas.empty() ? 0 : -1, Rng);
			Spares = EmptySpares(Map, Plan.Arenas);
			PlaceVeins(Map, Tune.Number("MapDesign", "Obsidian", "Share"), Tune.Whole("MapDesign", "Obsidian", "Length"), Tile::Bedrock, Rng);
			PlacePools(Map, Tune.Number("MapDesign", Theme, "PoolShare"), Rng);
			PlaceChambers(Map, Tune, Plan.Rooms, Rng);
			if (static_cast<int>(Map.Arenas.size()) == Plan.Arenas && Map.ExitReachable())
			{
				break;
			}
		}
		PlaceVeins(Map, Tune.Number("MapDesign", "Veins", "GoldShare"), Tune.Whole("MapDesign", "Veins", "GoldLength"), Tile::Gold, Rng);
		PlaceVeins(Map, Tune.Number("MapDesign", "Veins", "GemShare"), Tune.Whole("MapDesign", "Veins", "GemLength"), Tile::Gem, Rng);
		const float Reach = Tune.Number("MapDesign", "ExitSeams", "Reach");
		PlaceSeams(Map, Reach, Tune.Whole("MapDesign", "ExitSeams", "Gold"), Tune.Whole("MapDesign", "Veins", "GoldLength"), Tile::Gold, Rng);
		PlaceSeams(Map, Reach, Tune.Whole("MapDesign", "ExitSeams", "Gems"), Tune.Whole("MapDesign", "Veins", "GemLength"), Tile::Gem, Rng);

		PlaceSoil(Map, Tune, "Sand", Soil::Sand, Rng);
		PlaceSoil(Map, Tune, "Dirt", Soil::Dirt, Rng);

		const float Tough = Tune.Number("MapDesign", Theme, "BlockHealth");
		const float Soft[] = {1.f, Tune.Number("MapDesign", "Dirt", "Toughness"), Tune.Number("MapDesign", "Sand", "Toughness")};
		const float OreTough = Tough * Tune.Number("MapDesign", "Ore", "Toughness");
		for (Cell& C : Map.Cells)
		{
			C.Health = C.Kind == Tile::Rock ? Tough * Soft[static_cast<int>(C.Made)] : (C.Kind == Tile::Gold || C.Kind == Tile::Gem) ? OreTough : 0.f;
		}

		for (Cell& C : Map.Cells)
		{
			if (C.Kind == Tile::Brick)
			{
				const WayIn Way = Map.Chambers[C.Chamber].Way;
				C.Health = Tune.Number("Rooms", "Rooms", Way == WayIn::Strength ? "BrickHealth" : Way == WayIn::Magic ? "RuneHealth" : "LockHealth");
			}
		}

		const float Safe = Tune.Number("MapDesign", "Placement", "SafeRadius");
		for (int Try = 0; Try < 40000 && static_cast<int>(Map.EnemySpawns.size()) < Plan.Enemies; ++Try)
		{
			const int Spot = Rng.Int(0, Map.Count() - 1);
			const Vec P = Map.CenterOf(Spot);
			// As quiet in there as it is in the real ones.
			const bool Spare = std::any_of(Spares.begin(), Spares.end(), [P, &Tune](Vec Center) { return (P - Center).Length() < Tune.Number("MapDesign", "Arena", "Radius"); });
			if (Map.Cells[Spot].Kind == Tile::Floor && Map.Cells[Spot].Arena < 0 && Map.Cells[Spot].Chamber < 0 && !Spare && (P - Map.Start).Length() > Safe)
			{
				Map.EnemySpawns.push_back(P);
			}
		}
		Map.StandDoor();
		return Map;
	}
}
