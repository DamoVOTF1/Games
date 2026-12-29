#include "Career/Career.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <numeric>
#include <sstream>

namespace circuit
{
	namespace
	{
		std::vector<std::string> Split(const std::string& Text, char At)
		{
			std::vector<std::string> Out;
			std::istringstream In(Text);
			std::string One;
			while (std::getline(In, One, At))
			{
				Out.push_back(One);
			}
			return Out;
		}

		V3 Colour(const std::string& Text)
		{
			const std::vector<std::string> C = Split(Text, ',');
			const auto One = [&C](size_t I) { return I < C.size() ? std::strtof(C[I].c_str(), nullptr) / 255.f : 0.8f; };
			return {One(0), One(1), One(2)};
		}

		std::string Placed(int Place)
		{
			return std::to_string(Place) + (Place == 1 ? "st" : Place == 2 ? "nd" : Place == 3 ? "rd" : "th");
		}
	}

	Career::Career(const Tuning& Tune_) : Tune(Tune_), Sells(Tune_)
	{
		Calendar = Tune.List("Career", "Season", "Rounds");
		if (Calendar.empty())
		{
			Calendar.push_back("AlderPark");
		}
		for (int I = 1; Tune.Has("Career", "Drivers", "Driver" + std::to_string(I)); ++I)
		{
			const std::vector<std::string> Bits = Split(Tune.Text("Career", "Drivers", "Driver" + std::to_string(I)), '|');
			if (Bits.size() < 12)
			{
				continue;
			}
			const auto Number = [&Bits](size_t At) { return std::strtof(Bits[At].c_str(), nullptr); };
			Person One;
			One.Key = Bits[0];
			One.Name = Bits[1];
			One.Age = static_cast<int>(Number(2));
			One.League = std::clamp(static_cast<int>(Number(3)) - 1, 0, circuit::League::Many - 1);
			One.Skill = Number(4);
			One.Touchy = Number(5);
			One.Admires = Number(6);
			One.Grudge = Number(7);
			One.Rough = Number(8);
			One.About = Bits[9];
			One.Body = Colour(Bits[10]);
			One.Wing = Colour(Bits[11]);
			People.push_back(One);
		}
	}

	void Career::Start(uint32_t Seed)
	{
		const std::vector<Person> Fresh = Career(Tune).People;
		People = Fresh;
		for (Person& One : People)
		{
			const circuit::League In = circuit::League::Read(Tune, One.League);
			One.Fitted = Parts::All(std::min(In.High, In.Low + static_cast<int>(std::lround(Of(Section(One.League), "Spares") * One.Skill))));
		}
		Rolls = Seed;
		Dice = Random(Rolls);
		Season = 1;
		League = Round = Points = Races = Wins = Podiums = 0;
		Money = static_cast<int>(Of("Start", "Money"));
		Fitted = Parts::All(Class().Low);
		Damage.fill(0.f);
		Wear.fill(0.f);
		Told.clear();
		Story.clear();
		Last = Report();
		bStarted = true;
		ShuffleGrid();
		Tell("Intro");
	}

	// ---- Saving ----------------------------------------------------------------------------------

	std::string Career::Write() const
	{
		std::ostringstream Out;
		const auto Kit = [](const Parts& P) {
			std::string Text;
			for (int I = 0; I < Parts::Many; ++I)
			{
				Text += (I ? "," : "") + std::to_string(P[I]);
			}
			return Text;
		};
		Out << "FullCircuitCareer=2\nSeason=" << Season << "\nRound=" << Round << "\nLeague=" << League << "\nPoints=" << Points << "\nMoney=" << Money
			<< "\nRaces=" << Races << "\nWins=" << Wins << "\nPodiums=" << Podiums << "\nRolls=" << Rolls << "\nParts=" << Kit(Fitted);
		Out << "\nDamage=" << Damage[0] << "," << Damage[1] << "," << Damage[2] << "," << Damage[3];
		Out << "\nWear=" << Wear[0] << "," << Wear[1] << "," << Wear[2] << "," << Wear[3] << "\nGrid=";
		for (size_t I = 0; I < Lines.size(); ++I)
		{
			Out << (I ? "," : "") << (Lines[I].empty() ? "You" : Lines[I]);
		}
		Out << "\n";
		for (const Person& One : People)
		{
			Out << "Person" << One.Key << "=" << One.Opinion << "," << static_cast<int>(One.Between) << "," << One.Points << "," << One.YouAhead << "," << One.TheyAhead << "," << One.Close
				<< "," << One.League << "," << One.Money << "," << Kit(One.Fitted) << "\n";
		}
		for (const std::string& One : Told)
		{
			Out << "Told" << One << "=1\n";
		}
		return Out.str();
	}

	bool Career::Read(const std::string& Text)
	{
		std::map<std::string, std::vector<float>> Found;
		std::vector<std::string> Order;
		std::istringstream In(Text);
		std::string Line;
		while (std::getline(In, Line))
		{
			if (!Line.empty() && Line.back() == '\r')
			{
				Line.pop_back();
			}
			const size_t Equals = Line.find('=');
			if (Equals == std::string::npos)
			{
				continue;
			}
			if (Line.substr(0, Equals) == "Grid")
			{
				Order = Split(Line.substr(Equals + 1), ',');
				continue;
			}
			std::vector<float>& Values = Found[Line.substr(0, Equals)];
			for (const std::string& One : Split(Line.substr(Equals + 1), ','))
			{
				const float Value = std::strtof(One.c_str(), nullptr);
				Values.push_back(std::isfinite(Value) ? Value : 0.f);
			}
		}
		// Somebody may have changed the file, so nothing in it can break the game.
		const auto Number = [&Found](const std::string& Key, size_t At, float Low, float High) {
			const auto One = Found.find(Key);
			return One == Found.end() || At >= One->second.size() ? std::max(Low, std::min(High, 0.f)) : std::clamp(One->second[At], Low, High);
		};
		const auto Whole = [&Number](const std::string& Key, size_t At, float Low, float High) { return static_cast<int>(Number(Key, At, Low, High)); };
		if (Whole("FullCircuitCareer", 0, 0.f, 99.f) != 2 || !Found.count("Season"))
		{
			// One from before the classes cannot be gone on with.
			return false;
		}
		const auto Kit = [&](const std::string& Key, size_t From, int Which) {
			const circuit::League Bounds = circuit::League::Read(Tune, Which);
			Parts Out;
			for (int I = 0; I < Parts::Many; ++I)
			{
				Out[I] = Whole(Key, From + static_cast<size_t>(I), static_cast<float>(Bounds.Low), static_cast<float>(Bounds.High));
			}
			return Out;
		};
		constexpr float Top = static_cast<float>(circuit::League::Many - 1);
		Season = Whole("Season", 0, 1.f, 60.f);
		Round = Whole("Round", 0, 0.f, static_cast<float>(Rounds() - 1));
		League = Whole("League", 0, 0.f, Top);
		Points = Whole("Points", 0, 0.f, 9999.f);
		Money = Whole("Money", 0, 0.f, 9999999.f);
		Races = Whole("Races", 0, 0.f, 9999.f);
		Wins = Whole("Wins", 0, 0.f, 9999.f);
		Podiums = Whole("Podiums", 0, 0.f, 9999.f);
		Rolls = static_cast<uint32_t>(Whole("Rolls", 0, 1.f, 9999999.f));
		Dice = Random(Rolls);
		Fitted = Kit("Parts", 0, League);
		for (size_t I = 0; I < 4; ++I)
		{
			Damage[I] = Number("Damage", I, 0.f, 1.f);
			Wear[I] = Number("Wear", I, 0.f, 1.f);
		}
		for (Person& One : People)
		{
			const std::string Key = "Person" + One.Key;
			One.Opinion = Found.count(Key) ? Number(Key, 0, -100.f, 100.f) : 0.f;
			One.Between = static_cast<Rivalry>(Whole(Key, 1, 0.f, 2.f));
			One.Points = Whole(Key, 2, 0.f, 9999.f);
			One.YouAhead = Whole(Key, 3, 0.f, 9999.f);
			One.TheyAhead = Whole(Key, 4, 0.f, 9999.f);
			One.Close = Whole(Key, 5, 0.f, 99.f);
			One.League = Found.count(Key) ? Whole(Key, 6, 0.f, Top) : One.League;
			One.Money = Whole(Key, 7, 0.f, 9999999.f);
			One.Fitted = Kit(Key, 8, One.League);
		}
		Told.clear();
		for (const auto& [Key, Values] : Found)
		{
			if (Key.rfind("Told", 0) == 0)
			{
				Told.insert(Key.substr(4));
			}
		}
		Lines.clear();
		for (const std::string& One : Order)
		{
			Lines.push_back(One == "You" ? std::string() : One);
		}
		Story.clear();
		Last = Report();
		bStarted = true;
		return true;
	}

	// ---- Where you are ------------------------------------------------------------------------------

	int Career::Age() const
	{
		return static_cast<int>(Of("Start", "Age")) + Season - 1;
	}

	int Career::Laps() const
	{
		return std::max(1, static_cast<int>(Of(Section(League), "Laps")));
	}

	std::vector<int> Career::Field() const
	{
		std::vector<int> Out;
		for (int I = 0; I < static_cast<int>(People.size()) && Out.size() < 7; ++I)
		{
			if (People[static_cast<size_t>(I)].League == League)
			{
				Out.push_back(I);
			}
		}
		return Out;
	}

	int Career::PointsOf(int Kart) const
	{
		const std::vector<int> Who = Field();
		return Kart == 0 ? Points : Kart <= static_cast<int>(Who.size()) ? People[static_cast<size_t>(Who[static_cast<size_t>(Kart - 1)])].Points : 0;
	}

	std::vector<int> Career::Table() const
	{
		std::vector<int> Out(Field().size() + 1);
		std::iota(Out.begin(), Out.end(), 0);
		std::stable_sort(Out.begin(), Out.end(), [this](int A, int B) { return PointsOf(A) > PointsOf(B); });
		return Out;
	}

	float Career::Worst(const std::array<float, 4>& All)
	{
		return *std::max_element(All.begin(), All.end());
	}

	// ---- The workshop ---------------------------------------------------------------------------------

	int Career::PartPrice(int Part) const
	{
		return Fitted[Part] >= Class().High ? 0 : Sells.Price(Part, Fitted[Part] + 1);
	}

	int Career::MendPrice() const
	{
		const float Dear = std::pow(Of("Garage", "StepMore"), static_cast<float>(Fitted.Wings - 2));
		return static_cast<int>(std::ceil(Of("Garage", "Panel") * Dear * std::accumulate(Damage.begin(), Damage.end(), 0.f)));
	}

	int Career::TyrePrice() const
	{
		// Always a whole set, unless they have not been anywhere.
		const float Dear = std::pow(Of("Garage", "StepMore"), static_cast<float>(Fitted.Tyres - 2));
		return Worst(Wear) < 0.02f ? 0 : static_cast<int>(std::lround(Of("Garage", "Tyres") * Dear / 5.f)) * 5;
	}

	bool Career::Mend()
	{
		const int Price = MendPrice();
		if (Price <= 0 || Money <= 0)
		{
			return false;
		}
		const int Paid = std::min(Price, Money);
		const float Left = 1.f - static_cast<float>(Paid) / static_cast<float>(Price);
		Money -= Paid;
		for (float& One : Damage)
		{
			One *= Left;
		}
		return true;
	}

	bool Career::ChangeTyres()
	{
		const int Price = TyrePrice();
		if (Price <= 0 || Money < Price)
		{
			return false;
		}
		Money -= Price;
		Wear.fill(0.f);
		return true;
	}

	bool Career::Buy(int Part)
	{
		const int Price = PartPrice(Part);
		if (Price <= 0 || Money < Price)
		{
			return false;
		}
		Money -= Price;
		++Fitted[Part];
		return true;
	}

	// ---- Racing ------------------------------------------------------------------------------------------

	LineUp Career::Grid(int Harder) const
	{
		LineUp Out;
		std::vector<float> Pace = Tune.Numbers("Career", Section(League), "Pace");
		std::vector<float> More = Tune.Numbers("Career", "Season", "Harder");
		Pace.resize(2, 0.7f);
		More.resize(3, 0.f);
		Out.Fitted.push_back(Fitted);
		Out.Pace.push_back(0.5f);
		Out.Room.push_back(1.f);
		Out.Looks.push_back({"You", "YOU", {236.f / 255.f, 38.f / 255.f, 44.f / 255.f}, {250.f / 255.f, 246.f / 255.f, 236.f / 255.f}});
		const std::vector<int> Who = Field();
		for (const int I : Who)
		{
			const Person& One = People[static_cast<size_t>(I)];
			Out.Fitted.push_back(One.Fitted);
			const float Try = One.Between == Rivalry::None ? 0.f : Of("Opinions", "RivalPace");
			Out.Pace.push_back(Clamp(Mix(Pace[0], Pace[1], One.Skill) + More[static_cast<size_t>(std::clamp(Harder, 0, 2))] + Try, 0.3f, 0.99f));
			// Friends leave you a gap. Somebody in a feud does not.
			const float Feels = One.Opinion / 100.f;
			Out.Room.push_back(Clamp(1.f - 0.22f * One.Rough + (Feels > 0.f ? 0.2f : 0.45f) * Feels - (One.Between == Rivalry::Feud ? 0.12f : 0.f), 0.45f, 1.25f));
			Out.Looks.push_back({One.Key, One.Key.substr(0, 3), One.Body, One.Wing});
		}
		// Last race backwards, or drawn out of a hat.
		for (const std::string& Name : Lines)
		{
			int Kart = Name.empty() ? 0 : -1;
			for (size_t I = 0; I < Who.size(); ++I)
			{
				Kart = !Name.empty() && People[static_cast<size_t>(Who[I])].Key == Name ? static_cast<int>(I) + 1 : Kart;
			}
			if (Kart >= 0 && std::find(Out.Start.begin(), Out.Start.end(), Kart) == Out.Start.end())
			{
				Out.Start.push_back(Kart);
			}
		}
		Out.Damage = Damage;
		Out.Wear = Wear;
		Out.CrewMends = Of("Garage", "CrewMends");
		return Out;
	}

	void Career::ShuffleGrid()
	{
		Lines.assign(1, std::string());
		for (const int I : Field())
		{
			Lines.push_back(People[static_cast<size_t>(I)].Key);
		}
		for (size_t I = Lines.size() - 1; I > 0; --I)
		{
			std::swap(Lines[I], Lines[static_cast<size_t>(Dice.Next() * static_cast<float>(I + 1))]);
		}
	}

	int Career::PrizeFor(int Which, int Place) const
	{
		const std::vector<float> Purse = Tune.Numbers("Career", Section(Which), "Purse");
		return Place >= 1 && Place <= static_cast<int>(Purse.size()) ? static_cast<int>(Purse[static_cast<size_t>(Place - 1)]) : 0;
	}

	int Career::PointsFor(int Place) const
	{
		const std::vector<float> Each = Tune.Numbers("Career", "Season", "Points");
		return Place >= 1 && Place <= static_cast<int>(Each.size()) ? static_cast<int>(Each[static_cast<size_t>(Place - 1)]) : 0;
	}

	int Career::Keeps(int Pounds) const
	{
		return static_cast<int>(static_cast<float>(Pounds) * Of("Garage", "TheySpend"));
	}

	void Career::Spend(Person& One)
	{
		const int Best = circuit::League::Read(Tune, One.League).High;
		// The worst part first, as long as there is money for it.
		while (true)
		{
			int Pick = -1;
			for (int I = 0; I < Parts::Many; ++I)
			{
				if (One.Fitted[I] < Best && (Pick < 0 || One.Fitted[I] < One.Fitted[Pick]))
				{
					Pick = I;
				}
			}
			if (Pick < 0 || Sells.Price(Pick, One.Fitted[Pick] + 1) > One.Money)
			{
				return;
			}
			One.Money -= Sells.Price(Pick, One.Fitted[Pick] + 1);
			++One.Fitted[Pick];
		}
	}

	void Career::RaceElsewhere()
	{
		for (int Which = 0; Which < circuit::League::Many; ++Which)
		{
			if (Which == League)
			{
				continue;
			}
			std::vector<std::pair<float, Person*>> Order;
			for (Person& One : People)
			{
				if (One.League == Which)
				{
					Order.push_back({One.Skill + 0.25f * One.Fitted.Overall() + Dice.In(-0.35f, 0.35f), &One});
				}
			}
			std::sort(Order.begin(), Order.end(), [](const auto& A, const auto& B) { return A.first > B.first; });
			for (size_t I = 0; I < Order.size(); ++I)
			{
				const int Place = static_cast<int>(I) + 1;
				Order[I].second->Points += PointsFor(Place);
				Order[I].second->Money += Keeps(Place <= 3 ? PrizeFor(Which, Place) : static_cast<int>(Of("Garage", "DadPays")) * (Which + 1));
				Spend(*Order[I].second);
			}
		}
	}

	void Career::Finish(const Race& Done, bool bGaveUp)
	{
		const std::string Now = Section(League);
		const std::vector<int> Who = Field();
		Last = Report();
		std::vector<int> Order = Done.Order;
		if (bGaveUp)
		{
			// Everybody else moves up.
			Order.erase(std::remove(Order.begin(), Order.end(), 0), Order.end());
			Order.push_back(0);
		}
		std::vector<int> Places(Order.size());
		for (size_t I = 0; I < Order.size(); ++I)
		{
			Places[static_cast<size_t>(Order[I])] = static_cast<int>(I) + 1;
		}
		const int Mine = Places[0];
		Last.Place = Mine;
		++Races;
		Wins += Mine == 1 ? 1 : 0;
		Podiums += Mine <= 3 ? 1 : 0;

		// ---- Points and money
		Last.Points = bGaveUp ? 0 : PointsFor(Mine);
		Points += Last.Points;
		const auto Pay = [this](const std::string& What, float Pounds) {
			if (Pounds >= 1.f)
			{
				Last.Money.push_back({What, static_cast<int>(Pounds)});
				Last.Total += static_cast<int>(Pounds);
				Money += static_cast<int>(Pounds);
			}
		};
		const float Help = Of("Garage", "DadPays") * static_cast<float>(League + 1);
		if (!bGaveUp && Mine <= 3)
		{
			Pay(Placed(Mine) + " place", static_cast<float>(PrizeFor(League, Mine)));
		}
		else
		{
			Pay("From Dad", Help);
		}
		if (!bGaveUp && Done.Cars[0].BestLap > 0.f && Done.Cars[0].BestLap <= Done.Quickest + 0.0005f)
		{
			Pay("Fastest lap", Of(Now, "FastestLap"));
		}

		// ---- The kart, as it was left. Dad helps with the worst of it.
		const Car& Kart = Done.Cars[0].Machine;
		const float Bent = Worst(Kart.Damage);
		for (size_t I = 0; I < 4; ++I)
		{
			Damage[I] = std::min(Kart.Damage[I], Of("Garage", "DadPanels"));
			Wear[I] = std::min(Kart.Wheels[I].Wear, Of("Garage", "DadTyres"));
		}

		// ---- What everybody won, and what they think now
		std::vector<int> Cross;
		std::vector<int> Friendly;
		for (size_t K = 0; K < Who.size() && K + 1 < Done.Cars.size(); ++K)
		{
			Person& One = People[static_cast<size_t>(Who[K])];
			const Entrant& Theirs = Done.Cars[K + 1];
			const int Place = Places[K + 1];
			One.Points += PointsFor(Place);
			One.Money += Keeps(Place <= 3 ? PrizeFor(League, Place) : static_cast<int>(Help));
			Spend(One);
			const float Was = One.Opinion;
			float By = 0.f;
			if (Theirs.Harmed > 0.02f)
			{
				By -= std::min(Of("Opinions", "HarmMost"), Of("Opinions", "Harm") * Theirs.Harmed) * One.Touchy;
			}
			else
			{
				// Bad feeling wears off if you leave them alone.
				if (One.Opinion < 0.f)
				{
					One.Opinion = std::min(0.f, One.Opinion + Of("Opinions", "Fades") * (1.f - One.Grudge));
				}
				By += bGaveUp ? 0.f : Of("Opinions", "Clean");
			}
			if (!bGaveUp && Mine <= 3)
			{
				By += Of("Opinions", Mine == 1 ? "Win" : "Podium") * One.Admires;
			}
			One.Opinion = Clamp(One.Opinion + By, -100.f, 100.f);
			Last.Changes.push_back({Who[K], One.Opinion - Was});
			(Mine < Place ? One.YouAhead : One.TheyAhead) += 1;
			if (One.Between != Rivalry::None && Mine < Place && !bGaveUp)
			{
				Pay("Ahead of " + One.Key, Of(Now, "BeatRival"));
			}
			One.Close = !bGaveUp && std::abs(Mine - Place) == 1 ? One.Close + 1 : 0;
			if (One.Between != Rivalry::Feud && One.Opinion <= Of("Opinions", "FeudAt"))
			{
				Cross.push_back(Who[K]);
			}
			else if (One.Between == Rivalry::None && One.Close >= static_cast<int>(Of("Opinions", "CloseRaces")))
			{
				Friendly.push_back(Who[K]);
			}
			else if (One.Between == Rivalry::Feud && One.Opinion >= Of("Opinions", "PeaceAt"))
			{
				One.Between = Rivalry::None;
				Story.push_back({"", One.Name + " has forgiven you. The rivalry is over."});
			}
		}
		std::stable_sort(Last.Changes.begin(), Last.Changes.end(), [](const Report::Change& A, const Report::Change& B) { return std::fabs(A.By) > std::fabs(B.By); });
		RaceElsewhere();

		// ---- And what happens next
		if (!bGaveUp && Mine == 1)
		{
			TellOnce("FirstWin");
		}
		else if (!bGaveUp && Mine <= 3)
		{
			TellOnce("FirstPodium");
		}
		if (Bent > 0.7f)
		{
			TellOnce("FirstWreck");
		}
		for (const int I : Cross)
		{
			Become(I, Rivalry::Feud);
		}
		if (!Friendly.empty() && Cross.empty())
		{
			Become(Friendly.front(), Rivalry::Sporting);
		}
		// The winner starts the next one from the back.
		Lines.clear();
		for (auto I = Order.rbegin(); I != Order.rend(); ++I)
		{
			Lines.push_back(*I == 0 ? std::string() : People[static_cast<size_t>(Who[static_cast<size_t>(*I - 1)])].Key);
		}
		Rolls = static_cast<uint32_t>(Dice.Next() * 9000000.f) + 1u;
		if (++Round >= Rounds())
		{
			EndSeason();
		}
	}

	void Career::EndSeason()
	{
		const std::vector<int> Final = Table();
		const std::vector<int> Who = Field();
		const int Mine = static_cast<int>(std::find(Final.begin(), Final.end(), 0) - Final.begin()) + 1;
		const std::vector<float> Title = Tune.Numbers("Career", Section(League), "Title");
		const std::string Name = Class().Name;
		for (size_t I = 0; I < Final.size() && I < Title.size(); ++I)
		{
			const int Pounds = static_cast<int>(Title[I]);
			if (Final[I] == 0)
			{
				Money += Pounds;
				Last.Total += Pounds;
				Last.Money.push_back({Placed(Mine) + " in the championship", Pounds});
			}
			else
			{
				People[static_cast<size_t>(Who[static_cast<size_t>(Final[I] - 1)])].Money += Keeps(Pounds);
			}
		}

		// ---- The best of each class go up and the last of the next one come down. Nobody sends you down.
		const int Move = static_cast<int>(Of("Season", "MoveUp"));
		const int Was = League;
		std::vector<std::pair<Person*, int>> Moves;
		std::vector<std::string> With;
		bool bUp = false;
		for (int Which = 0; Which < circuit::League::Many; ++Which)
		{
			std::vector<std::pair<int, Person*>> Order;
			for (Person& One : People)
			{
				if (One.League == Which)
				{
					Order.push_back({One.Points, &One});
				}
			}
			if (Which == Was)
			{
				Order.push_back({Points, nullptr});
			}
			std::stable_sort(Order.begin(), Order.end(), [](const auto& A, const auto& B) { return A.first > B.first; });
			for (int I = 0; Which + 1 < circuit::League::Many && I < Move && I < static_cast<int>(Order.size()); ++I)
			{
				if (Person* One = Order[static_cast<size_t>(I)].second)
				{
					Moves.push_back({One, Which + 1});
					if (Which == Was)
					{
						With.push_back(One->Key);
					}
				}
				else
				{
					bUp = true;
				}
			}
			int Down = Which > 0 ? Move : 0;
			for (auto I = Order.rbegin(); Down > 0 && I != Order.rend(); ++I)
			{
				if (I->second)
				{
					Moves.push_back({I->second, Which - 1});
					--Down;
				}
			}
		}
		League += bUp ? 1 : 0;
		const auto Fit = [this](Parts& Has, int Which) {
			const circuit::League In = circuit::League::Read(Tune, Which);
			for (int I = 0; I < Parts::Many; ++I)
			{
				Has[I] = std::clamp(Has[I], In.Low, In.High);
			}
		};
		for (const auto& [One, Which] : Moves)
		{
			One->League = Which;
			Fit(One->Fitted, Which);
		}
		for (Person& One : People)
		{
			One.Points = One.Close = 0;
			Spend(One);
		}

		Story.push_back({"", "The season is over. You finished " + Placed(Mine) + " in the " + Name + " class with " + std::to_string(Points) + " points."});
		if (bUp)
		{
			// The old kart is sold.
			float Fetches = 0.f;
			for (int I = 0; I < Parts::Many; ++I)
			{
				for (int Tenths = circuit::League::Read(Tune, Was).Low + 1; Tenths <= Fitted[I]; ++Tenths)
				{
					Fetches += static_cast<float>(Sells.Price(I, Tenths)) * Of("Garage", "Sells");
				}
			}
			if (Fetches >= 1.f)
			{
				Last.Money.push_back({"Old kart sold", static_cast<int>(Fetches)});
				Last.Total += static_cast<int>(Fetches);
				Money += static_cast<int>(Fetches);
			}
			Fit(Fitted, League);
			Damage.fill(0.f);
			Wear.fill(0.f);
			Story.push_back({"", "You move up to the " + Class().Name + " class" + (With.size() == 2 ? ", with " + With[0] + " and " + With[1] + "." : ".")});
			TellOnce("MovedUp");
		}
		else if (Was + 1 < circuit::League::Many)
		{
			Story.push_back({"", "The top " + std::to_string(Move) + " move up. You stay in the " + Name + " class for another year."});
		}
		++Season;
		Round = 0;
		Points = 0;
		ShuffleGrid();
	}

	// ---- Everybody else --------------------------------------------------------------------------------------

	void Career::Become(int Who, Rivalry What)
	{
		Person& One = People[static_cast<size_t>(Who)];
		One.Between = What;
		One.Close = 0;
		Story.push_back({"", What == Rivalry::Feud ? One.Name + " blames you for the damage to their kart, and is now your rival." : "You and " + One.Name + " keep finishing side by side. You are now rivals."});
		TellOnce("FirstRival");
	}

	void Career::CallOut(int Who)
	{
		Person& One = People[static_cast<size_t>(Who)];
		if (One.Between == Rivalry::None)
		{
			One.Between = Rivalry::Sporting;
			One.Close = 0;
		}
	}

	bool Career::ShakeHands(int Who)
	{
		if (!WillShake(Who))
		{
			return false;
		}
		People[static_cast<size_t>(Who)].Between = Rivalry::None;
		return true;
	}

	bool Career::WillShake(int Who) const
	{
		const Person& One = People[static_cast<size_t>(Who)];
		return One.Between != Rivalry::Feud || One.Opinion >= Of("Opinions", "FeudAt") * 0.5f;
	}

	std::string Career::Thinks(int Who) const
	{
		const float How = People[static_cast<size_t>(Who)].Opinion;
		return How <= -60.f ? "Hostile" : How <= -25.f ? "Angry" : How < -5.f ? "Wary" : How <= 8.f ? "Neutral" : How <= 25.f ? "Friendly" : How <= 45.f ? "Respectful" : "Impressed";
	}

	// ---- The story --------------------------------------------------------------------------------------------

	void Career::Tell(const std::string& Part)
	{
		for (int I = 1; Tune.Has("Career", Part, "Page" + std::to_string(I)); ++I)
		{
			const std::string Text = Tune.Text("Career", Part, "Page" + std::to_string(I));
			const size_t Bar = Text.find('|');
			Story.push_back(Bar == std::string::npos ? Page{"", Text} : Page{Text.substr(0, Bar), Text.substr(Bar + 1)});
		}
	}

	void Career::TellOnce(const std::string& Part)
	{
		if (Told.insert(Part).second)
		{
			Tell(Part);
		}
	}
}
