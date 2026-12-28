#include "Gameplay/Stage.h"
#include "Rules/Exact.h"

namespace collapse
{
	void SetStage(Simulation& Sim, float CameraTurn)
	{
		Sim.StartRun(4, 0);
		FloorMap& Map = Sim.Map;
		const Vec Away{Exact::Cos(CameraTurn), Exact::Sin(CameraTurn)}; // from the camera into the picture
		const Vec Right{-Away.Y, Away.X};
		// The way out is in the middle of the picture, with everything placed around it.
		Map.Exit = Map.CenterOf(Map.IndexAt({Map.Extent() * 0.5f, Map.Extent() * 0.5f}));
		const Vec Middle = Map.Exit - Away * 1.7f;
		for (int I = 0; I < Map.Count(); ++I)
		{
			const Vec Off = Map.CenterOf(I) - Middle;
			const float Back = Off.Dot(Away);
			const float Side = Off.Dot(Right);
			Cell& C = Map.Cells[I];
			// Open towards the camera, with a rounded back wall.
			const bool Open = Back < 0.f ? std::fabs(Side) < 4.6f + 0.25f * -Back : Side * Side / 23.f + Back * Back / 8.5f < 1.f;
			C.Kind = Open ? Tile::Floor : Tile::Rock;
			C.Arena = -1;
			C.Seen = Off.Length() < 16.f;
			if (!Open && Back < 6.f && std::fabs(Side) > 1.5f)
			{
				// Something worth coming down for.
				const int Odd = (I * 7919) % 11;
				C.Kind = Odd < 2 ? Tile::Gold : Odd == 2 ? Tile::Gem : Tile::Rock;
			}
		}
		Map.Arenas.clear();
		Map.Posts.clear();
		Sim.Wares.clear();
		Sim.HasShop = false;
		Map.Cells[Map.IndexAt(Map.Exit)].Kind = Tile::Exit;
		Map.Start = Middle;
		Sim.Drops.clear();

		// Everyone side by side, facing out.
		const int Count = static_cast<int>(Sim.Rules.Starts.size());
		const Unit Hero = Sim.Units[0];
		const HeroSheet Sheet = Sim.Sheets[0];
		Sim.Units.clear();
		Sim.Sheets.clear();
		for (int I = 0; I < Count; ++I)
		{
			Unit Standing = Hero;
			Standing.Id = Hero.Id + I;
			Standing.Type = I;
			Standing.SinceDig = 0.f; // pickaxe in hand
			const float Side = (static_cast<float>(I) - 0.5f * static_cast<float>(Count - 1)) * 2.5f;
			Standing.Pos = Middle + Right * Side - Away * 0.5f;
			Standing.Facing = (Away * -1.f - Right * (Side * 0.12f)).Unit();
			HeroSheet Own = Sheet;
			Own.Start = I;
			Own.Now.Id = Sim.Rules.Starts[I].Id;
			Own.Now.Label = Sim.Rules.Starts[I].Label;
			Sim.Sheets.push_back(Own);
			Sim.Units.push_back(Standing);
		}
	}
}
