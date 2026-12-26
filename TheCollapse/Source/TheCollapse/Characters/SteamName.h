// Finds what a player is called on Steam in the text file Steam keeps next to itself. No Unreal types in here.
#pragma once

#include <string>

namespace collapse
{
	/** Text is Steam's config/loginusers.vdf. Id is the player's 64 bit Steam number if it is known, otherwise whoever
	    logged in last is taken. Gives the name they show to others, or nothing. Never the name they log in with. */
	std::string SteamNameIn(const std::string& Text, const std::string& Id);
}
