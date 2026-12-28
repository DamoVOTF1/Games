// What stands where: trees, stands and the people in them, signs, lights, and things that move about by themselves.
// No Unreal types in here.
#pragma once

#include "Scenery/Land.h"

#include <string>
#include <vector>

namespace moto
{
	/** Which material something needs. */
	enum class Stuff
	{
		Solid,  // painted, and takes two colours
		Leaves, // moves in the wind
		People, // jump up and down
		Cloth,  // flaps
		Sign,   // one of the pictures in Signs.png
		Light   // shines after dark
	};

	/** One copy of a model. */
	struct Copy
	{
		Place At;
		float Size = 1.f;
		V3 Main{1.f, 1.f, 1.f};
		V3 Second{1.f, 1.f, 1.f};
		int Picture = 0; // for signs
	};

	/** Every copy of one model. */
	struct Batch
	{
		std::string Model;
		Stuff Made = Stuff::Solid;
		bool bShadow = true;
		float Far = 0.f; // metres away at which they are left out, or 0 for never
		std::vector<Copy> Copies;
	};

	struct Lamp
	{
		V3 At;
		V3 Way;
	};

	class Layout
	{
	public:
		Layout(const Tuning& Tune, const Track& On, const Land& Ground);

		std::vector<Batch> Batches;
		std::vector<Lamp> Lamps;
		/** Things that move, one copy each. Where to is worked out by Move. */
		std::vector<Batch> Movers;
		/** Puts every mover where it is at that moment. Leader is where the front of the race is, for the helicopter. */
		void Move(float Seconds, const V3& Leader, float GateDown);
		/** Where a burst of flame comes out, in pairs either side of a jump, and how far into the lap that is. */
		struct Flame
		{
			float S;
			V3 At;
		};
		std::vector<Flame> Flames;
		V3 LightHouse; // the lamp
		V3 Fireworks;

	private:
		Batch& For(const std::string& Model, Stuff Made, bool bShadow, float Far);
		void Stands(const Track& On, const Land& Ground);
		void People(const Track& On, const Land& Ground);
		void Edges(const Track& On, const Land& Ground);
		void Plants(const Tuning& Tune, const Track& On);
		void Landmarks(const Track& On, const Land& Ground);
		Copy Bright();
		void Seat(const Place& Stand);

		std::vector<V3> Colours; // people's clothes, flags and balloons
		Random Dice{77};
		struct Way
		{
			int Kind;
			V3 At;
			float Turn;
			float Phase;
		};
		std::vector<Way> Ways; // one for each mover
		std::vector<Place> Gates;
		V3 Copter;
		float CopterTurn = 0.f;
		bool bCopter = false;
	};
}
