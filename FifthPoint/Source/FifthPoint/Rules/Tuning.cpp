#include "Rules/Tuning.h"

#include <algorithm>
#include <cstdlib>

namespace fp
{
	static std::string Trim(const std::string& In)
	{
		const char* const Blank = " \t\r\n";
		const size_t From = In.find_first_not_of(Blank);
		return From == std::string::npos ? std::string() : In.substr(From, In.find_last_not_of(Blank) - From + 1);
	}

	const std::vector<std::string>& Tuning::Areas()
	{
		static const std::vector<std::string> All = {"Flight", "World", "Mission01", "Mission02", "Mission03", "Mission04", "Ships", "Shapes", "Controls", "Sounds"};
		return All;
	}

	const std::vector<std::string>& Tuning::Missions()
	{
		static const std::vector<std::string> All = {"Mission01", "Mission02", "Mission03", "Mission04"};
		return All;
	}

	bool Tuning::Has(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return Values.find(Area + "/" + Section + "/" + Key) != Values.end();
	}

	void Tuning::Load(const std::string& Area, const std::string& Text)
	{
		std::string Section;
		size_t At = 0;
		while (At < Text.size())
		{
			size_t End = Text.find('\n', At);
			End = End == std::string::npos ? Text.size() : End;
			std::string Line = Text.substr(At, End - At);
			At = End + 1;
			// Comments start with a semicolon and may follow a value.
			Line = Trim(Line.substr(0, Line.find(';')));
			if (Line.empty())
			{
				continue;
			}
			if (Line.front() == '[' && Line.back() == ']')
			{
				Section = Trim(Line.substr(1, Line.size() - 2));
				std::vector<std::string>& Known = Order[Area];
				if (std::find(Known.begin(), Known.end(), Section) == Known.end())
				{
					Known.push_back(Section);
				}
				continue;
			}
			const size_t Equals = Line.find('=');
			if (Equals != std::string::npos)
			{
				Values[Area + "/" + Section + "/" + Trim(Line.substr(0, Equals))] = Trim(Line.substr(Equals + 1));
			}
		}
	}

	std::string Tuning::Text(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		const std::string Name = Area + "/" + Section + "/" + Key;
		const auto Found = Values.find(Name);
		if (Found == Values.end())
		{
			MissingKeys.insert(Name);
			return std::string();
		}
		return Found->second;
	}

	float Tuning::Number(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return std::strtof(Text(Area, Section, Key).c_str(), nullptr);
	}

	std::vector<std::string> Tuning::List(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		std::vector<std::string> Out;
		const std::string All = Text(Area, Section, Key);
		size_t At = 0;
		while (At <= All.size() && !All.empty())
		{
			size_t End = All.find(',', At);
			End = End == std::string::npos ? All.size() : End;
			Out.push_back(Trim(All.substr(At, End - At)));
			At = End + 1;
		}
		return Out;
	}

	std::vector<std::string> Tuning::Sections(const std::string& Area, const std::string& Prefix) const
	{
		std::vector<std::string> Out;
		const auto Found = Order.find(Area);
		if (Found != Order.end())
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
}
