#include "Sound/Clip.h"

#include <algorithm>
#include <cstring>

namespace collapse
{
	namespace
	{
		// The usual tables for IMA ADPCM: four bits a sample.
		const int StepSizes[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
			157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
			2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
			18500, 20350, 22385, 24623, 27086, 29794, 32767};
		const int StepMoves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
	}

	bool Clip::Unpack(const uint8_t* Data, size_t Size)
	{
		constexpr size_t Header = 16;
		uint32_t Head[3];
		if (Size < Header || std::memcmp(Data, "CSND", 4) != 0)
		{
			return false;
		}
		std::memcpy(Head, Data + 4, sizeof(Head));
		const size_t Long = Head[2];
		const size_t Packed = (Long + 1) / 2;
		if (Head[0] < 8000 || Head[0] > 96000 || Head[1] < 1 || Head[1] > 2 || Size - Header < Packed * Head[1])
		{
			return false;
		}
		Rate = static_cast<int>(Head[0]);
		Channels = static_cast<int>(Head[1]);
		Samples.resize(Long * Head[1]);
		for (size_t Side = 0; Side < Head[1]; ++Side)
		{
			const uint8_t* From = Data + Header + Side * Packed;
			int Guess = 0;
			int Step = 0;
			for (size_t I = 0; I < Long; ++I)
			{
				const int Code = (From[I / 2] >> (I % 2 ? 4 : 0)) & 15;
				const int Width = StepSizes[Step];
				const int Change = (Width >> 3) + (Code & 4 ? Width : 0) + (Code & 2 ? Width >> 1 : 0) + (Code & 1 ? Width >> 2 : 0);
				Guess = std::max(-32768, std::min(32767, Code & 8 ? Guess - Change : Guess + Change));
				Step = std::max(0, std::min(88, Step + StepMoves[Code & 7]));
				Samples[Side * Long + I] = static_cast<int16_t>(Guess);
			}
		}
		return true;
	}
}
