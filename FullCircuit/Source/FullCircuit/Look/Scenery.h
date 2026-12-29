// What stands beside a circuit and where: walls, stands, buildings, boats and trees. The
// things are listed in each track's own tuning file, the walls follow the track, and the trees find their own places.
#pragma once

#include "Rules/Maths.h"
#include "Rules/Tuning.h"
#include "Track/Barriers.h"
#include "Track/Track.h"

#include <string>
#include <vector>

namespace circuit
{
	/** One of something. */
	struct Copy
	{
		V3 At;
		float Yaw = 0.f;
		float Climb = 0.f; // nose up, in radians
		float Size = 1.f;
		float Stretch = 1.f; // longer or shorter along X only
		V3 Main{1.f, 1.f, 1.f}; // colours as they look on a screen
		V3 Second{1.f, 1.f, 1.f};
	};

	struct Batch
	{
		std::string Model;
		bool bPlant = false; // moves in the wind
		std::vector<Copy> Copies;
	};

	/** A hole in the ground with water in it. */
	struct Pool
	{
		float X0, Y0, X1, Y1;
	};

	class Scenery
	{
	public:
		Scenery(const Tuning& Tune, const std::string& Area, const Track& On);

		std::vector<Batch> Batches;
		std::vector<V3> Paint[2]; // the colours of the walls, and then of the tyres in front of them
		std::vector<Pool> Pools;
		float WaterLevel = -1.25f;

		/** How much ground there is, which is more than the screen has to show. The painted picture covers exactly this. */
		static constexpr float LandWide = 264.f;
		static constexpr float LandHigh = 132.f;

		bool IsWater(const V2& P, float Spare = 0.f) const;
		/** Whether something this wide and this tall can stand there without covering any of the track. */
		bool IsFree(const Track& On, const V2& P, float Radius, float Tall) const;
		/** How a piece of wall is drawn. The walls can bend, so they are kept apart from everything else. */
		Copy Draw(const WallPiece& Piece) const;
		static const char* ModelOf(WallKind Kind);
		/** Half its length, half its width, and its height. */
		static V3 SizeOf(const std::string& Model);

	private:
		void Add(const std::string& Model, const Copy& One, bool bPlant = false);
		void PutPits(const Tuning& Tune, const Track& On);
		void PutThings(const Tuning& Tune, const std::string& Area, const Track& On);
		void PutPlants(const Tuning& Tune, const std::string& Area, const Track& On);

		struct Taken
		{
			V2 At;
			float Yaw;
			V3 Size;
		};
		std::vector<Taken> Things;
		V2 Hides; // what the close view cannot see behind each metre of height
	};
}
