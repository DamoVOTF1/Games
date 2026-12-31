// The small jets that turn a ship and push it about. Nothing out here can lean on air, so whenever a ship rolls, turns, slides or slows
// down, some of these have to be doing it. This works out which: the ones whose push, taken together, is what the ship is being given.
// Where they are comes from the models: Content/Models/*.jets, made by Tools/make_models.py.
#pragma once

#include "Rules/Basics.h"

#include <string>
#include <vector>

namespace fp
{
	struct Jet
	{
		V3 At;               // on the ship: forwards, right and up
		V3 Way;              // which way it blows. The ship goes the other way
		float Size = 1.f;
	};

	class Jets
	{
	public:
		void Read(const std::string& Text);
		bool IsEmpty() const { return All.empty(); }

		/** Push is metres a second every second, and Twist radians the same way: nose right, nose up, and right wing down. Both are as the
		 *  ship sees them. Out gets how hard each jet is working, from 0 to 1. Whatever pushes forwards is left to the engines. */
		void Work(V3 Push, const V3& Twist, std::vector<float>& Out) const;
		/** What the ship gets when they work like that, on the same scale: for the tests. */
		void Gives(const std::vector<float>& Work_, V3& Push, V3& Twist) const;

		std::vector<Jet> All;

	private:
		struct Row
		{
			float Does[6];
		};
		std::vector<Row> Rows;   // what each one does by itself: three ways of pushing and three of turning
		float Arm = 1.f;         // how far from the middle they are, more or less
	};
}
