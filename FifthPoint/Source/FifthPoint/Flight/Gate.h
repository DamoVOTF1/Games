// The crossing, worked out for any moment of it: the dead place in between, the way out tearing open, and it closing behind.
// Only where things are and how bright. World/SpaceWorld.cpp draws it, and Tools/preview does too.
#pragma once

#include "Rules/Basics.h"

#include <vector>

namespace fp
{
	/** A point of light, or a streak if Long is more than Wide. */
	struct Spark
	{
		V3 At;
		V3 Way;
		float Wide = 1.f;
		float Long = 0.f;
		V3 Colour;
	};

	/** One of the things that are made of light and turn. Size is in metres: how deep, and how wide each way. */
	struct Veil
	{
		enum class Shapes { Funnel, Disc } Shape = Shapes::Funnel;
		V3 Size;
		float Turn = 0.f;     // radians about the way out
		float Slide = 0.f;    // how far its picture has run down into the middle
		V3 Colour;
		float X = 0.f;        // where its rim is
	};

	class Gate
	{
	public:
		/** Seconds: in the dark until Mouth, outside from then on, and the ship comes through at Out. */
		static constexpr float Mouth = 8.0f, Out = 9.75f, Crossing = 13.0f, Shut = 15.6f;
		/** How fast that clock runs against a real one. */
		static constexpr float Rate = 1.38f;
		/** How far it is, in metres, from where the picture starts to the way out. The same as in Tools/models/passage.py. */
		static constexpr float Length = 5200.f;
		static constexpr int Veils = 5;

		/** How far along at this moment, and how fast. */
		static float Along(float Clock);
		static float Speed(float Clock);

		/** Lightning in the dark, for whoever has to make a noise about it. */
		static float Thunder(float Clock);
		/** How much of the screen is nothing but light, at the moment it goes through. */
		static float Blank(float Clock);
		/** Where the ship is on its way up the throat, behind where the player will be given it. 0 once it is out. */
		static float Behind(float Clock) { return Clock < Out ? (Clock - Out) * 420.f : 0.f; }

		/** Everything below is as it is at this moment. */
		/** Held is how long it has been kept open at this moment, for a way that somebody else is going through: the light goes on moving. */
		void Set(float Clock, float Held = 0.f);

		bool bInside = false;     // in subspace
		bool bOpen = false;       // the way out can be seen from outside
		Place Lane;               // where the start of it is by now, for a ship that stays where it is
		float Flash = 0.f;        // lightning, 0 to 1 and a bit
		float Dawn = 0.f;         // light from the way out: 0 in the dark, 1 as it goes by
		float Open = 0.f;         // how far open it is, from outside
		Veil Layers[Veils];
		float Dark = 0.f;         // how wide the black in the middle of it is
		std::vector<Spark> Sparks;
		V3 LampAt;                // one real light, for whatever is near enough to be lit
		V3 LampColour;
		float Lamp = 0.f;
		float Shake = 0.f;

	private:
		void Within(float Clock);
		void Without(float Clock, float Held);
		void Bolt(const V3& A, const V3& B, float Wide, float Wild, const V3& Colour, Random& Dice);
	};
}
