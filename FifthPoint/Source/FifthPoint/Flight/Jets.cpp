#include "Flight/Jets.h"

#include <cstdlib>
#include <sstream>

namespace fp
{
	namespace
	{
		// What counts as flat out, for something small. Big ships are gentler, and their jets are bigger
		constexpr float FullPush = 45.f, FullTwist = 3.2f;
	}

	void Jets::Read(const std::string& Text)
	{
		All.clear();
		Rows.clear();
		std::istringstream Lines(Text);
		std::string Line;
		while (std::getline(Lines, Line))
		{
			if (Line.empty() || Line[0] == ';')
			{
				continue;
			}
			float N[7] = {};
			std::istringstream Cells(Line);
			std::string Cell;
			int Count = 0;
			while (Count < 7 && std::getline(Cells, Cell, ','))
			{
				N[Count++] = std::strtof(Cell.c_str(), nullptr);
			}
			if (Count == 7)
			{
				All.push_back({{N[0], N[1], N[2]}, V3{N[3], N[4], N[5]}.Unit(), N[6]});
			}
		}
		if (All.empty())
		{
			return;
		}
		Arm = 0.f;
		for (const Jet& J : All)
		{
			Arm += J.At.Length() / static_cast<float>(All.size());
		}
		Arm = std::max(0.1f, Arm);
		for (const Jet& J : All)
		{
			// It pushes the opposite way to the one it blows. How much of that turns the ship goes by how far out it is
			const V3 F = -J.Way, P = J.At * (1.f / Arm);
			Rows.push_back({{F.X, F.Y, F.Z, F.Y * P.X - F.X * P.Y, F.Z * P.X - F.X * P.Z, F.Y * P.Z - F.Z * P.Y}});
		}
	}

	void Jets::Work(V3 Push, const V3& Twist, std::vector<float>& Out) const
	{
		Out.assign(All.size(), 0.f);
		if (All.empty())
		{
			return;
		}
		Push.X = std::min(0.f, Push.X);
		const auto Part = [](float A, float Full) { return Clamp(A / Full, -1.f, 1.f); };
		float Left[6] = {Part(Push.X, FullPush), Part(Push.Y, FullPush), Part(Push.Z, FullPush), Part(Twist.X, FullTwist), Part(Twist.Y, FullTwist), Part(Twist.Z, FullTwist)};
		float Most = 0.f;
		for (const float L : Left)
		{
			Most = std::max(Most, std::fabs(L));
		}
		if (Most < 0.012f)
		{
			return;
		}
		// The least work that does it: each jet in turn takes up as much of what is left as it can, over and over. None of them can suck
		constexpr float Idle = 0.02f;
		for (int Round = 0; Round < 14; ++Round)
		{
			for (size_t I = 0; I < Rows.size(); ++I)
			{
				const Row& R = Rows[I];
				float Along = 0.f, Long = Idle;
				for (int K = 0; K < 6; ++K)
				{
					Along += R.Does[K] * Left[K];
					Long += R.Does[K] * R.Does[K];
				}
				const float New = std::max(0.f, Out[I] + (Along - Idle * Out[I]) / Long);
				const float More = New - Out[I];
				Out[I] = New;
				for (int K = 0; K < 6; ++K)
				{
					Left[K] -= R.Does[K] * More;
				}
			}
		}
		// Shared between several, each does only a little. What is seen is how hard it works next to the hardest
		float Top = 0.f;
		for (const float O : Out)
		{
			Top = std::max(Top, O);
		}
		for (float& O : Out)
		{
			O = Top > 1e-5f ? O / Top * Most : 0.f;
			O = O < 0.05f * Most ? 0.f : O;
		}
	}

	void Jets::Gives(const std::vector<float>& Work_, V3& Push, V3& Twist) const
	{
		float Sum[6] = {};
		for (size_t I = 0; I < Rows.size() && I < Work_.size(); ++I)
		{
			for (int K = 0; K < 6; ++K)
			{
				Sum[K] += Rows[I].Does[K] * Work_[I];
			}
		}
		Push = {Sum[0], Sum[1], Sum[2]};
		Twist = {Sum[3], Sum[4], Sum[5]};
	}
}
