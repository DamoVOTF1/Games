// The ground as shapes to draw: the track itself, and the land for as far as you can see. No Unreal types in here.
#pragma once

#include "Track/Track.h"

#include <vector>

namespace moto
{
	/** One piece of ground. Colours are as light is added up, not as a screen shows them. */
	struct Mesh
	{
		std::vector<V3> Points;
		std::vector<V3> Normals;
		std::vector<V3> Tangents; // the way the texture goes across
		std::vector<V3> Colours;
		std::vector<float> Worn; // 1 where bikes ride, 0 where they do not
		std::vector<float> U;
		std::vector<float> V;
		std::vector<int> Corners; // three for each triangle
	};

	/** The colours land can have, read from World.ini. */
	struct Palette
	{
		V3 Grass, Dry, Dirt, RedDirt, Sand, PaleSand, Rock, RedRock, RedRockDark, SeaBed;
		explicit Palette(const Tuning& Tune);
		static V3 Hex(const std::string& Text);
	};

	class Land
	{
	public:
		Land(const Tuning& Tune, const Track& On);

		/** The lap and the start straight, in pieces. */
		std::vector<Mesh> TrackPieces() const;
		/** Everything else, in pieces. */
		std::vector<Mesh> LandPieces() const;
		/** Height of what is drawn, beside the track. */
		float Height(float S, float D) const;
		/** What colour the ground is there. */
		V3 Colour(float X, float Y, float Z, float Steep) const;

	private:
		Mesh Ribbon(float From, float To) const;
		V3 DirtAt(float S) const;

		const Track& On;
		Palette Paint;
	};
}
