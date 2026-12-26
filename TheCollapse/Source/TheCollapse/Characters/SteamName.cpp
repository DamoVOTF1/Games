#include "Characters/SteamName.h"

#include <cctype>

namespace collapse
{
	namespace
	{
		bool SameWord(const std::string& A, const char* B)
		{
			size_t I = 0;
			for (; I < A.size() && B[I]; ++I)
			{
				if (std::tolower(static_cast<unsigned char>(A[I])) != std::tolower(static_cast<unsigned char>(B[I])))
				{
					return false;
				}
			}
			return I == A.size() && !B[I];
		}
	}

	std::string SteamNameIn(const std::string& Text, const std::string& Id)
	{
		// The file is words in quotes: "users" { "7656..." { "PersonaName" "Someone" "MostRecent" "1" ... } ... }
		int Depth = 0;
		bool HasKey = false;
		std::string Key;
		std::string Who;
		std::string Name;
		bool Latest = false;
		std::string Best;
		int Known = 0;
		std::string Only;
		for (size_t I = 0; I < Text.size(); ++I)
		{
			const char C = Text[I];
			if (C == '{')
			{
				if (++Depth == 2)
				{
					Who = Key;
					Name.clear();
					Latest = false;
				}
				HasKey = false;
			}
			else if (C == '}')
			{
				if (Depth-- == 2 && !Name.empty())
				{
					if (!Id.empty() && Who == Id)
					{
						return Name;
					}
					Best = Latest ? Name : Best;
					Only = Name;
					++Known;
				}
				HasKey = false;
			}
			else if (C == '"')
			{
				std::string Word;
				for (++I; I < Text.size() && Text[I] != '"'; ++I)
				{
					if (Text[I] == '\\' && I + 1 < Text.size())
					{
						++I;
					}
					Word += Text[I];
				}
				if (!HasKey)
				{
					Key = Word;
					HasKey = true;
				}
				else
				{
					if (Depth == 2 && SameWord(Key, "PersonaName"))
					{
						Name = Word;
					}
					else if (Depth == 2 && SameWord(Key, "MostRecent"))
					{
						Latest = Word == "1";
					}
					HasKey = false;
				}
			}
		}
		return !Best.empty() ? Best : Known == 1 ? Only : std::string();
	}
}
