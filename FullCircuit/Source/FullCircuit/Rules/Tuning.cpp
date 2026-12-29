#include "Rules/Tuning.h"

#include <cstdlib>
#include <sstream>

namespace circuit
{
	namespace
	{
		std::string Trim(const std::string& In)
		{
			const char* const Blank = " \t\r\n";
			const size_t From = In.find_first_not_of(Blank);
			return From == std::string::npos ? std::string() : In.substr(From, In.find_last_not_of(Blank) - From + 1);
		}

		std::string Name(const std::string& Area, const std::string& Section, const std::string& Key)
		{
			return Area + "/" + Section + "/" + Key;
		}
	}

	const std::vector<std::string>& Tuning::Areas()
	{
		static const std::vector<std::string> All = {"Karts", "Cars", "Race", "Career", "AlderPark", "SaltHarbour", "CopperCanyon", "FrostHollow", "Camera", "Controls", "Sounds"};
		return All;
	}

	void Tuning::Load(const std::string& Area, const std::string& Text)
	{
		std::istringstream Lines(Text);
		std::string Line;
		std::string Section;
		while (std::getline(Lines, Line))
		{
			Line = Trim(Line.substr(0, Line.find(';')));
			if (Line.empty())
			{
				continue;
			}
			if (Line.front() == '[' && Line.back() == ']')
			{
				Section = Trim(Line.substr(1, Line.size() - 2));
				continue;
			}
			const size_t Equals = Line.find('=');
			if (Equals != std::string::npos)
			{
				Values[Name(Area, Section, Trim(Line.substr(0, Equals)))] = Trim(Line.substr(Equals + 1));
			}
		}
	}

	const std::string* Tuning::Find(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		const auto Found = Values.find(Name(Area, Section, Key));
		if (Found == Values.end())
		{
			NotThere.insert(Name(Area, Section, Key));
			return nullptr;
		}
		return &Found->second;
	}

	bool Tuning::Has(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		return Values.count(Name(Area, Section, Key)) > 0;
	}

	float Tuning::Number(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		const std::string* Found = Find(Area, Section, Key);
		return Found ? std::strtof(Found->c_str(), nullptr) : 0.f;
	}

	std::string Tuning::Text(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		const std::string* Found = Find(Area, Section, Key);
		return Found ? *Found : std::string();
	}

	std::vector<std::string> Tuning::List(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		std::vector<std::string> Out;
		if (const std::string* Found = Find(Area, Section, Key))
		{
			std::istringstream Parts(*Found);
			std::string One;
			while (std::getline(Parts, One, ','))
			{
				One = Trim(One);
				if (!One.empty())
				{
					Out.push_back(One);
				}
			}
		}
		return Out;
	}

	std::vector<float> Tuning::Numbers(const std::string& Area, const std::string& Section, const std::string& Key) const
	{
		std::vector<float> Out;
		for (const std::string& One : List(Area, Section, Key))
		{
			Out.push_back(std::strtof(One.c_str(), nullptr));
		}
		return Out;
	}
}
