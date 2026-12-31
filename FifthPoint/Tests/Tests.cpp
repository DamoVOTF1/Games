#include "Common.h"
#include "Flight/Jets.h"
#include "Map/Chart.h"
#include "Sound/Synth.h"

#include <cstring>

static int Failed = 0;
#define CHECK(What) do { if (!(What)) { ++Failed; std::printf("FAILED line %d: %s\n", __LINE__, #What); } } while (0)

static void Flying(const fp::Tuning& Tune)
{
	fp::Handling Is;
	Is.Read(Tune, "Chiron");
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
	// Sideways is to the side, without turning, and it stops again
	fp::Craft D;
	Do = fp::Hands();
	Do.Side = 1.f;
	for (int I = 0; I < 240; ++I) { D.Fly(Is, Do, 1.f / 60.f); }
	CHECK(D.Going.Y > Is.Slide * 0.95f && D.Going.Y < Is.Slide * 1.05f && std::fabs(D.Going.X) < 0.5f && D.Now.X.X > 0.9999f);
	Do.Side = 0.f;
	for (int I = 0; I < 300; ++I) { D.Fly(Is, Do, 1.f / 60.f); }
	CHECK(std::fabs(D.Going.Y) < 0.5f);
}

/** Whatever way a ship is pushed or turned, it has the jets to do it with, and those are the ones that fire. */
static void Pushing(const fp::Tuning& Tune)
{
	std::vector<std::string> Names = {"Drone"};
	for (const std::string& Name : Tune.Sections("Ships", ""))
	{
		if (Name != "StationRing" && Name != "Station" && Name != "Buoy" && Name.compare(0, 4, "Rock") != 0 && Name != "Drone") { Names.push_back(Name); }
	}
	for (const std::string& Name : Names)
	{
		fp::Jets J;
		J.Read(ReadFile(std::string(CONTENT_DIR) + "/Models/" + Name + ".jets"));
		if (J.IsEmpty())
		{
			++Failed;
			std::printf("FAILED: %s has no jets\n", Name.c_str());
			continue;
		}
		static const char* const Moves[] = {"back", "right", "left", "up", "down", "nose right", "nose left", "nose up", "nose down", "roll right", "roll left"};
		std::vector<float> Out;
		float Worst = 1.f;
		for (int I = 0; I < 11; ++I)
		{
			const float Way = I % 2 ? 1.f : -1.f;
			fp::V3 Push, Twist;
			if (I == 0) { Push.X = -45.f; }
			else if (I < 3) { Push.Y = 45.f * Way; }
			else if (I < 5) { Push.Z = 45.f * Way; }
			else if (I < 7) { Twist.X = 3.2f * Way; }
			else if (I < 9) { Twist.Y = 3.2f * Way; }
			else { Twist.Z = 3.2f * Way; }
			J.Work(Push, Twist, Out);
			fp::V3 P, T;
			J.Gives(Out, P, T);
			const float Asked = (fp::Dot(P, Push * (1.f / 45.f)) + fp::Dot(T, Twist * (1.f / 3.2f))), All = std::sqrt(fp::Dot(P, P) + fp::Dot(T, T));
			const float Good = All > 1e-4f ? Asked / All : 0.f;
			Worst = std::min(Worst, Good);
			if (Good < 0.94f)
			{
				++Failed;
				std::printf("FAILED: %s cannot go %s properly (%.2f)\n", Name.c_str(), Moves[I], Good);
			}
		}
		J.Work({}, {}, Out);
		for (const float O : Out) { CHECK(O == 0.f); }
		std::printf("%-8s %3zu jets, worst %.2f\n", Name.c_str(), J.All.size(), Worst);
	}
}

static void Solid(const fp::Mission& M)
{
	const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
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

/** How many lines there are in the steps, without the ones for people who stray. */
static int Ordered(const fp::Mission& M)
{
	size_t Count = 0;
	for (const fp::Step& S : M.Steps)
	{
		Count += S.Say.size() + S.Then.size();
	}
	return static_cast<int>(Count);
}

static void Crossing()
{
	// The passage goes by without a jump, whatever is drawn is somewhere, and the player is never left in the dark
	fp::Gate G;
	for (int I = 0; I <= 60 * 17; ++I)
	{
		const float T = static_cast<float>(I) / 60.f;
		G.Set(T);
		CHECK(G.bInside == (T < fp::Gate::Mouth));
		for (const fp::Spark& S : G.Sparks)
		{
			CHECK(std::isfinite(S.At.X + S.At.Y + S.At.Z + S.Wide + S.Long + S.Colour.X + S.Way.X));
			CHECK(S.Wide >= 0.f && S.Long >= 0.f && S.Colour.X >= 0.f && S.Colour.Z >= 0.f);
			CHECK(S.Colour.Z >= S.Colour.Y && S.Colour.Y >= S.Colour.X);      // and all of it is blue
		}
		CHECK(G.Sparks.size() < 2200);
		CHECK(T < fp::Gate::Shut || (G.Sparks.empty() && !G.bOpen && fp::Gate::Blank(T) == 0.f));
		if (G.bInside)
		{
			// A straight line: the way out is dead ahead from the first moment to the last
			const fp::V3 End = G.Lane.Point({fp::Gate::Length, 0.f, 0.f});
			CHECK(End.Y == 0.f && End.Z == 0.f && End.X > -1.f);
			for (const fp::Spark& S : G.Sparks) { CHECK(S.Long == 0.f || (S.Way.Y == 0.f && S.Way.Z == 0.f)); }
		}
	}
	CHECK(std::fabs(fp::Gate::Along(fp::Gate::Mouth) - fp::Gate::Length) < 1.f);
}

/** Somebody who will not do as they are told: goes off sideways once in formation, and comes back later. */
static void Straying(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune);
	bool bMild = false, bFirm = false, bBack = false;
	float Left = -1.f, Furthest = 0.f;
	int Said = 0, Last = -1;
	bool bRising = true;
	while (!M.bOver && M.Clock < 600.f)
	{
		fp::Hands Do = Pilot(M);
		if (M.Doing()->Kind == "Follow" && Left < 0.f) { Left = M.Clock; }
		if (Left > 0.f && M.Clock < Left + 26.f)
		{
			Do = fp::Hands();
			Do.Set = 10;
			Do.Right = M.Clock < Left + 2.2f ? 1.f : 0.f;
		}
		else if (Left > 0.f && M.Off > 200.f) { Do.Set = 10; }
		M.Advance(1.f / 60.f, Do);
		Furthest = std::max(Furthest, M.Off);
		for (const fp::Event& E : M.Events)
		{
			bMild = bMild || (E.What == fp::Happening::Strayed && E.Which == 1);
			bFirm = bFirm || (E.What == fp::Happening::Strayed && E.Which == 2);
			if (E.What != fp::Happening::Said) { continue; }
			const std::string& Id = M.Lines[static_cast<size_t>(E.Which)].Id;
			if (Id.compare(0, 5, "Stray") == 0 || Id.compare(0, 3, "Far") == 0)
			{
				// He never goes back to being patient
				const int Much = Id.back() - '0';
				bRising = bRising && Much >= std::min(Last, 5);
				Last = Much;
				++Said;
				std::printf("  %5.1f s  %s\n", M.Clock, M.Lines[static_cast<size_t>(E.Which)].Text.c_str());
			}
		}
		bBack = bBack || (bFirm && M.Strayed == 0 && M.Off < M.Near);
	}
	std::printf("Straying: went %.0f m off, %d warnings, %d firm orders, back %s, over at %.0f s\n", Furthest, M.Warnings, Said, bBack ? "in place" : "never", M.Clock);
	CHECK(bMild && bFirm && bBack && Said > 1 && bRising && M.Temper >= Said && M.bOver);
}

/** Flying by hand: M lets go of the leader's speed and takes hold of it again. */
static void Matching(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune);
	while (!M.bFormed && M.Clock < 90.f) { M.Advance(1.f / 60.f, Pilot(M)); }
	CHECK(M.bMatched);
	fp::Hands Do = Pilot(M);
	Do.bMatch = true;
	M.Advance(1.f / 60.f, Do);
	CHECK(!M.bMatched && M.Me.Hold < 0.f);
	M.Advance(1.f / 60.f, Do);
	CHECK(M.bMatched);
	Do = Pilot(M);
	Do.Power = 1.f;
	M.Advance(1.f / 60.f, Do);
	CHECK(!M.bMatched);
	fp::Mission N = LoadMission(Tune);
	N.Skip();
	CHECK(!N.HasStick() && N.Cross > fp::Mission::Crossing - 0.7f && N.Me.Now.At.X > 300.f);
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
				const fp::V3 In = M.Things[static_cast<size_t>(M.Find("Warthog"))].Now.Inside(M.Me.Now.At);
				std::printf("  %5.1f s  %-22s %-44s %6.0f m/s, seen from her: %5.0f %5.0f %5.0f\n", M.Clock, M.Steps[static_cast<size_t>(E.Which)].Kind.c_str(), M.Steps[static_cast<size_t>(E.Which)].Goal.c_str(), M.Me.Speed(), In.X, In.Y, In.Z);
			}
			if (E.What == fp::Happening::Scraped)
			{
				std::printf("  %5.1f s  scraped at %.0f m/s\n", M.Clock, E.Hard);
			}
		}
		const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
		for (const char* Id : {"AlphaOne", "AlphaTwo", "AlphaThree"})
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
	std::printf("  In position for %.0f%% of %.0f s, %d warnings\n", 100.f * M.InPlace / std::max(1.f, M.InWing), M.InWing, M.Warnings);
	CHECK(Said == Ordered(M));
	CHECK(M.Warnings == 0);
	CHECK(M.InPlace > 0.85f * M.InWing);
	CHECK(M.Scrapes == 0);
	CHECK(Closest > 13.f);
	CHECK(bSolidWing);
	CHECK((M.Me.Now.At - M.Pad().At).Length() < 0.2f && fp::Dot(M.Me.Now.X, M.Pad().X) > 0.999f);
}

/** The second mission: out, through, round to see her come in, and then the range. Nothing that is fired may hurt anything. */
static void Second(const fp::Tuning& Tune, float Frames)
{
	fp::Mission M = LoadMission(Tune, "Mission02");
	std::printf("Mission 2 at %.0f frames a second\n", Frames);
	int Said = 0, Jumps = 0, Tagged = 0;
	bool bCame = false;
	float Closest = 1e9f, Drawn = 0.f;
	while (!M.bOver && M.Clock < 1500.f)
	{
		const int Leg = M.Leg;
		M.Advance(1.f / Frames, Pilot(M));
		CHECK(M.Leg == Leg || M.Cross == 0.f);
		for (const fp::Event& E : M.Events)
		{
			Said += E.What == fp::Happening::Said;
			Jumps += E.What == fp::Happening::Jumped;
			Tagged += E.What == fp::Happening::Tagged;
			if (E.What == fp::Happening::StepDone)
			{
				std::printf("  %5.1f s  %-10s %-36s %5.0f m/s at %6.0f %6.0f %6.0f\n", M.Clock, M.Steps[static_cast<size_t>(E.Which)].Kind.c_str(), M.Steps[static_cast<size_t>(E.Which)].Goal.c_str(), M.Me.Speed(), M.Me.Now.At.X, M.Me.Now.At.Y, M.Me.Now.At.Z);
			}
			if (E.What == fp::Happening::Scraped) { std::printf("  %5.1f s  scraped at %.0f m/s\n", M.Clock, E.Hard); }
			if (E.What == fp::Happening::Strayed) { std::printf("  %5.1f s  strayed, %.0f m\n", M.Clock, M.Off); }
		}
		const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
		bCame = bCame || (M.Leg == 1 && Ship.bHere && Ship.Now.At.X > 1000.f);
		for (const fp::Thing& T : M.Things)
		{
			CHECK(std::isfinite(T.Now.At.X) && std::isfinite(T.Now.X.X) && T.Hull == 100.f);
			if (T.bHere && (T.Does == fp::Thing::Ways::Lead || T.Does == fp::Thing::Ways::Wing) && M.WithWing()) { Closest = std::min(Closest, (T.Now.At - M.Me.Now.At).Length()); }
		}
		CHECK(std::isfinite(M.Me.Now.At.X) && M.Guns.Bolts.size() < 200 && M.Guns.Smoke.size() < 800);
		if (M.Doing() && M.Doing()->Kind == "Duel") { Drawn += 1.f / Frames; }
	}
	std::printf("  Took %.0f s, %d lines, %d scrapes, wing never closer than %.0f m, in position %.0f%%, %d warnings. %d of %d rounds and %d of %d missiles hit. Duel %.0f s\n", M.Clock, Said, M.Scrapes, Closest, 100.f * M.InPlace / std::max(1.f, M.InWing), M.Warnings, M.Guns.Struck, M.Guns.Shots, M.Guns.Landed, M.Guns.Launched, Drawn);
	CHECK(M.bOver && Jumps == 1 && Tagged == 7 && bCame && M.bHarmless());
	CHECK(Said == Ordered(M));
	CHECK(M.Scrapes == 0 && M.Warnings == 0 && Closest > 13.f);
	CHECK(M.InPlace > 0.85f * M.InWing);
}

/** Nobody is allowed to shoot before they are told to, and shooting at friends is remarked on. */
static void Trigger(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune, "Mission02");
	fp::Hands Do;
	Do.bGun = Do.bMissile = true;
	for (int I = 0; I < 120; ++I) { M.Advance(1.f / 60.f, Do); }
	CHECK(M.Guns.Shots == 0 && M.Guns.Launched == 0 && M.Guns.Bolts.empty());
	bool bTold = false;
	while (!M.bOver && M.Clock < 900.f && !bTold)
	{
		Do = Pilot(M);
		if (M.Doing()->Kind == "Guns" && M.InStep > 2.f)
		{
			const fp::Thing& T = M.Things[static_cast<size_t>(M.Find("AlphaTwo"))];
			const fp::V3 In = M.Me.Now.InsideWay(T.Now.At - M.Me.Now.At);
			Do = fp::Hands();
			Do.Set = In.Length() > 500.f ? 8 : 0;
			Do.Right = fp::Clamp(std::atan2(In.Y, In.X) * 2.2f, -1.f, 1.f);
			Do.Up = fp::Clamp(std::atan2(In.Z, std::sqrt(In.X * In.X + In.Y * In.Y)) * 2.2f, -1.f, 1.f);
			Do.bGun = true;
		}
		M.Advance(1.f / 60.f, Do);
		for (const fp::Event& E : M.Events) { bTold = bTold || (E.What == fp::Happening::Said && M.Lines[static_cast<size_t>(E.Which)].Id == "Careful"); }
	}
	CHECK(bTold);
}

static void Stars()
{
	fp::Chart C;
	const std::string Folder = std::string(CONTENT_DIR) + "/Stars/";
	CHECK(C.Read(ReadFile(Folder + "Systems.csv"), ReadFile(Folder + "Links.csv")));
	CHECK(C.All[0].Name == "Sol" && C.All[0].Gate == fp::System::Gates::Giant && C.All[0].Between == "Saturn");
	// Where the second mission says it is going, by the way it says
	const std::vector<int> There = C.Route(0, C.Find("Mu Herculis"));
	CHECK(There.size() == 4 && C.All[static_cast<size_t>(There[1])].Name == "Struve 2398");
	CHECK(C.Find("Vega") >= 0 && C.All[static_cast<size_t>(C.Find("Vega"))].Links.empty());
	int Counts[9] = {}, Reached = 0;
	for (size_t I = 0; I < C.All.size(); ++I)
	{
		const fp::System& S = C.All[I];
		CHECK(S.Far <= 50.f && std::fabs(S.At.Length() - S.Far) < 0.2f);
		CHECK(S.Links.size() <= 7);
		CHECK(S.Links.empty() || S.Gate != fp::System::Gates::None);          // no Lagrange point, no crossing
		CHECK(S.Gate == fp::System::Gates::None || !S.Between.empty());
		if (S.Gate != fp::System::Gates::None) { ++Counts[S.Links.size()]; }
		const std::vector<int> Way = C.Route(0, static_cast<int>(I));
		CHECK(static_cast<int>(Way.size()) - 1 == S.Jumps);
		Reached += !Way.empty();
	}
	for (const fp::Link& L : C.Lines)
	{
		const fp::V3 A = C.All[static_cast<size_t>(L.A)].At, B = C.All[static_cast<size_t>(L.B)].At;
		CHECK(std::fabs((A - B).Length() - L.Long) < 0.02f);
		for (size_t I = 0; I < C.All.size(); ++I)                              // nothing in the line of sight
		{
			if (static_cast<int>(I) == L.A || static_cast<int>(I) == L.B) { continue; }
			const float T = fp::Clamp(fp::Dot(C.All[I].At - A, B - A) / (L.Long * L.Long), 0.f, 1.f);
			CHECK((A + (B - A) * T - C.All[I].At).Length() > 0.99f);
		}
	}
	const int Few = Counts[1] + Counts[2] + Counts[3], Many = Counts[4] + Counts[5] + Counts[6] + Counts[7];
	std::printf("Stars: %zu systems, %zu links, %d with one to three, %d with four to seven, %d with none, %d reached from Sol\n", C.All.size(), C.Lines.size(), Few, Many, Counts[0], Reached);
	CHECK(Few > 3 * Many && Many > 5);
	// Seen from the galaxy's north, with its middle at the top, the way it turns is to the left
	fp::Watcher W;
	W.Round = fp::Pi;
	W.Up = 1.5f;
	float X = 0.f, Y = 0.f, Z = 0.f;
	CHECK(W.Sees({10.f, 0.f, 0.f}, X, Y, Z) && Y > 0.1f);
	CHECK(W.Sees({0.f, 10.f, 0.f}, X, Y, Z) && X < -0.1f);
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
	Pushing(Tune);
	Solid(LoadMission(Tune));
	Stars();
	Crossing();
	Matching(Tune);
	Straying(Tune);
	Whole(Tune, 60.f);
	Whole(Tune, 24.f);
	Whole(Tune, 144.f);
	Trigger(Tune);
	Second(Tune, 60.f);
	Second(Tune, 24.f);
	Second(Tune, 144.f);
	Sounds(Tune);
	for (const std::string& Key : Tune.Missing())
	{
		++Failed;
		std::printf("FAILED: nothing in the tuning files for %s\n", Key.c_str());
	}
	std::printf(Failed ? "%d FAILED\n" : "All passed\n", Failed);
	return Failed ? 1 : 0;
}
