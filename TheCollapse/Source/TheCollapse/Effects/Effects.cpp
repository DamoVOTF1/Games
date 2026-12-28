#include "Effects/Effects.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	namespace
	{
		constexpr float Pi = 3.14159265f;

		using Tint = Effects::Tint;

		// Light of its own is well over 1, so that it blooms.
		const Tint Hot{1.f, 0.42f, 0.10f};
		const Tint Cold{0.42f, 0.78f, 1.f};
		const Tint Pale{0.80f, 0.95f, 1.f};
		const Tint Volts{0.40f, 0.62f, 1.f};
		const Tint Violet{0.36f, 0.26f, 1.f};
		const Tint Magic{0.60f, 0.26f, 1.f};
		const Tint Living{0.24f, 1.f, 0.36f};
		const Tint Golden{1.f, 0.72f, 0.24f};
		const Tint Gore{1.f, 0.05f, 0.09f};
		const Tint White{1.f, 1.f, 1.f};

		Tint Mix(const Tint& A, const Tint& B, float T)
		{
			return {A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T};
		}

		float Clamp01(float X) { return std::max(0.f, std::min(1.f, X)); }

		Vec3 On(Vec P, float Z = 0.f) { return {P.X, P.Y, Z}; }

		/** The same turn of the dice every time for the same number. */
		float Chance(uint32_t Seed)
		{
			Seed ^= Seed >> 16;
			Seed *= 0x7feb352du;
			Seed ^= Seed >> 15;
			Seed *= 0x846ca68bu;
			Seed ^= Seed >> 16;
			return static_cast<float>(Seed & 0xFFFFFFu) / 16777215.f;
		}
	}

	float Vec3::Length() const { return std::sqrt(Dot(*this)); }

	Vec3 Vec3::Unit() const
	{
		const float Long = Length();
		return Long > 1e-6f ? *this * (1.f / Long) : Vec3{1.f, 0.f, 0.f};
	}

	const char* Effects::NameOf(Art Which)
	{
		static const char* const Names[Arts] = {"Scorch", "Frost", "Rune", "Wave", "Swirl", "Smoke", "Blast", "Flame", "Crackle", "Bubble", "Glow", "Streak", "Star", "Bits"};
		return Names[static_cast<int>(Which)];
	}

	const char* Effects::NameOf(Lump Which)
	{
		static const char* const Names[Lumps] = {"Spear", "Crystals_0", "Crystals_1", "Splinter", "Meteor"};
		return Names[static_cast<int>(Which)];
	}

	int Effects::Across(Art Which)
	{
		static const int Many[Arts] = {2, 2, 2, 1, 1, 2, 6, 4, 2, 2, 1, 1, 1, 4};
		return Many[static_cast<int>(Which)];
	}

	void Effects::Setup(const Tuning& Tune, const HeroRules& Rules)
	{
		static const char* const Names[] = {"Arcane", "Fire", "Ice", "Lightning", "Life", "Blood", "Holy", "Ward", "Earth", "Speed", "Time", "Light", "Gold"};
		Made.clear();
		for (const SpellDef& Spell : Rules.Spells)
		{
			const std::string Look = Tune.Text("Models", "Spell." + Spell.Id, "Look");
			Element What = Element::Arcane;
			for (int I = 0; I < static_cast<int>(std::size(Names)); ++I)
			{
				What = Look == Names[I] ? static_cast<Element>(I) : What;
			}
			Made.push_back(What);
		}
		const float Tilt = Tune.Number("Camera", "View", "Tilt") * Pi / 180.f;
		const float Turn = Tune.Number("Camera", "View", "Turn") * Pi / 180.f;
		Right = {-std::sin(Turn), std::cos(Turn), 0.f};
		Up = {std::sin(Tilt) * std::cos(Turn), std::sin(Tilt) * std::sin(Turn), std::cos(Tilt)};
		Back = {-std::cos(Tilt) * std::cos(Turn), -std::cos(Tilt) * std::sin(Turn), std::sin(Tilt)};
	}

	void Effects::Clear()
	{
		Bits.clear();
		Bolts.clear();
		Solids.clear();
		Flashes.clear();
		Homes.clear();
		Sheets.clear();
		Bodies.clear();
		Lamps.clear();
		Rubbles.clear();
	}

	Tint Effects::ColourOf(Element Which)
	{
		switch (Which)
		{
		case Element::Fire: return Hot;
		case Element::Ice: return Cold;
		case Element::Lightning: return Volts;
		case Element::Life: return Living;
		case Element::Blood: return Gore;
		case Element::Holy: return Golden;
		case Element::Ward: return {0.22f, 0.52f, 1.f};
		case Element::Earth: return {0.85f, 0.50f, 0.20f};
		case Element::Speed: return {0.72f, 1.f, 0.18f};
		case Element::Time: return {0.20f, 1.f, 0.55f};
		case Element::Light: return {1.f, 0.86f, 0.55f};
		case Element::Gold: return Golden;
		default: return Magic;
		}
	}

	// ---- The bits things are made of -------------------------------------------------

	float Effects::Rand(float From, float To) { return From + (To - From) * Dice.Unit(); }

	Vec3 Effects::Any(float Flat, float Tall)
	{
		const float Way = Rand(0.f, 2.f * Pi);
		const float Lift = Rand(-1.f, 1.f);
		const float Out = std::sqrt(1.f - Lift * Lift) * std::cbrt(Dice.Unit());
		return {std::cos(Way) * Out * Flat, std::sin(Way) * Out * Flat, Lift * Tall};
	}

	int Effects::Often(float Rate)
	{
		const float Due = Rate * Step;
		return static_cast<int>(Due) + (Dice.Unit() < Due - std::floor(Due) ? 1 : 0);
	}

	void Effects::Light(const Vec3& At, const Tint& Shine, float Strength, float Reach, float Span)
	{
		Flashes.push_back({{At, Shine, Strength, Reach}, 0.f, Span});
	}

	void Effects::Flames(const Vec3& At, const Vec3& Vel, float Size, float Span)
	{
		Bit One;
		One.What = Art::Flame;
		One.Frame = Dice.Int(0, 15);
		One.Rate = Rand(17.f, 25.f);
		One.Loops = true;
		One.How = Lies::Standing;
		One.Pos = At;
		One.Vel = Vel;
		One.Drag = 1.5f;
		One.Span = Span;
		One.Wide = Size;
		One.Ends = Size * 0.35f;
		One.Tall = Rand(1.1f, 1.5f);
		One.From = Tint{1.7f, 1.45f, 1.2f};
		One.To = Tint{1.f, 0.55f, 0.35f} * 0.9f;
		One.In = 0.15f;
		One.Out = 0.35f;
		Add(One);
	}

	void Effects::Embers(const Vec3& At, int Count, float Force)
	{
		for (int I = 0; I < Count; ++I)
		{
			Bit One;
			One.What = Art::Streak;
			One.How = Lies::Along;
			One.Pos = At + Any(0.15f, 0.1f);
			One.Vel = Any(3.6f, 1.5f) * Force + Vec3{0.f, 0.f, Rand(1.5f, 6.f) * Force};
			One.Fall = Rand(5.f, 11.f);
			One.Drag = 1.1f;
			One.Bounces = true;
			One.Span = Rand(0.5f, 1.5f);
			One.Wide = Rand(0.10f, 0.22f);
			One.Ends = One.Wide * 0.5f;
			One.Trail = 0.055f;
			One.From = Tint{1.f, 0.75f, 0.32f} * 6.f;
			One.To = Tint{1.f, 0.16f, 0.02f} * 2.5f;
			One.Out = 0.55f;
			Add(One);
		}
	}

	void Effects::Sparks(const Vec3& At, const Tint& Shine, int Count, float Force, float Fall, float Long)
	{
		for (int I = 0; I < Count; ++I)
		{
			Bit One;
			One.What = Art::Streak;
			One.How = Lies::Along;
			One.Pos = At;
			One.Vel = Any(5.f, 4.f) * Force + Vec3{0.f, 0.f, Rand(0.f, 2.5f) * Force};
			One.Fall = Fall;
			One.Drag = 2.6f;
			One.Bounces = Fall > 0.f;
			One.Span = Rand(0.18f, 0.5f);
			One.Wide = Rand(0.09f, 0.17f);
			One.Ends = 0.04f;
			One.Trail = Long;
			One.From = Mix(Shine, White, 0.45f) * 6.f;
			One.To = Shine * 3.f;
			One.Out = 0.4f;
			Add(One);
		}
	}

	void Effects::Smoke(const Vec3& At, const Vec3& Vel, float From, float To, float Span, const Tint& Shade, float Solid, float Wait)
	{
		Bit One;
		One.What = Art::Smoke;
		One.Frame = Dice.Int(0, 3);
		One.Pos = At;
		One.Vel = Vel;
		One.Drag = 1.4f;
		One.Age = -Wait;
		One.Span = Span;
		One.Wide = From;
		One.Ends = To;
		One.Eased = 0.6f;
		One.Turn = Rand(0.f, 2.f * Pi);
		One.Spin = Rand(-0.5f, 0.5f);
		One.From = One.To = Shade;
		One.Solid = Solid;
		One.In = 0.14f;
		One.Out = 0.25f;
		Add(One);
	}

	void Effects::Mist(const Vec3& At, const Vec3& Vel, float From, float To, float Span, float Solid)
	{
		Smoke(At, Vel, From, To, Span, Tint{0.17f, 0.36f, 0.58f}, Solid * 0.75f);
	}

	void Effects::Flakes(const Vec3& At, int Count, float Spread, float Size)
	{
		for (int I = 0; I < Count; ++I)
		{
			Bit One;
			One.What = Art::Bits;
			One.Frame = Dice.Int(2, 3);
			One.Pos = At + Any(Spread, Spread * 0.6f);
			One.Vel = Any(0.5f, 0.3f) + Vec3{0.f, 0.f, -0.35f};
			One.Drag = 0.4f;
			One.Span = Rand(0.8f, 1.7f);
			One.Wide = One.Ends = Size * Rand(0.6f, 1.25f);
			One.Turn = Rand(0.f, Pi);
			One.Spin = Rand(-1.6f, 1.6f);
			One.From = Pale * 1.9f;
			One.To = Cold * 1.3f;
			One.In = 0.2f;
			Add(One);
		}
	}

	void Effects::Splinters(const Vec3& At, int Count, float Force, float Size)
	{
		for (int I = 0; I < Count; ++I)
		{
			Chunk One;
			One.What = Lump::Splinter;
			One.Pos = At + Any(0.12f, 0.12f);
			One.Vel = Any(3.4f, 1.2f) * Force + Vec3{0.f, 0.f, Rand(1.5f, 5.f) * Force};
			One.Ahead = Any(1.f, 1.f).Unit();
			One.Axis = Any(1.f, 1.f).Unit();
			One.Spin = Rand(5.f, 16.f);
			One.Fall = 13.f;
			One.Span = Rand(0.7f, 1.4f);
			One.Size = Size * Rand(0.5f, 1.2f);
			One.Lands = true;
			Solids.push_back(One);
		}
	}

	void Effects::Ground(Art What, int Frame, Vec At, float Wide, const Tint& Shine, float Solid, float Span, float Wait)
	{
		Bit One;
		One.What = What;
		One.Frame = Frame;
		One.How = Lies::Flat;
		// Each kind has its own height, so that they do not fight over the floor.
		One.Pos = On(At, 0.030f + 0.012f * static_cast<float>(static_cast<int>(What)) + Rand(0.f, 0.008f));
		One.Age = -Wait;
		One.Span = Span;
		One.Wide = Wide * 0.75f;
		One.Ends = Wide;
		One.Eased = 0.12f;
		One.Turn = Rand(0.f, 2.f * Pi);
		One.From = One.To = Shine;
		One.Solid = Solid;
		One.In = 0.02f;
		One.Out = 0.55f;
		Add(One);
	}

	void Effects::Ripple(Vec At, float Radius, const Tint& Shine, float Span, float Wait)
	{
		Bit One;
		One.What = Art::Wave;
		One.How = Lies::Flat;
		One.Pos = On(At, 0.09f);
		One.Age = -Wait;
		One.Span = Span;
		One.Wide = Radius * 0.3f;
		One.Ends = Radius * 2.2f;
		One.Eased = 0.5f;
		One.Turn = Rand(0.f, 2.f * Pi);
		One.From = Shine;
		One.To = Shine * 0.3f;
		One.In = 0.f;
		One.Out = 0.25f;
		Add(One);
	}

	void Effects::Zap(const Vec3& From, const Vec3& To, const Tint& Shine, float Thick, int Forks, float Span, float Wait)
	{
		Bolt One;
		One.From = From;
		One.To = To;
		One.Age = -Wait;
		One.Span = Span;
		One.Thick = Thick;
		One.Jag = 0.15f;
		One.Forks = Forks;
		One.Seed = static_cast<uint32_t>(Dice.Int(1, 1 << 28));
		One.Shine = Shine;
		Bolts.push_back(One);
	}

	void Effects::Circle(Vec At, int Which, float Wide, const Tint& Shine, float Span)
	{
		Bit One;
		One.What = Art::Rune;
		One.Frame = Which;
		One.How = Lies::Flat;
		One.Pos = On(At, 0.07f);
		One.Span = Span;
		One.Wide = Wide * 0.55f;
		One.Ends = Wide;
		One.Eased = 0.3f;
		One.Turn = Rand(0.f, 2.f * Pi);
		One.Spin = 0.9f;
		One.From = Mix(Shine, White, 0.2f) * 2.6f;
		One.To = Shine * 1.4f;
		One.In = 0.08f;
		One.Out = 0.45f;
		Add(One);
	}

	// ---- Whole spells ----------------------------------------------------------------

	/** Fire, all at once. */
	void Effects::Explode(Vec At, float Radius)
	{
		const float Grand = std::min(1.f, Radius / 3.5f);
		const int Many = Radius < 1.6f ? 1 : Radius < 3.f ? 3 : 6;
		for (int I = 0; I < Many; ++I)
		{
			// The first goes off in the middle, and sets off others round it.
			Bit One;
			One.What = Art::Blast;
			One.Rate = 36.f / (0.75f + 0.55f * Grand);
			const float Way = 2.f * Pi * static_cast<float>(I) / static_cast<float>(std::max(1, Many - 1)) + 0.6f;
			const float Out = I == 0 ? 0.f : Radius * Rand(0.42f, 0.60f);
			One.Pos = On(At, 0.35f + 0.22f * Radius) + Vec3{std::cos(Way) * Out, std::sin(Way) * Out, I == 0 ? 0.f : -0.12f * Radius};
			One.Age = I == 0 ? 0.f : -Rand(0.03f, 0.17f);
			One.Span = 36.f / One.Rate;
			One.Wide = One.Ends = (I == 0 ? 2.35f : Rand(1.1f, 1.5f)) * Radius * (Many == 1 ? 1.15f : 1.f);
			One.Turn = I == 0 ? Rand(-0.4f, 0.4f) : Rand(-0.9f, 0.9f);
			One.From = Tint{2.1f, 1.7f, 1.35f} * (I == 0 ? 1.f - 0.25f * Grand : 0.62f);
			One.To = White * 0.25f;
			One.In = 0.f;
			One.Out = 0.55f;
			Add(One);
		}
		Bit Flare;
		Flare.What = Art::Glow;
		Flare.Pos = On(At, 0.6f);
		Flare.Span = 0.22f;
		Flare.Wide = Radius * 3.f;
		Flare.Ends = Radius * 5.5f;
		Flare.From = Tint{1.f, 0.46f, 0.13f} * (1.5f - 0.8f * Grand);
		Flare.To = Hot * 0.2f;
		Flare.In = 0.f;
		Flare.Out = 0.f;
		Add(Flare);
		Ripple(At, Radius * 1.25f, Tint{1.f, 0.55f, 0.22f} * 2.6f, 0.34f + 0.10f * Radius);
		Ground(Art::Scorch, Dice.Int(0, 1), At, Radius * 2.3f, White, 0.95f, 9.f);
		Ground(Art::Scorch, Dice.Int(2, 3), At, Radius * 2.0f, White * 5.f, 0.f, 3.2f + Radius * 0.6f, 0.12f);
		Embers(On(At, 0.4f), 12 + static_cast<int>(16.f * Radius), 0.75f + 0.28f * Radius);
		const int Puffs = 5 + static_cast<int>(3.f * Radius);
		for (int I = 0; I < Puffs; ++I)
		{
			const float Way = 2.f * Pi * (static_cast<float>(I) + Rand(-0.3f, 0.3f)) / static_cast<float>(Puffs);
			const Vec3 Out{std::cos(Way), std::sin(Way), 0.f};
			Smoke(On(At, 0.2f) + Out * (Radius * 0.55f), Out * (1.1f * Radius) + Vec3{0.f, 0.f, 0.5f}, 0.5f * Radius, 0.95f * Radius, Rand(1.0f, 1.9f), Tint{0.12f, 0.10f, 0.09f}, 0.55f, 0.10f);
		}
		for (int I = 0; I < 3 + static_cast<int>(2.f * Radius); ++I)
		{
			Smoke(On(At, 0.7f) + Any(Radius * 0.35f, 0.2f), {Rand(-0.3f, 0.3f), Rand(-0.3f, 0.3f), Rand(0.9f, 1.8f)}, 0.45f * Radius, 1.1f * Radius, Rand(1.6f, 2.8f), Tint{0.08f, 0.07f, 0.065f}, 0.5f, Rand(0.25f, 0.6f));
		}
		if (Radius > 1.4f)
		{
			// Some of it goes on burning.
			for (int I = 0; I < static_cast<int>(3.f * Radius); ++I)
			{
				const float Way = Rand(0.f, 2.f * Pi);
				const float Out = Radius * std::sqrt(Rand(0.02f, 0.75f));
				const float Size = Rand(0.35f, 0.75f);
				Flames({At.X + std::cos(Way) * Out, At.Y + std::sin(Way) * Out, Size * 0.55f}, {}, Size, Rand(1.0f, 2.8f));
			}
		}
		Light(On(At, 1.1f), Hot, 9.f + 5.f * Radius, 4.f + 2.4f * Radius, 0.45f + 0.15f * Radius);
		Light(On(At, 0.5f), Hot, 2.5f, 2.f + 1.2f * Radius, 2.6f);
		Rubbles.push_back({At, static_cast<int>(6.f + 11.f * Radius), 0.8f + 0.25f * Radius});
	}

	/** Ice, landing. Grown leaves some of it standing there. */
	void Effects::Freeze(Vec At, float Radius, bool Grown)
	{
		Ground(Art::Frost, Dice.Int(0, 3), At, Radius * 2.4f, White * 0.7f, 1.f, 4.5f);
		Ripple(At, Radius * 1.15f, Cold * 1.6f, 0.32f);
		Splinters(On(At, 0.35f), 5 + static_cast<int>(7.f * Radius), 0.65f + 0.22f * Radius, 0.75f);
		for (int I = 0; I < 6 + static_cast<int>(6.f * Radius); ++I)
		{
			// Powder.
			Bit One;
			One.What = Art::Bits;
			One.Frame = 6;
			One.Pos = On(At, 0.4f);
			One.Vel = Any(3.2f, 1.6f) + Vec3{0.f, 0.f, Rand(0.5f, 3.f)};
			One.Fall = 6.f;
			One.Drag = 1.8f;
			One.Span = Rand(0.35f, 0.8f);
			One.Wide = Rand(0.12f, 0.26f);
			One.Ends = One.Wide * 0.6f;
			One.Turn = Rand(0.f, 2.f * Pi);
			One.Spin = Rand(-9.f, 9.f);
			One.From = Pale * 2.4f;
			One.To = Cold * 1.2f;
			Add(One);
		}
		for (int I = 0; I < 4 + static_cast<int>(3.f * Radius); ++I)
		{
			Mist(On(At, 0.25f) + Any(Radius * 0.5f, 0.1f), Any(1.3f * Radius, 0.1f) + Vec3{0.f, 0.f, 0.15f}, 0.45f + 0.25f * Radius, 0.9f + 0.6f * Radius, Rand(0.9f, 1.7f), 0.34f);
		}
		Flakes(On(At, 0.7f), 5 + static_cast<int>(5.f * Radius), Radius * 0.7f + 0.2f);
		Bit Glint;
		Glint.What = Art::Star;
		Glint.Pos = On(At, 0.45f);
		Glint.Span = 0.22f;
		Glint.Wide = 0.8f + Radius;
		Glint.Ends = 0.3f;
		Glint.From = Pale * 3.f;
		Glint.To = Cold;
		Glint.In = 0.f;
		Glint.Out = 0.1f;
		Add(Glint);
		Light(On(At, 0.7f), Cold, 4.f + 2.f * Radius, 3.f + 1.4f * Radius, 0.4f);
		if (Grown)
		{
			Chunk One;
			One.What = Dice.Int(0, 1) == 0 ? Lump::Crystals0 : Lump::Crystals1;
			One.Pos = On(At);
			const float Way = Rand(0.f, 2.f * Pi);
			One.Ahead = {std::cos(Way), std::sin(Way), 0.f};
			One.Size = 0.42f + 0.14f * Radius;
			One.Grows = 0.10f;
			One.Span = Rand(1.0f, 1.6f);
			Solids.push_back(One);
		}
	}

	/** Ice coming up out of the floor all round. */
	void Effects::Eruption(Vec At, float Radius)
	{
		for (float Out = 0.75f; Out < Radius + 0.1f; Out += 0.62f)
		{
			const int Many = std::max(5, static_cast<int>(2.f * Pi * Out / 0.72f));
			const float First = Rand(0.f, 2.f * Pi);
			for (int I = 0; I < Many; ++I)
			{
				const float Way = First + 2.f * Pi * (static_cast<float>(I) + Rand(-0.25f, 0.25f)) / static_cast<float>(Many);
				const float Far = Out + Rand(-0.14f, 0.14f);
				const Vec3 Side{std::cos(Way), std::sin(Way), 0.f};
				Chunk One;
				One.What = Dice.Int(0, 1) == 0 ? Lump::Crystals0 : Lump::Crystals1;
				One.Pos = On(At) + Side * Far;
				// Leans away from whoever did it.
				One.Axis = (Vec3{0.f, 0.f, 1.f} + Side * 0.45f).Unit();
				One.Ahead = {-Side.Y, Side.X, 0.f};
				One.Age = -0.055f * Out - Rand(0.f, 0.03f);
				One.Size = Rand(0.55f, 0.85f) * (0.75f + 0.35f * Out / Radius);
				One.Grows = 0.09f;
				One.Span = Rand(0.9f, 1.5f);
				Solids.push_back(One);
				if (I % 2 == 0)
				{
					Smoke(One.Pos + Vec3{0.f, 0.f, 0.3f}, Side * 1.2f + Vec3{0.f, 0.f, 0.5f}, 0.5f, 1.3f, Rand(0.8f, 1.5f), Tint{0.17f, 0.36f, 0.58f}, 0.26f, -One.Age);
				}
			}
		}
		Ground(Art::Frost, Dice.Int(0, 3), At, Radius * 2.5f, White * 0.7f, 1.f, 5.5f);
				Ripple(At, Radius * 1.2f, Pale * 2.4f, 0.42f);
		Ripple(At, Radius * 0.8f, Cold * 1.6f, 0.5f, 0.09f);
		Splinters(On(At, 0.4f), 26, 1.35f, 0.9f);
		Flakes(On(At, 0.9f), 26, Radius * 0.8f, 0.2f);
		Light(On(At, 1.2f), Cold, 9.f, 8.f, 0.7f);
		Rubbles.push_back({At, 10, 0.9f});
	}

	/** Where lightning goes to ground in somebody. */
	void Effects::Earthed(const Vec3& At, float Size, const Tint& Shine)
	{
		for (int I = 0; I < 3; ++I)
		{
			Bit One;
			One.What = Art::Crackle;
			One.Frame = Dice.Int(0, 3);
			One.Rate = 26.f;
			One.Loops = true;
			One.How = I == 0 ? Lies::Flat : Lies::Facing;
			One.Pos = I == 0 ? Vec3{At.X, At.Y, 0.10f} : At;
			One.Age = I == 2 ? -0.09f : 0.f;
			One.Span = I == 0 ? 0.42f : 0.20f;
			One.Wide = Size * (I == 0 ? 1.7f : 1.15f);
			One.Ends = One.Wide * 1.15f;
			One.Turn = Rand(0.f, 2.f * Pi);
			One.From = Mix(Shine, White, 0.55f) * 4.5f;
			One.To = Violet * 2.f;
			One.In = 0.f;
			One.Out = 0.3f;
			Add(One);
		}
		Bit Flare;
		Flare.What = Art::Star;
		Flare.Pos = At;
		Flare.Span = 0.13f;
		Flare.Wide = Size * 1.6f;
		Flare.Ends = Size * 0.7f;
		Flare.Turn = Rand(0.f, Pi);
		Flare.From = Mix(Shine, White, 0.6f) * 5.f;
		Flare.To = Shine * 2.f;
		Flare.In = 0.f;
		Flare.Out = 0.2f;
		Add(Flare);
		Sparks(At, Shine, 9 + static_cast<int>(6.f * Size), 0.7f + 0.3f * Size, 14.f, 0.045f);
		Light(At + Vec3{0.f, 0.f, 0.3f}, Volts, 7.f, 3.5f + 1.5f * Size, 0.22f);
	}

	/** Out of the sky. */
	void Effects::Thunder(Vec At, float Radius, const Tint& Shine)
	{
		const Vec3 Sky = On(At, 9.f) + Vec3{Rand(-1.4f, 1.4f), Rand(-1.4f, 1.4f), 0.f};
		Zap(Sky, On(At, 0.05f), Shine, 0.105f, 9, 0.34f);
		Zap(Sky + Any(0.5f, 0.f), On(At, 0.05f) + Any(0.25f, 0.f), Shine, 0.045f, 4, 0.22f, 0.05f);
		Earthed(On(At, 0.25f), Radius * 1.7f, Shine);
		Bit Ball;
		Ball.What = Art::Glow;
		Ball.Pos = On(At, 0.3f);
		Ball.Span = 0.26f;
		Ball.Wide = Radius * 3.6f;
		Ball.Ends = Radius * 5.f;
		Ball.From = Mix(Volts, White, 0.35f) * 2.6f;
		Ball.To = Violet * 0.3f;
		Ball.In = 0.f;
		Ball.Out = 0.f;
		Add(Ball);
		Ripple(At, Radius * 1.5f, Mix(Volts, White, 0.4f) * 2.6f, 0.28f);
		Ground(Art::Scorch, Dice.Int(0, 1), At, Radius * 1.9f, White, 0.8f, 5.f);
		for (int I = 0; I < 4; ++I)
		{
			Smoke(On(At, 0.2f) + Any(Radius * 0.4f, 0.05f), Any(0.6f, 0.1f) + Vec3{0.f, 0.f, Rand(0.5f, 1.1f)}, 0.35f, 1.0f, Rand(0.8f, 1.5f), Tint{0.17f, 0.18f, 0.23f}, 0.45f, 0.08f);
		}
		Light(On(At, 1.6f), Mix(Volts, White, 0.4f), 17.f, 9.f, 0.26f);
		Rubbles.push_back({At, 7, 1.f});
	}

	void Effects::Mended(Vec At, float Grand)
	{
		for (int I = 0; I < static_cast<int>(8.f + 26.f * Grand); ++I)
		{
			Bit One;
			One.What = Art::Bits;
			One.Frame = 0;
			One.Pos = On(At, 0.1f) + Any(0.45f + 0.3f * Grand, 0.1f);
			One.Vel = {0.f, 0.f, Rand(0.7f, 1.9f)};
			One.Drag = 0.5f;
			One.Age = -Rand(0.f, 0.5f);
			One.Span = Rand(0.7f, 1.3f);
			One.Wide = Rand(0.10f, 0.20f) * (1.f + 0.4f * Grand);
			One.Ends = One.Wide * 0.5f;
			One.From = Mix(Living, White, 0.25f) * 2.6f;
			One.To = Living * 1.6f;
			One.In = 0.15f;
			Add(One);
		}
		Bit Halo;
		Halo.What = Art::Glow;
		Halo.Pos = On(At, 0.6f);
		Halo.Span = 0.8f;
		Halo.Wide = 1.4f + Grand;
		Halo.Ends = 2.f + 1.4f * Grand;
		Halo.From = Living * 0.9f;
		Halo.To = Living * 0.2f;
		Add(Halo);
		Light(On(At, 0.9f), Living, 3.f + 3.f * Grand, 3.f + 2.f * Grand, 0.9f);
	}

	/** Here one moment, and there the next. */
	void Effects::Vanish(Vec From, Vec To)
	{
		for (int End = 0; End < 2; ++End)
		{
			const Vec At = End == 0 ? From : To;
			const float Wait = End == 0 ? 0.f : 0.05f;
			for (int I = 0; I < 2; ++I)
			{
				Bit Hole;
				Hole.What = Art::Swirl;
				Hole.How = I == 0 ? Lies::Flat : Lies::Facing;
				Hole.Pos = On(At, I == 0 ? 0.10f : 0.7f);
				Hole.Age = -Wait;
				Hole.Span = End == 0 ? 0.40f : 0.55f;
				Hole.Wide = End == 0 ? 2.3f : 0.3f;
				Hole.Ends = End == 0 ? 0.1f : 2.3f;
				Hole.Eased = End == 0 ? 1.f : 0.45f;
				Hole.Spin = End == 0 ? 15.f : -9.f;
				Hole.From = Mix(Magic, White, 0.25f) * (I == 0 ? 2.8f : 1.6f);
				Hole.To = Magic * 1.2f;
				Hole.In = 0.f;
				Add(Hole);
			}
			for (int I = 0; I < 14; ++I)
			{
				// Pulled up out of one place, and let down in the other.
				Bit Line;
				Line.What = Art::Streak;
				Line.How = Lies::Along;
				Line.Way = {0.f, 0.f, 1.f};
				Line.Pos = On(At, End == 0 ? 0.3f : 1.8f) + Any(0.42f, 0.3f);
				Line.Vel = {0.f, 0.f, End == 0 ? Rand(2.f, 7.f) : Rand(-6.f, -1.5f)};
				Line.Drag = 1.5f;
				Line.Age = -Wait - Rand(0.f, 0.10f);
				Line.Span = Rand(0.22f, 0.45f);
				Line.Wide = Rand(0.10f, 0.22f);
				Line.Ends = 0.03f;
				Line.Tall = Rand(5.f, 12.f);
				Line.From = Mix(Magic, White, 0.35f) * 4.f;
				Line.To = Violet * 2.f;
				Add(Line);
			}
			Ripple(At, 1.1f, Magic * 2.4f, 0.35f, Wait);
			Sparks(On(At, 0.7f), Magic, 12, 0.6f, 0.f, 0.05f);
			Light(On(At, 0.9f), Magic, 7.f, 4.5f, 0.4f);
		}
		// Something between the two of them.
		const Vec3 Way = On(To, 0.7f) - On(From, 0.7f);
		const int Many = std::min(40, static_cast<int>(Way.Length() * 5.f));
		for (int I = 0; I < Many; ++I)
		{
			Bit One;
			One.What = Art::Star;
			One.Pos = On(From, 0.7f) + Way * (static_cast<float>(I) / static_cast<float>(std::max(1, Many))) + Any(0.2f, 0.3f);
			One.Vel = Any(0.4f, 0.4f);
			One.Age = -0.12f * static_cast<float>(I) / static_cast<float>(std::max(1, Many));
			One.Span = Rand(0.25f, 0.6f);
			One.Wide = Rand(0.15f, 0.4f);
			One.Ends = 0.05f;
			One.From = Mix(Magic, White, 0.3f) * 3.f;
			One.To = Violet;
			Add(One);
		}
	}

	void Effects::Cast(const Simulation& Sim, const Event& What)
	{
		if (What.Amount < 0 || What.Amount >= static_cast<int>(Sim.Rules.Spells.size()))
		{
			return;
		}
		const SpellDef& Spell = Sim.Rules.Spells[What.Amount];
		const Element Kind = Of(What.Amount);
		const Tint Shine = ColourOf(Kind);
		const Unit& Who = Sim.Units[std::max(0, std::min(What.By, Sim.HeroCount() - 1))];
		const Vec At = What.Pos;
		const float Grand = static_cast<float>(std::min(4, static_cast<int>(Spell.Rank))) / 4.f;
		const Vec3 Hand = On(At + Who.Facing * 0.45f, 0.75f);
		// For the grander sort the floor writes itself. What goes straight out of the hand does without.
		const bool bWritten = Spell.Kind == SpellKind::Heal || Spell.Kind == SpellKind::Slow || Spell.Kind == SpellKind::Rain || Spell.Kind == SpellKind::Storm || Spell.Kind == SpellKind::Shield || Spell.Kind == SpellKind::Safe;
		if (bWritten)
		{
			Circle(At, Spell.Kind == SpellKind::Heal ? 1 : Spell.Kind == SpellKind::Slow ? 3 : Grand > 0.6f ? 2 : 0, 1.5f + 1.5f * Grand, Shine, 0.45f + 0.5f * Grand);
		}
		Bit Palm;
		Palm.What = Art::Star;
		Palm.Pos = Hand;
		Palm.Span = 0.20f;
		Palm.Wide = 0.9f + 0.7f * Grand;
		Palm.Ends = 0.2f;
		Palm.Turn = Rand(0.f, Pi);
		Palm.From = Mix(Shine, White, 0.4f) * 3.5f;
		Palm.To = Shine;
		Palm.In = 0.f;
		Palm.Out = 0.1f;
		Add(Palm);
		Light(Hand, Shine, 4.f + 5.f * Grand, 3.5f + 2.5f * Grand, 0.28f);
		switch (Spell.Kind)
		{
		case SpellKind::Heal:
		{
			const bool bAll = Spell.Power >= 0.99f;
			Mended(At, bAll ? 1.6f : 0.8f);
			// Light coming down through the roof.
			for (int I = 0; I < (bAll ? 9 : 4); ++I)
			{
				Bit Beam;
				Beam.What = Art::Streak;
				Beam.How = Lies::Along;
				Beam.Way = {0.f, 0.f, 1.f};
				Beam.Pos = On(At, 2.3f) + Any(bAll ? 0.75f : 0.45f, 0.f);
				Beam.Age = -Rand(0.f, 0.25f);
				Beam.Span = Rand(0.6f, 1.1f);
				Beam.Wide = Rand(0.5f, 1.2f);
				Beam.Ends = 0.15f;
				Beam.Tall = 4.8f / Beam.Wide;
				Beam.From = Mix(I % 3 == 0 ? Golden : Living, White, 0.25f) * 0.9f;
				Beam.To = Living * 0.3f;
				Beam.In = 0.2f;
				Add(Beam);
			}
			if (bAll)
			{
				Ripple(At, 3.f, Living * 1.8f, 0.8f, 0.1f);
			}
			break;
		}
		case SpellKind::Shield:
		case SpellKind::Safe:
			for (int I = 0; I < 2; ++I)
			{
				Bit Shell;
				Shell.What = Art::Bubble;
				Shell.Frame = Spell.Kind == SpellKind::Safe ? 1 : 0;
				Shell.Pos = On(At, 0.75f);
				Shell.Age = -0.08f * static_cast<float>(I);
				Shell.Span = 0.4f;
				Shell.Wide = I == 0 ? 0.4f : 3.4f;
				Shell.Ends = I == 0 ? 3.4f : 2.f;
				Shell.Eased = 0.5f;
				Shell.From = Mix(Shine, White, 0.3f) * 2.4f;
				Shell.To = Shine * 0.8f;
				Add(Shell);
			}
			Ripple(At, 1.8f, Shine * 2.f, 0.4f);
			break;
		case SpellKind::Haste:
			Ripple(At, 1.6f, Shine * 1.8f, 0.35f);
			for (int I = 0; I < 18; ++I)
			{
				Bit Line;
				Line.What = Art::Bits;
				Line.Frame = 7;
				Line.How = Lies::Flat;
				Line.Turn = Rand(0.f, 2.f * Pi);
				Line.Pos = On(At, 0.12f) + Any(0.8f, 0.f);
				Line.Vel = {0.f, 0.f, Rand(1.f, 3.f)};
				Line.Drag = 1.f;
				Line.Span = Rand(0.35f, 0.7f);
				Line.Wide = Rand(0.2f, 0.4f);
				Line.Ends = 0.1f;
				Line.How = Lies::Facing;
				Line.Turn = 0.f;
				Line.From = Shine * 2.6f;
				Line.To = Shine;
				Add(Line);
			}
			break;
		case SpellKind::Slow:
			Ripple(At, 9.f, Shine * 2.f, 1.1f);
			Ripple(At, 6.f, Shine * 1.4f, 1.2f, 0.15f);
			Circle(At, 3, 7.f, Shine * 0.8f, 1.8f);
			break;
		case SpellKind::Light:
			for (int I = 0; I < 12; ++I)
			{
				Bit Ray;
				Ray.What = Art::Streak;
				Ray.How = Lies::Along;
				const float Way = 2.f * Pi * static_cast<float>(I) / 12.f;
				Ray.Way = Right * std::cos(Way) + Up * std::sin(Way);
				Ray.Pos = On(At, 1.9f) + Ray.Way * 0.5f;
				Ray.Vel = Ray.Way * 5.f;
				Ray.Drag = 3.f;
				Ray.Span = 0.45f;
				Ray.Wide = 0.35f;
				Ray.Ends = 0.05f;
				Ray.Tall = 6.f;
				Ray.From = Shine * 4.f;
				Ray.To = Hot * 1.5f;
				Add(Ray);
			}
			Embers(On(At, 1.9f), 14, 0.7f);
			Light(On(At, 2.f), Shine, 14.f, 11.f, 1.f);
			break;
		case SpellKind::Find:
			for (int I = 0; I < 3; ++I)
			{
				Ripple(At, Spell.Reach, Golden * (2.2f - 0.6f * static_cast<float>(I)), 1.3f, 0.22f * static_cast<float>(I));
			}
			for (const int Near : Sim.Map.Near(At, Spell.Reach))
			{
				if (const Tile Has = Sim.Map.Cells[Near].Kind; Has == Tile::Gold || Has == Tile::Gem)
				{
					const Vec There = Sim.Map.CenterOf(Near);
					const float Wait = 1.3f * std::pow((There - At).Length() / Spell.Reach, 2.f);
					for (int I = 0; I < 2; ++I)
					{
						Bit Ping;
						Ping.What = I == 0 ? Art::Bits : Art::Star;
						Ping.Frame = I == 0 ? 4 : 0;
						Ping.Pos = On(There, 1.3f);
						Ping.Age = -Wait;
						Ping.Span = I == 0 ? 0.8f : 1.1f;
						Ping.Wide = I == 0 ? 0.3f : 1.3f;
						Ping.Ends = I == 0 ? 1.8f : 0.5f;
						Ping.Eased = 0.5f;
						Ping.From = (Has == Tile::Gem ? Tint{0.8f, 0.25f, 1.f} : Golden) * 3.f;
						Ping.To = Ping.From * 0.3f;
						Add(Ping);
					}
				}
			}
			break;
		case SpellKind::Tunnel:
			for (float Far = 0.6f; Far < Spell.Reach; Far += 0.45f)
			{
				// It goes through like a train.
				const Vec Spot = At + Who.Facing * Far;
				const float Wait = 0.045f * Far;
				Smoke(On(Spot, 0.4f) + Any(0.25f, 0.2f), On(Who.Facing, 0.f) * 1.6f + Any(1.f, 0.3f) + Vec3{0.f, 0.f, 0.6f}, 0.6f, 1.7f, Rand(0.9f, 1.7f), Tint{0.20f, 0.15f, 0.10f}, 0.62f, Wait);
				if (static_cast<int>(Far / 0.45f) % 4 == 1)
				{
					Ripple(Spot, 1.1f, Tint{1.f, 0.66f, 0.30f} * 1.4f, 0.3f, Wait);
				}
				Smoke(On(Spot, 0.15f), On(Who.Facing, 0.f) * 0.8f + Any(1.8f, 0.1f), 0.5f, 1.4f, Rand(0.7f, 1.3f), Tint{0.16f, 0.12f, 0.08f}, 0.55f, Wait);
				Rubbles.push_back({Spot, 5, 1.1f});
			}
			for (int I = 0; I < 16; ++I)
			{
				Bit Line;
				Line.What = Art::Streak;
				Line.How = Lies::Along;
				Line.Way = On(Who.Facing);
				Line.Pos = On(At + Who.Facing * 0.6f, 0.6f) + Any(0.4f, 0.4f);
				Line.Vel = On(Who.Facing) * Rand(12.f, 22.f);
				Line.Drag = 2.f;
				Line.Age = -Rand(0.f, 0.1f);
				Line.Span = 0.32f;
				Line.Wide = 0.16f;
				Line.Ends = 0.04f;
				Line.Tall = 9.f;
				Line.From = Tint{1.f, 0.72f, 0.36f} * 2.6f;
				Line.To = Shine;
				Add(Line);
			}
			break;
		case SpellKind::Arrows:
			for (int I = 0; I < 14; ++I)
			{
				if (Kind == Element::Fire)
				{
					Flames(Hand + Any(0.3f, 0.3f), {0.f, 0.f, Rand(0.5f, 1.4f)}, Rand(0.25f, 0.5f), Rand(0.3f, 0.7f));
				}
				else
				{
					Mist(Hand + Any(0.3f, 0.3f), Any(0.8f, 0.3f), 0.3f, 0.8f, Rand(0.5f, 1.f), 0.3f);
				}
			}
			if (Kind == Element::Ice)
			{
				Flakes(Hand, 14, 0.4f);
			}
			break;
		case SpellKind::Chain:
			for (int I = 0; I < 3; ++I)
			{
				Zap(Hand, Hand + Any(0.8f, 0.6f), Shine, 0.025f, 1, 0.24f, 0.03f * static_cast<float>(I));
			}
			break;
		default:
			if (Kind == Element::Fire)
			{
				Embers(Hand, 8 + static_cast<int>(18.f * Grand), 0.5f + 0.4f * Grand);
			}
			else if (Kind == Element::Ice)
			{
				Flakes(Hand, 6, 0.3f, 0.12f);
			}
			else if (Kind == Element::Lightning)
			{
				Zap(Hand, Hand + Any(0.6f, 0.5f), Shine, 0.02f, 1, 0.18f);
				if (Spell.Kind == SpellKind::Storm)
				{
					// Up it goes, to be coming down again shortly.
					Zap(Hand, On(At, 9.f) + Any(1.f, 0.f), Shine, 0.09f, 7, 0.4f);
					Ripple(At, Spell.Reach, Volts * 1.2f, 0.8f);
				}
			}
			break;
		}
	}

	/** A shot of a spell's has hit something, or somebody. Way is where it was going. */
	void Effects::Hit(const Simulation&, Vec At, int Spell, Vec Way, int By)
	{
		const Element Kind = Of(Spell);
		const Vec3 Spot = On(At, 0.5f);
		switch (Kind)
		{
		case Element::Ice: Freeze(At, 0.62f, false); break;
		case Element::Fire: Explode(At, 0.7f); break;
		case Element::Lightning:
			Earthed(Spot, 0.85f, Volts);
			for (int I = 0; I < 4; ++I)
			{
				Zap(Spot, On(At, 0.06f) + Any(0.85f, 0.f), Volts, 0.022f, 1, Rand(0.12f, 0.26f), Rand(0.f, 0.06f));
			}
			break;
		case Element::Blood:
			for (int I = 0; I < 34; ++I)
			{
				// Half of it goes all over the place, and the other half home.
				const bool bHome = I % 2 == 0;
				Bit Drop;
				Drop.What = I % 6 == 0 ? Art::Glow : Art::Bits;
				Drop.Frame = I % 6 == 0 ? 0 : 1;
				Drop.Pos = Spot + Any(0.15f, 0.15f);
				Drop.Vel = Any(2.8f, 1.6f) + Vec3{0.f, 0.f, Rand(0.6f, 3.2f)} + On(Way) * (bHome ? -1.f : 1.5f);
				Drop.Fall = bHome ? 0.f : 9.f;
				Drop.Drag = bHome ? 1.6f : 0.7f;
				Drop.Home = bHome ? By : -1;
				Drop.Span = bHome ? Rand(0.7f, 1.2f) : Rand(0.35f, 0.7f);
				Drop.Wide = Rand(0.14f, 0.28f);
				Drop.Ends = Drop.Wide * 0.7f;
				Drop.From = Tint{1.f, 0.07f, 0.09f} * 2.4f;
				Drop.To = Tint{0.75f, 0.01f, 0.03f} * 1.8f;
				Drop.Out = 0.8f;
				Add(Drop);
			}
			for (int I = 0; I < 5; ++I)
			{
				Smoke(Spot, Any(1.1f, 0.6f), 0.35f, 0.95f, Rand(0.4f, 0.8f), Tint{0.35f, 0.008f, 0.015f}, 0.6f);
			}
			Light(Spot, Gore, 6.f, 3.6f, 0.35f);
			break;
		default:
		{
			Bit Ring;
			Ring.What = Art::Swirl;
			Ring.Pos = Spot;
			Ring.Span = 0.24f;
			Ring.Wide = 0.25f;
			Ring.Ends = 1.15f;
			Ring.Eased = 0.5f;
			Ring.Spin = 12.f;
			Ring.From = Mix(Magic, White, 0.3f) * 3.2f;
			Ring.To = Magic;
			Ring.In = 0.f;
			Add(Ring);
			Sparks(Spot, Magic, 9, 0.55f, 4.f, 0.05f);
			Light(Spot, Magic, 3.5f, 2.8f, 0.2f);
			break;
		}
		}
	}

	/** A ball of fire on its way somewhere. */
	void Effects::Ball(const Vec3& At, const Vec3& Vel, float Size)
	{
		const Vec3 Way = Vel.Unit();
		Put(Art::Glow, 0, At, Lies::Facing, {}, Size * 3.4f, Size * 3.4f, 0.f, Hot * 0.6f, 0.f);
		for (int I = 0; I < 4; ++I)
		{
			// Wrapped round it, with their tips behind.
			const int Frame = static_cast<int>(Clock * 24.f) + I * 5;
			const float Long = Size * (1.5f + 0.28f * static_cast<float>(I));
			Put(Art::Flame, Frame, At - Way * (Long * 0.26f) + Up * (Size * 0.14f * (I == 1 ? 1.f : I == 2 ? -1.f : 0.f)), Lies::Along, Way * -1.f, Size * (1.25f - 0.10f * static_cast<float>(I)), Long, 0.f, Tint{1.45f, 1.2f, 1.f}, 0.9f);
		}
		Put(Art::Glow, 0, At, Lies::Facing, {}, Size * 0.9f, Size * 0.9f, 0.f, Tint{1.f, 0.72f, 0.32f} * 1.6f, 0.f);
		for (int I = Often(46.f); I > 0; --I)
		{
			Flames(At - Way * Rand(0.f, 0.4f) + Any(0.2f, 0.2f) * Size, Vel * 0.18f + Vec3{0.f, 0.f, 0.5f}, Size * Rand(0.5f, 0.9f), Rand(0.18f, 0.36f));
		}
		for (int I = Often(26.f); I > 0; --I)
		{
			Smoke(At - Way * (0.5f * Size), Vel * 0.08f + Vec3{0.f, 0.f, 0.5f}, 0.35f * Size, 0.95f * Size, Rand(0.5f, 0.9f), Tint{0.07f, 0.06f, 0.055f}, 0.42f, 0.08f);
		}
		for (int I = Often(34.f); I > 0; --I)
		{
			Embers(At, 1, 0.35f);
		}
		Lamplight(At, Hot, 4.5f + 0.9f * std::sin(Clock * 31.f), 3.6f + 1.4f * Size);
	}

	void Effects::ShowShot(const Simulation& Sim, const Shot& One)
	{
		const bool bSpell = One.Spell >= 0;
		const Vec3 At = On(One.Pos, 0.55f);
		const Vec3 Vel = On(One.Vel);
		const Vec3 Way = Vel.Unit();
		if (One.Coated >= 0)
		{
			// An arrow with something on the end of it.
			const bool bHot = Sim.Rules.Spells[One.Coated].Burn > 0.f;
			const Vec3 Tip = On(One.Pos, 0.5f) + Way * 0.25f;
			if (bHot)
			{
				Put(Art::Flame, static_cast<int>(Clock * 25.f), Tip - Way * 0.22f, Lies::Along, Way * -1.f, 0.34f, 0.75f, 0.f, White * 2.4f, 0.8f);
				for (int I = Often(40.f); I > 0; --I)
				{
					Flames(Tip - Way * Rand(0.1f, 0.6f), Vel * 0.1f + Vec3{0.f, 0.f, 0.4f}, Rand(0.16f, 0.3f), Rand(0.15f, 0.3f));
				}
				for (int I = Often(18.f); I > 0; --I)
				{
					Embers(Tip, 1, 0.3f);
				}
				Lamplight(Tip, Hot, 2.4f, 3.2f);
			}
			else
			{
				Put(Art::Star, 0, Tip, Lies::Facing, {}, 0.5f, 0.5f, Clock * 2.f, Pale * 2.4f, 0.f);
				for (int I = Often(40.f); I > 0; --I)
				{
					Mist(Tip - Way * Rand(0.f, 0.5f), Vel * 0.05f, 0.14f, 0.42f, Rand(0.3f, 0.6f), 0.35f);
				}
				for (int I = Often(22.f); I > 0; --I)
				{
					Flakes(Tip - Way * Rand(0.f, 0.4f), 1, 0.1f, 0.12f);
				}
				Lamplight(Tip, Cold, 1.6f, 2.8f);
			}
			return;
		}
		if (!One.FromHero || !(One.Magic || bSpell))
		{
			return;
		}
		const Element Kind = bSpell ? Of(One.Spell) : One.Blast > 0.f ? Element::Fire : Element::Arcane;
		switch (Kind)
		{
		case Element::Fire: Ball(At, Vel, 0.62f + 0.16f * One.Blast); break;
		case Element::Ice:
		{
			Bodies.push_back({Lump::Spear, At, Way, (Vec3{0.f, 0.f, 1.f} * std::cos(Clock * 7.f) + Way.Cross({0.f, 0.f, 1.f}) * std::sin(Clock * 7.f)), {1.15f, 1.15f, 1.15f}});
			Put(Art::Glow, 0, At, Lies::Facing, {}, 1.3f, 1.3f, 0.f, Cold * 0.55f, 0.f);
			Put(Art::Streak, 0, At - Way * 0.55f, Lies::Along, Way, 0.55f, 1.5f, 0.f, Cold * 1.1f, 0.f);
			Put(Art::Star, 0, At + Way * 0.45f, Lies::Facing, {}, 0.55f, 0.55f, 0.4f, Pale * (1.5f + std::sin(Clock * 40.f)), 0.f);
			for (int I = Often(48.f); I > 0; --I)
			{
				Mist(At - Way * Rand(0.1f, 0.7f) + Any(0.08f, 0.08f), Vel * 0.06f + Vec3{0.f, 0.f, -0.2f}, 0.22f, 0.65f, Rand(0.4f, 0.9f), 0.34f);
			}
			for (int I = Often(26.f); I > 0; --I)
			{
				Flakes(At - Way * Rand(0.f, 0.5f), 1, 0.14f, 0.15f);
			}
			Lamplight(At, Cold, 2.4f, 3.4f);
			break;
		}
		case Element::Lightning:
		{
			// A knot of it, that keeps coming undone.
			Put(Art::Glow, 0, At, Lies::Facing, {}, 1.5f, 1.5f, 0.f, Volts * 0.9f, 0.f);
			Put(Art::Crackle, static_cast<int>(Clock * 30.f) % 4, At, Lies::Facing, {}, 0.95f, 0.95f, std::floor(Clock * 30.f) * 1.7f, Mix(Volts, White, 0.5f) * 3.6f, 0.f);
			Put(Art::Star, 0, At, Lies::Facing, {}, 0.6f, 0.6f, Clock * 9.f, White * 3.f, 0.f);
			for (int I = Often(26.f); I > 0; --I)
			{
				Zap(At, At - Way * Rand(0.2f, 0.9f) + Any(0.45f, 0.4f), Volts, 0.018f, 1, 0.10f);
			}
			for (int I = Often(40.f); I > 0; --I)
			{
				Sparks(At, Volts, 1, 0.3f, 9.f, 0.05f);
			}
			Lamplight(At, Volts, 2.6f + 1.6f * Rand(0.f, 1.f), 3.4f);
			break;
		}
		case Element::Blood:
		{
			const float Beat = 1.f + 0.16f * std::sin(Clock * 22.f);
			Put(Art::Smoke, static_cast<int>(Clock * 9.f) % 4, At, Lies::Facing, {}, 0.72f * Beat, 0.72f * Beat, Clock * 5.f, Tint{0.42f, 0.006f, 0.014f}, 1.f);
			Put(Art::Glow, 0, At, Lies::Facing, {}, 1.5f * Beat, 1.5f * Beat, 0.f, Gore * 0.9f, 0.f);
			Put(Art::Glow, 0, At, Lies::Facing, {}, 0.45f, 0.45f, 0.f, Tint{1.f, 0.30f, 0.25f} * 2.6f, 0.f);
			for (int I = Often(44.f); I > 0; --I)
			{
				Bit Drop;
				Drop.What = Art::Bits;
				Drop.Frame = 1;
				Drop.Pos = At - Way * Rand(0.1f, 0.5f) + Any(0.12f, 0.12f);
				Drop.Vel = Vel * 0.25f + Any(0.6f, 0.4f);
				Drop.Fall = 5.f;
				Drop.Span = Rand(0.3f, 0.6f);
				Drop.Wide = Rand(0.10f, 0.22f);
				Drop.Ends = 0.06f;
				Drop.From = Tint{1.f, 0.05f, 0.08f} * 2.f;
				Drop.To = Tint{0.5f, 0.f, 0.02f};
				Add(Drop);
			}
			Lamplight(At, Gore, 2.2f, 3.f);
			break;
		}
		default:
		{
			// What any staff does: two lights going round each other.
			Put(Art::Glow, 0, At, Lies::Facing, {}, 0.95f, 0.95f, 0.f, Magic * 1.0f, 0.f);
			Put(Art::Star, 0, At, Lies::Facing, {}, 0.55f, 0.55f, Clock * 6.f, Mix(Magic, White, 0.6f) * 3.f, 0.f);
			Put(Art::Streak, 0, At - Way * 0.38f, Lies::Along, Way, 0.42f, 1.0f, 0.f, Magic * 1.8f, 0.f);
			const Vec3 Side = Way.Cross({0.f, 0.f, 1.f});
			for (const float Which : {0.f, Pi})
			{
				const float Turn = Clock * 17.f + Which;
				const Vec3 Spot = At + Side * (std::cos(Turn) * 0.17f) + Vec3{0.f, 0.f, std::sin(Turn) * 0.17f};
				Bit Bead;
				Bead.What = Art::Glow;
				Bead.Pos = Spot;
				Bead.Span = 0.22f;
				Bead.Wide = 0.17f;
				Bead.Ends = 0.02f;
				Bead.From = Mix(Magic, White, 0.45f) * 2.4f;
				Bead.To = Violet;
				Bead.In = 0.f;
				Bead.Out = 0.f;
				Add(Bead);
			}
			Lamplight(At, Magic, 1.4f, 2.8f);
			break;
		}
		}
	}

	void Effects::ShowStrike(const Simulation& Sim, const collapse::Strike& One)
	{
		const SpellDef& Spell = Sim.Rules.Spells[One.Spell];
		const Element Kind = Of(One.Spell);
		if (Kind == Element::Lightning)
		{
			if (One.LandsIn < 0.35f)
			{
				// The floor knows first.
				const float Near = 1.f - One.LandsIn / 0.35f;
				Put(Art::Crackle, static_cast<int>(Clock * 24.f + static_cast<float>(One.Id)) % 4, On(One.Pos, 0.12f), Lies::Flat, {}, 0.6f + 0.7f * Near, 0.6f + 0.7f * Near, std::floor(Clock * 24.f), Volts * (0.6f + 1.8f * Near), 0.f);
				Put(Art::Glow, 0, On(One.Pos, 0.08f), Lies::Flat, {}, 1.6f, 1.6f, 0.f, Violet * (0.5f * Near), 0.f);
			}
			return;
		}
		const bool bHuge = Spell.Radius > 2.f;
		const float First = bHuge ? 1.2f : 0.55f;
		if (One.LandsIn > First)
		{
			return;
		}
		const float Near = 1.f - One.LandsIn / First;
		const Vec3 Slant = bHuge ? Vec3{-3.6f, 1.8f, 9.5f} : Vec3{-2.4f, 1.2f, 13.f};
		const Vec3 At = On(One.Pos, 0.3f) + Slant * One.LandsIn;
		const Vec3 Way = (Slant * -1.f).Unit();
		if (Kind == Element::Ice)
		{
			Bodies.push_back({Lump::Spear, At, Way, Way.Cross(Right).Unit(), {1.5f, 1.5f, 1.5f}});
			Put(Art::Streak, 0, At - Way * 0.95f, Lies::Along, Way, 0.65f, 2.3f, 0.f, Cold * 1.1f, 0.f);
			Put(Art::Glow, 0, At, Lies::Facing, {}, 1.1f, 1.1f, 0.f, Cold * 0.45f, 0.f);
			Put(Art::Wave, 0, On(One.Pos, 0.08f), Lies::Flat, {}, Spell.Radius * 2.f * (1.25f - 0.6f * Near), Spell.Radius * 2.f * (1.25f - 0.6f * Near), 0.f, Cold * (0.45f * Near), 0.f);
			for (int I = Often(24.f); I > 0; --I)
			{
				Mist(At - Way * Rand(0.2f, 1.f), {}, 0.2f, 0.5f, Rand(0.3f, 0.6f), 0.28f);
			}
			return;
		}
		// Something large is coming, and everybody can see where.
		const float Wide = Spell.Radius * 2.f;
		Put(Art::Rune, 2, On(One.Pos, 0.07f), Lies::Flat, {}, Wide, Wide, Clock * 0.7f, Hot * (0.7f + 1.6f * Near + 0.5f * std::sin(Clock * 18.f) * Near), 0.f);
		Put(Art::Glow, 0, On(One.Pos, 0.06f), Lies::Flat, {}, Wide * 1.2f * Near + 0.4f, Wide * 1.2f * Near + 0.4f, 0.f, Hot * (0.7f * Near), 0.f);
		const float Size = 0.5f * Spell.Radius;
		const float Roll = Clock * 5.f;
		Bodies.push_back({Lump::Meteor, At, Vec3{std::cos(Roll), 0.f, std::sin(Roll)}, Vec3{0.f, 1.f, 0.f}, {Size, Size, Size}});
		Put(Art::Glow, 0, At, Lies::Facing, {}, Size * 4.6f, Size * 4.6f, 0.f, Hot * 1.1f, 0.f);
		for (int I = 0; I < 7; ++I)
		{
			const float Long = Size * (2.4f + 0.45f * static_cast<float>(I));
			const float Off = 0.34f * Size * std::sin(static_cast<float>(I) * 2.1f + 0.7f);
			Put(Art::Flame, static_cast<int>(Clock * 26.f) + I * 7, At - Way * (Long * 0.34f) + Right * Off, Lies::Along, Way * -1.f, Size * 1.35f, Long, 0.f, White * 2.6f, 0.9f);
		}
		for (int I = Often(90.f); I > 0; --I)
		{
			Smoke(At - Way * Rand(0.8f, 2.f) * Size, Way * 0.6f + Any(0.4f, 0.4f), 0.6f * Size, 1.7f * Size, Rand(0.6f, 1.2f), Tint{0.08f, 0.065f, 0.06f}, 0.55f);
		}
		for (int I = Often(120.f); I > 0; --I)
		{
			Embers(At + Any(0.4f, 0.4f) * Size, 1, 0.7f);
		}
		Lamplight(At, Hot, 10.f, 9.f);
		Lamplight(On(One.Pos, 0.6f), Hot, 6.f * Near, 6.f);
	}

	void Effects::ShowUnit(const Simulation& Sim, const Unit& One)
	{
		const float Tall = One.Kind == UnitKind::Boss ? 1.7f : One.Kind == UnitKind::Hero ? 1.1f : std::max(0.5f, Sim.StatsOf(One).Radius * 2.4f) * One.Size;
		const float Broad = std::max(0.24f, Sim.StatsOf(One).Radius * One.Size);
		if (One.BurnFor > 0.f)
		{
			for (int I = Often(16.f + 26.f * Broad); I > 0; --I)
			{
				const Vec3 Spot = On(One.Pos, 0.f) + Any(Broad, 0.f) + Vec3{0.f, 0.f, Rand(0.15f, 0.95f) * Tall};
				Flames(Spot, On(One.Vel) * 0.5f + Vec3{0.f, 0.f, Rand(0.5f, 1.2f)}, Rand(0.4f, 0.7f) * (0.7f + Broad), Rand(0.25f, 0.5f));
			}
			for (int I = Often(7.f); I > 0; --I)
			{
				Embers(On(One.Pos, Tall * 0.7f), 1, 0.4f);
				Smoke(On(One.Pos, Tall), {Rand(-0.2f, 0.2f), Rand(-0.2f, 0.2f), 1.1f}, 0.35f, 0.9f, Rand(0.7f, 1.3f), Tint{0.06f, 0.055f, 0.05f}, 0.42f);
			}
			Lamplight(On(One.Pos, 0.8f), Hot, 2.8f + 0.9f * std::sin(Clock * 23.f) * std::sin(Clock * 9.f), 4.4f);
		}
		if (One.FrozenFor > 0.f && One.Kind != UnitKind::Hero)
		{
			// Stuck in it up to the knees.
			const float Turn = static_cast<float>(One.Id) * 1.7f;
			Bodies.push_back({Lump::Crystals0, On(One.Pos), {std::cos(Turn), std::sin(Turn), 0.f}, {0.f, 0.f, 1.f}, {0.5f + Broad, 0.5f + Broad, 0.42f + 0.4f * Broad}});
			Put(Art::Frost, One.Id % 4, On(One.Pos, 0.04f), Lies::Flat, {}, 1.4f + 2.4f * Broad, 1.4f + 2.4f * Broad, Turn, White * 0.5f, 1.f);
		}
		if (One.ChillFor > 0.f || One.FrozenFor > 0.f)
		{
			const float Strong = Clamp01(std::max(One.ChillFor, One.FrozenFor) * 1.5f);
			Put(Art::Frost, One.Id % 4, On(One.Pos, 0.045f), Lies::Flat, {}, 0.8f + 2.f * Broad, 0.8f + 2.f * Broad, static_cast<float>(One.Id), White * (0.45f * Strong), 0.85f * Strong);
			for (int I = Often(9.f); I > 0; --I)
			{
				Mist(On(One.Pos, 0.2f) + Any(Broad + 0.1f, 0.12f), Any(0.35f, 0.05f), 0.35f, 0.85f, Rand(0.7f, 1.2f), 0.26f);
			}
			for (int I = Often(6.f); I > 0; --I)
			{
				Flakes(On(One.Pos, Tall), 1, Broad + 0.15f);
			}
			if (Often(3.f) > 0)
			{
				Bit Glint;
				Glint.What = Art::Star;
				Glint.Pos = On(One.Pos, Rand(0.2f, 1.f) * Tall) + Any(Broad, 0.f);
				Glint.Span = 0.35f;
				Glint.Wide = 0.05f;
				Glint.Ends = 0.45f;
				Glint.From = Glint.To = Pale * 2.f;
				Glint.In = 0.3f;
				Add(Glint);
			}
			Lamplight(On(One.Pos, 0.7f), Cold, 0.9f * Strong, 2.6f);
		}
		if (One.SafeFor > 0.f || One.ShieldLeft > 0.f)
		{
			const bool bGold = One.SafeFor > 0.f;
			const Tint Shine = ColourOf(bGold ? Element::Holy : Element::Ward);
			const float Beat = 1.f + 0.025f * std::sin(Clock * 5.f);
			const float Hurt = Clamp01(1.f - One.SinceHurt * 4.f);
			const Vec3 Middle = On(One.Pos, 0.72f);
			// Going, and it shows.
			const float Left = bGold && One.SafeFor < 1.f ? 0.55f + 0.45f * std::sin(Clock * 26.f) : 1.f;
			Put(Art::Bubble, bGold ? 1 : 0, Middle, Lies::Facing, {}, 2.05f * Beat, 2.05f * Beat, bGold ? Clock * 0.8f : 0.f, Mix(Shine, White, 0.15f) * ((1.15f + 2.f * Hurt) * Left), 1.f);
			Put(Art::Glow, 0, Middle, Lies::Facing, {}, 2.3f, 2.3f, 0.f, Shine * 0.22f, 0.f);
			Put(Art::Rune, 0, On(One.Pos, 0.07f), Lies::Flat, {}, 1.75f, 1.75f, Clock * 0.6f, Shine * (0.8f * Left), 0.f);
			if (bGold)
			{
				for (int I = Often(16.f); I > 0; --I)
				{
					Bit Mote;
					Mote.What = Art::Star;
					Mote.Pos = Middle + Any(0.95f, 0.9f);
					Mote.Vel = {0.f, 0.f, 0.6f};
					Mote.Span = 0.6f;
					Mote.Wide = 0.1f;
					Mote.Ends = 0.34f;
					Mote.From = Mote.To = Golden * 2.4f;
					Mote.In = 0.4f;
					Add(Mote);
				}
			}
			Lamplight(Middle, Shine, 1.8f, 3.6f);
		}
		if (One.ArrowsFor > 0.f && One.Arrows >= 0)
		{
			const Vec3 Hand = On(One.Pos + One.Facing * 0.36f, 0.75f);
			if (Of(One.Arrows) == Element::Fire)
			{
				for (int I = Often(18.f); I > 0; --I)
				{
					Flames(Hand + Any(0.10f, 0.2f), On(One.Vel) * 0.6f + Vec3{0.f, 0.f, 0.6f}, Rand(0.18f, 0.32f), Rand(0.2f, 0.4f));
				}
				Lamplight(Hand, Hot, 1.2f, 2.4f);
			}
			else
			{
				for (int I = Often(12.f); I > 0; --I)
				{
					Mist(Hand + Any(0.10f, 0.2f), {0.f, 0.f, -0.25f}, 0.12f, 0.4f, Rand(0.4f, 0.8f), 0.3f);
				}
				for (int I = Often(6.f); I > 0; --I)
				{
					Flakes(Hand, 1, 0.15f, 0.11f);
				}
				Lamplight(Hand, Cold, 0.9f, 2.2f);
			}
		}
		if (One.HasteFor > 0.f)
		{
			const Tint Shine = ColourOf(Element::Speed);
			const float Speed = One.Vel.Length();
			for (int I = Often(8.f + 9.f * Speed); I > 0; --I)
			{
				Bit Line;
				Line.What = Art::Streak;
				Line.How = Lies::Along;
				Line.Way = Speed > 0.3f ? On(One.Vel).Unit() : Vec3{0.f, 0.f, 1.f};
				Line.Pos = On(One.Pos, Rand(0.1f, 1.15f)) + Any(0.28f, 0.f) - Line.Way * 0.2f;
				Line.Vel = Speed > 0.3f ? On(One.Vel) * -0.15f : Vec3{0.f, 0.f, 1.2f};
				Line.Span = Rand(0.2f, 0.42f);
				Line.Wide = Rand(0.08f, 0.16f);
				Line.Ends = 0.02f;
				Line.Tall = 3.f + 1.6f * Speed;
				Line.From = Mix(Shine, White, 0.3f) * 2.6f;
				Line.To = Shine;
				Add(Line);
			}
			Put(Art::Rune, 0, On(One.Pos, 0.06f), Lies::Flat, {}, 1.1f, 1.1f, Clock * 7.f, Shine * 0.6f, 0.f);
			Lamplight(On(One.Pos, 0.4f), Shine, 0.9f, 2.4f);
		}
	}

	void Effects::ShowPatch(const Patch& One)
	{
		if (One.Kind != PatchKind::Coal)
		{
			return;
		}
		const float Wide = One.Radius * 2.f;
		if (One.Wait > 0.f)
		{
			// Coming down.
			Put(Art::Wave, 0, On(One.Pos, 0.08f), Lies::Flat, {}, Wide * 1.1f, Wide * 1.1f, 0.f, Hot * 0.9f, 0.f);
			const Vec3 At = On(One.Pos, 0.2f + 9.f * One.Wait);
			if (At.Z < 14.f)
			{
				Ball(At, {0.f, 0.f, -9.f}, 0.5f);
			}
			return;
		}
		const float Strong = Clamp01(One.Life / 0.8f);
		const float Turn = One.Pos.X * 3.7f + One.Pos.Y * 2.3f;
		Put(Art::Scorch, 0, On(One.Pos, 0.035f), Lies::Flat, {}, Wide * 1.35f, Wide * 1.35f, Turn, White, 0.9f * Strong);
		Put(Art::Scorch, 2, On(One.Pos, 0.05f), Lies::Flat, {}, Wide * 1.25f, Wide * 1.25f, Turn, White * ((4.f + std::sin(Clock * 7.f + Turn)) * Strong), 0.f);
		Put(Art::Glow, 0, On(One.Pos, 0.06f), Lies::Flat, {}, Wide * 1.5f, Wide * 1.5f, 0.f, Hot * (0.55f * Strong), 0.f);
		for (int I = Often(13.f * One.Radius * One.Radius * Strong + 2.f * Strong); I > 0; --I)
		{
			const float Size = Rand(0.35f, 0.7f);
			Flames(On(One.Pos, Size * 0.5f) + Any(One.Radius * 0.8f, 0.f), {0.f, 0.f, 0.3f}, Size, Rand(0.4f, 0.8f));
		}
		if (Often(5.f * Strong) > 0)
		{
			Embers(On(One.Pos, 0.2f) + Any(One.Radius * 0.6f, 0.f), 1, 0.4f);
		}
		Lamplight(On(One.Pos, 0.45f), Hot, 1.8f * Strong, 3.3f);
	}

	// ---- Every frame -----------------------------------------------------------------

	void Effects::Follow(const Simulation& Sim, const std::vector<Event>& Events, float Dt)
	{
		Sheets.clear();
		Bodies.clear();
		Lamps.clear();
		Rubbles.clear();
		Step = std::min(Dt, 0.1f);
		Clock += Step;
		const auto Seen = [&Sim](Vec P) { return Sim.Map.Cells[Sim.Map.IndexAt(P)].Seen; };
		for (const Event& One : Events)
		{
			if (!Seen(One.Pos) && One.Kind != EventKind::Blinked)
			{
				continue;
			}
			switch (One.Kind)
			{
			case EventKind::SpellCast: Cast(Sim, One); break;
			case EventKind::Zapped:
			{
				const Vec3 To = On(One.Pos, 0.5f);
				const Vec3 From = On(One.From, 0.72f);
				Zap(From, To, Volts, 0.065f, 5, 0.36f);
				Zap(From, To, Volts, 0.028f, 2, 0.28f, 0.03f);
				Earthed(To, 1.05f, Volts);
				break;
			}
			case EventKind::Struck:
			{
				const SpellDef& Spell = Sim.Rules.Spells[One.Amount];
				switch (Of(One.Amount))
				{
				case Element::Lightning: Thunder(One.Pos, Spell.Radius, Volts); break;
				case Element::Ice: Freeze(One.Pos, Spell.Radius * 0.75f, true); break;
				default: Explode(One.Pos, Spell.Radius); break;
				}
				break;
			}
			case EventKind::Exploded:
				if (Of(One.Amount) == Element::Ice && One.Amount >= 0)
				{
					Eruption(One.Pos, One.Damage);
				}
				else
				{
					Explode(One.Pos, One.Damage > 0.f ? One.Damage : 1.3f);
				}
				break;
			case EventKind::KettleBlew: Explode(One.Pos, 1.5f); break;
			case EventKind::Landed: Hit(Sim, One.Pos, One.Amount, One.From, One.By); break;
			case EventKind::Blinked: Vanish(One.From, One.Pos); break;
			case EventKind::Healed:
			case EventKind::Revived: Mended(One.Pos, One.Kind == EventKind::Revived ? 1.2f : 0.15f); break;
			case EventKind::Blocked: Sparks(On(One.Pos, 0.8f), ColourOf(Element::Ward), 10, 0.7f, 3.f, 0.05f); break;
			case EventKind::Worked:
				Circle(One.Pos, 0, 2.6f, Magic, 1.3f);
				Ripple(One.Pos, 2.f, Magic * 2.f, 0.6f);
				Sparks(On(One.Pos, 0.9f), Magic, 26, 0.7f, 0.f, 0.07f);
				Light(On(One.Pos, 1.f), Magic, 8.f, 5.f, 0.9f);
				break;
			default: break;
			}
		}

		Homes.clear();
		for (const Unit& One : Sim.Units)
		{
			if (One.Kind == UnitKind::Hero)
			{
				Homes[One.Type] = On(One.Pos, 0.7f);
			}
			if (One.Alive && !One.Hidden && !One.Away && Seen(One.Pos))
			{
				ShowUnit(Sim, One);
			}
		}
		for (const Shot& One : Sim.Shots)
		{
			ShowShot(Sim, One);
		}
		for (const collapse::Strike& One : Sim.Strikes)
		{
			ShowStrike(Sim, One);
		}
		for (const Patch& One : Sim.Patches)
		{
			ShowPatch(One);
		}
		const Unit& Us = Sim.Leader();
		if (Sim.FlareFor > 0.f && Us.Alive)
		{
			// It hangs about over your shoulder.
			const Vec3 At = On(Us.Pos, 1.95f + 0.06f * std::sin(Clock * 2.1f)) + Right * 0.38f;
			const Tint Shine = ColourOf(Element::Light);
			Put(Art::Glow, 0, At, Lies::Facing, {}, 0.95f, 0.95f, 0.f, Shine * 0.8f, 0.f);
			Put(Art::Star, 0, At, Lies::Facing, {}, 0.75f, 0.75f, Clock * 0.5f, Shine * (2.6f + 0.6f * std::sin(Clock * 13.f)), 0.f);
			Put(Art::Star, 0, At, Lies::Facing, {}, 0.42f, 0.42f, 0.8f - Clock * 0.7f, White * 2.f, 0.f);
			if (Often(5.f) > 0)
			{
				Embers(At, 1, 0.12f);
			}
		}
		if (Sim.SlowFor > 0.f)
		{
			const Tint Shine = ColourOf(Element::Time) * Clamp01(Sim.SlowFor);
			// One hand of it goes round as fast as a clock that has been told to take its time.
			Put(Art::Rune, 3, On(Us.Pos, 0.07f), Lies::Flat, {}, 3.4f, 3.4f, 0.f, Shine * 0.75f, 0.f);
			const float Hand = -Clock * 0.8f;
			const Vec3 Way{std::cos(Hand), std::sin(Hand), 0.f};
			Put(Art::Streak, 0, On(Us.Pos, 0.09f) + Way * 0.55f, Lies::Along, Way, 0.22f, 1.35f, 0.f, Shine * 1.6f, 0.f);
			for (int I = Often(14.f); I > 0; --I)
			{
				// Dust that has forgotten to fall.
				Bit Mote;
				Mote.What = Art::Glow;
				Mote.Pos = On(Us.Pos, 0.9f) + Any(5.f, 0.9f);
				Mote.Vel = {0.f, 0.f, 0.05f};
				Mote.Span = 1.6f;
				Mote.Wide = 0.12f;
				Mote.Ends = 0.12f;
				Mote.From = Mote.To = Shine * 1.8f;
				Mote.In = 0.3f;
				Add(Mote);
			}
		}

		// What is already in the air.
		for (size_t I = 0; I < Bits.size();)
		{
			Bit& One = Bits[I];
			One.Age += Step;
			if (One.Age >= One.Span)
			{
				One = Bits.back();
				Bits.pop_back();
				continue;
			}
			if (One.Age > 0.f)
			{
				if (One.Home >= 0 && One.Age > 0.12f)
				{
					if (const auto There = Homes.find(One.Home); There != Homes.end())
					{
						// Slowly at first, and then all at once.
						const float Eager = One.Age / One.Span;
						const Vec3 Off = There->second - One.Pos;
						One.Vel = One.Vel + (Off.Unit() * (4.f + 22.f * Eager) - One.Vel) * std::min(1.f, Step * (2.f + 16.f * Eager));
						One.Age = Off.Length() < 0.25f ? One.Span : One.Age;
					}
				}
				One.Vel = One.Vel * std::max(0.f, 1.f - One.Drag * Step);
				One.Vel.Z -= One.Fall * Step;
				One.Pos = One.Pos + One.Vel * Step;
				One.Turn += One.Spin * Step;
				if (One.Bounces && One.Pos.Z < 0.04f)
				{
					One.Pos.Z = 0.04f;
					One.Vel = {One.Vel.X * 0.5f, One.Vel.Y * 0.5f, std::fabs(One.Vel.Z) * 0.35f};
				}
				Draw(One);
			}
			++I;
		}
		for (size_t I = 0; I < Bolts.size();)
		{
			Bolt& One = Bolts[I];
			One.Age += Step;
			if (One.Age >= One.Span)
			{
				One = Bolts.back();
				Bolts.pop_back();
				continue;
			}
			if (One.Age >= 0.f)
			{
				Draw(One);
			}
			++I;
		}
		for (size_t I = 0; I < Solids.size();)
		{
			Chunk& One = Solids[I];
			One.Age += Step;
			if (One.Age >= One.Span)
			{
				if (One.Grows > 0.f && Dice.Unit() < 0.5f)
				{
					Splinters(One.Pos + Vec3{0.f, 0.f, 0.3f}, 3, 0.45f, 0.6f);
				}
				Solids[I] = Solids.back();
				Solids.pop_back();
				continue;
			}
			if (One.Age >= 0.f)
			{
				One.Vel.Z -= One.Fall * Step;
				One.Pos = One.Pos + One.Vel * Step;
				if (One.Lands && One.Pos.Z < 0.05f)
				{
					One.Pos.Z = 0.05f;
					One.Vel = {One.Vel.X * 0.45f, One.Vel.Y * 0.45f, std::fabs(One.Vel.Z) * 0.3f};
					One.Spin *= 0.5f;
				}
				Body Shown;
				Shown.What = One.What;
				Shown.At = One.Pos;
				const float Going = Clamp01((One.Span - One.Age) / 0.22f);
				float Size = One.Size;
				if (One.Grows > 0.f)
				{
					// Straight up, a little too far, and back down again at the end.
					const float Come = Clamp01(One.Age / One.Grows);
					const float Over = 1.f + 0.22f * std::sin(Clamp01(One.Age / (One.Grows * 2.6f)) * Pi);
					Shown.Ahead = One.Ahead;
					Shown.Up = One.Axis;
					Shown.Size = {Size, Size, Size * std::max(0.02f, Come * Over * Going)};
				}
				else
				{
					const float C = std::cos(One.Spin * Step);
					const float S = std::sin(One.Spin * Step);
					One.Ahead = (One.Ahead * C + One.Axis.Cross(One.Ahead) * S + One.Axis * (One.Axis.Dot(One.Ahead) * (1.f - C))).Unit();
					Size *= Going;
					Shown.Ahead = One.Ahead;
					Shown.Up = One.Ahead.Cross(std::fabs(One.Ahead.Z) > 0.7f ? Vec3{1.f, 0.f, 0.f} : Vec3{0.f, 0.f, 1.f}).Unit();
					Shown.Size = {Size, Size, Size};
				}
				Bodies.push_back(Shown);
			}
			++I;
		}
		for (size_t I = 0; I < Flashes.size();)
		{
			Flash& One = Flashes[I];
			One.Age += Step;
			if (One.Age >= One.Span)
			{
				One = Flashes.back();
				Flashes.pop_back();
				continue;
			}
			const float Left = 1.f - One.Age / One.Span;
			Lamp Now = One.What;
			Now.Strength *= Left * Left;
			Lamps.push_back(Now);
			++I;
		}
		for (Sheet& One : Sheets)
		{
			One.Depth = One.Middle.Dot(Back);
		}
		// By picture, and the furthest away first.
		std::stable_sort(Sheets.begin(), Sheets.end(), [](const Sheet& A, const Sheet& B) { return A.What != B.What ? A.What < B.What : A.Depth < B.Depth; });
	}

	// ---- Putting it on the screen ----------------------------------------------------

	void Effects::Put(Art What, int Frame, const Vec3& At, Lies How, const Vec3& Way, float Wide, float High, float Turn, const Tint& Shine, float Solid)
	{
		Sheet Out;
		Out.What = What;
		const int Many = Across(What) * Across(What);
		Out.Frame = ((Frame % Many) + Many) % Many;
		Out.Middle = At;
		Out.Wide = Wide;
		Out.High = High;
		Out.Shine = Shine;
		Out.Solid = Solid;
		Vec3 Side = Right;
		Vec3 Top = Up;
		if (How == Lies::Flat)
		{
			Side = {1.f, 0.f, 0.f};
			Top = {0.f, 1.f, 0.f};
		}
		else if (How == Lies::Standing)
		{
			// Upright enough to stand on the floor, and leaning back enough to be seen from up here.
			Top = (Vec3{0.f, 0.f, 1.f} + Up).Unit();
		}
		else if (How == Lies::Along)
		{
			Top = Way.Unit();
			Side = Top.Cross(Back);
			// End on, there is nothing to turn it by.
			Side = Side.Length() < 0.05f ? Right : Side.Unit();
			Top = Side.Cross(Top).Cross(Side).Unit(); // square to it, whatever happens
			if (What == Art::Streak)
			{
				// Its line runs across the picture.
				const Vec3 Was = Side;
				Side = Top;
				Top = Was * -1.f;
				std::swap(Out.Wide, Out.High);
			}
		}
		if (Turn != 0.f && How != Lies::Along)
		{
			const float C = std::cos(Turn);
			const float S = std::sin(Turn);
			const Vec3 Was = Side;
			Side = Side * C + Top * S;
			Top = Top * C - Was * S;
		}
		Out.Right = Side;
		Out.Up = Top;
		Sheets.push_back(Out);
	}

	void Effects::Draw(const Bit& One)
	{
		const float Share = One.Age / One.Span;
		const float Come = One.In > 0.f ? Clamp01(Share / One.In) : 1.f;
		const float Go = One.Out < 1.f ? 1.f - Clamp01((Share - One.Out) / (1.f - One.Out)) : 1.f;
		const float Fade = Come * Go;
		const float Grown = One.Eased != 1.f ? std::pow(Share, One.Eased) : Share;
		const float Wide = One.Wide + (One.Ends - One.Wide) * Grown;
		int Frame = One.Frame;
		if (One.Rate > 0.f)
		{
			const int Many = Across(One.What) * Across(One.What);
			const int On = static_cast<int>(One.Age * One.Rate);
			Frame = One.Loops ? One.Frame + On : std::min(Many - 1, On);
		}
		Vec3 Way = One.Way;
		float High = Wide * One.Tall;
		if (One.Trail > 0.f)
		{
			Way = One.Vel;
			High = Wide + One.Vel.Length() * One.Trail;
		}
		const Tint Shine = Mix(One.From, One.To, Share);
		Put(One.What, Frame, One.Pos, One.How, Way, Wide, High, One.Turn, Shine * Fade, One.Solid * Fade);
	}

	void Effects::Draw(const Bolt& One)
	{
		// It takes another way there several times over, which is what makes it look alive.
		const uint32_t Now = One.Seed + static_cast<uint32_t>(One.Age * 24.f) * 7919u;
		const float Left = 1.f - One.Age / One.Span;
		const float Strong = (0.35f + 0.65f * Left) * (0.72f + 0.55f * Chance(Now)) * std::min(1.f, Left * 5.f);
		const auto Line = [&](const Vec3& From, const Vec3& To, float Thick, float Bright)
		{
			const Vec3 Off = To - From;
			const float Long = Off.Length();
			const Vec3 Middle = From + Off * 0.5f;
			// A white thread, and the air round it.
			Put(Art::Streak, 0, Middle, Lies::Along, Off, Thick / 0.10f, Long / 0.80f, 0.f, Mix(One.Shine, White, 0.7f) * (5.f * Bright), 0.f);
			Put(Art::Streak, 0, Middle, Lies::Along, Off, Thick / 0.025f, Long / 0.80f + Thick * 6.f, 0.f, Mix(One.Shine, Violet, 0.45f) * (0.8f * Bright), 0.f);
		};
		const auto Path = [&](const Vec3& From, const Vec3& To, uint32_t Seed, float Thick, float Bright, int Forks, const auto& Again) -> void
		{
			const Vec3 Off = To - From;
			const float Long = Off.Length();
			int Many = 4;
			while (Many < 32 && Long / static_cast<float>(Many) > 0.24f)
			{
				Many *= 2;
			}
			const Vec3 Way = Off.Unit();
			const Vec3 Side = std::fabs(Way.Z) > 0.9f ? Vec3{1.f, 0.f, 0.f} : Way.Cross({0.f, 0.f, 1.f}).Unit();
			const Vec3 Over = Way.Cross(Side);
			std::vector<Vec3> Points(static_cast<size_t>(Many) + 1);
			Points.front() = From;
			Points.back() = To;
			uint32_t Roll = Seed;
			const auto Next = [&Roll]() { Roll += 0x9E3779B9u; return Chance(Roll) * 2.f - 1.f; };
			// Pulled out of line in the middle, and then in the middle of each half, and so on.
			float Out = Long * One.Jag;
			for (int Gap = Many; Gap > 1; Gap /= 2, Out *= 0.56f)
			{
				for (int I = Gap / 2; I < Many; I += Gap)
				{
					const Vec3 Mid = (Points[static_cast<size_t>(I - Gap / 2)] + Points[static_cast<size_t>(I + Gap / 2)]) * 0.5f;
					const float Across1 = Next();
					const float Across2 = Next();
					Points[static_cast<size_t>(I)] = Mid + Side * (Across1 * Out) + Over * (Across2 * Out);
				}
			}
			for (int I = 0; I < Many; ++I)
			{
				Line(Points[static_cast<size_t>(I)], Points[static_cast<size_t>(I) + 1], Thick, Bright);
			}
			for (int I = 0; I < Forks; ++I)
			{
				const int Where = 1 + static_cast<int>((Next() * 0.5f + 0.5f) * static_cast<float>(Many - 2));
				const float A = Next();
				const float B = Next();
				const Vec3 Turned = (Way + Side * (A * 1.1f) + Over * (B * 1.1f)).Unit();
				const float Far = Long * (0.16f + 0.10f * (Next() + 1.f));
				Again(Points[static_cast<size_t>(Where)], Points[static_cast<size_t>(Where)] + Turned * Far, Roll + static_cast<uint32_t>(I) * 131u, Thick * 0.45f, Bright * 0.6f, 0, Again);
			}
		};
		Path(One.From, One.To, Now, One.Thick, Strong, One.Forks, Path);
		Lamplight(One.To + Vec3{0.f, 0.f, 0.4f}, Mix(One.Shine, White, 0.25f), 5.f * Strong, 4.f);
	}
}
