// Reads the Content/Tuning/*.ini files. Every balance number in the game comes through here.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace collapse
{
	class Tuning
	{
	public:
		/** The files the rules need, without the .ini extension. */
		static const std::vector<std::string>& RuleAreas();

		/** Adds one file. Area is its name without .ini, for example "Economy". */
		void Load(const std::string& Area, const std::string& Text);

		bool Has(const std::string& Area, const std::string& Section, const std::string& Key) const;
		float Number(const std::string& Area, const std::string& Section, const std::string& Key) const;
		int Whole(const std::string& Area, const std::string& Section, const std::string& Key) const;
		std::string Text(const std::string& Area, const std::string& Section, const std::string& Key) const;

		/** Section names in an area that start with Prefix, in file order. */
		std::vector<std::string> Sections(const std::string& Area, const std::string& Prefix) const;

		/** One number for all that the rules go by. Two people with a different one are not playing the same game. */
		unsigned Sum() const;

		/** Keys the game asked for that no file has: usually a typo or a deleted line. */
		const std::set<std::string>& Missing() const { return MissingKeys; }
		/** Keys in the files that nothing has read. */
		std::vector<std::string> Unused() const;

	private:
		std::map<std::string, std::string> Values;
		std::map<std::string, std::vector<std::string>> SectionOrder;
		mutable std::set<std::string> MissingKeys;
		mutable std::set<std::string> ReadKeys;
	};
}
