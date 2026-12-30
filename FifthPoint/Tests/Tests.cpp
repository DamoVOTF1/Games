#include "Common.h"
#include "Sound/Synth.h"

#include <cstring>

static int Failed = 0;
#define CHECK(What) do { if (!(What)) { ++Failed; std::printf("FAILED line %d: %s\n", __LINE__, #What); } } while (0)

static void Flying(const fp::Tuning& Tune)
{
	fp::Handling Is;
	Is.Read(Tune, "Fledgling");
	fp::Craft A, B;
	fp::Hands Do;
	Do.Set = 10;
	Do.Right = 0.6f;
	Do.Up = 0.3f;
	for (int I = 0; I < 300; ++I) { A.Fly(Is, Do, 1.f / 30.f); }
	for (int I = 0; I < 1200; ++I) { B.Fly(Is, Do, 1.f / 120.f); }
	CHECK((A.Now.At - B.Now.At).Length() < 25.f);            // the same at any frame rate, near enough
	CHECK(std::fabs(fp::Dot(A.Now.X, A.Now.Y)) < 1e-3f);
	CHECK(std::fabs(fp::Dot(fp::Cross(A.Now.X, A.Now.Y), A.Now.Z) - 1.f) < 1e-3f);
	// Right is right, up is up, and leaning right puts the right wing down
	const fp::Place P = fp::Turned(fp::Place(), 0.1f, 0.f, 0.f), Q = fp::Turned(fp::Place(), 0.f, 0.1f, 0.f), R = fp::Turned(fp::Place(), 0.f, 0.f, 0.1f);
	CHECK(P.X.Y > 0.05f && Q.X.Z > 0.05f && R.Y.Z < -0.05f);
	fp::Craft C;
	Do = fp::Hands();
	Do.Set = 10;
	for (int I = 0; I < 900; ++I) { C.Fly(Is, Do, 1.f / 60.f); }
	CHECK(std::fabs(C.Speed() - Is.Cruise) < 2.f);
	Do.bBurn = true;
	for (int I = 0; I < 420; ++I) { C.Fly(Is, Do, 1.f / 60.f); }
	CHECK(C.Speed() > Is.Burn * 0.93f);
	for (int I = 0; I < 1200; ++I) { C.Fly(Is, Do, 1.f / 60.f); }
	CHECK(C.Fuel < 0.6f);
	// Drifting keeps going the way it was
	Do = fp::Hands();
	Do.bDrift = true;
	Do.Right = 1.f;
	const fp::V3 Was = C.Going;
	for (int I = 0; I < 120; ++I) { C.Fly(Is, Do, 1.f / 60.f); }
	CHECK((C.Going - Was).Length() < 0.01f && fp::Dot(C.Now.X, Was.Unit()) < 0.5f);
}

static void Solid(const fp::Mission& M)
{
	const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Wharthog"))];
	CHECK(Ship.Solid && !Ship.Solid->IsEmpty());
	const auto Hits = [&](fp::V3 At) { return Ship.Solid->Meet(At, 4.2f).bHit; };
	CHECK(!Hits({-5.f, 300.f, 0.f}));
	CHECK(Hits({-5.f, 106.f, 24.f}));     // above the door
	CHECK(Hits({120.f, 112.f, 0.f}));     // the side armour
	CHECK(Hits({328.f, 0.f, -44.f}));     // the beam cannon
	CHECK(Hits({30.f, 0.f, 116.f}));      // the bridge
	for (int Y = 130; Y >= 74; Y -= 4)    // all the way in through the door
	{
		CHECK(!Hits({-5.f, static_cast<float>(Y), 0.f}));
	}
	CHECK(Hits({-5.f, -47.f, 0.f}));       // the back wall
	// Nothing gets through the skin from outside, whichever way it comes
	fp::Random Dice(5);
	int Through = 0;
	for (int I = 0; I < 400; ++I)
	{
		const fp::V3 To{Dice.In(-280.f, 280.f), Dice.In(-20.f, 20.f), Dice.In(-20.f, 40.f)};
		fp::V3 At = To + Dice.Way() * 520.f;
		const fp::V3 Began = At;
		const fp::V3 Way = (To - At).Unit();
		bool bStopped = false;
		for (float Gone = 0.f; Gone < 560.f && !bStopped; Gone += 6.f)      // 360 metres a second at 60 frames
		{
			At = At + Way * 6.f;
			bStopped = Hits(At);
		}
		if (!bStopped)
		{
			++Through;
			std::printf("  went through towards %.0f %.0f %.0f from %.0f %.0f %.0f\n", To.X, To.Y, To.Z, Began.X, Began.Y, Began.Z);
		}
	}
	CHECK(Through == 0);
}

static void Whole(const fp::Tuning& Tune, float Frames)
{
	fp::Mission M = LoadMission(Tune);
	std::printf("At %.0f frames a second\n", Frames);
	int Said = 0;
	bool bSolidWing = true;
	float Closest = 1e9f, WingOff = 0.f;
	int Watched = 0;
	while (!M.bOver && M.Clock < 900.f)
	{
		M.Advance(1.f / Frames, Pilot(M));
		for (const fp::Event& E : M.Events)
		{
			Said += E.What == fp::Happening::Said;
			if (E.What == fp::Happening::StepDone)
			{
				const fp::V3 In = M.Things[static_cast<size_t>(M.Find("Wharthog"))].Now.Inside(M.Me.Now.At);
				std::printf("  %5.1f s  %-22s %-44s %6.0f m/s, seen from her: %5.0f %5.0f %5.0f\n", M.Clock, M.Steps[static_cast<size_t>(E.Which)].Kind.c_str(), M.Steps[static_cast<size_t>(E.Which)].Goal.c_str(), M.Me.Speed(), In.X, In.Y, In.Z);
			}
			if (E.What == fp::Happening::Scraped)
			{
				std::printf("  %5.1f s  scraped at %.0f m/s\n", M.Clock, E.Hard);
			}
		}
		const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Wharthog"))];
		for (const char* Id : {"AnvilOne", "AnvilTwo"})
		{
			const fp::Thing& T = M.Things[static_cast<size_t>(M.Find(Id))];
			if (T.bHere)
			{
				Closest = std::min(Closest, (T.Now.At - M.Me.Now.At).Length());
				bSolidWing = bSolidWing && !Ship.Solid->Meet(Ship.Now.Inside(T.Now.At), 2.f).bHit;
				if (T.Age > 12.f && M.Dock <= 0.f && !M.bGuided) { WingOff += (T.Now.At - M.Me.Now.At).Length(); ++Watched; }
			}
		}
		CHECK(std::isfinite(M.Me.Now.At.X));
	}
	std::printf("  Took %.0f s. %d lines said, %d scrapes, wing never closer than %.0f m and %.0f m off on average%s\n", M.Clock, Said, M.Scrapes, Closest, WingOff / static_cast<float>(std::max(1, Watched)), bSolidWing ? "" : ", but it went through the ship");
	CHECK(M.bOver);
	CHECK(Said == static_cast<int>(M.Lines.size()));
	CHECK(M.Scrapes == 0);
	CHECK(Closest > 13.f);
	CHECK(bSolidWing);
	CHECK((M.Me.Now.At - M.Pad().At).Length() < 0.2f && fp::Dot(M.Me.Now.X, M.Pad().X) > 0.999f);
}

static void Sounds(const fp::Tuning& Tune)
{
	fp::Synth S;
	S.SetRate(48000);
	S.SetVolumes(Tune);
	float Loudest = 0.f;
	double Total = 0.0;
	std::vector<float> Out(960);
	for (int I = 0; I < 1200; ++I)
	{
		S.SetShip(0.8f, I > 400 && I < 700 ? 1.f : 0.f, 0.6f, 0.4f);
		if (I % 60 == 10) { S.Play(static_cast<fp::Noise>((I / 60) % static_cast<int>(fp::Noise::Count)), 1.f, 0.2f); }
		S.Render(Out.data(), 480);
		for (const float A : Out)
		{
			CHECK(std::isfinite(A));
			Loudest = std::max(Loudest, std::fabs(A));
			Total += A * A;
		}
	}
	std::printf("Sound: loudest %.2f, on average %.3f\n", Loudest, std::sqrt(Total / (1200.0 * 960.0)));
	CHECK(Loudest <= 1.f && Loudest > 0.1f);
}

int main()
{
	const fp::Tuning Tune = LoadTuning();
	Flying(Tune);
	Solid(LoadMission(Tune));
	Whole(Tune, 60.f);
	Whole(Tune, 24.f);
	Whole(Tune, 144.f);
	Sounds(Tune);
	for (const std::string& Key : Tune.Missing())
	{
		++Failed;
		std::printf("FAILED: nothing in the tuning files for %s\n", Key.c_str());
	}
	std::printf(Failed ? "%d FAILED\n" : "All passed\n", Failed);
	return Failed ? 1 : 0;
}
