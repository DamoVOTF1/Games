// Everything about a dungeon that changes, in one list, so that it can be copied, sent to somebody and checked against theirs.
#pragma once

#include "Gameplay/Dungeon.h"

#include <cstdint>
#include <vector>

namespace collapse
{
	struct Packing
	{
		/** Makes To the same as From. Both have to have been made from the same tuning files. */
		static void Copy(const Dungeon& From, Dungeon& To);
		static std::vector<uint8_t> Pack(const Dungeon& From);
		/** False, and something half changed, if the bytes are not a whole dungeon. */
		static bool Unpack(const std::vector<uint8_t>& Bytes, Dungeon& To);
		/** The same for two dungeons that are the same, and nearly certainly not for two that are not. */
		static uint32_t Sum(const Dungeon& Of);
	};
}
