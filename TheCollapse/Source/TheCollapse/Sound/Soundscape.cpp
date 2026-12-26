#include "Sound/Soundscape.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
	namespace
	{
		/** True if there are fewer of something than there were. */
		bool Fewer(const std::vector<int>& Now, const std::vector<int>& Was, int Which)
		{
			return Now.size() == Was.size() && Which >= 0 && Which < static_cast<int>(Now.size()) && Now[Which] < Was[Which];
		}
	}

	void Soundscape::Read(const Tuning& Tune, const Finder& Find)
	{
		Entries.clear();
		NotFound.clear();
		Far = std::max(1.f, Tune.Number("Sounds", "Mix", "Far"));
		Fade = Tune.Number("Sounds", "Mix", "MusicFade");
		for (const std::string& Section : Tune.Sections("Sounds", "Sound."))
		{
			Entry E;
			E.Volume = Tune.Number("Sounds", Section, "Volume");
			E.Vary = Tune.Number("Sounds", Section, "Vary");
			E.Gap = Tune.Number("Sounds", Section, "Gap");
			// Either one file, or several takes with numbers on the end.
			const std::string File = Tune.Text("Sounds", Section, "File");
			if (const Mixer::Sound Only = Find(File))
			{
				E.Takes.push_back(Only);
			}
			else
			{
				for (int I = 0; I < 9; ++I)
				{
					const Mixer::Sound Take = Find(File + "_" + std::to_string(I));
					if (!Take)
					{
						break;
					}
					E.Takes.push_back(Take);
				}
			}
			if (E.Takes.empty())
			{
				NotFound.push_back(File);
			}
			Entries[Section.substr(Section.find('.') + 1)] = E;
		}
		ByWeapon.clear();
		for (const std::string& Section : Tune.Sections("Sounds", "Weapon."))
		{
			const auto Named = [&](const char* Key)
			{
				const std::string Name = Tune.Has("Sounds", Section, Key) ? Tune.Text("Sounds", Section, Key) : std::string();
				if (!Name.empty() && Entries.count(Name) == 0)
				{
					NotFound.push_back(Name);
				}
				return Name;
			};
			ByWeapon[Section.substr(Section.find('.') + 1)] = {Named("Swing"), Named("Hit")};
		}
	}

	void Soundscape::SetVolumes(const Tuning& Tune, Mixer& Out) const
	{
		Out.SetVolumes(Tune.Number("Sounds", "Mix", "Sounds"), Tune.Number("Sounds", "Mix", "Music"));
	}

	void Soundscape::Play(const std::string& Name, Mixer& Out, float Volume, float Side)
	{
		const auto Found = Entries.find(Name);
		if (Found == Entries.end() || Found->second.Takes.empty() || Clock - Found->second.Last < Found->second.Gap)
		{
			return;
		}
		Entry& E = Found->second;
		const int Count = static_cast<int>(E.Takes.size());
		int Take = Rng.Int(0, Count - 1);
		if (Take == E.Previous && Count > 1)
		{
			Take = (Take + 1) % Count; // never the same one twice running
		}
		E.Previous = Take;
		E.Last = Clock;
		Out.Play(E.Takes[Take], E.Volume * Volume, 1.f + E.Vary * Rng.Range(-1.f, 1.f), Side);
	}

	void Soundscape::PlayAt(const std::string& Name, const Simulation& Sim, Vec Where, Mixer& Out, float Volume)
	{
		const Vec Off = Where - Sim.Leader().Pos;
		const float Near = 1.f - Off.Length() / Far;
		// The right of the screen is up and to the left on the map.
		const float Side = (Off.Y - Off.X) * 0.7071f / Far;
		if (Near > 0.f)
		{
			Play(Name, Out, Volume * Near, std::max(-0.7f, std::min(0.7f, Side * 1.6f)));
		}
	}

	void Soundscape::Loop(const std::string& Name, float Volume, float Seconds, bool Music, Mixer& Out)
	{
		const auto Found = Entries.find(Name);
		if (Found != Entries.end() && !Found->second.Takes.empty())
		{
			Out.Keep(Name, Found->second.Takes[0], Volume * Found->second.Volume, Seconds, Music);
		}
	}

	std::string Soundscape::OfWeapon(const WeaponDef& Weapon, bool Hit, const char* Otherwise) const
	{
		const auto Found = ByWeapon.find(Weapon.Id);
		const std::string Own = Found == ByWeapon.end() ? std::string() : Hit ? Found->second.Hit : Found->second.Swing;
		return Own.empty() ? Otherwise : Own;
	}

	void Soundscape::Hear(const Simulation& Sim, const std::vector<Event>& Events, Mixer& Out)
	{
		const bool Ice = Sim.Plan.Theme == Biome::Ice;
		const Unit& Me = Sim.Leader();
		const HeroSheet& Sheet = Sim.Sheet();
		const auto Any = [&Events](EventKind Kind) { return std::any_of(Events.begin(), Events.end(), [Kind](const Event& E) { return E.Kind == Kind; }); };

		// The pickaxe does not always say that it was swung, so this goes by how long ago it was: whatever it meets sounds the same.
		const bool Picked = Me.SinceDig < DigWas;
		DigWas = Me.SinceDig;
		const WeaponDef& Weapon = Picked ? Sim.Rules.Gear.Weapons[Sim.Rules.Gear.Pickaxe] : Sheet.InHand(Sim.Rules);
		if (Picked && !Any(EventKind::BlockHit) && !Any(EventKind::BlockBroken))
		{
			PlayAt(OfWeapon(Weapon, false, "Swing"), Sim, Me.Pos, Out);
		}
		bool Swinging = Picked; // whether whoever is hurt next was hit with it
		for (const Event& E : Events)
		{
			const auto Here = [&](const std::string& Name, float Volume = 1.f) { PlayAt(Name, Sim, E.Pos, Out, Volume); };
			switch (E.Kind)
			{
			case EventKind::BlockHit:
			{
				// Obsidian is the same whatever is behind it, down to the blow that lets somebody out and leaves a hole there.
				const Tile Kind = Sim.Map.Cells[Sim.Map.IndexAt(E.Pos)].Kind;
				if (Kind == Tile::Gate)
				{
					Here("GateHit");
					break;
				}
				if (const Soil Made = Sim.Map.Cells[Sim.Map.IndexAt(E.Pos)].Made; Made != Soil::Firm && Kind == Tile::Rock)
				{
					Here("DigDirt");
					break;
				}
				Here(Kind == Tile::Bedrock || (Kind == Tile::Floor && Any(EventKind::ChildFreed)) ? "Obsidian" : Ice ? "DigIce" : "Dig");
				break;
			}
			case EventKind::BlockBroken:
			{
				const Soil Made = Sim.Map.Cells[Sim.Map.IndexAt(E.Pos)].Made;
				Here(Made == Soil::Sand ? "BreakSand" : Made == Soil::Dirt ? "BreakDirt" : Ice ? "BreakIce" : "Break");
				break;
			}
			case EventKind::GoldFound: Here("Gold"); break;
			case EventKind::GemFound: Here("Gem"); break;
			case EventKind::Swung:
				Swinging = true;
				if (!Picked)
				{
					const bool Heavy = Me.Skill >= 0 && (Sim.Rules.Skills.All[Me.Skill].When == SkillWhen::Held || Me.SkillLook >= 1);
					const bool Bare = E.Amount == static_cast<int>(WeaponKind::Tool);
					Here(Heavy && !Bare ? "SwingHeavy" : OfWeapon(Weapon, false, "Swing"));
				}
				break;
			case EventKind::Shot: Here(OfWeapon(Weapon, false, E.Amount == static_cast<int>(WeaponKind::Staff) ? "Staff" : "Bow")); break;
			case EventKind::EnemyHurt:
			{
				if (E.With != Blow::Hand)
				{
					Here(E.With == Blow::Arrow ? "ArrowHit" : "MagicHit");
					break;
				}
				// Spells that fall from above hurt things too. Only what is close enough, just after a swing, was hit with what is in hand.
				const bool Close = (E.Pos - Me.Pos).Length() < Weapon.Range + 1.5f;
				Here(Swinging && Close ? OfWeapon(Weapon, true, "Hit") : "Hit");
				break;
			}
			case EventKind::HeroHurt: Here("HeroHurt"); break;
			case EventKind::HeroDown: Here("HeroDown"); break;
			case EventKind::XpGained: Here("Kill"); break;
			case EventKind::SpellCast:
				if (E.Amount >= 0 && E.Amount < static_cast<int>(Sim.Rules.Spells.size()))
				{
					Here(Sim.Rules.Spells[E.Amount].Id);
				}
				if (Fewer(Sheet.Scrolls, ScrollsWas, E.Amount))
				{
					Here("Scroll");
				}
				break;
			case EventKind::Exploded: Here("Explode"); break;
			case EventKind::Struck: Here("Struck" + Sim.Rules.Spells[E.Amount].Id); break;
			case EventKind::Blocked: Here("Blocked"); break;
			case EventKind::Knocked: Here("Knocked"); break;
			case EventKind::Refilled: Here("Mana"); break;
			case EventKind::Healed:
				// Spells bring their own sound, and not everything that heals comes in a mug.
				if (Drank(Sim))
				{
					Here("Potion");
				}
				else if (!Any(EventKind::SpellCast))
				{
					Here("Healed");
				}
				break;
			case EventKind::Saved: Here("Saved"); break;
			case EventKind::StoneLanded: Here("StoneLands", 0.5f + 0.5f * E.Damage); break;
			case EventKind::Snarled: Here("Snarl"); break;
			case EventKind::CavedIn: Play("CaveIn", Out); break;
			case EventKind::Spoke: Play(Sim.SayingId, Out); break;
			case EventKind::LevelUp: Here("LevelUp"); break;
			case EventKind::SkillLearnt: Here("SkillLearnt"); break;
			case EventKind::SkillGrew: Here("SkillGrew"); break;
			case EventKind::Unleashed: Here("Ultimate"); break;
			case EventKind::ItemDropped: Here("ItemDrop"); break;
			case EventKind::ItemFound:
			{
				const ItemDef& Item = Sim.Rules.Gear.Items[E.Amount];
				const bool Known = Sim.LastItem == E.Amount;
				Here(Item.Spell >= 0 && !Item.Scroll ? "Book" : Known && Sim.LastSlot == Simulation::PutOn ? "PutOn" : Known && Sim.LastSlot == Simulation::InBag ? "InBag" : "ItemFound");
				break;
			}
			case EventKind::MapFound: Here("MapFound"); break;
			case EventKind::Bought: Here("Buy"); break;
			case EventKind::TooDear: Here("TooDear"); break;
			case EventKind::GateSealed: Play("GateSeal", Out); break;
			case EventKind::GateOpened: Play("GateOpen", Out); break;
			case EventKind::SlamLanded: Here("Slam"); break;
			case EventKind::BossFell: Here("BossFell"); break;
			case EventKind::BossRose: Here("BossRose"); break;
			case EventKind::ChildFreed: Here("ChildFreed"); break;
			case EventKind::WentHome: Play("WentHome", Out); break;
			}
		}
		ScrollsWas = Sheet.Scrolls;
		PotionsWas = Sheet.Potions;
	}

	bool Soundscape::Drank(const Simulation& Sim) const
	{
		const std::vector<int>& Now = Sim.Sheet().Potions;
		for (int I = 0; I < static_cast<int>(Now.size()); ++I)
		{
			if (Sim.Rules.Gear.Items[I].Slot == ItemSlot::HealthPotion && Fewer(Now, PotionsWas, I))
			{
				return true;
			}
		}
		return false;
	}

	void Soundscape::Surround(const Simulation* Sim, float Dt, Mixer& Out)
	{
		Clock += Dt;
		const bool Walking = Sim && Sim->Walking();
		bool Fight = false;
		bool Telly = false;
		float Fire = 0.f;
		bool Burning = false;
		if (Walking)
		{
			const Vec Me = Sim->Leader().Pos;
			for (const Unit& U : Sim->Units)
			{
				Fight = Fight || (U.Kind == UnitKind::Boss && U.Awake && U.Alive);
			}
			for (const Post& Thing : Sim->Map.Posts)
			{
				const float Near = std::max(0.f, 1.f - (Thing.Pos - Me).Length() / Far);
				Fire = Thing.Kind == Furniture::Fire ? Near : Fire;
				Telly = Telly || (Thing.Kind == Furniture::Telly && Fight);
			}
			if (Sim->CardFor > 0.f && CardWas != Sim->CardBoss)
			{
				Play("BossCard", Out);
			}
			CardWas = Sim->CardFor > 0.f ? Sim->CardBoss : -1;

			const bool Charged = Sim->Leader().HeldFor >= Sim->Rules.Skills.HoldTime;
			if (Charged && !WasCharged)
			{
				Play("Charged", Out);
			}
			WasCharged = Charged;
			const bool Jumping = Sim->Airborne(Sim->Leader());
			if (Jumping && !WasJumping)
			{
				Play("Jump", Out);
			}
			WasJumping = Jumping;
			Burning = Sim->Leader().BurnFor > 0.f && Sim->Leader().Alive;
			if (Burning && !WasBurning)
			{
				Play("Sizzle", Out);
			}
		}
		WasBurning = Burning;
		const bool Resting = Sim && Sim->State == Phase::Rest;
		const bool Over = Sim && !Walking;
		// The card has its own fanfare, and the music comes in under the end of it.
		const bool Waiting = Fight && Sim->CardFor > 0.f;
		Loop("BossMusic", Fight ? (Waiting ? 0.25f : 1.f) : 0.f, Fight ? 0.6f : Fade, true, Out);
		Loop("RestMusic", Resting ? 1.f : 0.f, Fade, true, Out);
		Loop("TitleMusic", !Sim || Over ? 1.f : 0.f, Fade, true, Out);
		Loop("Cave", Fight ? 0.35f : 1.f, 1.f, false, Out);
		Loop("Fire", Fire, 0.3f, false, Out);
		Loop("Burning", Burning ? 1.f : 0.f, 0.2f, false, Out);
		Loop("Telly", Telly ? 1.f : 0.f, 0.5f, false, Out);
		Loop("Rumble", !Walking ? 0.f : Sim->Tremor() > 0.f ? 1.f : Sim->Collapsing() ? 0.25f : 0.f, 0.5f, false, Out);
	}
}
