// Writes down everything in a race at one moment, for Tools/preview to draw. Usage: describe_scene Track Seconds [Share] [Hurt]
// Share is how far through the camera's arrival it is, from 0 to 1, less than 0 for the close view, or more than 1 for standing in the pits that many seconds. Hurt breaks everybody by up to that much.
#include "Tests/Common.h"

#include "Look/Arrival.h"
#include "Look/Bridges.h"
#include "Look/Chase.h"
#include "Look/Effects.h"
#include "Look/Framing.h"
#include "Look/Panels.h"
#include "Look/Scenery.h"
#include "Look/Trackside.h"
#include "Race/Race.h"

#include <cstdlib>

using namespace circuit;

int main(int Count, char** Words)
{
	const Tuning Tune = ReadTuning();
	const std::string Area = Count > 1 ? Words[1] : "AlderPark";
	const float Until = Count > 2 ? std::strtof(Words[2], nullptr) : 8.f;
	const float Share = Count > 3 ? std::strtof(Words[3], nullptr) : 1.f;
	const float Hurt = Count > 4 ? std::strtof(Words[4], nullptr) : 0.f;
	const Track On(Tune, Area);
	const Scenery Around(Tune, Area, On);
	const Framing View(16.f / 9.f, Tune.Number("Camera", "View", "Lens"), Tune.Number("Camera", "View", "Tilt"));
	Race R(Tune, Area, On);
	R.bWatching = true;
	R.Line("Pro", 5, 4);
	Effects Dirt;
	const auto Frame = [&]() {
		R.Events.clear();
		R.Advance(1.f / 60.f, {});
		Dirt.Update(1.f / 60.f, R);
	};
	for (int I = 0; I < 90; ++I)
	{
		Frame();
	}
	if (Until > 0.f)
	{
		R.Begin();
	}
	while (R.Clock < Until)
	{
		Frame();
	}
	if (Hurt > 0.f)
	{
		for (size_t I = 0; I < R.Cars.size(); ++I)
		{
			R.Cars[I].Machine.Damage[I % 4] = Hurt;
			R.Cars[I].Machine.Damage[(I + 1) % 4] = Hurt * 0.6f;
		}
		for (int I = 0; I < 12; ++I)
		{
			const float S = On.Lap() * (static_cast<float>(I) + 0.5f) / 12.f;
			R.Walls.Hit(S, I % 2 ? 1.f : -1.f, 6.f + static_cast<float>(I), 1.f);
		}
		for (int I = 0; I < 40; ++I)
		{
			Frame();
		}
	}
	if (const char* const Says = std::getenv("INCIDENT"))
	{
		// Somebody has spun near one of the marshals, and left bits of himself about.
		const size_t Which = static_cast<size_t>(std::atoi(Says)) % R.Crew.Posts.size();
		const float S = R.Crew.Posts[Which].Home.S;
		Car& C = R.Cars[3].Machine;
		C.Place(On, {S + 22.f < On.Lap() ? S + 22.f : S + 22.f - On.Lap(), 1.5f});
		C.Yaw += 2.3f;
		C.Damage = {0.95f, 0.2f, 0.95f, 0.1f};
		for (int I = 0; I < 5; ++I)
		{
			Litter L;
			L.Which = I < 1 ? 0 : I < 2 ? 2 : Litter::Chunk;
			L.Of = 3;
			L.Main = R.Cars[3].Body;
			L.Second = R.Cars[3].Wing;
			L.Place = {S + 12.f + 2.1f * static_cast<float>(I), I % 2 ? -1.5f - 0.4f * static_cast<float>(I) : 2.2f};
			L.At = On.At(L.Place.S, L.Place.D);
			L.Yaw = static_cast<float>(I) * 1.3f;
			R.Crew.Drop(L);
		}
		R.Cars[0].Machine.Place(On, {S > 14.f ? S - 14.f : S, -1.f});
		for (int I = 0; I < 90; ++I)
		{
			R.Crew.Step(1.f / 60.f, R.Cars, true, 20.f);
		}
	}
	Chase Close(Tune);
	Close.Jump(R.Cars[0].Machine, On);
	if (Share > 1.f)
	{
		// Between races in a career
		R.Cars[0].Machine.Place(On, On.PitBox(0));
	}
	const Shot From = Share > 1.f ? Stand(Share, 16.f / 9.f, R.Cars[0].Machine.Where, R.Cars[0].Machine.Yaw) : Share < 0.f ? Close.Look(16.f / 9.f) : Arrive(Share, Close.Look(16.f / 9.f), 16.f / 9.f, R.Cars[0].Machine.Where, R.Cars[0].Machine.Yaw, R.Cars[R.Order.front()].Machine.Where, R.Cars[R.Order.back()].Machine.Where);
	const auto Three = [](const V3& C) { return "[" + std::to_string(C.X) + "," + std::to_string(C.Y) + "," + std::to_string(C.Z) + "]"; };
	std::cout << "{\"shot\":{\"eye\":" << Three(From.Eye) << ",\"at\":" << Three(From.At) << ",\"up\":" << Three(From.Up) << ",\"fov\":" << From.FieldOfView << ",\"stop\":" << From.Stop << "},\"eye\":" << Three(View.Eye) << ",\"tilt\":" << View.Tilt << ",\"fov\":" << View.FieldOfView << ",\"water\":" << Around.WaterLevel << ",\"pools\":[";
	for (size_t I = 0; I < Around.Pools.size(); ++I)
	{
		const Pool& P = Around.Pools[I];
		std::cout << (I ? "," : "") << "[" << P.X0 << "," << P.Y0 << "," << P.X1 << "," << P.Y1 << "]";
	}
	std::cout << "],\"things\":[";
	bool bFirst = true;
	for (const Batch& B : Around.Batches)
	{
		for (const Copy& C : B.Copies)
		{
			std::cout << (bFirst ? "" : ",") << "[\"" << B.Model << "\"," << Three(C.At) << "," << C.Yaw << "," << C.Size << "," << C.Stretch << "," << Three(C.Main) << "," << Three(C.Second) << "," << C.Climb << "]\n";
			bFirst = false;
		}
	}
	for (const WallPiece& Piece : R.Walls.Pieces)
	{
		const Copy C = Around.Draw(Piece);
		std::cout << ",[\"" << Scenery::ModelOf(Piece.Kind) << "\"," << Three(C.At) << "," << C.Yaw << "," << C.Size << "," << C.Stretch << "," << Three(C.Main) << "," << Three(C.Second) << "," << C.Climb << "]\n";
	}
	std::cout << "],\"cars\":[";
	for (size_t I = 0; I < R.Cars.size(); ++I)
	{
		const Entrant& E = R.Cars[I];
		const Car& C = E.Machine;
		std::cout << (I ? "," : "") << "{\"at\":[" << C.Where.X << "," << C.Where.Y << "," << C.Level << "],\"slope\":[" << C.Slope.X << "," << C.Slope.Y << "],\"yaw\":" << C.Yaw << ",\"steer\":" << C.Steered << ",\"roll\":" << C.Roll << ",\"pitch\":" << C.Pitch << ",\"heave\":" << C.Heave
			<< ",\"damage\":[" << C.Damage[0] << "," << C.Damage[1] << "," << C.Damage[2] << "," << C.Damage[3] << "],\"panels\":[";
		bool bNext = false;
		for (const Panel& P : Panels(C, 1.f))
		{
			std::cout << (bNext ? "," : "") << "{\"pivot\":" << Three(P.Pivot) << ",\"move\":" << Three(P.Move) << ",\"yaw\":" << P.Yaw << ",\"pitch\":" << P.Pitch << ",\"roll\":" << P.Roll << ",\"shade\":" << P.Shade << ",\"gone\":" << (P.bGone ? 1 : 0) << "}";
			bNext = true;
		}
		std::cout << "],\"model\":\"" << C.Made.Model << "\",\"brake\":" << C.Braking << ",\"main\":" << Three(E.Body) << ",\"second\":" << Three(E.Wing) << ",\"place\":" << E.Place << ",\"name\":\"" << E.Short << "\",\"speed\":" << C.Speed() << "}\n";
	}
	std::cout << "],\"slabs\":[";
	bool bSlab = false;
	for (const Slab& One : BuildBridges(On, Around.Paint[0].size() > 2 ? Around.Paint[0][2] : V3{0.8f, 0.2f, 0.2f}))
	{
		std::cout << (bSlab ? "," : "") << "[" << Three(One.At[0]) << "," << Three(One.At[1]) << "," << Three(One.At[2]) << "," << Three(One.At[3]) << "," << Three(One.Colour) << "," << One.Rough << "]\n";
		bSlab = true;
	}
	std::cout << "],\"figures\":[";
	bool bFigure = false;
	for (const Figure& F : Trackside(R, Until))
	{
		std::cout << (bFigure ? "," : "") << "[\"" << ModelOf(F.Which) << "\"," << Three(F.At) << "," << F.Yaw << "," << F.Pitch << "," << F.Roll << "," << F.Size << "," << (F.bMirror ? 1 : 0) << "," << Three(F.Main) << "," << Three(F.Second) << "]\n";
		bFigure = true;
	}
	// How high the ground is, every two metres
	std::cout << "],\"land\":[";
	for (int Y = -80; Y <= 80; ++Y)
	{
		for (int X = -110; X <= 110; ++X)
		{
			std::cout << (X == -110 && Y == -80 ? "" : ",") << On.Hills().Height({static_cast<float>(X) * 2.f, static_cast<float>(Y) * 2.f});
		}
	}
	std::cout << "],\"bits\":[";
	bool bAny = false;
	for (const Bit& B : Dirt.Bits)
	{
		if (B.IsSolid())
		{
			std::cout << (bAny ? "," : "") << "[" << static_cast<int>(B.Kind) << "," << Three(B.At) << "," << B.Turn << "," << B.Size << "," << Three(B.Colour) << "]";
			bAny = true;
		}
	}
	std::cout << "],\"marks\":[";
	bAny = false;
	for (const Mark& M : Dirt.Marks)
	{
		if (M.Dark > 0.f)
		{
			std::cout << (bAny ? "," : "") << "[" << M.At.X << "," << M.At.Y << "," << M.At.Z << "," << M.Yaw << "," << M.Long << "," << M.Wide << "," << M.Dark << "]";
			bAny = true;
		}
	}
	std::cout << "]}\n";
}
