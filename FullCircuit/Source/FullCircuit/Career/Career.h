// Your career: the money, the kart and what is wrong with it, the season, everybody else's karts, and what they think of you. All of the
// numbers and all of the writing are in Career.ini.
#pragma once

#include "Race/Race.h"

#include <array>
#include <set>
#include <string>
#include <vector>

namespace circuit
{
	/** What there is between you and somebody. */
	enum class Rivalry
	{
		None,
		Sporting, // close races, or you called them out
		Feud // you broke their kart once too often
	};

	/** Somebody who races, in your class or another one. */
	struct Person
	{
		std::string Key; // their surname
		std::string Name;
		int Age = 17;
		std::string About;
		float Skill = 0.5f;
		float Touchy = 1.f;
		float Admires = 1.f;
		float Grudge = 0.5f;
		float Rough = 0.f;
		V3 Body;
		V3 Wing;

		// These change, and are saved.
		int League = 0;
		int Money = 0;
		Parts Fitted;
		float Opinion = 0.f; // of you, from -100 to 100
		Rivalry Between = Rivalry::None;
		int Points = 0;
		int YouAhead = 0; // how many races each of you finished in front of the other
		int TheyAhead = 0;
		int Close = 0; // races in a row next to each other
	};

	/** One page of the story. */
	struct Page
	{
		std::string Who; // empty when nobody is speaking
		std::string Text;
	};

	/** What parts cost and who makes them, for a career and for racing a friend. */
	class Shop
	{
	public:
		explicit Shop(const Tuning& Tune);

		static const char* NameOf(int Part);
		/** To go up to this many tenths. */
		int Price(int Part, int Tenths) const;
		/** Whoever makes them for karts of this class. */
		std::string Maker(int Part, int League) const;
		/** What one more tenth would do, in figures. */
		std::string Change(const Parts& Has, int Part) const;

	private:
		const Tuning& Tune;
		std::vector<float> Shares;
	};

	/** What came of a race. */
	struct Report
	{
		struct Line
		{
			std::string For;
			int Pounds = 0;
		};
		struct Change
		{
			int Who = 0; // in People
			float By = 0.f;
		};
		int Place = 0;
		int Points = 0;
		std::vector<Line> Money;
		int Total = 0;
		std::vector<Change> Changes; // what they think of you, biggest change first
	};

	class Career
	{
	public:
		explicit Career(const Tuning& Tune);

		/** From the very beginning. */
		void Start(uint32_t Seed = 1);
		/** False if there is nothing in it that makes sense, and then nothing has changed. */
		bool Read(const std::string& Text);
		std::string Write() const;
		/** Whether there is one to go on with. */
		bool bStarted = false;

		// ---- Where you are
		int Season = 1;
		int Round = 0; // how many are done this year
		int League = 0;
		int Age() const;
		int Rounds() const { return static_cast<int>(Calendar.size()); }
		const std::string& Where() const { return WhereIs(Round); }
		const std::string& WhereIs(int Which) const { return Calendar[static_cast<size_t>(Which) % Calendar.size()]; }
		int Laps() const;
		circuit::League Class() const { return circuit::League::Read(Tune, League); }
		/** Who is in your class, as places in People. The first of them drives kart 1, and you drive kart 0. */
		std::vector<int> Field() const;
		/** Karts by points, best first. */
		std::vector<int> Table() const;
		int PointsOf(int Kart) const;
		int Points = 0;
		int Money = 0;
		int Races = 0;
		int Wins = 0;
		int Podiums = 0;
		std::vector<Person> People;

		// ---- The kart
		Parts Fitted;
		std::array<float, 4> Damage{};
		std::array<float, 4> Wear{};
		static float Worst(const std::array<float, 4>& All);

		// ---- The workshop
		const Shop& Prices() const { return Sells; }
		/** What one more tenth costs, or 0 if that is as good as this class allows. */
		int PartPrice(int Part) const;
		/** What it would be to put everything right. With less than that, you get as much as you pay for. */
		int MendPrice() const;
		int TyrePrice() const;
		bool Mend();
		bool ChangeTyres();
		bool Buy(int Part);

		// ---- Racing
		/** Harder is which of the settings in the menu, from 0. */
		LineUp Grid(int Harder) const;
		/** Prizes, points, what everybody thinks now, and what is left of the kart. Call it once, when a race is over or you have given up. */
		void Finish(const Race& Done, bool bGaveUp = false);
		Report Last;

		// ---- Everybody else
		/** Makes somebody a rival. */
		void CallOut(int Who);
		/** Ends it. False if they are still too cross. */
		bool ShakeHands(int Who);
		bool WillShake(int Who) const;
		/** What they think, in a word or two. */
		std::string Thinks(int Who) const;

		// ---- The story
		/** What there is still to be told, first page first. Take them off as they are read. */
		std::vector<Page> Story;

	private:
		std::string Section(int Which) const { return "Class" + std::to_string(Which + 1); }
		float Of(const std::string& Part, const char* Key) const { return Tune.Number("Career", Part, Key); }
		int PrizeFor(int Which, int Place) const;
		int PointsFor(int Place) const;
		void Tell(const std::string& Part);
		/** Only the first time. */
		void TellOnce(const std::string& Part);
		void Become(int Who, Rivalry What);
		/** Everybody puts what they have won into their kart. */
		void Spend(Person& One);
		/** What somebody else has left for parts out of what they won. */
		int Keeps(int Pounds) const;
		/** The other two classes race as well, without being watched. */
		void RaceElsewhere();
		void EndSeason();
		void ShuffleGrid();

		const Tuning& Tune;
		Shop Sells;
		std::vector<std::string> Calendar;
		std::set<std::string> Told;
		std::vector<std::string> Lines; // the order on the next grid, from pole, by surname. Yours is empty
		Random Dice{1};
		uint32_t Rolls = 1;
	};
}
