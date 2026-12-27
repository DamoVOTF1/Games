#include "Characters/Roster.h"

#include <sstream>
#include "MapDesign/FloorMap.h"

namespace collapse
{
	namespace
	{
		Stats ReadCommon(const Tuning& Tune, const char* Area, const std::string& Section)
		{
			Stats S;
			S.Id = Section.substr(Section.find('.') + 1);
			S.Label = Tune.Text(Area, Section, "Label");
			S.Health = Tune.Number(Area, Section, "Health");
			S.Damage = Tune.Number(Area, Section, "Damage");
			S.Range = Tune.Number(Area, Section, "Range");
			S.Interval = Tune.Number(Area, Section, "Interval");
			S.Speed = Tune.Number(Area, Section, "Speed");
			S.Radius = Tune.Number(Area, Section, "Radius");
			S.Projectile = Tune.Number(Area, Section, "Projectile");
			return S;
		}

		std::vector<std::string> NamesIn(const std::string& Text)
		{
			std::vector<std::string> All;
			std::istringstream In(Text);
			for (std::string Name; std::getline(In, Name, ',');)
			{
				All.push_back(Name);
			}
			return All;
		}

		void Hurry(const Tuning& Tune, Stats& S)
		{
			S.Quick = Tune.Number("Gameplay", "Pace", "MonsterAttacks");
			S.Windup /= S.Quick;
			S.Interval /= S.Quick;
		}

		void ReadHostile(const Tuning& Tune, const char* Area, const std::string& Section, Stats& S)
		{
			S.Aggro = Tune.Number(Area, Section, "Aggro");
			S.Xp = Tune.Whole(Area, Section, "Xp");
		}
	}

	Roster Roster::Read(const Tuning& Tune)
	{
		Roster R;
		for (const std::string& Section : Tune.Sections("Enemies", "Enemy."))
		{
			Stats S = ReadCommon(Tune, "Enemies", Section);
			ReadHostile(Tune, "Enemies", Section, S);
			S.Home = BiomeFromName(Tune.Text("Enemies", Section, "Biome"));
			S.Share = Tune.Number("Enemies", Section, "Share");
			S.Chill = Tune.Has("Enemies", Section, "Chill") ? Tune.Number("Enemies", Section, "Chill") : 0.f;
			S.Windup = Tune.Has("Enemies", Section, "Windup") ? Tune.Number("Enemies", Section, "Windup") : 0.f;
			Hurry(Tune, S);
			S.Burn = Tune.Has("Enemies", Section, "Burn") ? Tune.Number("Enemies", Section, "Burn") : 0.f;
			const std::string Does = Tune.Has("Enemies", Section, "Manner") ? Tune.Text("Enemies", Section, "Manner") : "";
			const char* const Manners[] = {"Fights", "Flees", "Follows", "Sleeps", "Burrows", "Swarms", "Pretends", "Steals", "Guards", "Stares", "Slides", "Throws", "Drops", "Splits", "Burns", "Boils", "Heals", "Fines", "Haunts", "Digs"};
			for (int I = 0; I <= static_cast<int>(Manner::Digs); ++I)
			{
				S.Does = Does == Manners[I] ? static_cast<Manner>(I) : S.Does;
			}
			const auto Whole = [&](const char* Key, int Without) { return Tune.Has("Enemies", Section, Key) ? Tune.Whole("Enemies", Section, Key) : Without; };
			S.Anywhere = Tune.Text("Enemies", Section, "Biome") == "Any";
			S.From = Whole("From", 1);
			S.Most = Whole("Most", 0);
			S.Pack = Whole("Pack", 1);
			if (Tune.Has("Enemies", Section, "Regrets"))
			{
				S.Regrets = NamesIn(Tune.Text("Enemies", Section, "Regrets"));
				S.RegretChance = Tune.Number("Enemies", Section, "RegretChance");
			}
			R.Enemies.push_back(S);
		}
		for (const std::string& Section : Tune.Sections("Bosses", "Boss."))
		{
			const char* Area = "Bosses";
			Stats S = ReadCommon(Tune, Area, Section);
			ReadHostile(Tune, Area, Section, S);
			const std::string Style = Tune.Text(Area, Section, "Style");
			S.Style = Style == "Brood" ? BossStyle::Brood : Style == "Charger" ? BossStyle::Charger : Style == "Hollow" ? BossStyle::Hollow
				: Style == "Furnace" ? BossStyle::Furnace : Style == "Shade" ? BossStyle::Shade : Style == "Couch" ? BossStyle::Couch : BossStyle::Golem;
			S.About = Tune.Text(Area, Section, "About");
			S.Lives = Tune.Whole(Area, Section, "Lives");
			S.Windup = Tune.Has(Area, Section, "Windup") ? Tune.Number(Area, Section, "Windup") : 0.f;
			Hurry(Tune, S);
			S.Guard = Tune.Number(Area, Section, "Guard");
			S.Weakness = Tune.Number(Area, Section, "Weakness");
			S.EnrageAt = Tune.Number(Area, Section, "EnrageAt");
			S.EnrageSpeed = Tune.Number(Area, Section, "EnrageSpeed");
			R.Bosses.push_back(S);
		}
		for (const std::string& Section : Tune.Sections("Rooms", "Room."))
		{
			RoomDef Room;
			Room.Id = Section.substr(Section.find('.') + 1);
			Room.Label = Tune.Text("Rooms", Section, "Label");
			Room.About = Tune.Text("Rooms", Section, "About");
			const std::string What = Tune.Text("Rooms", Section, "Gimmick");
			Room.What = What == "Orphans" ? Gimmick::Orphans : What == "Union" ? Gimmick::Union : What == "Asleep" ? Gimmick::Asleep : Gimmick::Flock;
			for (const std::string& Mob : NamesIn(Tune.Text("Rooms", Section, "Mobs")))
			{
				Room.Mobs.push_back(R.FindEnemy(Mob));
			}
			Room.Count = Tune.Whole("Rooms", Section, "Count");
			Room.Elite = R.FindEnemy(Tune.Text("Rooms", Section, "Elite"));
			Room.Nastier = Tune.Number("Rooms", Section, "Nastier");
			Room.From = Tune.Whole("Rooms", Section, "From");
			R.Rooms.push_back(Room);
		}
		for (const std::string& Section : Tune.Sections("Rooms", "Trait."))
		{
			const auto Number = [&](const char* Key) { return Tune.Number("Rooms", Section, Key); };
			TraitDef Trait;
			Trait.Label = Tune.Text("Rooms", Section, "Label");
			Trait.Health = Number("Health");
			Trait.Damage = Number("Damage");
			Trait.Speed = Number("Speed");
			Trait.Size = Number("Size");
			Trait.Chill = Number("Chill");
			Trait.Burn = Number("Burn");
			Trait.Drain = Number("Drain");
			Trait.Burst = Number("Burst");
			R.Traits.push_back(Trait);
		}
		return R;
	}

	int Roster::PickEnemy(Biome Theme, Random& Rng, const std::string& Only, int Floor, const std::vector<int>& Already) const
	{
		if (!Only.empty())
		{
			return FindEnemy(Only);
		}
		const auto Chance = [&](int Which)
		{
			const Stats& S = Enemies[Which];
			const bool Room = S.Most <= 0 || Which >= static_cast<int>(Already.size()) || Already[Which] < S.Most;
			return (S.Home == Theme || S.Anywhere) && Floor >= S.From && Room ? S.Share : 0.f;
		};
		float Total = 0.f;
		for (int I = 0; I < static_cast<int>(Enemies.size()); ++I)
		{
			Total += Chance(I);
		}
		float Roll = Rng.Unit() * Total;
		int Last = 0;
		for (int I = 0; I < static_cast<int>(Enemies.size()); ++I)
		{
			if (Chance(I) <= 0.f)
			{
				continue;
			}
			Last = I;
			Roll -= Chance(I);
			if (Roll < 0.f)
			{
				break;
			}
		}
		return Last;
	}

	int Roster::FindEnemy(const std::string& Id) const
	{
		for (int I = 0; I < static_cast<int>(Enemies.size()); ++I)
		{
			if (Enemies[I].Id == Id)
			{
				return I;
			}
		}
		return 0;
	}
}
