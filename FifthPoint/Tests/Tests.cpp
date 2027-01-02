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
	CHECK((C.Going - Was).Length() < 0.01f && fp::Dot(C.Now.X, Was.Unit()) < 0.8f);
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
		if (Name != "StationRing" && Name != "Station" && Name != "Buoy" && Name != "Yard" && Name != "StandFast" && Name != "Torpedo" && Name != "Missile" && Name.compare(0, 4, "Rock") != 0 && Name != "Drone") { Names.push_back(Name); }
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
	CHECK(!N.HasStick() && N.Cross > fp::Mission::Crossing - 0.7f && N.Me.Now.At.X > 240.f);
}

/** N puts the ship in its place in the formation and keeps it there, burners and all, with nobody touching anything. */
static void Holding(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune);
	bool bAsked = false, bGave = false;
	float In = -1.f, Worst = 0.f, Slower = 0.f, Most = 0.f;
	while (!M.bOver && M.Clock < 400.f)
	{
		fp::Hands Do;
		if (!bAsked && M.WithWing() && M.HasStick() && M.InStep > 1.f) { Do.bForm = bAsked = true; }
		else if (bGave) { Do = Pilot(M); }
		M.Advance(1.f / 60.f, Do);
		for (const fp::Event& E : M.Events) { bGave = bGave || E.What == fp::Happening::LetGo; }
		if (M.bHeld)
		{
			if (In < 0.f && M.Off < 12.f) { In = M.Clock; }
			if (In > 0.f) { Worst = std::max(Worst, M.Off); }
			CHECK(std::isfinite(M.Me.Now.At.X) && std::fabs(M.Me.Now.X.Length() - 1.f) < 1e-3f);
			if (M.bFast() && M.InStep > 12.f)
			{
				Most = std::max(Most, M.Me.Speed());
				for (const char* Id : {"AlphaOne", "AlphaTwo", "AlphaThree"}) { Slower = std::max(Slower, std::fabs(M.Things[static_cast<size_t>(M.Find(Id))].Going.Length() - M.Me.Speed())); }
			}
		}
	}
	std::printf("Holding: in place after %.0f s, never more than %.0f m out after that, on burners at %.0f m/s and within %.0f of everybody else\n", In, Worst, Most, Slower);
	CHECK(bAsked && bGave && M.bOver && In > 0.f && In < 45.f && Worst < 40.f && Most > 180.f && Most < 206.f && Slower < 12.f && M.Warnings == 0);
}

static void Whole(const fp::Tuning& Tune, float Frames)
{
	fp::Mission M = LoadMission(Tune);
	std::printf("At %.0f frames a second\n", Frames);
	int Said = 0;
	bool bSolidWing = true;
	float Closest = 1e9f, WingOff = 0.f;
	int Watched = 0, Points = 0;
	while (!M.bOver && M.Clock < 900.f)
	{
		M.Advance(1.f / Frames, Pilot(M));
		for (const fp::Event& E : M.Events)
		{
			Said += E.What == fp::Happening::Said;
			if (Frames == 60.f && E.What == fp::Happening::Said) { std::printf("    %5.1f s  %s: %s\n", M.Clock, M.Lines[static_cast<size_t>(E.Which)].Who.c_str(), M.Lines[static_cast<size_t>(E.Which)].Text.c_str()); }
			if (Frames == 60.f && E.What == fp::Happening::Go) { std::printf("    %5.1f s  GO at %.0f m/s\n", M.Clock, M.Me.Speed()); }
			Points += E.What == fp::Happening::Waypoint;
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
	CHECK(Points == M.WaypointCount() && Points >= 3 && Points <= 4);
	CHECK(M.InPlace > 0.85f * M.InWing);
	CHECK(M.Scrapes == 0);
	CHECK(Closest > 10.f);
	CHECK(bSolidWing);
	CHECK((M.Me.Now.At - M.Pad().At).Length() < 0.2f && fp::Dot(M.Me.Now.X, M.Pad().X) > 0.999f);
}

/** The second mission: she comes in from subspace, everybody deploys, they stand off, they fight, and they go home. Nothing that is fired may hurt anything. */
static bool Second(const fp::Tuning& Tune, float Frames, bool bLoud = true, bool bIdle = false)
{
	fp::Mission M = LoadMission(Tune, "Mission02");
	std::printf("Mission 2 at %.0f frames a second%s\n", Frames, bIdle ? ", and not shooting back" : "");
	int Outs = 0, Thrown = 0, Points = 0, Theirs = 0, Rockets = 0;
	float Closest = 1e9f, Fastest = 0.f, Clear = -1.f, Began = 0.f, Apart = 0.f, Fought = 0.f, Gone = -1.f, Crash = 1e9f, Rail = 0.f, Quick = 0.f;
	const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
	while (!M.bOver && M.Clock < 1500.f)
	{
		fp::Hands Do = Pilot(M);
		if (bIdle && M.Fighting()) { Do.bGun = Do.bMissile = false; }
		const bool bWas = Ship.bHere;
		M.Advance(1.f / Frames, Do);
		if (Ship.bHere && !bWas) { Began = M.Clock; }
		Fastest = std::max(Fastest, Ship.Going.Length());
		if (Clear < 0.f && Ship.bHere && Ship.Now.At.X - 400.f > M.Portal.Now.At.X) { Clear = M.Clock - Began; }
		for (const fp::Event& E : M.Events)
		{
			Outs += E.What == fp::Happening::Tagged || E.What == fp::Happening::Lost;
			Thrown += E.What == fp::Happening::Thrown;
			Points += E.What == fp::Happening::Waypoint;
			Theirs += E.What == fp::Happening::TheirShot;
			Rockets += E.What == fp::Happening::TheirMissile;
			if (E.What == fp::Happening::Thrown) { Gone = M.Clock - Began; }
			if (bLoud && E.What == fp::Happening::Said) { std::printf("    %5.1f s  %s: %s\n", M.Clock, M.Lines[static_cast<size_t>(E.Which)].Who.c_str(), M.Lines[static_cast<size_t>(E.Which)].Text.c_str()); }
			if (E.What == fp::Happening::StepDone)
			{
				const fp::Step& S = M.Steps[static_cast<size_t>(E.Which)];
				if (S.Kind == "Hold") { Apart = (M.Things[static_cast<size_t>(M.Find("Ruairi"))].Now.At - M.Things[static_cast<size_t>(M.Find("BetaOne"))].Now.At).Length(); }
				std::printf("  %5.1f s  %-10s %-32s %5.0f m/s at %6.0f %6.0f %6.0f\n", M.Clock, S.Kind.c_str(), S.Goal.c_str(), M.Me.Speed(), M.Me.Now.At.X, M.Me.Now.At.Y, M.Me.Now.At.Z);
			}
			if (E.What == fp::Happening::Scraped) { std::printf("  %5.1f s  scraped at %.0f m/s\n", M.Clock, E.Hard); }
			if (E.What == fp::Happening::Strayed) { std::printf("  %5.1f s  strayed, %.0f m\n", M.Clock, M.Off); }
		}
		for (const fp::Thing& T : M.Things)
		{
			CHECK(std::isfinite(T.Now.At.X) && std::isfinite(T.Now.X.X) && T.Hull == 100.f);
			CHECK(T.Hits <= T.Need);
			if (T.bHere && T.Team == 1 && M.WithWing()) { Closest = std::min(Closest, (T.Now.At - M.Me.Now.At).Length()); }
			if (T.bHere && T.Team > 0 && !T.bOut && M.Fighting()) { Crash = std::min(Crash, (T.Now.At - M.Me.Now.At).Length()); }
		}
		CHECK(std::isfinite(M.Me.Now.At.X) && M.Guns.Bolts.size() < 400 && M.Guns.Smoke.size() < 1500);
		CHECK(!M.bAboard || !M.HasStick());
		if (M.Thrown >= 0.f && M.bAboard) { Rail += 1.f / Frames; Quick = std::max(Quick, (M.Me.Going - Ship.Going).Length()); }
		if (M.Fighting()) { Fought += 1.f / Frames; }
	}
	std::printf("  She came in at %.0f m/s at most and was clear after %.0f s. Out of the door after %.0f s. Stood off at %.0f m. %.1f s on the way out, and %.0f m/s when it is handed over\n", Fastest, Clear, Gone, Apart, Rail, Quick);
	CHECK(Rail > 6.f && Rail < 12.f && Quick > 60.f && Quick < 121.f);
	std::printf("  Fight %.0f s: %s, %d left to %d. You: %d destroyed, %d of %d taken, %d of %d lasers and %d of %d missiles hit. They fired %d and %d. Never closer than %.0f m\n", Fought, M.bWon ? "won" : "lost", M.Left(1), M.Left(2), M.MyKills, M.MyHits, M.MyNeed, M.Guns.Struck, M.Guns.Shots, M.Guns.Landed, M.Guns.Launched, Theirs, Rockets, Crash);
	std::printf("  Took %.0f s, %d scrapes, wing never closer than %.0f m, in position %.0f%%, %d warnings\n", M.Clock, M.Scrapes, Closest, 100.f * M.InPlace / std::max(1.f, M.InWing), M.Warnings);
	CHECK(M.bOver && M.bFought && Thrown == 1 && M.bHarmless() && Outs > 0);
	CHECK(Points == M.WaypointCount() && Points >= 3 && Points <= 4);
	CHECK(Fastest < 110.f && Clear > 12.f && Gone > 17.f);
	CHECK(std::fabs(Apart - 3000.f) < 120.f);
	CHECK(Fought > 15.f && Fought < 301.f && Theirs > 0);
	CHECK(M.Guns.Launched <= 20 && M.Guns.Rack == 20 - M.Guns.Launched);
	CHECK(M.Warnings == 0 && Closest > 10.f);
	CHECK(M.InPlace > 0.80f * M.InWing);
	CHECK((M.Me.Now.At - M.Pad().At).Length() < 0.2f);
	return M.bWon;
}

/** The third mission: they come from anywhere, and what they fire has to be stopped. bIdle is somebody who only watches. */
static fp::V3 Third(const fp::Tuning& Tune, float Frames, uint32_t Seed, bool bLoud, bool bIdle)
{
	fp::Mission M = LoadMission(Tune, "Mission03");
	M.Shuffle(Seed);
	std::vector<fp::V3> From;
	int Shells = 0, Tested = 0;
	float Fought = 0.f, Closest = 1e9f, Quickest = 0.f, Wing = 0.f;
	while (!M.bOver && M.Clock < 1500.f)
	{
		fp::Hands Do = Pilot(M);
		if (bIdle && M.Fighting()) { Do = fp::Hands(); Do.Set = 0; }
		M.Advance(1.f / Frames, Do);
		const fp::Place Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))].Now;
		for (const fp::Event& E : M.Events)
		{
			if (E.What == fp::Happening::Popped) { From.push_back(M.Things[static_cast<size_t>(E.Which)].Now.At - Ship.At); }
			Shells += E.What == fp::Happening::Shell && M.Striking();
			Tested += E.What == fp::Happening::Shell && !M.Striking();
			if (!bLoud) { continue; }
			if (E.What == fp::Happening::Said) { std::printf("    %5.1f s  %s: %s\n", M.Clock, M.Lines[static_cast<size_t>(E.Which)].Who.c_str(), M.Lines[static_cast<size_t>(E.Which)].Text.c_str()); }
			if (E.What == fp::Happening::Tagged) { std::printf("    %5.1f s  -- %s stopped by %s, %.0f m out\n", M.Clock, M.Things[static_cast<size_t>(E.Which)].Name.c_str(), E.Hard < 0.f ? "you" : M.Things[static_cast<size_t>(E.Hard)].Name.c_str(), (M.Things[static_cast<size_t>(E.Which)].Now.At - Ship.At).Length()); }
			if (E.What == fp::Happening::Impact) { std::printf("    %5.1f s  -- impact\n", M.Clock); }
			if (E.What == fp::Happening::StepDone) { std::printf("  %5.1f s  %-10s %s\n", M.Clock, M.Steps[static_cast<size_t>(E.Which)].Kind.c_str(), M.Steps[static_cast<size_t>(E.Which)].Goal.c_str()); }
			if (E.What == fp::Happening::Strayed || E.What == fp::Happening::Scraped) { std::printf("  %5.1f s  strayed or scraped, %.0f m\n", M.Clock, M.Off); }
		}
		for (const fp::Thing& T : M.Things)
		{
			CHECK(std::isfinite(T.Now.At.X) && std::isfinite(T.Now.X.X) && T.Hull == 100.f);
			if (T.Does == fp::Thing::Ways::Torpedo && T.bHere) { Quickest = std::max(Quickest, T.Going.Length()); }
			if (T.bHere && T.Team == 1 && !T.bStall) { Closest = std::min(Closest, (T.Now.At - M.Me.Now.At).Length()); Wing = std::max(Wing, T.Going.Length()); }
		}
		CHECK(M.Guns.Bolts.size() < 900 && M.Guns.Smoke.size() < 1500);
		Fought += M.Fighting() ? 1.f / Frames : 0.f;
	}
	std::printf("Mission 3 at %.0f frames, seed %u%s: %s in %.0f s, strike %.0f s. %d fired: you %d, wing %d, guns %d, through %d. %d shells and %d in the test. %d warnings, %d scrapes, closest %.0f, wing at most %.0f m/s\n", Frames, Seed, bIdle ? ", watching" : "", M.bWon ? "won" : "lost", M.Clock, Fought, M.Fired, M.MyKills, M.StoppedByWing, M.StoppedByGuns, M.Through, Shells, Tested, M.Warnings, M.Scrapes, Closest, Wing);
	CHECK(M.bOver && M.bStruck && M.Fired == 8 && M.MyKills + M.StoppedByWing + M.StoppedByGuns + M.Through == 8 && M.Coming == 0);
	CHECK(From.size() == 4 && (!bIdle || Shells > 100) && Tested > 100 && M.Scrapes <= 1);
	for (size_t I = 0; I < From.size(); ++I)
	{
		CHECK(std::fabs(From[I].Length() - 13000.f) < 60.f);
		CHECK(I == 0 || fp::Dot(From[I].Unit(), From[I - 1].Unit()) < 0.5f);
	}
	CHECK(std::fabs(Quickest - 300.f) < 2.f);     // nobody catches one from behind
	CHECK(Wing < M.Mine.Burn * 1.05f && Closest > 6.f && M.Warnings == 0);
	return {static_cast<float>(M.MyKills), static_cast<float>(M.StoppedByWing + M.StoppedByGuns), static_cast<float>(M.Through)};
}

/** Nobody in Alpha wing ever goes faster than a Ulysses can, or picks up speed faster, whatever they are doing. */
static void Honest(const fp::Tuning& Tune, const char* Area)
{
	fp::Mission M = LoadMission(Tune, Area);
	float Most = 0.f, Hardest = 0.f, Harbour = 0.f;
	std::vector<fp::V3> Was(M.Things.size());
	while (!M.bOver && M.Clock < 900.f)
	{
		M.Advance(1.f / 60.f, Pilot(M));
		for (size_t I = 0; I < M.Things.size(); ++I)
		{
			const fp::Thing& T = M.Things[I];
			if (!T.bHere || T.bStall || (T.Does != fp::Thing::Ways::Lead && T.Does != fp::Thing::Ways::Wing)) { continue; }
			Most = std::max(Most, T.Going.Length());
			if (T.Age > 4.f) { Hardest = std::max(Hardest, (T.Going - Was[I]).Length() * 60.f); }
			if (M.Doing() && M.Doing()->Kind == "Land" && M.InStep > 3.f && M.bHarbour) { Harbour = std::max(Harbour, T.Going.Length()); }
			Was[I] = T.Going;
		}
	}
	std::printf("Honest, %s: at most %.0f m/s, %.0f m/s2, and %.0f m/s round the Warthog\n", Area, Most, Hardest, Harbour);
	CHECK(Most < M.Mine.Burn * 1.05f && Hardest < 150.f && Harbour < M.HarbourSpeed * 1.08f);
}

/** The fourth mission: past everybody in the fleet, and the captain to the flagship. Nobody shoots at anybody. */
static void Fourth(const fp::Tuning& Tune, float Frames, bool bLoud)
{
	fp::Mission M = LoadMission(Tune, "Mission04");
	const int Hermes = M.Find("Hermes");
	CHECK(Hermes >= 0);
	int Said = 0;
	float Hull = 1e9f, Together = 0.f, Escort = 0.f, Fastest = 0.f;
	std::string Who;
	while (!M.bOver && M.Clock < 1200.f)
	{
		const int Step = M.Now;
		M.Advance(1.f / Frames, Pilot(M));
		const fp::Thing& H = M.Things[static_cast<size_t>(Hermes)];
		for (const fp::Event& E : M.Events)
		{
			Said += E.What == fp::Happening::Said;
			if (bLoud && E.What == fp::Happening::Said) { std::printf("    %5.1f s  at %5.0f %5.0f %5.0f  %s: %s\n", M.Clock, M.Me.Now.At.X, M.Me.Now.At.Y, M.Me.Now.At.Z, M.Lines[static_cast<size_t>(E.Which)].Who.c_str(), M.Lines[static_cast<size_t>(E.Which)].Text.c_str()); }
			if (bLoud && E.What == fp::Happening::StepDone) { std::printf("  %5.1f s  %s done, %.0f m/s, Hermes is %.0f m off at %.0f m/s\n", M.Clock, M.Steps[static_cast<size_t>(E.Which)].Goal.c_str(), M.Me.Speed(), (H.Now.At - M.Me.Now.At).Length(), H.Going.Length()); }
		}
		if (M.Doing() && M.Steps[static_cast<size_t>(Step)].Kind == "Follow" && H.Stage == fp::Thing::Trip::With && M.Doing()->Send < 0) { Escort += 1.f / Frames; Together += (H.Now.At - M.Me.Now.At).Length() < 420.f ? 1.f / Frames : 0.f; }
		if (H.Stage != fp::Thing::Trip::Aboard) { Fastest = std::max(Fastest, H.Going.Length()); }
		for (const fp::Thing& T : M.Things)
		{
			if (!T.Solid || T.Model == "Warthog" || (T.Now.At - M.Me.Now.At).Length() > T.Long * 0.5f + 700.f) { continue; }
			// How far it is from the nearest wall: as big a ball as fits
			for (float Room = 20.f; Room < Hull && Room < 400.f; Room += 20.f)
			{
				if (T.Solid->Meet(T.Now.Inside(M.Me.Now.At), Room).bHit) { Hull = Room; Who = T.Name; break; }
			}
		}
	}
	const fp::Thing& H = M.Things[static_cast<size_t>(Hermes)];
	std::printf("Mission 4 at %.0f frames: %.0f s, %d lines, %d warnings, %d scrapes, in position %.0f%%. Nearest hull %.0f m (%s). Hermes with them %.0f of %.0f s, %.0f m/s at most\n", Frames, M.Clock, Said, M.Warnings, M.Scrapes, 100.f * M.InPlace / std::max(1.f, M.InWing), Hull, Who.c_str(), Together, Escort, Fastest);
	CHECK(M.bOver && M.Clock < 720.f && M.Warnings == 0 && M.Scrapes == 0);
	CHECK(H.Stage == fp::Thing::Trip::There && Said == Ordered(M));
	CHECK(Hull > 100.f && Together > 0.8f * Escort && Fastest < M.Mine.Burn * 1.05f);
	int Ships = 0, Destroyers = 0, Cruisers = 0, Small = 0, Civil = 0, Wings = 0;
	for (const fp::Thing& T : M.Things) { Ships += T.Model == "Mammoth" || T.Model == "Lion"; Destroyers += T.Model == "Bison"; Cruisers += T.Model == "Jackal" || T.Model == "Stoat"; }
	for (const fp::Thing& T : M.Things)
	{
		Small += T.Model == "Kestrel" || T.Model == "Shrike" || T.Model == "Goshawk" || T.Model == "Otter" || T.Model == "Marten";
		Civil += T.Model == "Halcyon" || T.Model == "Bowser" || T.Model == "Atlas" || T.Model == "Iris";
		for (const char* Wing : {"Beta ", "Gamma ", "Delta "}) { Wings += T.Name.rfind(Wing, 0) == 0; }
	}
	// Nobody in the line is near anybody else in it
	for (const fp::Thing& A : M.Things)
	{
		for (const fp::Thing& B : M.Things)
		{
			const bool bBoth = A.Long > 400.f && B.Long > 400.f && A.Long < 5000.f && B.Long < 5000.f && &A != &B;
			CHECK(!bBoth || (A.Now.At - B.Now.At).Length() > 7000.f);
		}
	}
	CHECK(Small == 5 && Civil >= 8 && Wings == 12);
	CHECK(Ships == 2 && Destroyers == 4 && Cruisers == 7);
}

/** Legs down to stand on, up on the way out, and down again before it lands. And what is made of the player afterwards goes by how many they got. */
static void Gear(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune, "Mission02");
	const size_t One = static_cast<size_t>(M.Find("Ruairi"));
	CHECK(M.Gear == 1.f && M.Things[One].Gear == 1.f);
	float Flying = 0.f, AtDoor = 0.f;
	int Moves = 0, Rated = 0;
	std::string Rate;
	while (!M.bOver && M.Clock < 900.f)
	{
		M.Advance(1.f / 60.f, Pilot(M));
		for (const fp::Event& E : M.Events)
		{
			Moves += E.What == fp::Happening::Gear;
			if (E.What == fp::Happening::Said && M.Lines[static_cast<size_t>(E.Which)].Id.rfind("R2Rate", 0) == 0) { ++Rated; Rate = M.Lines[static_cast<size_t>(E.Which)].Id; }
		}
		if (M.HasStick() && M.Doing() && M.Doing()->Kind != "Land") { Flying = std::max(Flying, M.Gear); }
		if (M.Dock > 0.f && AtDoor == 0.f) { AtDoor = M.Gear; }
	}
	std::printf("Gear: %.2f in flight, %.2f at the door, moved %d times. Appraisal %s for %d\n", Flying, AtDoor, Moves, Rate.c_str(), M.MyKills);
	CHECK(Flying == 0.f && AtDoor == 1.f && Moves == 2 && M.Gear == 1.f && M.Things[One].Gear == 0.f);
	CHECK(Rated == 1 && Rate == "R2Rate" + std::to_string(std::min(4, M.MyKills)));
}

/** Ten stalls, a fighter's width clear of each other and of the walls, all the way out of the door. */
static void Leaving(const fp::Tuning& Tune)
{
	const fp::Mission M = LoadMission(Tune, "Mission01");
	const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
	for (int Bay = 1; Bay <= 10; ++Bay)
	{
		for (float Along = 0.f; Along < 220.f; Along += 2.f)
		{
			const fp::Place P = Ship.Now.Inside(M.Berth(Bay, 1.f, Along).At).Y > 0.f ? M.Berth(Bay, 1.f, Along) : M.Berth(Bay, 1.f, Along);
			CHECK(!Ship.Solid->Meet(Ship.Now.Inside(P.At), 4.2f).bHit);
			CHECK((M.Berth(Bay, 1.f, Along + 0.5f).At - P.At).Length() < 0.62f);
		}
	}
	int Standing = 0;
	for (const fp::Thing& T : M.Things) { Standing += T.Bay > 0 ? 1 : 0; }
	CHECK(Standing <= 10);
}

/** Ten laser hits or two missiles, and not one fewer. */
static void Counting(const fp::Tuning& Tune)
{
	for (const bool bMissiles : {false, true})
	{
		fp::Mission M = LoadMission(Tune, "Mission02");
		while (!M.Fighting()) { M.Advance(1.f / 60.f, Pilot(M)); }
		const int Who = M.Find("BetaFour");
		int Shots = 0;
		while (!M.Things[static_cast<size_t>(Who)].bOut && Shots < 40)
		{
			const int Was = M.Things[static_cast<size_t>(Who)].Hits;
			M.Guns.Reports.push_back({bMissiles ? fp::Arms::Did::Blast : fp::Arms::Did::Struck, Who, bMissiles, -1, M.Things[static_cast<size_t>(Who)].Now.Point({-4.f, 0.5f, 0.f})});
			M.Advance(1.f / 240.f, fp::Hands());
			CHECK(M.Things[static_cast<size_t>(Who)].Hits > Was);
			++Shots;
		}
		CHECK(Shots == (bMissiles ? 2 : 10));
		CHECK(M.MyKills == 1 && M.Left(2) == 3);
		CHECK(M.Things[static_cast<size_t>(Who)].Parts[static_cast<int>(fp::Part::Tail)] == 10);
	}
}

/** Nobody is allowed to shoot before they are told to, and shooting at friends is remarked on and not counted. */
static void Trigger(const fp::Tuning& Tune)
{
	fp::Mission M = LoadMission(Tune, "Mission02");
	bool bTold = false;
	while (!M.bOver && M.Clock < 900.f && !bTold && M.FightFor < 20.f)
	{
		fp::Hands Do = Pilot(M);
		if (!M.Fighting())
		{
			Do.bGun = Do.bMissile = true;
			M.Advance(1.f / 60.f, Do);
			CHECK(M.Guns.Shots == 0 && M.Guns.Launched == 0);
			continue;
		}
		const int Which = M.Find("AlphaTwo");
		const int Was = M.Things[static_cast<size_t>(Which)].Hits;
		M.Guns.Reports.push_back({fp::Arms::Did::Struck, Which, false, -1, {}});
		M.Advance(1.f / 60.f, fp::Hands());
		CHECK(M.Things[static_cast<size_t>(Which)].Hits <= Was + 1);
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
	// The story: green, red where it touches that, and one that nobody is told about
	CHECK(C.Tell(ReadFile(Folder + "Story.csv")));
	const int Home = C.Find("Zeta Herculis");
	CHECK(C.All[static_cast<size_t>(Home)].bHome && C.All[static_cast<size_t>(Home)].Jumps >= 5 && C.All[static_cast<size_t>(Home)].Jumps <= 7);
	for (int Mission = 1; Mission <= 9; ++Mission)
	{
		CHECK(C.Known(Home, Mission) == fp::System::Sides::Nobody && C.Known(0, Mission) == fp::System::Sides::UTA);
		for (size_t I = 0; I < C.All.size(); ++I) { CHECK(C.Known(static_cast<int>(I), Mission) == fp::System::Sides::Nobody || C.All[I].Gate != fp::System::Gates::None); }
	}
	CHECK(C.Known(C.Find("Gliese 649"), 1) == fp::System::Sides::Kral && C.Known(C.Find("Gliese 669"), 9) == fp::System::Sides::Nobody);
	CHECK(C.Known(C.Find("Gliese 747"), 1) == fp::System::Sides::Nobody && C.Known(C.Find("Gliese 747"), 3) == fp::System::Sides::Kral);
	CHECK(C.All[static_cast<size_t>(Home)].About.empty() && C.All[static_cast<size_t>(Home)].Places.empty());
	CHECK(C.Search("mu her", 5).at(0) == C.Find("Mu Herculis") && C.Search("SOL", 5).at(0) == 0 && C.Search("titan", 3).at(0) == 0);
	CHECK(C.Search("", 5).empty() && C.Search("zzz", 5).empty() && C.Search("gliese", 8).size() == 8);
	for (const char* Area : {"Mission02", "Mission03", "Mission04"})
	{
		// Each mission is on the way to where they are all going
		const fp::Tuning T = LoadTuning();
		const std::vector<int> Way = C.Route(0, C.Find(T.Text(Area, "Mission", "Bound")));
		CHECK(std::find(Way.begin(), Way.end(), C.Find(T.Text(Area, "Mission", "System"))) != Way.end());
	}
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
		if (I % 45 == 10) { S.Play(static_cast<fp::Noise>((I / 45) % static_cast<int>(fp::Noise::Count)), 1.f, 0.2f); }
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

/** A mission with the player flying somewhere open, and the wing about. */
static fp::Mission Aloft(const fp::Tuning& Tune, const char* Area = "Mission04")
{
	fp::Mission M = LoadMission(Tune, Area);
	while (!M.bFormed && M.Clock < 120.f) { M.Advance(1.f / 60.f, Pilot(M)); }
	CHECK(M.bFormed);
	return M;
}

/** Puts the player a little way off somebody, and lets them run into each other at this speed. Side is which way they come from, as the other one sees it. */
static fp::Mission Rammed(const fp::Tuning& Tune, float Fast, fp::V3 Side, float Frames, int* Which = nullptr)
{
	fp::Mission M = Aloft(Tune);
	const int Who = M.Find("AlphaTwo");
	if (Which) { *Which = Who; }
	fp::Thing& T = M.Things[static_cast<size_t>(Who)];
	T.State.Works[static_cast<int>(fp::Device::Engines)] = 0.f; // so that he does not get out of the way
	M.Me.Now = fp::Facing(T.Now.At + T.Now.Way(Side).Unit() * 34.f, -T.Now.Way(Side));
	M.Me.Going = T.Going - T.Now.Way(Side).Unit() * Fast;
	M.Me.Spin = {};
	fp::Hands Do;
	Do.bDrift = true;
	for (float Gone = 0.f; Gone < 34.f / Fast + 0.5f && M.MyState.Since > 50.f && M.Dead < 0.f; Gone += 1.f / Frames)
	{
		M.Advance(1.f / Frames, Do);
	}
	return M;
}

static void Crashing(const fp::Tuning& Tune)
{
	// Everything in every mission can be run into
	for (const char* Area : {"Mission01", "Mission02", "Mission03", "Mission04"})
	{
		const fp::Mission M = LoadMission(Tune, Area);
		CHECK(M.MyBalls.size() > 5 && M.MyMass > 5.f);
		for (const fp::Thing& T : M.Things)
		{
			if (!T.Solid && T.Balls.empty()) { ++Failed; std::printf("FAILED: nothing stops anybody flying through %s (%s) in %s\n", T.Name.c_str(), T.Model.c_str(), Area); }
		}
	}
	// Two fighters
	for (const float Fast : {2.f, 6.f, 10.f, 15.f, 20.f, 30.f, 60.f, 320.f})
	{
		for (const fp::V3 Side : {fp::V3{-1.f, 0.f, 0.f}, fp::V3{0.f, 1.f, 0.f}, fp::V3{1.f, 0.05f, 0.f}})
		{
			int Who = 0;
			const fp::Mission M = Rammed(Tune, Fast, Side, 60.f, &Who);
			const fp::Thing& T = M.Things[static_cast<size_t>(Who)];
			if (Side.X < -0.5f || M.Dead >= 0.f) { std::printf("Into Alpha Two at %3.0f m/s: me %3.0f%% (life %.2f engines %.2f radar %.2f guns %.2f missiles %.2f)%s, him %3.0f%%%s, going apart at %.0f m/s\n", Fast, M.MyState.Frame * 100.f, M.MyState.Works[0], M.MyState.Works[1], M.MyState.Works[2], M.MyState.Works[3], M.MyState.Works[4], M.Dead >= 0.f ? " DESTROYED" : "", T.State.Frame * 100.f, T.bDead ? " DESTROYED" : "", (M.Me.Going - T.Going).Length()); }
			CHECK(Fast > 2.f || (M.MyState.Frame > 0.97f && M.MyState.bWhole()));
			CHECK(Fast > 15.f || (M.Dead < 0.f && !T.bDead));
			CHECK(Fast < 15.f || (M.MyState.Frame < 0.6f && T.State.Frame < 0.6f));
			CHECK(Fast != 20.f || (M.Dead < 0.f && M.MyState.Frame < 0.35f));     // nearly fatal
			CHECK(Fast < 30.f || (M.Dead >= 0.f && T.bDead && M.bOut));
		}
	}
	// The same at any frame rate
	CHECK(std::fabs(Rammed(Tune, 15.f, {0.f, 1.f, 0.f}, 24.f).MyState.Frame - Rammed(Tune, 15.f, {0.f, 1.f, 0.f}, 144.f).MyState.Frame) < 0.15f);
	// Into the side of a ship of eight hundred metres, on the port side, where there is no door
	for (const float Fast : {4.f, 10.f, 18.f, 30.f, 120.f, 200.f})
	{
		fp::Mission M = Aloft(Tune);
		const fp::Thing& Ship = M.Things[static_cast<size_t>(M.Find("Warthog"))];
		M.Me.Now = Ship.Now * fp::Facing({120.f, -150.f, 0.f}, {0.f, 1.f, 0.f});
		M.Me.Going = Ship.Now.Y * Fast;
		M.Me.Spin = {};
		fp::Hands Do;
		Do.bDrift = true;
		for (float Gone = 0.f; Gone < 60.f / Fast + 1.f && M.MyState.Since > 50.f && M.Dead < 0.f; Gone += 1.f / 60.f) { M.Advance(1.f / 60.f, Do); }
		std::printf("Into the Warthog at %3.0f m/s: me %3.0f%%%s\n", Fast, M.MyState.Frame * 100.f, M.Dead >= 0.f ? " DESTROYED" : "");
		CHECK(!Ship.bDead && !Ship.bShoved && Ship.State.Frame >= 1.f);
		CHECK(Fast > 10.f || M.Dead < 0.f);
		CHECK(Fast < 30.f || (M.Dead >= 0.f && M.DeadBy == Ship.Name));
	}
}

/** Down the list, one after another, and the armour stays as it is. */
static void Mending(const fp::Tuning& Tune)
{
	fp::Mission M = Rammed(Tune, 18.f, {0.f, 1.f, 0.f}, 60.f);
	CHECK(M.Dead < 0.f);
	std::fill(std::begin(M.MyState.Works), std::end(M.MyState.Works), 0.1f);
	float Armour = 0.f;
	for (const float A : M.MyState.Armour) { Armour += A; }
	CHECK(Armour < 4.9f);
	const float Frame = M.MyState.Frame, Air = M.MyState.Air;
	std::vector<int> Order;
	bool bAll = false, bOneAtATime = true, bCoasted = true, bSaidSo = false;
	float Lowest = 1e9f;
	fp::V3 Was = M.Me.Going;
	const float Began = M.Clock;
	while (!bAll && M.Clock < Began + 240.f && M.Dead < 0.f)
	{
		float Before[fp::DeviceCount];
		std::copy(std::begin(M.MyState.Works), std::end(M.MyState.Works), Before);
		const bool bEngines = M.Works(fp::Device::Engines);
		fp::Hands Do;
		Do.Set = 10;
		M.Advance(1.f / 60.f, Do);
		int Better = 0;
		for (int I = 0; I < fp::DeviceCount; ++I) { Better += M.MyState.Works[I] > Before[I]; }
		bOneAtATime = bOneAtATime && Better <= 1;
		bCoasted = bCoasted && (bEngines || (M.Me.Going - Was).Length() < 0.5f);
		Was = M.Me.Going;
		Lowest = std::min(Lowest, M.MyState.Air);
		for (const fp::Event& E : M.Events)
		{
			if (E.What == fp::Happening::DeviceWhole) { Order.push_back(E.Which); }
			bAll = bAll || E.What == fp::Happening::AllWhole;
			bSaidSo = bSaidSo || (E.What == fp::Happening::Said && M.Lines[static_cast<size_t>(E.Which)].Id == "DmgFix");
		}
	}
	std::printf("Mended in %.0f s, %zu of them in order, air down to %.0f s\n", M.Clock - Began, Order.size(), Lowest);
	CHECK(bAll && bOneAtATime && bCoasted && Order == std::vector<int>({0, 1, 2, 3, 4}));
	CHECK(M.Me.Speed() > 60.f && Lowest < Air - 3.f && Lowest > 20.f);
	float Left = 0.f;
	for (const float A : M.MyState.Armour) { Left += A; }
	CHECK(Left == Armour && M.MyState.Frame == Frame);
	for (int I = 0; I < 1200; ++I)
	{
		M.Advance(1.f / 60.f, Pilot(M));
		for (const fp::Event& E : M.Events) { bSaidSo = bSaidSo || (E.What == fp::Happening::Said && M.Lines[static_cast<size_t>(E.Which)].Id == "DmgFix"); }
	}
	CHECK(bSaidSo);
	// No air, and nobody gets to it in time
	fp::Mission N = Aloft(Tune);
	N.MyState.Air = 1.f;
	N.MyState.Works[0] = 0.f;
	for (int I = 0; I < 120; ++I) { N.Advance(1.f / 60.f, Pilot(N)); }
	CHECK(N.Dead > 0.f && N.bNoAir);
	// No guns, no missiles, and no radar
	fp::Mission F = LoadMission(Tune, "Mission02");
	while (!F.Shooting() && F.Clock < 300.f) { F.Advance(1.f / 60.f, Pilot(F)); }
	CHECK(F.Shooting());
	for (int I = 0; I < 30; ++I) { F.Advance(1.f / 60.f, Pilot(F)); }
	CHECK(F.Guns.Target >= 0);
	std::fill(std::begin(F.MyState.Works), std::end(F.MyState.Works), 0.f);
	F.MyState.Since = 0.f;
	const int Shots = F.Guns.Shots, Rack = F.Guns.Rack;
	for (int I = 0; I < 90; ++I)
	{
		fp::Hands Do;
		Do.bGun = true;
		Do.bMissile = I % 20 < 10;
		F.Advance(1.f / 60.f, Do);
	}
	CHECK(F.Guns.Shots == Shots && F.Guns.Rack == Rack && F.Guns.Target < 0 && !F.bHeld);
}

/** Losing somebody is the end of the mission, and so is being lost. */
static void Losing(const fp::Tuning& Tune)
{
	int Who = 0;
	fp::Mission M = Rammed(Tune, 60.f, {-1.f, 0.f, 0.f}, 60.f, &Who);
	CHECK(M.Dead >= 0.f && M.Things[static_cast<size_t>(Who)].bDead && !M.Things[static_cast<size_t>(Who)].bHere && M.Scraps.size() >= 24 && !M.DeadBy.empty());
	std::string Said;
	int Steps = 0;
	const float Began = M.Clock;
	while (!M.bOver && M.Clock < Began + 30.f)
	{
		M.Advance(1.f / 60.f, fp::Hands());
		for (const fp::Event& E : M.Events)
		{
			if (E.What == fp::Happening::Said) { Said += M.Lines[static_cast<size_t>(E.Which)].Id + " "; }
			Steps += E.What == fp::Happening::StepDone;
		}
	}
	std::printf("Destroyed: over after %.1f s, and they said %s\n", M.Clock - Began, Said.c_str());
	CHECK(M.bOver && M.Clock - Began < 12.f && Said == "DmgDown1 DmgDown2 " && Steps == 0);
	// One of ours, and the player gets away with it
	fp::Mission N = Aloft(Tune);
	fp::Thing& T = N.Things[static_cast<size_t>(N.Find("AlphaThree"))];
	T.State.Works[static_cast<int>(fp::Device::Engines)] = 0.f;
	T.State.Frame = 0.05f;
	N.Me.Now = fp::Facing(T.Now.Point({0.f, 30.f, 0.f}), -T.Now.Y);
	N.Me.Going = T.Going - T.Now.Y * 14.f;
	fp::Hands Do;
	Do.bDrift = true;
	Said.clear();
	for (int I = 0; I < 1800 && !N.bOver; ++I)
	{
		N.Advance(1.f / 60.f, Do);
		for (const fp::Event& E : N.Events) { if (E.What == fp::Happening::Said) { Said += N.Lines[static_cast<size_t>(E.Which)].Id + " "; } }
	}
	std::printf("Lost %s: they said %s\n", N.LostName.c_str(), Said.c_str());
	CHECK(N.bOver && N.bFailed && N.bMine_ && N.Dead < 0.f && N.LostName == "Alpha Three" && Said.find("DmgFail") != std::string::npos);
}

/** Whether anybody runs into anybody when nobody means to: in all of them, whatever the dice say. */
static void Clear(const fp::Tuning& Tune)
{
	int Knocks = 0, Losses = 0, Runs = 0;
	for (uint32_t Seed = 1; Seed < 13; ++Seed)
	{
		for (const char* Area : {"Mission02", "Mission03"})
		{
			fp::Mission M = LoadMission(Tune, Area);
			M.Shuffle(Seed * 31);
			++Runs;
			while (!M.bOver && M.Clock < 600.f)
			{
				M.Advance(1.f / 60.f, Pilot(M));
				for (const fp::Event& E : M.Events) { Losses += E.What == fp::Happening::Destroyed; }
				for (const fp::Thing& T : M.Things)
				{
					if (T.SinceHit < 0.017f)
					{
						++Knocks;
						std::printf("  %s seed %u %.0f s: %s was hit, %.0f%% left, %.0f m from me\n", Area, Seed, M.Clock, T.Name.c_str(), T.State.Frame * 100.f, (T.Now.At - M.Me.Now.At).Length());
					}
				}
			}
			CHECK(M.bOver);
		}
	}
	std::printf("%d fights: %d knocks, %d ships lost\n", Runs, Knocks, Losses);
	CHECK(Losses <= 2 && Knocks < 6);
}

/** Somebody who flies like a fool, for a long time, with everything switched on. Whatever happens, it has to make sense. */
static void Reckless(const fp::Tuning& Tune)
{
	int Dead = 0, Failures = 0, Hits = 0, Runs = 0;
	for (const char* Area : {"Mission01", "Mission02", "Mission03", "Mission04"})
	{
		for (uint32_t Seed = 1; Seed < 7; ++Seed)
		{
			fp::Mission M = LoadMission(Tune, Area);
			fp::Random Dice(Seed * 977);
			fp::Hands Do;
			++Runs;
			while (!M.bOver && M.Clock < 420.f)
			{
				if (Dice.Share() < 0.02f)
				{
					Do = fp::Hands();
					Do.Right = Dice.In(-1.f, 1.f);
					Do.Up = Dice.In(-1.f, 1.f);
					Do.Lean = Dice.In(-1.f, 1.f);
					Do.Side = Dice.In(-1.f, 1.f);
					Do.Set = static_cast<int>(Dice.In(0.f, 11.f));
					Do.bBurn = Dice.Share() < 0.5f;
					Do.bDrift = Dice.Share() < 0.15f;
					Do.bGun = Dice.Share() < 0.5f;
					Do.bMissile = Dice.Share() < 0.3f;
					Do.bForm = Dice.Share() < 0.1f;
				}
				// Straight at somebody, half of the time
				if (M.HasStick() && M.Dead < 0.f && std::fmod(M.Clock, 20.f) > 10.f)
				{
					const size_t Who = (Seed * 7 + static_cast<size_t>(M.Clock / 20.f)) % M.Things.size();
					const fp::V3 In = M.Me.Now.InsideWay(M.Things[Who].Now.At - M.Me.Now.At).Unit();
					Do.Right = fp::Clamp(In.Y * 3.f, -1.f, 1.f);
					Do.Up = fp::Clamp(In.Z * 3.f, -1.f, 1.f);
				}
				M.Advance(1.f / (Seed % 2 ? 60.f : 23.f), Do);
				Do.bForm = false;
				for (const fp::Event& E : M.Events) { Hits += E.What == fp::Happening::Damaged; }
				bool bGood = std::isfinite(M.Me.Now.At.X + M.Me.Now.At.Y + M.Me.Now.At.Z + M.Me.Spin.X + M.Me.Going.Length()) && M.Me.Going.Length() < 900.f && std::fabs(M.Me.Now.X.Length() - 1.f) < 1e-2f;
				for (const fp::Thing& T : M.Things) { bGood = bGood && std::isfinite(T.Now.At.X + T.Going.X + T.Now.X.X) && std::fabs(T.Now.X.Length() - 1.f) < 1e-2f; }
				CHECK(bGood);
				if (!bGood) { break; }
			}
			Dead += M.Dead >= 0.f;
			Failures += M.bFailed;
		}
	}
	std::printf("%d reckless flights: hit %d times, destroyed %d times, lost somebody else %d times\n", Runs, Hits, Dead, Failures);
	CHECK(Hits + Dead > 8);
}

/** Traffic that only follows a line is knocked off it, and finds its way back. */
static void Shoving(const fp::Tuning& Tune)
{
	int Many = 0;
	for (const char* Area : {"Mission01", "Mission04"})
	{
		const fp::Mission First = Aloft(Tune, Area);
		for (size_t I = 0; I < First.Things.size(); ++I)
		{
			if (First.Things[I].Balls.empty() || !fp::Mission::CanTouch(First.Things[I]) || fp::Mission::Flying(First.Things[I])) { continue; }
			fp::Mission M = First;
			fp::Thing& T = M.Things[I];
			M.Me.Now = fp::Facing(T.Now.Point({0.f, T.Around + 11.f, 0.f}), -T.Now.Y);
			M.Me.Going = T.Going - T.Now.Y * 9.f;
			M.Me.Spin = {};
			fp::Hands Do;
			Do.bDrift = true;
			while (T.SinceHit > 5.f && M.Clock < First.Clock + 6.f) { M.Advance(1.f / 60.f, Do); }
			const bool bHit = T.SinceHit < 1.f;
			float Furthest = 0.f;
			fp::Hands Away;
			Away.bDrift = true;
			for (int K = 0; K < 60 * 70 && !M.bOver; ++K) { M.Advance(1.f / 60.f, Away); Furthest = std::max(Furthest, T.Shoved.Length()); CHECK(std::fabs(T.Now.X.Length() - 1.f) < 1e-2f); }
			const bool bBack = T.Does == fp::Thing::Ways::Still || T.Does == fp::Thing::Ways::Drift || T.Shoved.Length() < 12.f;
			if (!bHit || !bBack || Furthest > 90.f) { std::printf("  %s in %s: hit %d, %.0f m off its line at most, %.1f m after a minute\n", T.Name.c_str(), Area, bHit, Furthest, T.Shoved.Length()); }
			CHECK(!bHit || (bBack && Furthest < 90.f));
			Many += bHit;
		}
	}
	std::printf("%d of the small ones were knocked and came back\n", Many);
	CHECK(Many >= 5);
}

int main(int Count, char** Words)
{
	const fp::Tuning Tune = LoadTuning();
	Crashing(Tune);
	Mending(Tune);
	Losing(Tune);
	Reckless(Tune);
	Shoving(Tune);
	Clear(Tune);
	if (Count > 1 && std::strcmp(Words[1], "crash") == 0) { std::printf("%d failed\n", Failed); return Failed; }
	Flying(Tune);
	Pushing(Tune);
	Solid(LoadMission(Tune));
	Stars();
	Crossing();
	Matching(Tune);
	Straying(Tune);
	Holding(Tune);
	Whole(Tune, 60.f);
	Whole(Tune, 24.f);
	Whole(Tune, 144.f);
	Trigger(Tune);
	Counting(Tune);
	Second(Tune, 60.f);
	Second(Tune, 24.f, false);
	Second(Tune, 144.f, false);
	Second(Tune, 60.f, false, true);
	Leaving(Tune);
	for (const char* Area : {"Mission01", "Mission02", "Mission03", "Mission04"}) { Honest(Tune, Area); }
	Third(Tune, 60.f, 1, true, false);
	Gear(Tune);
	float Away = 0.f, Most = 0.f;
	for (int I = 0; I < 60000; ++I) { const float G = fp::Glance(static_cast<float>(I) * 0.02f, 77); Away += G > 1.f; Most = std::max(Most, G); CHECK(G >= 0.f && G <= 2.f); }
	std::printf("Looking away %.0f%% of the time\n", Away / 600.f);
	CHECK(Most > 1.95f && Away > 3000.f && Away < 12000.f);
	Fourth(Tune, 60.f, true);
	Fourth(Tune, 24.f, false);
	Fourth(Tune, 144.f, false);
	fp::V3 All, None;
	for (uint32_t Seed = 2; Seed < 14; ++Seed)
	{
		All = All + Third(Tune, Seed % 3 == 0 ? 24.f : Seed % 3 == 1 ? 60.f : 144.f, Seed, false, false);
		None = None + Third(Tune, 60.f, Seed, false, true);
	}
	std::printf("Out of 96: you %.0f, the others %.0f, through %.0f. Only watching: the others %.0f, through %.0f\n", All.X, All.Y, All.Z, None.Y, None.Z);
	CHECK(All.X > All.Y * 0.5f && All.Z < 20.f && None.Z > All.Z * 1.5f);
	Sounds(Tune);
	for (const std::string& Key : Tune.Missing())
	{
		++Failed;
		std::printf("FAILED: nothing in the tuning files for %s\n", Key.c_str());
	}
	std::printf(Failed ? "%d FAILED\n" : "All passed\n", Failed);
	return Failed ? 1 : 0;
}
