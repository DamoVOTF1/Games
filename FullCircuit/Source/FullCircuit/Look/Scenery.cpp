#include "Look/Scenery.h"

#include "Look/Chase.h"
#include "Race/Marshals.h"

#include <map>

namespace circuit
{
	namespace
	{
		V3 Named(const std::string& Name)
		{
			static const std::map<std::string, V3> All = {
				{"White", {0.94f, 0.94f, 0.91f}}, {"Red", {0.84f, 0.17f, 0.17f}}, {"Blue", {0.13f, 0.35f, 0.70f}}, {"Yellow", {0.96f, 0.75f, 0.16f}},
				{"Green", {0.11f, 0.42f, 0.29f}}, {"Teal", {0.08f, 0.53f, 0.56f}}, {"Orange", {0.93f, 0.45f, 0.14f}}, {"Dark", {0.13f, 0.14f, 0.17f}},
				{"Silver", {0.66f, 0.68f, 0.71f}}, {"Sand", {0.85f, 0.75f, 0.57f}}, {"Brick", {0.66f, 0.36f, 0.27f}}};
			const auto Found = All.find(Name);
			return Found == All.end() ? V3{0.8f, 0.8f, 0.8f} : Found->second;
		}

		/** How far things lean out from under where they stand, seen from the camera: outwards from the middle, and up the screen. */
		V2 LeansTo(const V2& P, float Tall)
		{
			return {P.X * Tall / 434.f, P.Y * Tall / 434.f - Tall * 0.23f};
		}
	}

	V3 Scenery::SizeOf(const std::string& Model)
	{
		static const std::map<std::string, V3> All = {
			{"Stand", {5.0f, 2.2f, 3.5f}}, {"Pits", {17.3f, 4.3f, 4.9f}}, {"Tower", {2.6f, 2.6f, 10.f}}, {"Truck", {6.3f, 1.3f, 3.6f}}, {"Marquee", {2.6f, 2.6f, 3.2f}},
			{"Tent", {1.4f, 1.0f, 1.3f}}, {"Umbrella", {1.4f, 1.4f, 2.5f}}, {"Parked", {2.1f, 0.95f, 1.35f}}, {"Container", {3.05f, 1.25f, 2.6f}}, {"Warehouse", {7.8f, 4.4f, 7.f}},
			{"Crane", {10.6f, 4.0f, 14.f}}, {"Yacht", {5.8f, 1.8f, 1.6f}}, {"Dinghy", {2.8f, 1.0f, 0.4f}}, {"Pontoon", {5.0f, 1.05f, 0.f}}, {"Gantry", {0.5f, 7.2f, 5.8f}},
			{"Tree_0", {2.1f, 2.1f, 5.2f}}, {"Tree_1", {2.1f, 2.1f, 5.2f}}, {"Tree_2", {2.1f, 2.1f, 5.2f}}, {"Pine", {1.5f, 1.5f, 6.7f}}, {"Palm", {2.3f, 2.3f, 4.5f}},
			{"Cactus", {0.25f, 0.77f, 2.9f}}, {"Scrub", {0.6f, 0.6f, 0.7f}}, {"RedRock_0", {2.3f, 2.0f, 4.0f}}, {"RedRock_1", {1.6f, 1.2f, 3.1f}}, {"Butte", {6.0f, 4.7f, 8.2f}},
			{"Digger", {6.0f, 1.5f, 5.2f}}, {"Dumper", {3.5f, 1.9f, 4.4f}}, {"Headframe", {7.0f, 1.9f, 11.8f}}, {"Shed", {4.5f, 2.8f, 5.0f}},
			{"SnowPine_0", {1.5f, 1.5f, 7.2f}}, {"SnowPine_1", {1.3f, 1.3f, 5.3f}}, {"SnowRock_0", {2.0f, 1.45f, 3.0f}}, {"SnowRock_1", {1.2f, 1.0f, 2.6f}},
			{"Chalet", {4.95f, 4.3f, 7.2f}}, {"Snowman", {0.7f, 1.0f, 2.6f}}, {"ChairLift", {6.0f, 3.2f, 9.0f}},
			{"Bush", {0.85f, 0.85f, 0.8f}}, {"Crew", {1.6f, 0.5f, 1.8f}}, {"Rock", {0.75f, 0.6f, 0.6f}}};
		const auto Found = All.find(Model);
		return Found == All.end() ? V3{1.f, 1.f, 1.f} : Found->second;
	}

	Scenery::Scenery(const Tuning& Tune, const std::string& Area, const Track& On)
		: Hides(Chase::Hides(Tune))
	{
		if (Tune.Has(Area, "Water", "Level"))
		{
			WaterLevel = Tune.Number(Area, "Water", "Level");
		}
		for (int I = 1; Tune.Has(Area, "Water", "Pool" + std::to_string(I)); ++I)
		{
			const std::vector<float> Four = Tune.Numbers(Area, "Water", "Pool" + std::to_string(I));
			if (Four.size() == 4)
			{
				Pools.push_back({Four[0], Four[1], Four[2], Four[3]});
			}
		}
		for (const auto& [Which, Key] : {std::pair<int, const char*>{0, "WallColours"}, std::pair<int, const char*>{1, "TyreColours"}})
		{
			for (const std::string& Name : Tune.List(Area, "Scenery", Key))
			{
				Paint[Which].push_back(Named(Name));
			}
		}
		PutPits(Tune, On);
		PutThings(Tune, Area, On);
		// Nothing grows where a marshal stands.
		for (const Post& One : FindPosts(Tune, Area, On))
		{
			Things.push_back({One.At, 0.f, {1.1f, 1.1f, 2.5f}});
		}
		PutPlants(Tune, Area, On);
	}

	void Scenery::Add(const std::string& Model, const Copy& One, bool bPlant)
	{
		for (Batch& B : Batches)
		{
			if (B.Model == Model)
			{
				B.Copies.push_back(One);
				return;
			}
		}
		Batches.push_back({Model, bPlant, {One}});
	}

	bool Scenery::IsWater(const V2& P, float Spare) const
	{
		for (const Pool& W : Pools)
		{
			if (P.X > W.X0 - Spare && P.X < W.X1 + Spare && P.Y > W.Y0 - Spare && P.Y < W.Y1 + Spare)
			{
				return true;
			}
		}
		return false;
	}

	bool Scenery::IsFree(const Track& On, const V2& P, float Radius, float Tall) const
	{
		const V2 Lean = LeansTo(P, Tall);
		for (const float T : {0.f, 0.5f, 1.f})
		{
			const Spot At = On.Find(P + Lean * T);
			if (std::fabs(At.D) < On.Wall(At.S, At.D) + Radius)
			{
				return false;
			}
			// From lower down and to one side, as long as it leaves all of the road to be seen.
			const Spot Behind = On.Find(P + Hides * (Tall * T));
			if (std::fabs(Behind.D) < On.Half() + 0.4f)
			{
				return false;
			}
		}
		return true;
	}

	const char* Scenery::ModelOf(WallKind Kind)
	{
		return Kind == WallKind::Steel ? "Wall_Armco" : Kind == WallKind::Tyres ? "Wall_Tyres" : "Wall_Concrete";
	}

	Copy Scenery::Draw(const WallPiece& Piece) const
	{
		Copy One;
		One.At = {Piece.At.X, Piece.At.Y, Piece.High};
		One.Yaw = Piece.Yaw;
		One.Climb = Piece.Climb;
		One.Stretch = Piece.Long / 2.f;
		const std::vector<V3>& Pick = Paint[Piece.Kind == WallKind::Tyres ? 1 : 0];
		const V3 New = Pick.empty() ? V3{1.f, 1.f, 1.f} : Pick[static_cast<size_t>(Piece.Paint) % Pick.size()];
		// Knocked about ones are scraped down to something dark.
		const float Left = 1.f - 0.72f * Piece.Scar;
		One.Main = {New.X * Left, New.Y * Left, New.Z * Left};
		return One;
	}

	void Scenery::PutPits(const Tuning& Tune, const Track& On)
	{
		const PitLane& Lane = On.Pits();
		if (!Lane.bThere)
		{
			return;
		}
		const float Lap = On.Lap();
		const auto Round = [Lap](float Along) { return Along < 0.f ? Along + Lap : Along; };
		const int Many = static_cast<int>(std::lround((Lane.WallTo - Lane.WallFrom) / 2.f));
		for (int I = 0; I < Many; ++I)
		{
			const float S = Round(Mix(Lane.WallFrom, Lane.WallTo, (static_cast<float>(I) + 0.5f) / static_cast<float>(Many)));
			const V2 P = On.At(S, Lane.WallNear * Lane.Side);
			const V2 Way = On.Way(S);
			Copy One;
			One.At = On.Hills().On(P);
			One.Yaw = std::atan2(Way.Y, Way.X) + (Lane.Side < 0.f ? Pi : 0.f);
			One.Stretch = (Lane.WallTo - Lane.WallFrom) / static_cast<float>(Many) / 2.f;
			One.Main = Named(I % 4 < 2 ? "White" : "Red");
			Add("Wall_Concrete", One);
		}
		for (int I = 0; I < PitLane::Many; ++I)
		{
			const Spot Box = On.PitBox(I);
			const V2 P = On.At(Box.S, (Lane.Outer + 0.75f) * Lane.Side);
			const V2 Way = On.Way(Box.S);
			Copy One;
			One.At = On.Hills().On(P);
			One.Yaw = std::atan2(Way.Y, Way.X) + (Lane.Side < 0.f ? Pi : 0.f);
			const auto Colour = [&](const char* Key) {
				const std::vector<float> C = Tune.Numbers("Race", "Colours", Key + std::to_string(I + 1));
				return C.size() == 3 ? V3{C[0] / 255.f, C[1] / 255.f, C[2] / 255.f} : V3{1.f, 1.f, 1.f};
			};
			One.Main = Colour("Body");
			One.Second = Colour("Wing");
			Things.push_back({P, One.Yaw, SizeOf("Crew")});
			Add("Crew", One);
		}
	}

	void Scenery::PutThings(const Tuning& Tune, const std::string& Area, const Track& On)
	{
		for (int I = 1; Tune.Has(Area, "Scenery", "Thing" + std::to_string(I)); ++I)
		{
			const std::vector<std::string> Six = Tune.List(Area, "Scenery", "Thing" + std::to_string(I));
			if (Six.size() != 6 && Six.size() != 7)
			{
				continue;
			}
			Copy One;
			One.At = {std::strtof(Six[1].c_str(), nullptr), std::strtof(Six[2].c_str(), nullptr), 0.f};
			One.Yaw = std::strtof(Six[3].c_str(), nullptr) * Pi / 180.f;
			One.Main = Named(Six[4]);
			One.Second = Named(Six[5]);
			One.Size = Six.size() == 7 ? std::strtof(Six[6].c_str(), nullptr) : 1.f;
			const std::string& Model = Six[0];
			if (Model == "Gantry")
			{
				// Always over the start line, whatever the track does.
				const V2 Middle = On.At(0.f, 0.f);
				One.Size = (On.Half() + 1.25f) / 6.6f;
				const V2 Way = On.Way(0.f);
				One.At = On.Hills().On(Middle);
				One.Yaw = std::atan2(Way.Y, Way.X);
			}
			else if (Model == "Yacht" || Model == "Dinghy")
			{
				One.At.Z = WaterLevel;
			}
			else if (Model == "Pontoon")
			{
				One.At.Z = WaterLevel + 0.75f;
			}
			else
			{
				const V3 Big = SizeOf(Model);
				One.At.Z = On.Hills().Lowest({One.At.X, One.At.Y}, One.Yaw, Big.X * One.Size, Big.Y * One.Size);
			}
			if (Model != "Gantry")
			{
				const V3 Big = SizeOf(Model);
				Things.push_back({{One.At.X, One.At.Y}, One.Yaw, {Big.X * One.Size, Big.Y * One.Size, Big.Z * One.Size}});
			}
			Add(Model, One);
		}
	}

	void Scenery::PutPlants(const Tuning& Tune, const std::string& Area, const Track& On)
	{
		const std::vector<std::string> Kinds = Tune.List(Area, "Plants", "Kinds");
		const int Many = static_cast<int>(Tune.Number(Area, "Plants", "Many"));
		const float Apart = Tune.Number(Area, "Plants", "Apart");
		std::vector<Pool> Ponds;
		for (int I = 1; Tune.Has(Area, "Paint", "Pond" + std::to_string(I)); ++I)
		{
			const std::vector<float> P = Tune.Numbers(Area, "Paint", "Pond" + std::to_string(I));
			if (P.size() == 4)
			{
				Ponds.push_back({P[0], P[1], P[2], P[3]});
			}
		}
		std::vector<std::pair<Pool, float>> Paved;
		for (int I = 1; Tune.Has(Area, "Paint", "Pad" + std::to_string(I)); ++I)
		{
			const std::vector<float> P = Tune.Numbers(Area, "Paint", "Pad" + std::to_string(I));
			if (P.size() == 4)
			{
				Paved.push_back({{P[0], P[1], P[2], P[3]}, 0.f});
			}
		}
		for (int I = 1; Tune.Has(Area, "Paint", "Road" + std::to_string(I)); ++I)
		{
			const std::vector<float> P = Tune.Numbers(Area, "Paint", "Road" + std::to_string(I));
			for (size_t K = 1; K + 3 < P.size(); K += 2)
			{
				Paved.push_back({{std::min(P[K], P[K + 2]), std::min(P[K + 1], P[K + 3]), std::max(P[K], P[K + 2]), std::max(P[K + 1], P[K + 3])}, P[0] * 0.5f});
			}
		}
		const std::vector<float> Words = Tune.Numbers(Area, "Paint", "WordsAt");
		if (Words.size() == 4 && Words[2] > 0.f)
		{
			// Letters are about half as wide as they are tall.
			const float Long = static_cast<float>(Tune.Text(Area, "Paint", "Words").size()) * Words[2] * 0.25f;
			Paved.push_back({{Words[0] - Long, Words[1] - Words[2] * 0.5f, Words[0] + Long, Words[1] + Words[2]}, 0.3f});
		}
		if (Kinds.empty())
		{
			return;
		}
		Random Dice(77);
		std::vector<V2> Planted;
		for (int Try = 0; Try < Many * 40 && static_cast<int>(Planted.size()) < Many; ++Try)
		{
			const V2 P{Dice.In(-LandWide * 0.5f, LandWide * 0.5f), Dice.In(-LandHigh * 0.5f, LandHigh * 0.5f)};
			// In clumps: some places have hardly any.
			const float Clump = std::sin(P.X * 0.093f + 1.3f) * std::sin(P.Y * 0.117f + 0.4f) + 0.5f * std::sin(P.X * 0.21f + P.Y * 0.17f);
			if (Clump < Dice.In(-0.9f, 0.9f))
			{
				continue;
			}
			const std::string& Kind = Kinds[static_cast<size_t>(Dice.Next() * static_cast<float>(Kinds.size())) % Kinds.size()];
			Copy One;
			One.Size = Dice.In(Tune.Number(Area, "Plants", "Smallest"), Tune.Number(Area, "Plants", "Biggest"));
			const V3 Big = SizeOf(Kind);
			const float Radius = Big.X * One.Size;
			bool bFree = !IsWater(P, Kind == "Palm" ? 1.0f : Radius) && IsFree(On, P, Radius + 1.0f, Big.Z * One.Size);
			for (size_t I = 0; bFree && I < Planted.size(); ++I)
			{
				bFree = (Planted[I] - P).Length() > Apart;
			}
			for (size_t I = 0; bFree && I < Things.size(); ++I)
			{
				const V2 To = P - Things[I].At;
				const V2 Way = Facing(Things[I].Yaw);
				bFree = std::fabs(To.Dot(Way)) > Things[I].Size.X + Radius || std::fabs(To.Dot(Way.Right())) > Things[I].Size.Y + Radius;
			}
			for (size_t I = 0; bFree && I < Ponds.size(); ++I)
			{
				bFree = Square((P.X - Ponds[I].X0) / (Ponds[I].X1 + Radius + 0.8f)) + Square((P.Y - Ponds[I].Y0) / (Ponds[I].Y1 + Radius + 0.8f)) > 1.f;
			}
			for (size_t I = 0; bFree && I < Paved.size(); ++I)
			{
				const Pool& R = Paved[I].first;
				const float Out = Paved[I].second + Radius * 0.6f;
				bFree = P.X < R.X0 - Out || P.X > R.X1 + Out || P.Y < R.Y0 - Out || P.Y > R.Y1 + Out;
			}
			if (!bFree)
			{
				continue;
			}
			Planted.push_back(P);
			// Rocks and cactuses do not bend in the wind.
			const bool bStiff = Kind.find("Rock") != std::string::npos || Kind == "Cactus";
			One.At = On.Hills().On(P);
			One.Yaw = Dice.In(-Pi, Pi);
			Add(Kind, One, !bStiff);
		}

		// Further out nothing is in the way of anything, so they only have to keep off the water.
		const int Outside = static_cast<int>(Tune.Number(Area, "Plants", "Outside"));
		for (int I = 0; I < Outside; ++I)
		{
			const V2 P{Dice.In(-185.f, 185.f), Dice.In(-128.f, 112.f)};
			const std::string& Kind = Kinds[static_cast<size_t>(Dice.Next() * static_cast<float>(Kinds.size())) % Kinds.size()];
			if ((std::fabs(P.X) < LandWide * 0.5f + 1.f && std::fabs(P.Y) < LandHigh * 0.5f + 1.f) || IsWater(P, 2.f))
			{
				continue;
			}
			Copy One;
			One.At = On.Hills().On(P);
			One.Yaw = Dice.In(-Pi, Pi);
			One.Size = Dice.In(1.f, 1.5f);
			Add(Kind, One, Kind.find("Rock") == std::string::npos && Kind != "Cactus");
		}
	}
}
