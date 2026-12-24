// The block map for one floor, and the generator that builds it.
#pragma once

#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <vector>

namespace collapse
{
	enum class Tile : uint8_t
	{
		Floor,
		Rock,    // plain block, can be dug out
		Gold,    // block with gold in it
		Gem,     // block with gems in it
		Bedrock, // map edge and boss room walls, cannot be dug
		Gate,    // boss room gate, open or shut depending on its arena
		Pool,    // lava, burns heroes
		Exit
	};

	struct Cell
	{
		Tile Kind = Tile::Rock;
		int8_t Arena = -1; // which boss room this cell is inside or part of
		bool Seen = false;
		float Health = 0.f;
	};

	enum class ArenaState : uint8_t { Open, Closing, Sealed, Cleared };

	struct Arena
	{
		int CenterX = 0;
		int CenterY = 0;
		int Radius = 0;
		std::vector<int> GateCells;
		ArenaState State = ArenaState::Open;
		float SealIn = 0.f;

		Vec Center() const { return {static_cast<float>(CenterX) + 0.5f, static_cast<float>(CenterY) + 0.5f}; }
	};

	struct FloorPlan
	{
		int Number = 1;
		Biome Theme = Biome::Stone;
		int Size = 48;
		float TimeLimit = 180.f;
		int Arenas = 1;
		int Enemies = 10;
		float EnemyPower = 1.f;
		bool ExitLocked = false;

		static FloorPlan Read(const Tuning& Tune, int Number);
		static int Count(const Tuning& Tune);
	};

	class FloorMap
	{
	public:
		int Size = 0;
		std::vector<Cell> Cells;
		std::vector<Arena> Arenas;
		std::vector<Vec> EnemySpawns;
		Vec Start;
		Vec Exit;

		int Index(int X, int Y) const { return Y * Size + X; }
		int IndexAt(Vec P) const;
		bool Inside(int X, int Y) const { return X >= 0 && Y >= 0 && X < Size && Y < Size; }
		Vec CenterOf(int CellIndex) const;

		/** Blocks movement and shots right now. */
		bool Solid(int X, int Y) const;
		bool SolidAt(Vec P) const { return Solid(static_cast<int>(std::floor(P.X)), static_cast<int>(std::floor(P.Y))); }
		bool Diggable(int CellIndex) const;
		/** The boss room whose floor contains P, or -1. The gateway does not count. */
		int ArenaAt(Vec P) const;
		bool ClearLine(Vec From, Vec To) const;

		/** Steps from the nearest source to every cell, walking only. -1 = cannot be reached. */
		std::vector<int> WalkDistances(const std::vector<Vec>& Sources) const;

		static FloorMap Generate(const Tuning& Tune, const FloorPlan& Plan, Random& Rng);
	};

	Biome BiomeFromName(const std::string& Name);
	const char* BiomeName(Biome Theme);
}
