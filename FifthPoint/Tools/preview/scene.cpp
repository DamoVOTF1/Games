// Writes down where everything is at chosen moments of the mission, for look.py to take pictures of.
//   fifthpoint_scene 30 75.5
#include "Common.h"

#include <cstdlib>

static void Write(const fp::Place& P)
{
	std::printf("[%.4f,%.4f,%.4f],[%.6f,%.6f,%.6f],[%.6f,%.6f,%.6f]", P.At.X, P.At.Y, P.At.Z, P.X.X, P.X.Y, P.X.Z, P.Z.X, P.Z.Y, P.Z.Z);
}

int main(int Count, char** Words)
{
	const fp::Tuning Tune = LoadTuning();
	fp::Mission M = LoadMission(Tune);
	std::printf("[");
	for (int I = 1; I < Count; ++I)
	{
		while (M.Clock < std::atof(Words[I]) && !M.bOver)
		{
			M.Advance(1.f / 60.f, Pilot(M));
		}
		std::printf("%s{\"t\":%.1f,\"goal\":\"%s\",\"me\":[", I > 1 ? "," : "", M.Clock, M.Doing() ? M.Doing()->Goal.c_str() : "");
		Write(M.Me.Now);
		std::printf("],\"things\":[");
		bool bFirst = true;
		for (const fp::Thing& T : M.Things)
		{
			if (T.bHere)
			{
				std::printf("%s[\"%s\",", bFirst ? "" : ",", T.Model.c_str());
				Write(T.Now);
				std::printf("]");
				bFirst = false;
			}
		}
		std::printf("]}");
	}
	std::printf("]\n");
	return 0;
}
