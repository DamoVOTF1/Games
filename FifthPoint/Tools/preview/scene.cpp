// Writes down where everything is at chosen moments of the mission, for look.py to take pictures of.
//   fifthpoint_scene 30 75.5
//   fifthpoint_scene Mission04 120
#include "Common.h"

#include <cstdlib>

static void Write(const fp::Place& P)
{
	std::printf("[%.4f,%.4f,%.4f],[%.6f,%.6f,%.6f],[%.6f,%.6f,%.6f]", P.At.X, P.At.Y, P.At.Z, P.X.X, P.X.Y, P.X.Z, P.Z.X, P.Z.Y, P.Z.Z);
}

int main(int Count, char** Words)
{
	const fp::Tuning Tune = LoadTuning();
	const bool bNamed = Count > 1 && Words[1][0] == 'M';
	fp::Mission M = LoadMission(Tune, bNamed ? Words[1] : "Mission01");
	std::printf("[");
	const int First = bNamed ? 2 : 1;
	for (int I = First; I < Count; ++I)
	{
		while (M.Clock < std::atof(Words[I]) && !M.bOver)
		{
			M.Advance(1.f / 60.f, Pilot(M));
		}
		std::printf("%s{\"t\":%.1f,\"sky\":\"%s\",\"flown\":\"%s\",\"goal\":\"%s\",\"me\":[", I > First ? "," : "", M.Clock, M.Sky.c_str(), M.Flown.c_str(), M.Doing() ? M.Doing()->Goal.c_str() : "");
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
				if (!T.Badge.empty())
				{
					std::printf(",[\"%s\",", T.Badge.c_str());
					Write(T.Now);
					std::printf("]");
				}
			}
		}
		std::printf("]}");
	}
	std::printf("]\n");
	return 0;
}
