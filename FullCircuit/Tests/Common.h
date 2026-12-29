// Reads the tuning files from disk, for everything that runs without Unreal.
#pragma once

#include "Rules/Tuning.h"

#include <fstream>
#include <iostream>
#include <sstream>

inline circuit::Tuning ReadTuning()
{
	circuit::Tuning Tune;
	for (const std::string& Area : circuit::Tuning::Areas())
	{
		std::ifstream File(std::string(CONTENT_DIR) + "/Tuning/" + Area + ".ini");
		std::stringstream Text;
		Text << File.rdbuf();
		if (!File)
		{
			std::cerr << "There is no " << Area << ".ini\n";
		}
		Tune.Load(Area, Text.str());
	}
	return Tune;
}
