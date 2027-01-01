#include "Map/Chart.h"

#include <algorithm>
#include <cstdlib>
#include <queue>
#include <sstream>

namespace fp
{
	namespace
	{
		std::vector<std::vector<std::string>> CellsOf(const std::string& Text)
		{
			std::vector<std::vector<std::string>> Out;
			std::istringstream In(Text);
			std::string Row;
			while (std::getline(In, Row))
			{
				while (!Row.empty() && (Row.back() == '\r' || Row.back() == ' '))
				{
					Row.pop_back();
				}
				if (Row.empty() || Row[0] == ';')
				{
					continue;
				}
				std::vector<std::string> Cells(1);
				for (const char C : Row)
				{
					if (C == ',')
					{
						Cells.emplace_back();
					}
					else
					{
						Cells.back() += C;
					}
				}
				Out.push_back(Cells);
			}
			return Out;
		}

		float ToNumber(const std::string& Text) { return std::strtof(Text.c_str(), nullptr); }
	}

	bool Chart::Read(const std::string& Systems, const std::string& InLinks)
	{
		All.clear();
		Lines.clear();
		for (const std::vector<std::string>& C : CellsOf(Systems))
		{
			if (C.size() < 13)
			{
				return false;
			}
			System S;
			S.Name = C[0];
			S.At = {ToNumber(C[1]), ToNumber(C[2]), ToNumber(C[3])};
			S.Far = ToNumber(C[4]);
			S.Bright = ToNumber(C[5]);
			S.Colour = ToNumber(C[6]);
			S.Kind = C[7];
			S.Stars = std::atoi(C[8].c_str());
			S.bNamed = C[9] == "1";
			S.Gate = C[10] == "Two stars" ? System::Gates::Pair : C[10] == "Star and giant" ? System::Gates::Giant : System::Gates::None;
			S.Between = C[11];
			S.Jumps = std::atoi(C[12].c_str());
			All.push_back(S);
		}
		const int Count = static_cast<int>(All.size());
		for (const std::vector<std::string>& C : CellsOf(InLinks))
		{
			Link L;
			if (C.size() >= 3)
			{
				L = {std::atoi(C[0].c_str()), std::atoi(C[1].c_str()), ToNumber(C[2])};
			}
			if (C.size() < 3 || L.A < 0 || L.B < 0 || L.A >= Count || L.B >= Count || L.A == L.B)
			{
				return false;
			}
			All[static_cast<size_t>(L.A)].Links.push_back(L.B);
			All[static_cast<size_t>(L.B)].Links.push_back(L.A);
			Lines.push_back(L);
		}
		return Count > 0;
	}

	bool Chart::Tell(const std::string& Story)
	{
		for (const std::vector<std::string>& C : CellsOf(Story))
		{
			const int Which = C.empty() ? -1 : Find(C[0]);
			if (C.size() < 5 || Which < 0)
			{
				return false;
			}
			System& S = All[static_cast<size_t>(Which)];
			S.bHome = C[1] == "HOME";
			S.Side = C[1] == "UTA" ? System::Sides::UTA : System::Sides::Kral;
			S.Since = std::atoi(C[2].c_str());
			std::istringstream Places(C[3]);
			std::string One;
			while (std::getline(Places, One, ';'))
			{
				const size_t From = One.find_first_not_of(' ');
				if (From != std::string::npos)
				{
					S.Places.push_back(One.substr(From));
				}
			}
			S.About = C[4];
			// Somebody may put a comma in what it says
			for (size_t I = 5; I < C.size(); ++I)
			{
				S.About += "," + C[I];
			}
		}
		return true;
	}

	System::Sides Chart::Known(int Which, int Mission) const
	{
		if (Which < 0 || Which >= static_cast<int>(All.size()))
		{
			return System::Sides::Nobody;
		}
		const System& S = All[static_cast<size_t>(Which)];
		if (S.Since > Mission || S.bHome)
		{
			return System::Sides::Nobody;
		}
		if (S.Side == System::Sides::Kral)
		{
			for (const int To : S.Links)
			{
				if (All[static_cast<size_t>(To)].Side == System::Sides::UTA && All[static_cast<size_t>(To)].Since <= Mission)
				{
					return System::Sides::Kral;
				}
			}
			return System::Sides::Nobody;
		}
		return S.Side;
	}

	std::vector<int> Chart::Search(const std::string& Letters, size_t Most) const
	{
		const auto Low = [](const std::string& Text) {
			std::string Out;
			for (const char C : Text)
			{
				Out += C >= 'A' && C <= 'Z' ? static_cast<char>(C - 'A' + 'a') : C;
			}
			return Out;
		};
		const std::string For = Low(Letters);
		if (For.empty())
		{
			return {};
		}
		std::vector<std::pair<int, int>> Found;
		for (int I = 0; I < static_cast<int>(All.size()); ++I)
		{
			const System& S = All[static_cast<size_t>(I)];
			const std::string Name = Low(S.Name);
			const size_t At = Name.find(For);
			int Score = At == 0 ? (Name.size() == For.size() ? 0 : 1) : At != std::string::npos ? (Name[At - 1] == ' ' ? 2 : 3) : 9;
			for (const std::string& Place : S.Places)
			{
				const std::string Called = Low(Place.substr(0, Place.find(':')));
				Score = std::min(Score, Called.compare(0, For.size(), For) == 0 ? 2 : Called.find(For) != std::string::npos ? 4 : 9);
			}
			if (Score == 9 && Low(S.Between).find(For) != std::string::npos)
			{
				Score = 5;
			}
			if (Score < 9)
			{
				// The ones that can be crossed to come before the ones that cannot. All of them are nearest first already
				Found.push_back({Score * 2 + (S.Gate == System::Gates::None ? 1 : 0), I});
			}
		}
		std::sort(Found.begin(), Found.end());
		std::vector<int> Out;
		for (size_t I = 0; I < Found.size() && I < Most; ++I)
		{
			Out.push_back(Found[I].second);
		}
		return Out;
	}

	int Chart::Find(const std::string& Name) const
	{
		for (int I = 0; I < static_cast<int>(All.size()); ++I)
		{
			if (All[static_cast<size_t>(I)].Name == Name)
			{
				return I;
			}
		}
		return -1;
	}

	std::vector<int> Chart::Route(int From, int To) const
	{
		const int Count = static_cast<int>(All.size());
		if (From < 0 || To < 0 || From >= Count || To >= Count)
		{
			return {};
		}
		// Every crossing costs a thousand light years, so the fewest of them always wins
		std::vector<float> Cost(All.size(), 1e18f);
		std::vector<int> Before(All.size(), -1);
		using Entry = std::pair<float, int>;
		std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> Todo;
		Cost[static_cast<size_t>(From)] = 0.f;
		Todo.push({0.f, From});
		while (!Todo.empty())
		{
			const auto [Spent, At] = Todo.top();
			Todo.pop();
			if (Spent > Cost[static_cast<size_t>(At)])
			{
				continue;
			}
			for (const int Next : All[static_cast<size_t>(At)].Links)
			{
				const float Will = Spent + 1000.f + (All[static_cast<size_t>(Next)].At - All[static_cast<size_t>(At)].At).Length();
				if (Will < Cost[static_cast<size_t>(Next)])
				{
					Cost[static_cast<size_t>(Next)] = Will;
					Before[static_cast<size_t>(Next)] = At;
					Todo.push({Will, Next});
				}
			}
		}
		if (From != To && Before[static_cast<size_t>(To)] < 0)
		{
			return {};
		}
		std::vector<int> Out{To};
		while (Out.back() != From)
		{
			Out.push_back(Before[static_cast<size_t>(Out.back())]);
		}
		return {Out.rbegin(), Out.rend()};
	}

	bool Watcher::Sees(const V3& At, float& Right, float& Top, float& Deep) const
	{
		// The galaxy's longitude grows to the left for somebody above its north, so across is turned over: this is a map, and not a mirror
		const V3 P{At.X - Middle.X, -(At.Y - Middle.Y), At.Z - Middle.Z};
		const V3 Eye = V3{std::cos(Up) * std::cos(Round), std::cos(Up) * std::sin(Round), std::sin(Up)} * Out;
		const Place Look = Facing(Eye, -Eye);
		const V3 In = Look.Inside(P);
		Deep = In.X;
		if (In.X < 0.3f)
		{
			return false;
		}
		constexpr float Zoom = 2.1f;
		Right = In.Y / In.X * Zoom;
		Top = In.Z / In.X * Zoom;
		return true;
	}

	void Watcher::Turn(float Right, float Top)
	{
		Round = std::fmod(Round + Right, 2.f * Pi);
		Up = Clamp(Up + Top, -1.5f, 1.5f);
	}

	void Watcher::Closer(float Steps)
	{
		Out = Clamp(Out * std::pow(0.86f, Steps), 6.f, 170.f);
	}

	V3 StarColour(float Index)
	{
		static constexpr float Stops[][4] = {{-0.35f, 0.55f, 0.68f, 1.f}, {0.f, 0.74f, 0.83f, 1.f}, {0.35f, 0.96f, 0.96f, 1.f}, {0.65f, 1.f, 0.93f, 0.80f}, {1.0f, 1.f, 0.78f, 0.53f}, {1.45f, 1.f, 0.58f, 0.32f}, {2.0f, 1.f, 0.40f, 0.20f}};
		constexpr int Last = static_cast<int>(sizeof(Stops) / sizeof(Stops[0])) - 1;
		int I = 0;
		while (I < Last - 1 && Index > Stops[I + 1][0])
		{
			++I;
		}
		const float T = Clamp((Index - Stops[I][0]) / (Stops[I + 1][0] - Stops[I][0]), 0.f, 1.f);
		return {Lerp(Stops[I][1], Stops[I + 1][1], T), Lerp(Stops[I][2], Stops[I + 1][2], T), Lerp(Stops[I][3], Stops[I + 1][3], T)};
	}
}
