#include "Gameplay/Scores.h"

#include "Gameplay/Simulation.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace collapse
{
	RunScore RunScore::Of(const Simulation& Sim, const std::string& Ending, const std::string& When)
	{
		RunScore S;
		S.Name = Sim.HeroName();
		S.Class = Sim.Rules.Classes[Sim.Sheet().Class].Label;
		S.Ending = Ending;
		S.When = When;
		S.Floor = Sim.Plan.Number;
		S.Level = Sim.Sheet().Level;
		S.Gold = Sim.Purse.GoldEarned;
		S.Bosses = Sim.BossesBeaten;
		S.Kills = Sim.Kills;
		S.Seconds = static_cast<int>(Sim.RunTime);
		S.Won = Sim.State == Phase::Won;
		return S;
	}

	bool RunScore::Beats(const RunScore& Other) const
	{
		if (Won != Other.Won)
		{
			return Won;
		}
		if (Floor != Other.Floor)
		{
			return Floor > Other.Floor;
		}
		if (Bosses != Other.Bosses)
		{
			return Bosses > Other.Bosses;
		}
		return Gold != Other.Gold ? Gold > Other.Gold : Seconds < Other.Seconds;
	}

	std::string RunScore::ToLine() const
	{
		// Words last to be safe, and with nothing in them that would end them early.
		const auto Clean = [](std::string Text)
		{
			std::replace(Text.begin(), Text.end(), '|', '/');
			std::replace(Text.begin(), Text.end(), '\n', ' ');
			return Text;
		};
		std::ostringstream Out;
		Out << (Won ? 1 : 0) << '|' << Floor << '|' << Level << '|' << Gold << '|' << Bosses << '|' << Kills << '|' << Seconds << '|' << Clean(When) << '|' << Clean(Class) << '|' << Clean(Name) << '|' << Clean(Ending);
		return Out.str();
	}

	bool RunScore::FromLine(const std::string& Line, RunScore& Out)
	{
		std::vector<std::string> Parts;
		std::istringstream In(Line);
		for (std::string Part; std::getline(In, Part, '|');)
		{
			Parts.push_back(Part);
		}
		if (Parts.size() < 10)
		{
			return false;
		}
		const auto Whole = [&Parts](size_t Which) { return std::max(0, std::atoi(Parts[Which].c_str())); };
		Out = RunScore();
		Out.Won = Whole(0) > 0;
		Out.Floor = Whole(1);
		Out.Level = Whole(2);
		Out.Gold = Whole(3);
		Out.Bosses = Whole(4);
		Out.Kills = Whole(5);
		Out.Seconds = Whole(6);
		Out.When = Parts[7];
		Out.Class = Parts[8];
		Out.Name = Parts[9];
		Out.Ending = Parts.size() > 10 ? Parts[10] : "";
		return true;
	}

	int AddScore(std::vector<RunScore>& Best, const RunScore& New, int Most)
	{
		const auto Where = std::find_if(Best.begin(), Best.end(), [&New](const RunScore& Old) { return New.Beats(Old); });
		const int Place = static_cast<int>(Where - Best.begin());
		Best.insert(Where, New);
		if (static_cast<int>(Best.size()) > Most)
		{
			Best.resize(static_cast<size_t>(std::max(0, Most)));
		}
		return Place < Most ? Place : -1;
	}
}
