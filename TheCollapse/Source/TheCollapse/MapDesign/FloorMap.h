// The hexagonal block map for one floor, and the generator that builds it.
#pragma once

#include "MapDesign/Hex.h"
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
		Bedrock, // black obsidian: cannot be dug. The map edge, the walls of boss rooms, and here and there
		Gate,    // boss room gate, open or shut depending on its arena
		Pool,    // lava, burns heroes
		Brick,   // the wall of a chamber. How it comes down depends on which one
		Exit
	};

	/** What a plain block is made of. It stays on the floor when the block is gone. */
	enum class Soil : uint8_t { Firm, Dirt, Sand };

	struct Cell
	{
		Tile Kind = Tile::Rock;
		Soil Made = Soil::Firm;
		int8_t Arena = -1; // which boss room this cell is inside or part of
		int8_t Chamber = -1; // which walled room it is inside or part of
		bool Dug = false; // was rock until the player dug it out
		bool Seen = false;
		uint8_t SeenBy = 0; // with several players, a bit for each. Seen is then for whoever is looking
		bool Buried = false; // somebody is walled up in here. Nothing shows it
		float Health = 0.f;
	};

	enum class ArenaState : uint8_t { Open, Closing, Sealed, Cleared };

	struct Arena
	{
		int Middle = 0; // cell
		Vec Center;
		float Radius = 0.f;
		std::vector<int> GateCells;
		ArenaState State = ArenaState::Open;
		float SealIn = 0.f; // while it is Closing: there is no way out already, and this is how long until the fight
	};

	/** What gets you through the walls of a chamber. */
	enum class WayIn : uint8_t { Strength, Magic, Lock };

	/** A room that somebody has built, with somebody in it. */
	struct Chamber
	{
		Vec Center;
		float Radius = 0.f;
		WayIn Way = WayIn::Strength;
		int Door = -1;  // the bit of wall with the front door in it
		Vec Front;      // the side with some room in front of it
		int Who = -1;   // an index into Roster::Rooms
		bool Open = false;    // somebody has been through the wall
		bool Entered = false;
	};

	enum class Furniture : uint8_t { Sofa, Telly, Fire, Table, Bedroll, Anvil, Forge, Space }; // Space is only in the way

	/** Something standing on the floor that has to be walked around. */
	struct Post
	{
		Furniture Kind = Furniture::Sofa;
		Vec Pos;
		Vec Facing{1.f, 0.f};
		float Radius = 0.5f;
	};

	struct FloorPlan
	{
		int Number = 1;
		Biome Theme = Biome::Stone;
		int Size = 48; // tiles across; the map is as deep as it is wide
		float TimeLimit = 180.f;
		int Arenas = 1;
		int Rooms = 0; // with walls. There can be fewer, if they do not fit
		std::string Mobs; // the only kind of monster there, or nothing for all that live there
		int Enemies = 10;
		float EnemyPower = 1.f;
		bool ExitLocked = false;
		float BossDoor = 0.f; // how likely it is that the only way out is through a boss
		bool Shop = false; // somebody is selling things near the start

		static FloorPlan Read(const Tuning& Tune, int Number);
		static int Count(const Tuning& Tune);
	};

	class FloorMap
	{
	public:
		int Columns = 0;
		int Rows = 0;
		std::vector<Cell> Cells;
		std::vector<Arena> Arenas;
		std::vector<Chamber> Chambers;
		std::vector<Vec> EnemySpawns;
		std::vector<Post> Posts;
		Vec Start;
		Vec Exit;

		int Count() const { return static_cast<int>(Cells.size()); }
		/** Size of the whole map, in blocks. */
		float Extent() const { return (static_cast<float>(Columns) + 0.5f) * Hex::Width; }
		/** The tile that holds P, or -1 outside the map. */
		int Find(Vec P) const;
		/** The tile that holds P, or the nearest one. */
		int IndexAt(Vec P) const;
		Vec CenterOf(int CellIndex) const;
		/** The tile across one of the six sides, or -1 at the edge of the map. */
		int Neighbour(int CellIndex, int Side) const;
		/** Every tile whose centre is within Radius blocks of P. */
		std::vector<int> Near(Vec P, float Radius) const;

		/** Blocks movement and shots right now. */
		bool Solid(int CellIndex) const;
		bool SolidAt(Vec P) const;
		/** How far a body at P overlaps the solid tiles around it, and the way out of the worst one. */
		float Overlap(Vec P, float Radius, Vec& Away) const;
		bool Diggable(int CellIndex) const;
		/** The boss room whose floor contains P, or -1. The gateway does not count. */
		int ArenaAt(Vec P) const;
		/** The chamber whose floor contains P, or -1. Its walls do not count, even with a hole in them. */
		int ChamberAt(Vec P) const;
		bool ClearLine(Vec From, Vec To) const;

		/** Tiles walked from the nearest source to every cell. -1 = cannot be reached. */
		std::vector<int> WalkDistances(const std::vector<Vec>& Sources) const;

		/** True if the exit can be reached by walking and digging, without crossing lava or a boss room. */
		bool ExitReachable() const { return Reachable(IndexAt(Exit)); }
		bool Reachable(int Goal) const;
		/** The way you go through the exit, which is up the screen: in at the front, out at the back. */
		static constexpr Vec Inwards{0.70711f, 0.70711f};
		/** Puts the two sides of the door in the way, once everything else is where it should be. */
		void StandDoor();
		/** Whether a step went through the doorway: 1 from the front, -1 from the back, 0 not at all. */
		int ThroughDoor(Vec From, Vec To) const;
		/** Turns Loose blocks of the black stone around a boss room into plain ones that take Tough damage, and walls somebody up in
		    the first Count of them. There is nothing but more black stone behind. Returns how many people it found room for. */
		int Bury(int Room, int Count, int Loose, float Tough, Random& Rng);
		/** The blocks around a boss room with somebody still inside. */
		std::vector<int> BuriedIn(int Room) const;

		/** Clears a corner for a shop near the start. Centre is where its table goes; false if nowhere fits. */
		bool FindShop(float Near, float Far, Vec& Center, Random& Rng);
		/** The quiet cave between two floors, laid out round Center. */
		static FloorMap Rest(Vec& Center);
		/** The training room: the same, but with things to dig in its walls. */
		static FloorMap Training(const Tuning& Tune, Vec& Center);

		static FloorMap Generate(const Tuning& Tune, const FloorPlan& Plan, Random& Rng);
		/** Hits a block on this floor takes from someone who deals Digging a hit. */
		static int HitsToBreak(const Tuning& Tune, const FloorPlan& Plan, float Digging);
	};

	Biome BiomeFromName(const std::string& Name);
	const char* BiomeName(Biome Theme);
}
