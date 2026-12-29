// The numbers in Content/Tuning. Each file is an area, with [Sections] of Key=Value lines. A ; starts a comment.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace circuit
{
	class Tuning
	{
	public:
		/** Every file there should be. */
		static const std::vector<std::string>& Areas();

		void Load(const std::string& Area, const std::string& Text);

		float Number(const std::string& Area, const std::string& Section, const std::string& Key) const;
		std::string Text(const std::string& Area, const std::string& Section, const std::string& Key) const;
		/** Things separated by commas. */
		std::vector<std::string> List(const std::string& Area, const std::string& Section, const std::string& Key) const;
		std::vector<float> Numbers(const std::string& Area, const std::string& Section, const std::string& Key) const;
		bool Has(const std::string& Area, const std::string& Section, const std::string& Key) const;

		/** What was asked for and not there, which is always a mistake. */
		const std::set<std::string>& Missing() const { return NotThere; }

	private:
		const std::string* Find(const std::string& Area, const std::string& Section, const std::string& Key) const;

		std::map<std::string, std::string> Values;
		mutable std::set<std::string> NotThere;
	};
}
