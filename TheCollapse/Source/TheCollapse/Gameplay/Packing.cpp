#include "Gameplay/Packing.h"

#include <cstring>
#include <map>
#include <string>
#include <type_traits>

namespace collapse
{
	// The lists. Whatever is not in them has to be the same for everybody anyway, or be nobody's business but the screen's. The Packing test finds
	// out if something is missing.
	struct Fields
	{
		template <class F> static void Each(F&& Do, const Personal*)
		{
			Do(&Personal::Anvil);
			Do(&Personal::Welded);
			Do(&Personal::Purse);
			Do(&Personal::PlayerName);
			Do(&Personal::Kills);
			Do(&Personal::BossesBeaten);
			Do(&Personal::TimeBonus);
			Do(&Personal::LastItem);
			Do(&Personal::LastSlot);
			Do(&Personal::LastItemFor);
			Do(&Personal::LastSkill);
			Do(&Personal::LastSkillFor);
			Do(&Personal::FlareFor);
			Do(&Personal::FoundLockedExit);
			Do(&Personal::HasMap);
			Do(&Personal::Saying);
			Do(&Personal::SayingId);
			Do(&Personal::SayingFor);
			Do(&Personal::Banner);
			Do(&Personal::BannerFor);
			Do(&Personal::LostReason);
			Do(&Personal::RoomCard);
			Do(&Personal::RoomFor);
			Do(&Personal::RegretIn);
			Do(&Personal::WrongWayIn);
			Do(&Personal::Slain);
			Do(&Personal::WarmFor);
			Do(&Personal::GuideFor);
			Do(&Personal::GoldFireFor);
			Do(&Personal::LastHeard);
			Do(&Personal::ArrowTime);
			Do(&Personal::AssistIn);
			Do(&Personal::Line);
			Do(&Personal::LineIn);
			Do(&Personal::Stubborn);
			Do(&Personal::StubbornIn);
			Do(&Personal::ShoutIn);
			Do(&Personal::EtherealIn);
			Do(&Personal::EmptyIn);
			Do(&Personal::Guided);
			Do(&Personal::SeenArrow);
			Do(&Personal::Warmed);
			Do(&Personal::LastSaid);
			Do(&Personal::SavedHere);
			Do(&Personal::Swings);
			Do(&Personal::Shoots);
			Do(&Personal::Pauses);
			Do(&Personal::Counted);
			Do(&Personal::GoldFireBy);
			Do(&Personal::GoldFireIn);
			Do(&Personal::GoldFireShare);
			Do(&Personal::DoorFor);
			Do(&Personal::SpentNow);
			Do(&Personal::Judged);
			Do(&Personal::Verdict);
			Do(&Personal::Sold);
			Do(&Personal::Party);
			Do(&Personal::Asked);
			Do(&Personal::AskedFor);
			Do(&Personal::TradeWith);
			Do(&Personal::Puts);
			Do(&Personal::PutsGold);
			Do(&Personal::PutsGems);
			Do(&Personal::Agreed);
			Do(&Personal::PutsChanged);
		}
		template <class F> static void Each(F&& Do, const HeroSheet*)
		{
			Do(&HeroSheet::Start);
			Do(&HeroSheet::Class);
			Do(&HeroSheet::Points);
			Do(&HeroSheet::Level);
			Do(&HeroSheet::Xp);
			Do(&HeroSheet::Unspent);
			Do(&HeroSheet::Spent);
			Do(&HeroSheet::Punched);
			Do(&HeroSheet::Weapons);
			Do(&HeroSheet::Drinks);
			Do(&HeroSheet::Held);
			Do(&HeroSheet::Spells);
			Do(&HeroSheet::Known);
			Do(&HeroSheet::Scrolls);
			Do(&HeroSheet::Worn);
			Do(&HeroSheet::Bag);
			Do(&HeroSheet::Potions);
			Do(&HeroSheet::Honed);
			Do(&HeroSheet::Found);
			Do(&HeroSheet::Skills);
			Do(&HeroSheet::Mana);
			Do(&HeroSheet::SprintLeft);
			Do(&HeroSheet::HealthIn);
			Do(&HeroSheet::ManaIn);
			Do(&HeroSheet::BreathIn);
			Do(&HeroSheet::Winded);
			Do(&HeroSheet::Empty);
			Do(&HeroSheet::UltimateIn);
			Do(&HeroSheet::SpellIn);
			Do(&HeroSheet::PotionIn);
			Do(&HeroSheet::Extra);
			Do(&HeroSheet::ItemSkills);
			Do(&HeroSheet::Digging);
			Do(&HeroSheet::MaxMana);
			Do(&HeroSheet::ManaBack);
			Do(&HeroSheet::HealthBack);
			Do(&HeroSheet::MaxSprint);
			Do(&HeroSheet::SprintBack);
			Do(&HeroSheet::JumpCost);
			Do(&HeroSheet::PotionWait);
			Do(&HeroSheet::PotionCharges);
		}
		template <class F> static void Each(F&& Do, const Shot*)
		{
			Do(&Shot::Id);
			Do(&Shot::Pos);
			Do(&Shot::Vel);
			Do(&Shot::Damage);
			Do(&Shot::Life);
			Do(&Shot::Blast);
			Do(&Shot::FromHero);
			Do(&Shot::By);
			Do(&Shot::Magic);
			Do(&Shot::Skill);
			Do(&Shot::SkillLook);
			Do(&Shot::Spell);
			Do(&Shot::Coated);
			Do(&Shot::Mild);
			Do(&Shot::From);
			Do(&Shot::Chill);
			Do(&Shot::Burn);
			Do(&Shot::Comes);
			Do(&Shot::Look);
			Do(&Shot::Carries);
			Do(&Shot::CarriesHealth);
			Do(&Shot::Fine);
			Do(&Shot::Back);
			Do(&Shot::Turning);
			Do(&Shot::Struck);
		}
		template <class F> static void Each(F&& Do, const Arena*)
		{
			Do(&Arena::Middle);
			Do(&Arena::Center);
			Do(&Arena::Radius);
			Do(&Arena::GateCells);
			Do(&Arena::State);
			Do(&Arena::SealIn);
		}
		template <class F> static void Each(F&& Do, const FloorPlan*)
		{
			Do(&FloorPlan::Number);
			Do(&FloorPlan::Theme);
			Do(&FloorPlan::Size);
			Do(&FloorPlan::TimeLimit);
			Do(&FloorPlan::Arenas);
			Do(&FloorPlan::Rooms);
			Do(&FloorPlan::Mobs);
			Do(&FloorPlan::Enemies);
			Do(&FloorPlan::EnemyPower);
			Do(&FloorPlan::ExitLocked);
			Do(&FloorPlan::BossDoor);
			Do(&FloorPlan::Shop);
		}
		template <class F> static void Each(F&& Do, const FloorMap*)
		{
			Do(&FloorMap::Columns);
			Do(&FloorMap::Rows);
			Do(&FloorMap::Cells);
			Do(&FloorMap::Arenas);
			Do(&FloorMap::Chambers);
			Do(&FloorMap::EnemySpawns);
			Do(&FloorMap::Posts);
			Do(&FloorMap::Start);
			Do(&FloorMap::Exit);
		}
		template <class F> static void Each(F&& Do, const Simulation::Traveller*)
		{
			Do(&Simulation::Traveller::Body);
			Do(&Simulation::Traveller::Sheet);
			Do(&Simulation::Traveller::Mine);
		}
		template <class F> static void Each(F&& Do, const Simulation*)
		{
			Each(Do, static_cast<const Personal*>(nullptr)); // whoever's turn it is
			Do(&Simulation::State);
			Do(&Simulation::Sheets);
			Do(&Simulation::Plan);
			Do(&Simulation::Map);
			Do(&Simulation::Units);
			Do(&Simulation::Shots);
			Do(&Simulation::Slams);
			Do(&Simulation::Patches);
			Do(&Simulation::Strikes);
			Do(&Simulation::Drops);
			Do(&Simulation::Wares);
			Do(&Simulation::KeeperHas);
			Do(&Simulation::Stock);
			Do(&Simulation::HasShop);
			Do(&Simulation::ShopAt);
			Do(&Simulation::MapNumber);
			Do(&Simulation::Controlled);
			Do(&Simulation::RunTime);
			Do(&Simulation::TimeLeft);
			Do(&Simulation::SlowFor);
			Do(&Simulation::Stones);
			Do(&Simulation::RoomOrder);
			Do(&Simulation::BossOrder);
			Do(&Simulation::CardBoss);
			Do(&Simulation::CardFor);
			Do(&Simulation::GateRoom);
			Do(&Simulation::GateFor);
			Do(&Simulation::Kept);
			Do(&Simulation::Together);
			Do(&Simulation::Fallen);
			Do(&Simulation::Through);
			Do(&Simulation::Parties);
			Do(&Simulation::HasForge);
			Do(&Simulation::ForgeAt);
			Do(&Simulation::Late);
			Do(&Simulation::Talker);
			Do(&Simulation::Talk);
			Do(&Simulation::TalkId);
			Do(&Simulation::TalkFor);
			Do(&Simulation::TalkIn);
			Do(&Simulation::HammerIn);
			Do(&Simulation::Blows);
			Do(&Simulation::Runs);
			Do(&Simulation::Opener);
			Do(&Simulation::Rng);
			Do(&Simulation::Heroes);
			Do(&Simulation::NextId);
			Do(&Simulation::ThinkIn);
			Do(&Simulation::FloorTime);
			Do(&Simulation::Crumbs);
			Do(&Simulation::NextStone);
			Do(&Simulation::Mild);
			Do(&Simulation::Using);
			Do(&Simulation::ToHeroes);
			Do(&Simulation::Arrivals);
			Do(&Simulation::BlowAt);
			Do(&Simulation::Hitting);
			Do(&Simulation::Bare);
		}
		template <class F> static void Each(F&& Do, const Dungeon*)
		{
			Do(&Dungeon::CaveOpen);
			Do(&Dungeon::CaveFor);
			Do(&Dungeon::At);
			Do(&Dungeon::Down);
			Do(&Dungeon::Over);
			Do(&Dungeon::Floor);
			Do(&Dungeon::Cave);
		}
	};

	namespace
	{
		template <class T> struct IsVector : std::false_type {};
		template <class T> struct IsVector<std::vector<T>> : std::true_type {};
		template <class T> constexpr bool Plain = std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>;

		struct Writer
		{
			std::vector<uint8_t>& Out;

			void Bytes(const void* From, size_t Count)
			{
				const uint8_t* const P = static_cast<const uint8_t*>(From);
				Out.insert(Out.end(), P, P + Count);
			}
			template <class T> void Put(const T& What)
			{
				if constexpr (std::is_same_v<T, std::string> || IsVector<T>::value)
				{
					const uint32_t Count = static_cast<uint32_t>(What.size());
					Bytes(&Count, sizeof(Count));
					if constexpr (std::is_same_v<T, std::string>)
					{
						Bytes(What.data(), What.size());
					}
					else if constexpr (std::is_same_v<T, std::vector<bool>>)
					{
						for (const bool One : What)
						{
							const uint8_t Bit = One;
							Bytes(&Bit, 1);
						}
					}
					else if constexpr (Plain<typename T::value_type>)
					{
						Bytes(What.data(), What.size() * sizeof(typename T::value_type));
					}
					else
					{
						for (const auto& One : What)
						{
							Put(One);
						}
					}
				}
				else if constexpr (std::is_same_v<T, std::map<std::string, int>>)
				{
					const uint32_t Count = static_cast<uint32_t>(What.size());
					Bytes(&Count, sizeof(Count));
					for (const auto& [Key, Value] : What)
					{
						Put(Key);
						Put(Value);
					}
				}
				else if constexpr (Plain<T>)
				{
					Bytes(&What, sizeof(T));
				}
				else
				{
					Fields::Each([&](auto Member) { Put(What.*Member); }, &What);
				}
			}
		};

		struct Reader
		{
			const std::vector<uint8_t>& In;
			size_t At = 0;
			bool Bad = false;

			void Bytes(void* To, size_t Count)
			{
				if (Bad || Count > In.size() - At)
				{
					Bad = true;
					return;
				}
				if (Count > 0)
				{
					std::memcpy(To, In.data() + At, Count);
				}
				At += Count;
			}
			uint32_t Count(size_t Each)
			{
				uint32_t Many = 0;
				Bytes(&Many, sizeof(Many));
				Bad = Bad || Many > (In.size() - At) / std::max<size_t>(1, Each); // more than there is room for
				return Bad ? 0 : Many;
			}
			template <class T> void Get(T& What)
			{
				if constexpr (std::is_same_v<T, std::string>)
				{
					What.resize(Count(1));
					Bytes(What.data(), What.size());
				}
				else if constexpr (std::is_same_v<T, std::vector<bool>>)
				{
					What.assign(Count(1), false);
					for (size_t I = 0; I < What.size(); ++I)
					{
						uint8_t Bit = 0;
						Bytes(&Bit, 1);
						What[I] = Bit != 0;
					}
				}
				else if constexpr (IsVector<T>::value)
				{
					if constexpr (Plain<typename T::value_type>)
					{
						What.resize(Count(sizeof(typename T::value_type)));
						Bytes(What.data(), What.size() * sizeof(typename T::value_type));
					}
					else
					{
						What.resize(Count(1));
						for (auto& One : What)
						{
							Get(One);
						}
					}
				}
				else if constexpr (std::is_same_v<T, std::map<std::string, int>>)
				{
					What.clear();
					for (uint32_t Left = Count(1); Left > 0 && !Bad; --Left)
					{
						std::string Key;
						Get(Key);
						Get(What[Key]);
					}
				}
				else if constexpr (Plain<T>)
				{
					Bytes(&What, sizeof(T));
				}
				else
				{
					Fields::Each([&](auto Member) { Get(What.*Member); }, &What);
				}
			}
		};

		struct Summer
		{
			uint32_t Now = 2166136261u;

			template <class T> void Add(T What)
			{
				static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
				uint8_t Bytes[sizeof(T)];
				std::memcpy(Bytes, &What, sizeof(T));
				for (const uint8_t B : Bytes)
				{
					Now = (Now ^ B) * 16777619u;
				}
			}
		};
	}

	std::vector<uint8_t> Packing::Pack(const Dungeon& From)
	{
		std::vector<uint8_t> Out;
		Out.reserve(200000);
		Writer{Out}.Put(From);
		return Out;
	}

	bool Packing::Unpack(const std::vector<uint8_t>& Bytes, Dungeon& To)
	{
		Reader In{Bytes};
		In.Get(To);
		if (In.Bad || In.At != Bytes.size())
		{
			return false;
		}
		// What a hero can do is worked out from what they have.
		for (Simulation* const Place : {&To.Floor, &To.Cave})
		{
			Place->WorkOut();
		}
		return true;
	}

	namespace
	{
		/** Only what changes: the lists of monsters and items are the same for both already, and long. */
		template <class T> void Same(const T& From, T& To)
		{
			if constexpr (std::is_array_v<T>)
			{
				std::memcpy(&To, &From, sizeof(T));
			}
			else if constexpr (std::is_same_v<T, Simulation>)
			{
				Fields::Each([&](auto Member) { Same(From.*Member, To.*Member); }, &From);
			}
			else
			{
				To = From;
			}
		}
	}

	void Packing::Copy(const Dungeon& From, Dungeon& To)
	{
		Fields::Each([&](auto Member) { Same(From.*Member, To.*Member); }, &From);
	}

	uint32_t Packing::Sum(const Dungeon& Of)
	{
		Summer All;
		for (int P = 0; P < Of.Players(); ++P)
		{
			const Unit& Body = Of.BodyOf(P);
			const HeroSheet& Sheet = Of.SheetOf(P);
			const Personal& Mind = Of.MindOf(P);
			All.Add(Of.WhereIs(P));
			All.Add(Body.Pos.X);
			All.Add(Body.Pos.Y);
			All.Add(Body.Health);
			All.Add(Sheet.Xp);
			All.Add(Sheet.Mana);
			All.Add(Sheet.SprintLeft);
			All.Add(Sheet.Bag.size());
			All.Add(Mind.Purse.Gold);
			All.Add(Mind.Purse.Gems);
			All.Add(Mind.SayingFor);
			All.Add(Mind.TradeWith);
			All.Add(Mind.PutsChanged);
			All.Add(Body.Helped);
		}
		for (const Simulation* const Place : {&Of.Floor, &Of.Cave})
		{
			All.Add(Place->State);
			All.Add(Place->TimeLeft);
			All.Add(Place->Dice());
			for (const Unit& U : Place->Units)
			{
				All.Add(U.Id);
				All.Add(U.Pos.X);
				All.Add(U.Pos.Y);
				All.Add(U.Health);
			}
			for (const Shot& B : Place->Shots)
			{
				All.Add(B.Pos.X);
				All.Add(B.Pos.Y);
			}
			for (const Cell& C : Place->Map.Cells)
			{
				All.Add(C.Kind);
				All.Add(C.Health);
			}
		}
		return All.Now;
	}
}
