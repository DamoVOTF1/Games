// Reads the Content/Tuning/*.ini files. Every number worth changing comes through here.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace fp
{
	class Tuning
	{
	public:
		/** The files there are, without the .ini. */
		static const std::vector<std::string>& Areas();
		/** The ones of those that are missions, in order. */
		static const std::vector<std::string>& Missions();
		/** Area is the name of the file without .ini, for example "Flight". */
		void Load(const std::string& Area, const std::string& Text);

		float Number(const std::string& Area, const std::string& Section, const std::string& Key) const;
		std::string Text(const std::string& Area, const std::string& Section, const std::string& Key) const;
		/** Whether it is there at all, for what does not have to be. */
		bool Has(const std::string& Area, const std::string& Section, const std::string& Key) const;
		/** What is between the commas. */
		std::vector<std::string> List(const std::string& Area, const std::string& Section, const std::string& Key) const;
		/** Section names that start with Prefix, in file order. */
		std::vector<std::string> Sections(const std::string& Area, const std::string& Prefix) const;
		/** Whatever was asked for that no file has: usually a typo. */
		const std::set<std::string>& Missing() const { return MissingKeys; }

	private:
		std::map<std::string, std::string> Values;
		std::map<std::string, std::vector<std::string>> Order;
		mutable std::set<std::string> MissingKeys;
	};
}
