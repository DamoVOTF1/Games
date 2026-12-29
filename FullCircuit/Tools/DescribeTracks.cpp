// Writes down where a track goes, for Tools/make_ground.py to paint. The game works the same thing out from the same code,
// so the picture and the grip always agree.
#include "Tests/Common.h"
#include "Track/Track.h"

int main(int Count, char** Words)
{
	const circuit::Tuning Tune = ReadTuning();
	const circuit::Track On(Tune, Count > 1 ? Words[1] : "AlderPark");
	const auto Row = [&](const char* Name, auto Get, bool bLast = false) {
		std::cout << "\"" << Name << "\":[";
		for (int I = 0; I < On.Count(); ++I)
		{
			std::cout << (I ? "," : "") << Get(On.Lap() * static_cast<float>(I) / static_cast<float>(On.Count()));
		}
		std::cout << (bLast ? "]" : "],\n");
	};
	std::cout << "{\"lap\":" << On.Lap() << ",\"half\":" << On.Half() << ",\"kerb\":" << circuit::Track::KerbWide << ",\n";
	Row("x", [&](float S) { return On.Middle(S).X; });
	Row("y", [&](float S) { return On.Middle(S).Y; });
	Row("wx", [&](float S) { return On.Way(S).X; });
	Row("wy", [&](float S) { return On.Way(S).Y; });
	Row("bend", [&](float S) { return On.Bend(S); });
	Row("left", [&](float S) { return On.Wall(S, -1.f); });
	Row("right", [&](float S) { return On.Wall(S, 1.f); });
	Row("kerbleft", [&](float S) { return On.Kerb(S, -1.f); });
	Row("kerbright", [&](float S) { return On.Kerb(S, 1.f); });
	Row("gravelleft", [&](float S) { return On.IsGravel(S, -1.f) ? 1 : 0; });
	Row("gravelright", [&](float S) { return On.IsGravel(S, 1.f) ? 1 : 0; });
	Row("line", [&](float S) { return On.LineAt(S); });
	Row("deck", [&](float S) { return On.DeckAt(S, true) ? 1 : 0; });
	Row("high", [&](float S) { return On.High(On.Middle(S), S); });
	std::cout << "\"decks\":[";
	for (size_t I = 0; I < On.Decks().size(); ++I)
	{
		const circuit::Deck& D = On.Decks()[I];
		std::cout << (I ? "," : "") << "[" << D.From << "," << D.To << "," << D.Over << "," << D.Below << "," << D.Clear << "]";
	}
	std::cout << "],\n\"grid\":[";
	for (int I = 0; I < 8; ++I)
	{
		const circuit::Spot At = On.Grid(I);
		std::cout << (I ? "," : "") << "[" << At.S << "," << At.D << "]";
	}
	const circuit::PitLane& P = On.Pits();
	std::cout << "],\"pits\":{\"there\":" << (P.bThere ? 1 : 0) << ",\"side\":" << P.Side << ",\"opens\":" << P.Opens << ",\"from\":" << P.WallFrom << ",\"to\":" << P.WallTo << ",\"closes\":" << P.Closes
		<< ",\"near\":" << P.WallNear << ",\"far\":" << P.WallFar << ",\"lane\":" << P.Lane << ",\"box\":" << P.Boxes << ",\"outer\":" << P.Outer << ",\"first\":" << P.BoxFrom << ",\"apart\":" << P.BoxApart << "},\n\"land\":[";
	// How high the ground is, every metre
	for (int Y = -76; Y <= 76; ++Y)
	{
		for (int X = -140; X <= 140; ++X)
		{
			std::cout << (X == -140 && Y == -76 ? "" : ",") << On.Hills().Height({static_cast<float>(X), static_cast<float>(Y)});
		}
	}
	std::cout << "]}\n";
}
