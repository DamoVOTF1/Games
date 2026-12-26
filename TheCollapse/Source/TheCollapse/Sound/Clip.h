// One recorded sound, unpacked and ready to mix. Tools/make_sounds.py writes the files. No Unreal types in here.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace collapse
{
	struct Clip
	{
		int Rate = 44100;
		int Channels = 1;
		std::vector<int16_t> Samples; // channels one after another, not woven together

		int Length() const { return Channels > 0 ? static_cast<int>(Samples.size()) / Channels : 0; }
		/** Unpacks a .snd file. False if it is not one. */
		bool Unpack(const uint8_t* Data, size_t Size);
	};
}
