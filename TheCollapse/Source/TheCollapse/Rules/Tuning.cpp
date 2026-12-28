#include "Rules/Tuning.h"

#include <cmath>
#include <cstdlib>

namespace collapse
{
	namespace
	{
		std::string Trimmed(const std::string& In)
		{
			const char* Blank = " \t\r\n";
			const size_t First = In.find_first_not_of(Blank);
			if (First == std::string::npos)
			{
				return std::string();
			}
			return In.substr(First, In.find_last_not_of(Blank) - First + 1);
		}
	}

	const std::vector<std::string>& Tuning::RuleAreas()
	{
		static const std::vector<std::string> Areas = {
			"Floors", "MapDesign", "Gameplay", "Economy", "Characters", "Classes", "Skills", "Spells", "Weapons", "Items", "ItemSkills", "Enemies", "Bosses", "Rooms", "Tutorial", "Afterlife"};
		return Areas;
	}

	void Tuning::Load(const std::string& Area, const std::string& Text)
	{
		std::string Section;
		size_t Start = 0;
		while (Start < Text.size())
		{
			size_t End = Text.find('\n', Start);
			if (End == std::string::npos)
			{
				End = Text.size();
			}
			const std::string Line = Trimmed(Text.substr(Start, End - Start));
			Start = End + 1;
			if (Line.empty() || Line[0] == ';' || Line[0] == '#')
			{
				continue;
			}
			if (Line.front() == '[' && Line.back() == ']')
			{
				Section = Line.substr(1, Line.size() - 2);
				SectionOrder[Area].push_back(Section);
				continue;
			}
			const size_t Equals = Line.find('=');
			if (Equals != std::string::npos)
			{
				Values[Area + "/" + Section + "/" + Trimmed(Line.substr(0, Equals))] = Trimmed(Line.substr(Equals + 1));
			}
		}
	}

	unsigned Tuning::Sum() const
	{
		unsigned Out = 2166136261u;
		for (const std::string& Area : RuleAreas())
		{
			for (auto Entry = Values.lower_bound(Area + "/"); Entry != Values.end() && Entry->first.compare(0, Area.size() + 1, Area + "/") == 0; ++Entry)
			{
				for (const std::string& Part : {Entry->first, Entry->second})
				{
					for (const char C : Part)
					{
						Out = (Out ^ static_cast<unsigned char>(C)) * 16777619u;
					}
					Out = (Out ^ 1u) * 16777619u;
				}
			}
		}
		return Out;
	}

	std::string Tuning::Text(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		const std::string Path = Area + "/" + Section + "/" + Key;
		const auto Found = Values.find(Path);
		if (Found == Values.end())
		{
			MissingKeys.insert(Path);
			return std::string();
		}
		ReadKeys.insert(Path);
		return Found->second;
	}

	bool Tuning::Has(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return Values.count(Area + "/" + Section + "/" + Key) != 0;
	}

	float Tuning::Number(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return std::strtof(Text(Area, Section, Key).c_str(), nullptr);
	}

	int Tuning::Whole(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return static_cast<int>(std::lround(Number(Area, Section, Key)));
	}

	std::vector<std::string> Tuning::Sections(const std::string& Area, const std::string& Prefix) const
	{
		std::vector<std::string> Out;
		const auto Found = SectionOrder.find(Area);
		if (Found != SectionOrder.end())
		{
			for (const std::string& Name : Found->second)
			{
				if (Name.compare(0, Prefix.size(), Prefix) == 0)
				{
					Out.push_back(Name);
				}
			}
		}
		return Out;
	}

	std::vector<std::string> Tuning::Unused() const
	{
		std::vector<std::string> Out;
		for (const auto& Entry : Values)
		{
			if (ReadKeys.count(Entry.first) == 0)
			{
				Out.push_back(Entry.first);
			}
		}
		return Out;
	}
}
