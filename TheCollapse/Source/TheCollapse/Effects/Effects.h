// What spells look like: fire, ice, lightning and the rest, as lists of pictures, solid things and lights for something else to draw.
// Knows nothing about Unreal, so that Tools/effects/show.cpp can draw the same lists without it. Units are blocks, with Z up.
#pragma once

#include "Gameplay/Simulation.h"

#include <cstdint>
#include <map>
#include <vector>

namespace collapse
{
	struct Vec3
	{
		float X = 0.f;
		float Y = 0.f;
		float Z = 0.f;
		Vec3 operator+(const Vec3& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
		Vec3 operator-(const Vec3& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
		Vec3 operator*(float S) const { return {X * S, Y * S, Z * S}; }
		float Dot(const Vec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
		Vec3 Cross(const Vec3& O) const { return {Y * O.Z - Z * O.Y, Z * O.X - X * O.Z, X * O.Y - Y * O.X}; }
		float Length() const;
		Vec3 Unit() const;
	};

	/** What a spell is made of. In Models.ini as Look. */
	enum class Element : uint8_t { Arcane, Fire, Ice, Lightning, Life, Blood, Holy, Ward, Earth, Speed, Time, Light, Gold };

	/** The pictures, Content/Textures/Fx_*.png, in the order they are drawn: what lies on the floor first. */
	enum class Art : uint8_t { Scorch, Frost, Rune, Wave, Swirl, Smoke, Blast, Flame, Crackle, Bubble, Glow, Streak, Star, Bits, Count };
	/** And the models, Content/Models/Fx_*.mesh. */
	enum class Lump : uint8_t { Spear, Crystals0, Crystals1, Splinter, Meteor, Count };

	class Effects
	{
	public:
		static constexpr int Arts = static_cast<int>(Art::Count);
		static constexpr int Lumps = static_cast<int>(Lump::Count);
		static const char* NameOf(Art Which);
		static const char* NameOf(Lump Which);
		/** How many pictures there are in a file, across and down. */
		static int Across(Art Which);

		struct Tint
		{
			float R = 1.f;
			float G = 1.f;
			float B = 1.f;
			Tint operator*(float S) const { return {R * S, G * S, B * S}; }
		};

		// ---- What there is to draw this frame.
		struct Sheet
		{
			Art What = Art::Glow;
			int Frame = 0;
			Vec3 Middle;
			Vec3 Right; // both a unit long
			Vec3 Up;
			float Wide = 1.f;
			float High = 1.f;
			Tint Shine;
			float Solid = 1.f; // how much of what is behind it a picture that hides anything hides
			float Depth = 0.f; // for putting them in order
		};
		struct Body
		{
			Lump What = Lump::Splinter;
			Vec3 At;
			Vec3 Ahead{1.f, 0.f, 0.f}; // where its X goes
			Vec3 Up{0.f, 0.f, 1.f};
			Vec3 Size{1.f, 1.f, 1.f};
		};
		struct Lamp
		{
			Vec3 At;
			Tint Shine;
			float Strength = 1.f;
			float Reach = 3.f; // in blocks
		};
		/** Bits of floor to throw about. */
		struct Rubble
		{
			Vec At;
			int Count = 0;
			float Force = 1.f;
		};
		std::vector<Sheet> Sheets;
		std::vector<Body> Bodies;
		std::vector<Lamp> Lamps;
		std::vector<Rubble> Rubbles;

		/** Which way the camera looks, in degrees, and what each spell is made of. */
		void Setup(const Tuning& Tune, const HeroRules& Rules);
		void Clear();
		/** Works out everything above. Dt is real seconds since the last time. */
		void Follow(const Simulation& Sim, const std::vector<Event>& Events, float Dt);
		size_t Busy() const { return Bits.size() + Bolts.size() + Solids.size(); }

	private:
		/** How a picture hangs in the air. */
		enum class Lies : uint8_t { Facing, Flat, Standing, Along };
		struct Bit
		{
			Art What = Art::Glow;
			int Frame = 0;
			float Rate = 0.f; // frames a second
			bool Loops = false;
			Lies How = Lies::Facing;
			Vec3 Pos;
			Vec3 Vel;
			float Fall = 0.f; // blocks a second, each second
			float Drag = 0.f; // share of its speed lost each second, more or less
			bool Bounces = false;
			float Age = 0.f; // below 0 until it is its turn
			float Span = 1.f;
			float Wide = 1.f; // when it starts
			float Ends = 1.f; // and when it goes
			float Tall = 1.f; // times as high as it is wide
			float Eased = 1.f; // below 1 grows quickly at first and then slows down
			float Turn = 0.f;
			float Spin = 0.f;
			Tint From;
			Tint To;
			float Solid = 1.f;
			float In = 0.08f;  // share of its life that it takes to come up
			float Out = 0.5f;  // and when it starts to go
			Vec3 Way{1.f, 0.f, 0.f}; // for Along, if it is not where it is going
			float Trail = 0.f; // for Along: seconds of its own speed that it is long
			int Home = -1;     // a unit it makes for
		};
		struct Bolt
		{
			Vec3 From;
			Vec3 To;
			float Age = 0.f;
			float Span = 0.3f;
			float Thick = 0.05f;
			float Jag = 0.16f;
			int Forks = 3;
			uint32_t Seed = 0;
			Tint Shine;
		};
		struct Chunk
		{
			Lump What = Lump::Splinter;
			Vec3 Pos;
			Vec3 Vel;
			Vec3 Ahead{1.f, 0.f, 0.f};
			Vec3 Axis{0.f, 0.f, 1.f};
			float Spin = 0.f;
			float Fall = 0.f;
			float Age = 0.f;
			float Span = 1.f;
			float Grows = 0.f; // seconds to come up out of the floor
			float Size = 1.f;
			bool Lands = false;
		};
		struct Flash
		{
			Lamp What;
			float Age = 0.f;
			float Span = 0.3f;
		};

		// ---- The bits things are made of
		float Rand(float From, float To);
		Vec3 Any(float Flat, float Up); // anywhere in a flattened ball
		int Often(float Rate);          // how many of something that happens so many times a second happen this frame
		void Add(const Bit& What) { Bits.push_back(What); }
		void Light(const Vec3& At, const Tint& Shine, float Strength, float Reach, float Span);
		void Flames(const Vec3& At, const Vec3& Vel, float Size, float Span);
		void Embers(const Vec3& At, int Count, float Force);
		void Sparks(const Vec3& At, const Tint& Shine, int Count, float Force, float Fall, float Long);
		void Smoke(const Vec3& At, const Vec3& Vel, float From, float To, float Span, const Tint& Shade, float Solid, float Wait = 0.f);
		void Mist(const Vec3& At, const Vec3& Vel, float From, float To, float Span, float Solid);
		void Flakes(const Vec3& At, int Count, float Spread, float Size = 0.16f);
		void Splinters(const Vec3& At, int Count, float Force, float Size);
		void Ground(Art What, int Frame, Vec At, float Wide, const Tint& Shine, float Solid, float Span, float Wait = 0.f);
		void Ripple(Vec At, float Radius, const Tint& Shine, float Span, float Wait = 0.f);
		void Zap(const Vec3& From, const Vec3& To, const Tint& Shine, float Thick, int Forks, float Span, float Wait = 0.f);
		void Circle(Vec At, int Which, float Wide, const Tint& Shine, float Span);

		// ---- Whole spells
		void Explode(Vec At, float Radius);
		void Freeze(Vec At, float Radius, bool Grown);
		void Eruption(Vec At, float Radius);
		void Thunder(Vec At, float Radius, const Tint& Shine);
		void Earthed(const Vec3& At, float Size, const Tint& Shine);
		void Cast(const Simulation& Sim, const Event& What);
		void Hit(const Simulation& Sim, Vec At, int Spell, Vec Way, int By);
		void Vanish(Vec From, Vec To);
		void Mended(Vec At, float Grand);
		void ShowShot(const Simulation& Sim, const Shot& One);
		void ShowStrike(const Simulation& Sim, const collapse::Strike& One);
		void ShowUnit(const Simulation& Sim, const Unit& One);
		void ShowPatch(const Patch& One);
		void Ball(const Vec3& At, const Vec3& Vel, float Size);

		// ---- Putting it on the screen
		void Put(Art What, int Frame, const Vec3& At, Lies How, const Vec3& Way, float Wide, float High, float Turn, const Tint& Shine, float Solid);
		void Lamplight(const Vec3& At, const Tint& Shine, float Strength, float Reach) { Lamps.push_back({At, Shine, Strength, Reach}); }
		void Draw(const Bit& One);
		void Draw(const Bolt& One);
		Element Of(int Spell) const { return Spell >= 0 && Spell < static_cast<int>(Made.size()) ? Made[Spell] : Element::Arcane; }
		static Tint ColourOf(Element Which);

		std::vector<Element> Made; // for each spell
		std::vector<Bit> Bits;
		std::vector<Bolt> Bolts;
		std::vector<Chunk> Solids;
		std::vector<Flash> Flashes;
		std::map<int, Vec3> Homes; // where every unit is, for what is making for one
		Random Dice{4711};
		Vec3 Right;
		Vec3 Up;
		Vec3 Back; // towards the camera
		float Clock = 0.f;
		float Step = 0.f;
	};
}
