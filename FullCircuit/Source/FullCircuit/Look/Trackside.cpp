#include "Look/Trackside.h"

namespace circuit
{
	namespace
	{
		constexpr float Tall = 1.35f; // like the karts, bigger than life so that they can be seen
		constexpr float Cloth = 2.5f; // and the flags more so
	}

	const char* ModelOf(Prop Which)
	{
		static const char* const Names[] = {"Marshal", "Marshal_Waves", "Marshal_Runs", "Flag", "Flag_Chequered", "Kart_Nose", "Kart_Rear", "Kart_PodLeft", "Kart_PodRight", "Shard"};
		return Names[static_cast<size_t>(Which)];
	}

	V3 ColourOf(Flag Which)
	{
		switch (Which)
		{
		case Flag::Green: return {0.06f, 0.62f, 0.20f};
		case Flag::Blue: return {0.07f, 0.28f, 0.88f};
		case Flag::Yellow:
		case Flag::Waved: return {1.f, 0.86f, 0.f};
		default: return {1.f, 1.f, 1.f};
		}
	}

	std::vector<Figure> Trackside(const Race& R, float Clock)
	{
		std::vector<Figure> All;
		const Track& On = R.On();
		for (size_t I = 0; I < R.Crew.Posts.size(); ++I)
		{
			const Marshal& M = R.Crew.Posts[I];
			const float Beat = Clock + static_cast<float>(I) * 1.7f;
			const V2 Ahead = Facing(M.Yaw);
			Figure One;
			One.Size = Tall;
			One.Yaw = M.Yaw;
			One.At = On.Hills().On(M.Where);
			if (M.bRunning)
			{
				// One stride after the other
				One.Which = Prop::Runs;
				One.bMirror = std::fmod(Beat * 3.2f, 1.f) > 0.5f;
				One.At.Z += 0.10f * std::fabs(std::sin(Beat * 3.2f * 2.f * Pi)) - 0.12f;
				One.Pitch = -0.16f;
				All.push_back(One);
				continue;
			}
			const bool bShows = M.Shows != Flag::None && M.Fetching < 0;
			One.Which = bShows ? Prop::Waves : Prop::Marshal;
			One.Yaw += bShows ? 0.f : 0.25f * std::sin(Beat * 0.4f);
			All.push_back(One);
			if (!bShows)
			{
				continue;
			}
			Figure Cloth_;
			Cloth_.Which = M.Shows == Flag::Chequered ? Prop::Chequered : Prop::Flag;
			Cloth_.Main = ColourOf(M.Shows);
			Cloth_.Size = Cloth;
			Cloth_.Yaw = M.Yaw;
			const V2 Hand = M.Where + Ahead * (0.16f * Tall) + Ahead.Right() * (0.47f * Tall);
			Cloth_.At = {Hand.X, Hand.Y, One.At.Z + 1.80f * Tall};
			const bool bWild = M.Shows == Flag::Waved || M.Shows == Flag::Chequered;
			// Swung right over from side to side, which shows the face of it to anybody looking down, or held out to one side
			Cloth_.Pitch = bWild ? -0.35f + 0.12f * std::sin(Beat * 12.f) : -0.20f;
			Cloth_.Roll = bWild ? 1.25f * std::sin(Beat * 6.f) : M.Shows == Flag::Green ? 0.9f + 0.45f * std::sin(Beat * 4.5f) : 1.15f + 0.08f * std::sin(Beat * 2.f);
			All.push_back(Cloth_);
		}
		for (const Litter& L : R.Crew.Lying)
		{
			Figure One;
			One.Main = L.Main;
			One.Second = L.Second;
			One.Yaw = L.Yaw;
			const bool bPanel = L.Which != Litter::Chunk;
			// Panels are made where they go on the kart, so they have to be brought back to the middle.
			static const V3 Middles[] = {{1.15f, 0.f, 0.16f}, {-1.15f, 0.f, 0.20f}, {-0.15f, -0.70f, 0.18f}, {-0.15f, 0.70f, 0.18f}};
			const V3 Off = bPanel ? Middles[static_cast<size_t>(L.Which)] : V3{};
			One.Which = bPanel ? static_cast<Prop>(static_cast<int>(Prop::Nose) + L.Which) : Prop::Shard;
			One.Size = bPanel ? 1.f : 1.55f;
			One.Roll = bPanel ? 0.12f + std::min(1.f, L.Up) * std::sin(L.Age * 9.f) : std::min(1.f, L.Up * 2.f) * std::sin(L.Age * 13.f);
			const V2 At = L.At - Facing(L.Yaw) * Off.X - Facing(L.Yaw).Right() * Off.Y;
			One.At = {At.X, At.Y, On.High(L.At, L.Place.S) + L.Up + (bPanel ? 0.13f - Off.Z : 0.04f)};
			All.push_back(One);
		}
		return All;
	}
}
