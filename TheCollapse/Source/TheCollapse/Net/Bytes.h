// Putting things into packets and getting them out again.
#pragma once

#include "Gameplay/Simulation.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace collapse
{
	struct BytesOut
	{
		std::vector<uint8_t> All;

		template <class T> void Put(T What)
		{
			static_assert(std::is_arithmetic_v<T>);
			uint8_t Raw[sizeof(T)];
			std::memcpy(Raw, &What, sizeof(T));
			All.insert(All.end(), Raw, Raw + sizeof(T));
		}
		void Text(const std::string& What, size_t Longest = 200)
		{
			const std::string Cut = What.substr(0, Longest);
			Put(static_cast<uint8_t>(Cut.size()));
			All.insert(All.end(), Cut.begin(), Cut.end());
		}
		void Input(const PlayerInput& In);
	};

	struct BytesIn
	{
		const std::vector<uint8_t>& All;
		size_t At = 0;
		bool Bad = false; // there was less in it than it said

		template <class T> T Get()
		{
			T Out{};
			if (Bad || At + sizeof(T) > All.size())
			{
				Bad = true;
				return T{};
			}
			std::memcpy(&Out, All.data() + At, sizeof(T));
			At += sizeof(T);
			return Out;
		}
		std::string Text()
		{
			const size_t Count = Get<uint8_t>();
			if (Bad || At + Count > All.size())
			{
				Bad = true;
				return {};
			}
			std::string Out(All.begin() + static_cast<long>(At), All.begin() + static_cast<long>(At + Count));
			At += Count;
			return Out;
		}
		PlayerInput Input();
	};

	/** What is left of an input once it has been through a packet. Everybody has to play with that, whoever's it is. */
	PlayerInput Rounded(const PlayerInput& In);
}
