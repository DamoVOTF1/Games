// Loads the game's own files, and flies the mission by itself.
#pragma once

#include "Mission/Mission.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

inline std::string ReadFile(const std::string& Path)
{
	std::ifstream In(Path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(In), {});
}

inline fp::Tuning LoadTuning()
{
	fp::Tuning Tune;
	for (const std::string& Area : fp::Tuning::Areas())
	{
		Tune.Load(Area, ReadFile(std::string(CONTENT_DIR) + "/Tuning/" + Area + ".ini"));
	}
	return Tune;
}

inline fp::Mission LoadMission(const fp::Tuning& Tune)
{
	fp::Mission M(Tune, "Mission01");
	for (const char* Name : {"Warthog", "Station", "StationRing", "Atlas"})
	{
		const std::string Bytes = ReadFile(std::string(CONTENT_DIR) + "/Models/" + Name + ".wall");
		auto Solid = std::make_shared<fp::Walls>();
		if (!Solid->Read(reinterpret_cast<const uint8_t*>(Bytes.data()), Bytes.size()))
		{
			std::printf("FAILED: could not read %s.wall\n", Name);
			std::exit(1);
		}
		M.Harden(Name, Solid);
	}
	return M;
}

/** Flies the way a careful beginner would, with the same controls: keeps on the lit path, and looks a little way ahead. */
inline fp::Hands Pilot(const fp::Mission& M)
{
	fp::Hands Do;
	fp::V3 To;
	const fp::Step* S = M.Doing();
	if (!M.Target(To))
	{
		Do.Set = 5;
		return Do;
	}
	float Along = 0.f;
	if (M.WithWing())
	{
		// Aims past the slot, so as not to go round and round it
		const fp::Place Slot = M.Slot();
		Along = fp::Dot(Slot.At - M.Me.Now.At, Slot.X);
		To = Slot.Point({80.f + M.LedSpeed * 0.7f + std::max(0.f, -Along), 0.f, 0.f});
	}
	const fp::V3 In = M.Me.Now.InsideWay(To - M.Me.Now.At);
	const float Right = std::atan2(In.Y, In.X), Up = std::atan2(In.Z, std::sqrt(In.X * In.X + In.Y * In.Y));
	Do.Right = fp::Clamp(Right * 2.2f - M.Me.Spin.X * 0.25f, -1.f, 1.f);
	Do.Up = fp::Clamp(Up * 2.2f - M.Me.Spin.Y * 0.25f, -1.f, 1.f);
	Do.Lean = fp::Clamp(M.Me.Now.Y.Z * 1.2f, -1.f, 1.f);
	const bool bAhead = std::fabs(Right) < 0.35f && std::fabs(Up) < 0.35f;
	if (S->Kind == "Land")
	{
		Do.Set = bAhead ? 6 : 4;
	}
	else if (!M.bMatched)
	{
		Do.Set = static_cast<int>(fp::Clamp((M.LedSpeed + Along * 0.35f) / 9.5f, 0.f, 10.f));
	}
	return Do;
}
