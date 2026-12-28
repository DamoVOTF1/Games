// Checks the track, the race and what is drawn, without Unreal. Give a name to run only some: gatedrop_tests Race
#include "Riders/Pose.h"
#include "Scenery/Effects.h"
#include "Scenery/Layout.h"
#include "Sound/Racket.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

using namespace moto;

static int Failed = 0;

#define CHECK(What, ...) \
	do \
	{ \
		if (!(What)) \
		{ \
			++Failed; \
			std::printf("  FAILED line %d: %s", __LINE__, #What); \
			std::printf("  " __VA_ARGS__); \
			std::printf("\n"); \
		} \
	} while (false)

static Tuning Load()
{
	Tuning T;
	for (const std::string& Area : Tuning::Areas())
	{
		std::ifstream File(std::string(CONTENT_DIR) + "/Tuning/" + Area + ".ini");
		std::stringstream Text;
		Text << File.rdbuf();
		CHECK(!Text.str().empty(), "%s.ini", Area.c_str());
		T.Load(Area, Text.str());
	}
	return T;
}

static void TestTrack()
{
	const Tuning T = Load();
	const Track On(T);
	std::printf("  a lap is %.0f m\n", On.Lap());
	CHECK(On.Lap() > 1000.f && On.Lap() < 3000.f);
	CHECK(On.Finish() > 0.f && On.Finish() < On.Lap() - 110.f, "the finish has to be before the start straight joins");
	const float Reach = 4.f * T.Number("Track", "Circuit", "HalfWidth");
	for (float S = 0.f; S < On.Lap(); S += 3.f)
	{
		const V3 P = On.Middle(S).At;
		CHECK(On.Nearest(P.X, P.Y, S, 70.f).Away > Reach, "the track runs into itself at %.0f", S);
		CHECK(std::fabs(On.Bend(S)) < 0.065f, "too tight at %.0f", S);
		CHECK(std::fabs(On.Ground(S + 0.5f, 0.f) - On.Ground(S, 0.f)) < 0.6f, "a cliff at %.0f", S);
		CHECK(Track::Offshore(P.X, P.Y) < -12.f, "in the sea at %.0f", S);
	}
	for (const Jump& One : On.Jumps())
	{
		CHECK(One.At > 40.f && One.At + One.Long() < On.Lap() - 105.f, "%s is where the start straight joins", One.Name.c_str());
		CHECK(On.Pace(One.At + One.Up - 0.5f) > 14.f, "%s cannot be jumped at any speed", One.Name.c_str());
	}
	CHECK(T.Missing().empty(), "%s", T.Missing().empty() ? "" : T.Missing().begin()->c_str());
}

static void TestRace()
{
	const Tuning T = Load();
	const Track On(T);
	Race R(T, On);
	for (uint32_t Seed = 1; Seed <= 4; ++Seed)
	{
		R.Line(Seed, "Pro");
		R.Watching = true;
		CHECK(R.Riders.size() == 40);
		R.Advance(0.5f, {});
		CHECK(R.Riders[3].Speed == 0.f, "somebody went before the gate dropped");
		R.Now = Stage::Racing;
		int Falls = 0;
		int Bangs = 0;
		float Clock = 0.f;
		for (; Clock < 420.f && !R.Riders[R.Order.back()].HasFinished(); Clock += 1.f / 60.f)
		{
			R.Events.clear();
			R.Advance(1.f / 60.f, {});
			for (const Event& E : R.Events)
			{
				Falls += E.What == Happening::Crashed;
				Bangs += E.What == Happening::Bumped;
			}
			for (const Rider& A : R.Riders)
			{
				if (!std::isfinite(A.S + A.D + A.Z + A.Speed + A.Pitch + A.Heading) || A.Z < On.Ground(A.S, A.D) - 0.15f || A.Z > On.Ground(A.S, A.D) + 16.f)
				{
					CHECK(false, "rider %d has gone wrong at %.0f: %.2f across, %.2f up, going %.1f, down %.1f", A.Id, A.S, A.D, A.Z - On.Ground(A.S, A.D), A.Speed, A.DownFor);
					return;
				}
			}
		}
		const float First = R.Riders[R.Order.front()].FinishTime;
		const float Last = R.Riders[R.Order.back()].FinishTime;
		std::printf("  race %u: first %.1f s, last %.1f s, %d falls, %d bangs\n", Seed, First, Last, Falls, Bangs);
		CHECK(First > 150.f && Last > First && Last - First < 60.f);
		CHECK(Falls > 2 && Falls < 90);
		std::set<int> Places;
		for (const Rider& A : R.Riders)
		{
			Places.insert(A.Place);
		}
		CHECK(Places.size() == 40, "two people in one place");
	}
}

/** Somebody with a keyboard who is a bit slow to react. Clever is whether they know about landing and boost. */
static Controls Keys(const Race& R, bool bClever)
{
	const Track& On = R.On();
	const Rider& A = R.Riders[0];
	Controls C;
	C.Gas = 1.f;
	const float Look = A.S + 3.f + A.Speed * 0.5f;
	float Want = (On.Bend(Look) > 0.f ? -1.f : 1.f) * On.Berm(Look) * 2.f;
	if (A.S < -15.f)
	{
		Want = A.D * Clamp(On.Half(Look) / std::max(std::fabs(A.D), On.Half(Look)), 0.f, 1.f);
	}
	const float Off = (Want - A.D) * 0.10f - A.Heading + On.Bend(A.S + A.Speed * 0.3f) * A.Speed * 0.35f;
	C.Steer = Off > 0.1f ? 1.f : Off < -0.1f ? -1.f : 0.f;
	if (bClever)
	{
		if (A.Speed > On.Pace(A.S + 5.f) + 3.f)
		{
			C.Brake = 1.f;
			C.Gas = 0.f;
		}
		if (A.InAir)
		{
			C.Steer = 0.f;
			C.Gas = A.Rising < 0.f ? 0.f : 1.f;
		}
		C.Boost = A.Boost > 0.3f && !A.InAir && On.Pace(A.S + 10.f) > 26.f && On.Pace(A.S + 40.f) > 25.f;
	}
	return C;
}

static void TestPlayer()
{
	const Tuning T = Load();
	const Track On(T);
	Race R(T, On);
	for (const bool bClever : {false, true})
	{
		for (const char* Level : {"Rookie", "Pro", "Factory"})
		{
			float Places = 0.f;
			for (uint32_t Seed = 1; Seed <= 5; ++Seed)
			{
				R.Line(Seed, Level);
				R.Now = Stage::Racing;
				std::vector<Controls> Late(9);
				for (int Tick = 0; Tick < 60 * 420 && R.Now != Stage::Over; ++Tick)
				{
					Late.push_back(Keys(R, bClever));
					R.Events.clear();
					R.Advance(1.f / 60.f, Late[Late.size() - 9]);
				}
				CHECK(R.Now == Stage::Over, "never finished");
				Places += static_cast<float>(R.Riders[0].Place) / 5.f;
			}
			std::printf("  %s rider against %s: usually comes %.0f\n", bClever ? "a careful" : "a flat-out", Level, Places);
			CHECK(Places < (std::strcmp(Level, "Rookie") == 0 ? 20.f : 38.f), "too hard");
			CHECK(Places > 1.4f, "too easy");
		}
	}
	// Doing nothing at all leaves you behind the gate.
	R.Line(3, "Pro");
	R.Now = Stage::Racing;
	for (int Tick = 0; Tick < 600; ++Tick)
	{
		R.Advance(1.f / 60.f, {});
	}
	CHECK(R.Riders[0].Speed < 0.5f);
}

static void TestTricks()
{
	const Tuning T = Load();
	const Track On(T);
	Race R(T, On);
	const auto Try = [&](float Brake, float LetGo) {
		R.Line(2, "Pro");
		R.Now = Stage::Racing;
		R.Clock = 1.f;
		R.Riders.resize(1);
		R.Order.resize(1);
		Rider& A = R.Riders[0];
		// At the bottom of the big one, at a good speed
		A.S = 1012.f;
		A.D = 0.f;
		A.Z = On.Ground(A.S, 0.f);
		A.Speed = 23.f;
		bool bDone = false;
		bool bFell = false;
		for (int Tick = 0; Tick < 260; ++Tick)
		{
			Controls C;
			const bool bTrick = A.InAir && A.AirTime > 0.18f && A.AirTime < LetGo;
			C.Crouch = bTrick;
			C.Brake = bTrick ? Brake : 0.f;
			C.Gas = A.InAir ? 0.f : 1.f;
			R.Events.clear();
			R.Advance(1.f / 60.f, C);
			for (const Event& E : R.Events)
			{
				bDone = bDone || E.What == Happening::TrickDone;
				bFell = bFell || E.What == Happening::Crashed;
			}
		}
		return std::make_pair(bDone, bFell);
	};
	CHECK(Try(0.f, 0.9f) == std::make_pair(true, false), "a superman let go of in time");
	CHECK(Try(0.f, 9.f).second, "a superman nobody let go of");
	CHECK(Try(1.f, 0.6f) == std::make_pair(true, false), "a backflip");
}

static void TestPoses()
{
	const Tuning T = Load();
	const Track On(T);
	Race R(T, On);
	R.Watching = true;
	R.Line(4, "Pro");
	R.Now = Stage::Racing;
	float Worst = 0.f;
	for (int Tick = 0; Tick < 60 * 90; ++Tick)
	{
		R.Advance(1.f / 60.f, {});
		if (Tick % 20)
		{
			continue;
		}
		for (const Rider& A : R.Riders)
		{
			const Pose P = Arrange(A, R.BikeAt(A), static_cast<float>(Tick) / 60.f);
			for (const Place& One : P.At)
			{
				CHECK(std::isfinite(One.At.Length()) && std::fabs(One.X.Length() - 1.f) < 0.01f && std::fabs(Dot(One.X, One.Z)) < 0.01f);
			}
			if (!A.IsDown())
			{
				for (int Side = 0; Side < 2; ++Side)
				{
					const V3 Grip = P.At[PartFront].Point({-0.105f, Side ? 0.34f : -0.34f, 0.175f});
					Worst = std::max(Worst, (P.At[PartForeArmL + Side].Point({0.29f, 0.f, 0.f}) - Grip).Length());
				}
			}
		}
	}
	std::printf("  hands are never more than %.0f cm off the grips\n", Worst * 100.f);
	CHECK(Worst < 0.10f);
}

static void TestScenery()
{
	const Tuning T = Load();
	const Track On(T);
	const Land Ground(T, On);
	Layout Things(T, On, Ground);
	const auto Exists = [](const std::string& Name) { return std::ifstream(std::string(CONTENT_DIR) + "/Models/" + Name + ".mesh").good(); };
	size_t People = 0;
	for (const std::vector<Batch>* List : {&Things.Batches, &Things.Movers})
	{
		for (const Batch& B : *List)
		{
			CHECK(Exists(B.Model), "there is no model called %s", B.Model.c_str());
			People += B.Made == Stuff::People ? B.Copies.size() : 0;
			if (B.Model == "Arch" || B.Model == "StartGantry" || B.Model == "RockArch" || B.Model == "Bus" || &B >= Things.Movers.data())
			{
				continue; // these go over the track, or under it
			}
			for (const Copy& C : B.Copies)
			{
				const Track::Near By = On.Nearest(C.At.At.X, C.At.At.Y);
				CHECK(By.Away > 10.2f || C.At.At.Z > 7.f, "%s is on the track at %.0f, %.1f m from the middle", B.Model.c_str(), By.S, By.Away);
			}
		}
	}
	for (int Part_ = 0; Part_ < PartCount; ++Part_)
	{
		CHECK(Exists(PartModel(Part_)), "%s", PartModel(Part_));
	}
	std::printf("  %zu people watching, %zu floodlights\n", People, Things.Lamps.size());
	// The land must stay out of sight under the track.
	for (const Mesh& M : Ground.LandPieces())
	{
		CHECK(M.Points.size() == M.Normals.size() && M.Points.size() == M.Worn.size() && M.Corners.size() % 3 == 0);
		for (const V3& P : M.Points)
		{
			const Track::Near By = On.Nearest(P.X, P.Y);
			if (!By.Chute && By.Away < 9.f)
			{
				CHECK(P.Z < On.Dirt(By.S, 0.f) - 0.5f, "land comes up through the track at %.0f", By.S);
			}
		}
	}
	for (const Mesh& M : Ground.TrackPieces())
	{
		for (size_t I = 0; I < M.Points.size(); ++I)
		{
			if (!std::isfinite(M.Points[I].Length()) || M.Normals[I].Z < 0.02f)
			{
				CHECK(false, "the track folds over itself near %.0f %.0f", M.Points[I].X, M.Points[I].Y);
				return;
			}
		}
	}
}

static void TestEffects()
{
	const Tuning T = Load();
	const Track On(T);
	const Land Ground(T, On);
	Layout Things(T, On, Ground);
	Effects Dust(T);
	Race R(T, On);
	R.Watching = true;
	R.Line(4, "Pro");
	R.Now = Stage::Racing;
	size_t Most = 0;
	for (int Tick = 0; Tick < 60 * 40; ++Tick)
	{
		R.Events.clear();
		R.Advance(1.f / 60.f, {});
		const Rider& A = R.Riders[20];
		Dust.Update(1.f / 60.f, R, R.Events, Things, On.At(A.S - 5.f, A.D, A.Z + 2.f), Tick > 2000);
		Things.Move(static_cast<float>(Tick) / 60.f, On.Middle(A.S).At, 1.f);
		Most = std::max(Most, Dust.Bits.size());
	}
	std::printf("  at most %zu bits of dust and dirt\n", Most);
	CHECK(Most > 60 && Most <= 1000);
}

static void TestSound()
{
	const Tuning T = Load();
	static Racket Out;
	Out.SetVolumes(T);
	Out.SetRate(48000);
	std::vector<float> Some(960);
	double Sum = 0.0;
	double Loud = 0.0;
	int Count = 0;
	const auto Start = std::chrono::steady_clock::now();
	for (int I = 0; I < 1200; ++I)
	{
		const float Speed = std::min(27.f, static_cast<float>(I) * 0.04f);
		for (int K = 0; K < Racket::Motors; ++K)
		{
			Out.Set(K, {Racket::RevsAt(Speed + static_cast<float>(K), 1.f, I % 300 > 250), I % 200 < 150 ? 1.f : 0.f, K ? 0.4f : 1.f, 0.3f * static_cast<float>(K) - 0.8f});
		}
		Out.SetAround(0.5f, 0.5f, 1.f);
		if (I % 50 == 0)
		{
			Out.Play(static_cast<Noise_>(I / 50 % 11));
		}
		Out.Render(Some.data(), 480);
		for (const float S : Some)
		{
			if (!std::isfinite(S) || std::fabs(S) > 1.f)
			{
				CHECK(false, "the sound has gone wrong");
				return;
			}
			Sum += S;
			Loud += S * S;
			++Count;
		}
	}
	const double Took = std::chrono::duration<double>(std::chrono::steady_clock::now() - Start).count();
	std::printf("  loudness %.3f, and it uses %.1f%% of one core\n", std::sqrt(Loud / Count), Took / 12.0 * 100.0);
	CHECK(std::fabs(Sum / Count) < 0.01);
	CHECK(std::sqrt(Loud / Count) > 0.03);
}

int main(int Many, char** Words)
{
	const std::pair<const char*, std::function<void()>> All[] = {{"Track", TestTrack}, {"Race", TestRace}, {"Player", TestPlayer}, {"Tricks", TestTricks}, {"Poses", TestPoses}, {"Scenery", TestScenery}, {"Effects", TestEffects}, {"Sound", TestSound}};
	for (const auto& [Name, Test] : All)
	{
		if (Many > 1 && !std::strstr(Words[1], Name))
		{
			continue;
		}
		std::printf("%s\n", Name);
		Test();
	}
	std::printf(Failed ? "%d FAILED\n" : "All good\n", Failed);
	return Failed ? 1 : 0;
}
