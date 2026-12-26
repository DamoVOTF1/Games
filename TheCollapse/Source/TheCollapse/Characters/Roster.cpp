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

		std::vector<std::string> Listed(const std::string& Text)
		{
			std::vector<std::string> All;
			std::istringstream In(Text);
			for (std::string Name; std::getline(In, Name, ',');)
			{
				All.push_back(Name);
			}
			return All;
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
			S.Burn = Tune.Has("Enemies", Section, "Burn") ? Tune.Number("Enemies", Section, "Burn") : 0.f;
			const std::string Does = Tune.Has("Enemies", Section, "Manner") ? Tune.Text("Enemies", Section, "Manner") : "";
			S.Does = Does == "Flees" ? Manner::Flees : Does == "Follows" ? Manner::Follows : Does == "Sleeps" ? Manner::Sleeps : Manner::Fights;
			if (Tune.Has("Enemies", Section, "Regrets"))
			{
				S.Regrets = Listed(Tune.Text("Enemies", Section, "Regrets"));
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
			S.Summons = Tune.Text(Area, Section, "Summons");
			S.Guard = Tune.Number(Area, Section, "Guard");
			S.SpecialEvery = Tune.Number(Area, Section, "SpecialEvery");
			S.SpecialTime = Tune.Number(Area, Section, "SpecialTime");
			S.SpecialPower = Tune.Number(Area, Section, "SpecialPower");
			S.Weakness = Tune.Number(Area, Section, "Weakness");
			S.SlamRadius = Tune.Number(Area, Section, "SlamRadius");
			S.SlamDamage = Tune.Number(Area, Section, "SlamDamage");
			S.SlamWindup = Tune.Number(Area, Section, "SlamWindup");
			S.SlamEvery = Tune.Number(Area, Section, "SlamEvery");
			S.SlamAtHero = Tune.Whole(Area, Section, "SlamAtHero") != 0;
			S.VolleyShots = Tune.Whole(Area, Section, "VolleyShots");
			S.VolleyEvery = Tune.Number(Area, Section, "VolleyEvery");
			S.SummonCount = Tune.Whole(Area, Section, "SummonCount");
			S.SummonEvery = Tune.Number(Area, Section, "SummonEvery");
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
			for (const std::string& Mob : Listed(Tune.Text("Rooms", Section, "Mobs")))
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

	int Roster::PickEnemy(Biome Theme, Random& Rng, const std::string& Only) const
	{
		if (!Only.empty())
		{
			return FindEnemy(Only);
		}
		float Total = 0.f;
		for (const Stats& S : Enemies)
		{
			Total += S.Home == Theme ? S.Share : 0.f;
		}
		float Roll = Rng.Unit() * Total;
		int Last = 0;
		for (int I = 0; I < static_cast<int>(Enemies.size()); ++I)
		{
			if (Enemies[I].Home != Theme || Enemies[I].Share <= 0.f)
			{
				continue;
			}
			Last = I;
			Roll -= Enemies[I].Share;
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
