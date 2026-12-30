// Writes down the crossing at chosen seconds, for look.py to take pictures of.
//   fifthpoint_gate 2.0 8.6 > gate.json
#include "Flight/Gate.h"

#include <cstdio>
#include <cstdlib>

static void Put(const fp::V3& A)
{
	std::printf("[%.4f,%.4f,%.4f]", A.X, A.Y, A.Z);
}

int main(int Count, char** Words)
{
	fp::Gate G;
	std::printf("[");
	for (int I = 1; I < Count; ++I)
	{
		const float T = static_cast<float>(std::atof(Words[I]));
		G.Set(T);
		std::printf("%s{\"t\":%.3f,\"inside\":%d,\"flash\":%.4f,\"dawn\":%.4f,\"white\":%.4f,\"open\":%.4f,\"lamp\":%.4f,\"passage\":[", I > 1 ? "," : "", T, G.bInside, G.Flash, G.Dawn, fp::Gate::Blank(T), G.Open, G.Lamp);
		Put(G.Passage.At); std::printf(","); Put(G.Passage.X); std::printf(","); Put(G.Passage.Y); std::printf(","); Put(G.Passage.Z);
		std::printf("],\"lampat\":"); Put(G.LampAt); std::printf(",\"lampcolour\":"); Put(G.LampColour); std::printf(",\"dark\":%.3f", G.Dark);
		std::printf(",\"veils\":[");
		for (int K = 0; K < fp::Gate::Veils && !G.bInside; ++K)
		{
			const fp::Veil& V = G.Layers[K];
			std::printf("%s{\"disc\":%d,\"turn\":%.4f,\"slide\":%.4f,\"x\":%.2f,\"size\":", K ? "," : "", V.Shape == fp::Veil::Shapes::Disc, V.Turn, V.Slide, V.X);
			Put(V.Size); std::printf(",\"colour\":"); Put(V.Colour); std::printf("}");
		}
		std::printf("],\"sparks\":[");
		for (size_t K = 0; K < G.Sparks.size(); ++K)
		{
			const fp::Spark& S = G.Sparks[K];
			std::printf("%s[", K ? "," : ""); Put(S.At); std::printf(","); Put(S.Way); std::printf(",%.3f,%.3f,", S.Wide, S.Long); Put(S.Colour); std::printf("]");
		}
		std::printf("]}");
	}
	std::printf("]\n");
	return 0;
}
