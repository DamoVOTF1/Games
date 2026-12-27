// The best runs so far, and which of two is the better.
#pragma once

#include <string>
#include <vector>

namespace collapse
{
	class Simulation;

	/** How one run went. */
	struct RunScore
	{
		std::string Name;
		std::string Class;
		std::string Ending; // what became of them
		std::string When;   // the date
		int Floor = 0;
		int Level = 0;
		int Gold = 0;       // earned, not what was left
		int Bosses = 0;
		int Kills = 0;
		int Seconds = 0;
		bool Won = false;

		static RunScore Of(const Simulation& Sim, const std::string& Ending, const std::string& When);
		/** Getting out beats not getting out, then it goes by floor, bosses, gold, and who was quicker. */
		bool Beats(const RunScore& Other) const;
		/** On one line, to be kept in a file, and back again. */
		std::string ToLine() const;
		static bool FromLine(const std::string& Line, RunScore& Out);
	};

	/** Puts a run where it belongs in a list that is best first, and drops whatever is past Most. Returns its place, from 0, or -1
	    if it did not make it. */
	int AddScore(std::vector<RunScore>& Best, const RunScore& New, int Most);
}
