// The training room: a step at a time from Tutorial.ini, with somebody to practise on.
#include "Gameplay/Simulation.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	void Simulation::StartLesson(uint32_t Seed, int Start)
	{
		StartRun(Seed, Start);
		Lessons.clear();
		for (const std::string& Section : Tune.Sections("Tutorial", "Step."))
		{
			LessonStep Step;
			Step.Id = Section.substr(5);
			Step.Goal = Tune.Text("Tutorial", Section, "Goal");
			Step.Say = Tune.Text("Tutorial", Section, "Say");
			Step.Task = Tune.Text("Tutorial", Section, "Task");
			Step.Gives = Tune.Text("Tutorial", Section, "Gives");
			Step.Many = Tune.Number("Tutorial", Section, "Many");
			Lessons.push_back(Step);
		}
		if (Lessons.empty())
		{
			return;
		}
		Vec Middle;
		Plan.Theme = Biome::Stone;
		Plan.Arenas = 0;
		Map = FloorMap::Training(Tune, Middle);
		Arrive();
		const Vec Up{0.707f, 0.707f};
		const Vec Right{-0.707f, 0.707f};
		Map.Posts.push_back({Furniture::Fire, Middle - Up * 2.4f - Right * 1.2f, Up * -1.f, 0.55f});
		Map.StandDoor();
		State = Phase::Rest;
		BannerFor = 0.f;
		Line = 2; // they know where they are
		GaryAt = Middle + Up * 1.6f + Right * 2.6f;
		Unit Gary = MakeHostile(UnitKind::Enemy, Cast.FindEnemy("Gary"), GaryAt);
		Gary.Awake = true;
		Units.push_back(Gary);
		int& Wits = Sheets[Units[Controlled].Type].Points[static_cast<int>(Attribute::Intelligence)];
		Wits = std::max(Wits, Tune.Whole("Tutorial", "Room", "Intelligence"));
		RefreshHero(Units[Controlled]);
		Lesson = -1;
		Think();
		NextLesson();
	}

	int Simulation::StatOf(const std::string& Goal)
	{
		for (int I = 0; I < AttributeCount; ++I)
		{
			if (Goal == AttributeName(I))
			{
				return I;
			}
		}
		return -1;
	}

	void Simulation::NextLesson()
	{
		++Lesson;
		LessonDone = LessonRest = 0.f;
		if (!InLesson())
		{
			LessonOver = true;
			return;
		}
		const LessonStep& Now = Lessons[Lesson];
		Unit& U = Units[Controlled];
		HeroSheet& Pupil = Sheets[U.Type];
		Say(Now.Say);
		if (const int Item = Now.Gives.empty() ? -1 : Rules.Gear.FindItem(Now.Gives); Item >= 0)
		{
			Loot Gift;
			Gift.Id = NextId++;
			// Within reach, on the side with the most room.
			const Vec Middle = Map.Posts[0].Pos + Vec{0.707f, 0.707f} * 2.4f;
			Gift.Pos = U.Pos + (Middle - U.Pos).Unit() * 1.8f;
			Gift.Item = Item;
			Drops.push_back(Gift);
			Emit(EventKind::ItemDropped, Gift.Pos, Item);
		}
		if (Now.Goal == "Drink")
		{
			U.Health = std::min(U.Health, U.MaxHealth * Tune.Number("Tutorial", "Room", "HealthLeft"));
			U.SinceHurt = 0.f;
			const int Potion = Rules.Gear.FindItem(Tune.Text("Items", "Potions", "StartWith"));
			if (Potion >= 0 && Pupil.PotionCount(Rules, ItemSlot::HealthPotion) == 0)
			{
				Pupil.Potions[Potion] = 1;
			}
			for (float& Wait : Pupil.PotionIn[0])
			{
				Wait = 0.f;
			}
		}
		else if (Now.Goal == "Staff" || Now.Goal == "Cast" || Now.Goal == "Bow")
		{
			Pupil.Mana = Pupil.MaxMana;
			Pupil.SprintLeft = Pupil.MaxSprint;
			RefreshHero(U);
		}
		else if (Now.Goal == "Warm")
		{
			U.Health = std::min(U.Health, U.MaxHealth * 0.6f);
			Warmed = false;
		}
		else if (StatOf(Now.Goal) >= 0)
		{
			// Up a level for the first of them, and a point each.
			if (Pupil.Level == 1)
			{
				GainXp(std::max(1, XpToLevel() - Pupil.Xp));
			}
			Pupil.Unspent = 1;
		}
		else if (Now.Goal == "Kill")
		{
			Unit Grub = MakeHostile(UnitKind::Enemy, Cast.FindEnemy("Grub"), Map.Exit - Vec{-0.707f, 0.707f} * 2.f);
			Grub.Awake = true;
			Arrivals.push_back(Grub);
		}
	}

	bool Simulation::KeptForLater(Tile Kind) const
	{
		const std::string Goal = Kind == Tile::Gold ? "Gold" : Kind == Tile::Rock ? "Dig" : "";
		return InLesson() && !Goal.empty() && std::any_of(Lessons.begin() + Lesson + 1, Lessons.end(), [&Goal](const LessonStep& Step) { return Step.Goal == Goal; });
	}

	void Simulation::RunLesson(float Dt, const PlayerInput& Input, Vec Was)
	{
		const std::string Goal = Lessons[Lesson].Goal;
		Unit& U = Units[Controlled];
		const HeroSheet& Pupil = Sheets[U.Type];
		const Vec Went = U.Pos - Was;
		const float Along = Went.Unit().Dot(U.Facing);
		const bool Air = Airborne(U);
		if (Goal == "Forward" || Goal == "Back" || Goal == "Run")
		{
			const bool Counts = Goal == "Forward" ? Along > 0.7f : Goal == "Back" ? Along < -0.5f : U.Sprinting;
			LessonDone += Counts && !Air ? std::min(0.5f, Went.Length()) : 0.f;
		}
		else if (Goal == "Jump")
		{
			LessonDone += Air && !WasInAir ? 1.f : 0.f;
		}
		else if (Goal == "Wait")
		{
			LessonDone += Dt;
		}
		else if (Goal == "Warm")
		{
			LessonDone = Warmed && U.Health >= U.MaxHealth * 0.99f ? 1.f : 0.f;
		}
		else if (Goal == "Wear")
		{
			LessonDone = std::any_of(std::begin(Pupil.Worn), std::end(Pupil.Worn), [](int Item) { return Item >= 0; }) ? 1.f : 0.f;
		}
		else if (StatOf(Goal) >= 0)
		{
			LessonDone = Pupil.Unspent <= 0 ? 1.f : 0.f;
		}
		WasInAir = Air;
		const WeaponKind Held = Pupil.HeldKind(Rules);
		const bool Unarmed = Pupil.Weapons[Pupil.Held] < 0;
		for (; Heard < Events.size(); ++Heard)
		{
			const Event& E = Events[Heard];
			const bool OnGary = E.Kind == EventKind::EnemyHurt && (E.Pos - GaryAt).Length() < 0.5f;
			const bool ByPick = U.SinceDig < 0.1f;
			LessonDone += Goal == "Dig" && E.Kind == EventKind::BlockBroken ? 1.f : 0.f;
			LessonDone += Goal == "Gold" && E.Kind == EventKind::GoldFound ? 1.f : 0.f;
			LessonDone += Goal == "Stone" && E.Kind == EventKind::BlockHit && Map.Cells[Map.IndexAt(E.Pos)].Kind == Tile::Bedrock ? 1.f : 0.f;
			LessonDone += Goal == "Pick" && OnGary && ByPick ? 1.f : 0.f;
			LessonDone += Goal == "Punch" && OnGary && !ByPick && Unarmed ? 1.f : 0.f;
			LessonDone += Goal == "Melee" && OnGary && !ByPick && !Unarmed && Held == WeaponKind::Melee ? 1.f : 0.f;
			LessonDone += Goal == "Bow" && OnGary && Held == WeaponKind::Bow ? 1.f : 0.f;
			LessonDone += Goal == "Staff" && OnGary && Held == WeaponKind::Staff ? 1.f : 0.f;
			LessonDone += Goal == "Cast" && E.Kind == EventKind::SpellCast ? 1.f : 0.f;
			LessonDone += Goal == "Drink" && E.Kind == EventKind::Healed ? 1.f : 0.f;
			LessonDone += Goal == "Kill" && E.Kind == EventKind::XpGained ? 1.f : 0.f;
		}
		for (Unit& Other : Units)
		{
			if (Other.Kind == UnitKind::Enemy && StatsOf(Other).Id == "Gary")
			{
				Other.Health = Other.MaxHealth;
			}
		}
		// He gets to finish his sentence, and you to read it, unless somebody is in a hurry.
		const bool Done = LessonDone >= Lessons[Lesson].Many - 0.001f;
		LessonDone = std::min(LessonDone, Lessons[Lesson].Many);
		LessonRest = Done && SayingFor <= 0.f ? LessonRest + Dt : 0.f;
		if (Goal != "Leave" && (LessonRest >= Tune.Number("Tutorial", "Room", "Pause") || Input.Skip))
		{
			NextLesson();
		}
	}
}
