#include "MapDesign/FloorMap.h"

#include <algorithm>
#include <cstdlib>

namespace collapse
{
	namespace
	{
		const int StepX[4] = {1, -1, 0, 0};
		const int StepY[4] = {0, 0, 1, -1};

		void ClearDisc(FloorMap& Map, int CX, int CY, int Radius)
		{
			for (int Y = CY - Radius; Y <= CY + Radius; ++Y)
			{
				for (int X = CX - Radius; X <= CX + Radius; ++X)
				{
					const int DX = X - CX;
					const int DY = Y - CY;
					if (X < 1 || Y < 1 || X >= Map.Size - 1 || Y >= Map.Size - 1 || DX * DX + DY * DY > Radius * Radius + 1)
					{
						continue;
					}
					Cell& C = Map.Cells[Map.Index(X, Y)];
					if (C.Kind != Tile::Bedrock && C.Arena < 0)
					{
						C.Kind = Tile::Floor;
					}
				}
			}
		}

		void CarveCaves(FloorMap& Map, const Tuning& Tune, Random& Rng)
		{
			const float Open = Tune.Number("MapDesign", "Caves", "OpenChance");
			const int Passes = Tune.Whole("MapDesign", "Caves", "Smoothing");
			const int N = Map.Size;
			for (int Y = 1; Y < N - 1; ++Y)
			{
				for (int X = 1; X < N - 1; ++X)
				{
					Map.Cells[Map.Index(X, Y)].Kind = Rng.Chance(Open) ? Tile::Floor : Tile::Rock;
				}
			}
			for (int Pass = 0; Pass < Passes; ++Pass)
			{
				const std::vector<Cell> Before = Map.Cells;
				for (int Y = 1; Y < N - 1; ++Y)
				{
					for (int X = 1; X < N - 1; ++X)
					{
						int Walls = 0;
						for (int DY = -1; DY <= 1; ++DY)
						{
							for (int DX = -1; DX <= 1; ++DX)
							{
								Walls += Before[Map.Index(X + DX, Y + DY)].Kind != Tile::Floor ? 1 : 0;
							}
						}
						Map.Cells[Map.Index(X, Y)].Kind = Walls >= 5 ? Tile::Rock : Tile::Floor;
					}
				}
			}
		}

		void PlaceArenas(FloorMap& Map, const Tuning& Tune, int Wanted, Random& Rng)
		{
			const int R = Tune.Whole("MapDesign", "Arena", "Radius");
			const int Margin = R + 5;
			for (int Try = 0; Try < 400 && static_cast<int>(Map.Arenas.size()) < Wanted; ++Try)
			{
				Arena A;
				A.CenterX = Rng.Int(Margin, Map.Size - 1 - Margin);
				A.CenterY = Rng.Int(Margin, Map.Size - 1 - Margin);
				A.Radius = R;
				bool Clash = false;
				for (const Arena& Other : Map.Arenas)
				{
					Clash = Clash || (A.Center() - Other.Center()).Length() < static_cast<float>(2 * R + 8);
				}
				if (Clash)
				{
					continue;
				}
				const int8_t Id = static_cast<int8_t>(Map.Arenas.size());
				// An uneven floor. The gateway side keeps its full radius so the gate always joins it.
				const int Side = Rng.Int(0, 3);
				const float Uneven = Tune.Number("MapDesign", "Arena", "Unevenness");
				const float Turn = Rng.Range(0.f, 6.28f);
				const auto IsFloor = [&](int DX, int DY)
				{
					const float D = std::sqrt(static_cast<float>(DX * DX + DY * DY));
					const float Angle = std::atan2(static_cast<float>(DY), static_cast<float>(DX));
					const float Wave = 0.5f + 0.3f * std::sin(3.f * Angle + Turn) + 0.2f * std::sin(5.f * Angle + 2.f * Turn);
					const int Out = StepX[Side] * DX + StepY[Side] * DY;
					const int Across = std::abs(StepX[Side] == 0 ? DX : DY);
					const bool Passage = Out >= 0 && Out <= R && Across <= 1;
					return Passage || D <= static_cast<float>(R) * (1.f - Uneven * Wave);
				};
				for (int DY = -R - 1; DY <= R + 1; ++DY)
				{
					for (int DX = -R - 1; DX <= R + 1; ++DX)
					{
						const bool Floor = std::max(std::abs(DX), std::abs(DY)) <= R && IsFloor(DX, DY);
						bool Edge = false;
						for (int NY = -1; NY <= 1 && !Floor; ++NY)
						{
							for (int NX = -1; NX <= 1; ++NX)
							{
								Edge = Edge || (std::max(std::abs(DX + NX), std::abs(DY + NY)) <= R && IsFloor(DX + NX, DY + NY));
							}
						}
						if (Floor || Edge)
						{
							Cell& C = Map.Cells[Map.Index(A.CenterX + DX, A.CenterY + DY)];
							C.Arena = Id;
							C.Kind = Floor ? Tile::Floor : Tile::Bedrock;
						}
					}
				}
				// A three-wide gateway, with clear floor in front of it.
				for (int Across = -1; Across <= 1; ++Across)
				{
					const int GX = A.CenterX + StepX[Side] * (R + 1) + (StepX[Side] == 0 ? Across : 0);
					const int GY = A.CenterY + StepY[Side] * (R + 1) + (StepY[Side] == 0 ? Across : 0);
					Map.Cells[Map.Index(GX, GY)].Kind = Tile::Gate;
					Map.Cells[Map.Index(GX, GY)].Arena = Id;
					A.GateCells.push_back(Map.Index(GX, GY));
				}
				ClearDisc(Map, A.CenterX + StepX[Side] * (R + 3), A.CenterY + StepY[Side] * (R + 3), 2);
				Map.Arenas.push_back(A);
			}
		}

		bool FreeSpot(const FloorMap& Map, int X, int Y, int Clearance)
		{
			for (int DY = -Clearance; DY <= Clearance; ++DY)
			{
				for (int DX = -Clearance; DX <= Clearance; ++DX)
				{
					if (!Map.Inside(X + DX, Y + DY) || Map.Cells[Map.Index(X + DX, Y + DY)].Arena >= 0)
					{
						return false;
					}
				}
			}
			return true;
		}

		void PlaceStartAndExit(FloorMap& Map, const Tuning& Tune, Random& Rng)
		{
			const int Clearing = Tune.Whole("MapDesign", "Placement", "StartClearing");
			const float Wanted = Tune.Number("MapDesign", "Placement", "ExitDistance") * static_cast<float>(Map.Size);
			int SX = Map.Size / 2, SY = Map.Size / 2, EX = 3, EY = 3;
			float Best = -1.f;
			// Random pairs; the first far enough apart wins, otherwise the furthest pair found.
			for (int Try = 0; Try < 2000 && Best < Wanted; ++Try)
			{
				const int AX = Rng.Int(4, Map.Size - 5), AY = Rng.Int(4, Map.Size - 5);
				const int BX = Rng.Int(3, Map.Size - 4), BY = Rng.Int(3, Map.Size - 4);
				if (!FreeSpot(Map, AX, AY, Clearing) || !FreeSpot(Map, BX, BY, 1))
				{
					continue;
				}
				const float D = Vec{static_cast<float>(AX - BX), static_cast<float>(AY - BY)}.Length();
				if (D > Best)
				{
					Best = D;
					SX = AX; SY = AY; EX = BX; EY = BY;
				}
			}
			ClearDisc(Map, SX, SY, Clearing);
			ClearDisc(Map, EX, EY, 1);
			Map.Cells[Map.Index(EX, EY)].Kind = Tile::Exit;
			Map.Start = Map.CenterOf(Map.Index(SX, SY));
			Map.Exit = Map.CenterOf(Map.Index(EX, EY));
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
				int X = Rng.Int(1, Map.Size - 2);
				int Y = Rng.Int(1, Map.Size - 2);
				for (int Step = 0; Step < Length && Left > 0; ++Step)
				{
					if (!Map.Inside(X, Y) || Map.Cells[Map.Index(X, Y)].Kind != Tile::Rock)
					{
						break;
					}
					Map.Cells[Map.Index(X, Y)].Kind = Ore;
					--Left;
					const int Dir = Rng.Int(0, 3);
					X += StepX[Dir];
					Y += StepY[Dir];
				}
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
				const int X = Rng.Int(2, Map.Size - 3);
				const int Y = Rng.Int(2, Map.Size - 3);
				const Vec P = Map.CenterOf(Map.Index(X, Y));
				if ((P - Map.Start).Length() < 5.f || (P - Map.Exit).Length() < 4.f || !FreeSpot(Map, X, Y, 4))
				{
					continue;
				}
				for (int DY = 0; DY <= 1; ++DY)
				{
					for (int DX = 0; DX <= 1; ++DX)
					{
						Cell& C = Map.Cells[Map.Index(X + DX, Y + DY)];
						if (C.Kind == Tile::Floor)
						{
							C.Kind = Tile::Pool;
							--Left;
						}
					}
				}
			}
		}

		/** True if the exit can be reached by walking and digging, without crossing lava or a boss room. */
		bool ExitReachable(const FloorMap& Map)
		{
			std::vector<char> Visited(Map.Cells.size(), 0);
			std::vector<int> Queue{Map.IndexAt(Map.Start)};
			Visited[Queue[0]] = 1;
			const int Goal = Map.IndexAt(Map.Exit);
			for (size_t Head = 0; Head < Queue.size(); ++Head)
			{
				if (Queue[Head] == Goal)
				{
					return true;
				}
				const int X = Queue[Head] % Map.Size;
				const int Y = Queue[Head] / Map.Size;
				for (int Dir = 0; Dir < 4; ++Dir)
				{
					if (!Map.Inside(X + StepX[Dir], Y + StepY[Dir]))
					{
						continue;
					}
					const int Next = Map.Index(X + StepX[Dir], Y + StepY[Dir]);
					const Cell& C = Map.Cells[Next];
					if (!Visited[Next] && C.Kind != Tile::Bedrock && C.Kind != Tile::Pool && C.Arena < 0)
					{
						Visited[Next] = 1;
						Queue.push_back(Next);
					}
				}
			}
			return false;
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
		P.EnemyPower = Tune.Number("Floors", Section, "EnemyPower");
		P.ExitLocked = Tune.Whole("Floors", Section, "ExitLocked") != 0;
		return P;
	}

	int FloorMap::IndexAt(Vec P) const
	{
		const int X = std::min(Size - 1, std::max(0, static_cast<int>(std::floor(P.X))));
		const int Y = std::min(Size - 1, std::max(0, static_cast<int>(std::floor(P.Y))));
		return Index(X, Y);
	}

	Vec FloorMap::CenterOf(int CellIndex) const
	{
		return {static_cast<float>(CellIndex % Size) + 0.5f, static_cast<float>(CellIndex / Size) + 0.5f};
	}

	bool FloorMap::Solid(int X, int Y) const
	{
		if (!Inside(X, Y))
		{
			return true;
		}
		const Cell& C = Cells[Index(X, Y)];
		switch (C.Kind)
		{
		case Tile::Rock:
		case Tile::Gold:
		case Tile::Gem:
		case Tile::Bedrock:
			return true;
		case Tile::Gate:
			return Arenas[C.Arena].State == ArenaState::Sealed;
		default:
			return false;
		}
	}

	bool FloorMap::Diggable(int CellIndex) const
	{
		const Tile Kind = Cells[CellIndex].Kind;
		return Kind == Tile::Rock || Kind == Tile::Gold || Kind == Tile::Gem;
	}

	int FloorMap::ArenaAt(Vec P) const
	{
		const Cell& C = Cells[IndexAt(P)];
		return C.Kind == Tile::Gate ? -1 : C.Arena;
	}

	bool FloorMap::ClearLine(Vec From, Vec To) const
	{
		const Vec Delta = To - From;
		const int Steps = std::max(1, static_cast<int>(Delta.Length() / 0.2f));
		for (int Step = 1; Step < Steps; ++Step)
		{
			if (SolidAt(From + Delta * (static_cast<float>(Step) / static_cast<float>(Steps))))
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
			const int Index0 = IndexAt(P);
			if (Distance[Index0] < 0)
			{
				Distance[Index0] = 0;
				Queue.push_back(Index0);
			}
		}
		for (size_t Head = 0; Head < Queue.size(); ++Head)
		{
			const int X = Queue[Head] % Size;
			const int Y = Queue[Head] / Size;
			for (int Dir = 0; Dir < 4; ++Dir)
			{
				const int NX = X + StepX[Dir];
				const int NY = Y + StepY[Dir];
				if (Solid(NX, NY))
				{
					continue;
				}
				const int Next = Index(NX, NY);
				if (Distance[Next] < 0 && Cells[Next].Kind != Tile::Pool)
				{
					Distance[Next] = Distance[Queue[Head]] + 1;
					Queue.push_back(Next);
				}
			}
		}
		return Distance;
	}

	FloorMap FloorMap::Generate(const Tuning& Tune, const FloorPlan& Plan, Random& Rng)
	{
		const std::string Theme = BiomeName(Plan.Theme);
		FloorMap Map;
		for (int Attempt = 0; Attempt < 20; ++Attempt)
		{
			Map = FloorMap();
			Map.Size = Plan.Size;
			Map.Cells.assign(static_cast<size_t>(Plan.Size) * static_cast<size_t>(Plan.Size), Cell());
			for (int I = 0; I < Map.Size; ++I)
			{
				Map.Cells[Map.Index(I, 0)].Kind = Tile::Bedrock;
				Map.Cells[Map.Index(I, Map.Size - 1)].Kind = Tile::Bedrock;
				Map.Cells[Map.Index(0, I)].Kind = Tile::Bedrock;
				Map.Cells[Map.Index(Map.Size - 1, I)].Kind = Tile::Bedrock;
			}
			CarveCaves(Map, Tune, Rng);
			PlaceArenas(Map, Tune, Plan.Arenas, Rng);
			PlaceStartAndExit(Map, Tune, Rng);
			PlacePools(Map, Tune.Number("MapDesign", Theme, "PoolShare"), Rng);
			if (static_cast<int>(Map.Arenas.size()) == Plan.Arenas && ExitReachable(Map))
			{
				break;
			}
		}
		PlaceVeins(Map, Tune.Number("MapDesign", "Veins", "GoldShare"), Tune.Whole("MapDesign", "Veins", "GoldLength"), Tile::Gold, Rng);
		PlaceVeins(Map, Tune.Number("MapDesign", "Veins", "GemShare"), Tune.Whole("MapDesign", "Veins", "GemLength"), Tile::Gem, Rng);

		const float Tough = Tune.Number("MapDesign", Theme, "BlockHealth");
		const float OreTough = Tough * Tune.Number("MapDesign", "Ore", "Toughness");
		for (Cell& C : Map.Cells)
		{
			C.Health = C.Kind == Tile::Rock ? Tough : (C.Kind == Tile::Gold || C.Kind == Tile::Gem) ? OreTough : 0.f;
		}

		const float Safe = Tune.Number("MapDesign", "Placement", "SafeRadius");
		for (int Try = 0; Try < 20000 && static_cast<int>(Map.EnemySpawns.size()) < Plan.Enemies; ++Try)
		{
			const int Spot = Rng.Int(0, static_cast<int>(Map.Cells.size()) - 1);
			const Vec P = Map.CenterOf(Spot);
			if (Map.Cells[Spot].Kind == Tile::Floor && Map.Cells[Spot].Arena < 0 && (P - Map.Start).Length() > Safe)
			{
				Map.EnemySpawns.push_back(P);
			}
		}
		return Map;
	}
}
