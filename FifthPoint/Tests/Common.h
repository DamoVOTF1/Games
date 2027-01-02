// Loads the game's own files.
#pragma once

#include "Mission/Autopilot.h"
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

inline fp::Mission LoadMission(const fp::Tuning& Tune, const char* Area = "Mission01")
{
	fp::Mission M(Tune, Area);
	for (const char* Name : {"Warthog", "Station", "StationRing", "Atlas", "RockA", "RockB", "RockC", "Yard", "Owl", "Mammoth", "Lion", "Bison", "Jackal", "Pelican", "Stoat", "StandFast", "Otter", "Marten", "Halcyon", "Bowser", "Kestrel", "Shrike", "Goshawk"})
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

using fp::Pilot;
