#include "Career/Career.h"

#include <cmath>

namespace circuit
{
	namespace
	{
		const char* const PartNames[] = {"Engine", "Tyres", "Bodywork", "Chassis", "Gearbox"};
	}

	Shop::Shop(const Tuning& Tune_) : Tune(Tune_)
	{
		Shares = Tune.Numbers("Career", "Garage", "Shares");
		Shares.resize(Parts::Many, 1.f);
	}

	const char* Shop::NameOf(int Part)
	{
		return PartNames[std::clamp(Part, 0, Parts::Many - 1)];
	}

	int Shop::Price(int Part, int Tenths) const
	{
		const float Pounds = Tune.Number("Career", "Garage", "FirstStep") * std::pow(Tune.Number("Career", "Garage", "StepMore"), static_cast<float>(Tenths - 3)) * Shares[static_cast<size_t>(Part)];
		return static_cast<int>(std::lround(Pounds / 5.f)) * 5;
	}

	std::string Shop::Maker(int Part, int League) const
	{
		const std::vector<std::string> Makers = Tune.List("Career", NameOf(Part), "Makers");
		return Makers.empty() ? std::string() : Makers[std::min(static_cast<size_t>(std::max(0, League)), Makers.size() - 1)];
	}

	std::string Shop::Change(const Parts& Has, int Part) const
	{
		Parts After = Has;
		++After[Part];
		const Spec Old(Tune, Has);
		const Spec New(Tune, After);
		const auto Tenth = [](float V) {
			const long Whole = std::lround(std::fabs(V) * 10.f);
			return std::to_string(Whole / 10) + "." + std::to_string(Whole % 10);
		};
		const auto Per = [&Tenth](float From, float To) { return Tenth((To / std::max(0.001f, From) - 1.f) * 100.f) + "%"; };
		switch (Part)
		{
		case 0: return "+" + Tenth((New.Power - Old.Power) / 745.7f) + " hp, +" + Tenth((New.Top() - Old.Top()) * 3.6f) + " km/h";
		case 1: return "+" + Per(Old.Grip, New.Grip) + " grip, last " + Per(Old.TyreLife, New.TyreLife) + " longer";
		case 2: return "-" + Per(Old.Drag, New.Drag) + " drag, +" + Per(Old.Down, New.Down) + " downforce";
		case 3: return "-" + Per(Old.High, New.High) + " weight height, -" + Per(Old.LeanLoss, New.LeanLoss) + " lean";
		default:
			if (New.Gears.size() > Old.Gears.size())
			{
				return std::to_string(New.Gears.size()) + " gears instead of " + std::to_string(Old.Gears.size());
			}
			return "+" + Per(Old.PushAt(2.f), New.PushAt(2.f)) + " pull from low speed";
		}
	}
}
