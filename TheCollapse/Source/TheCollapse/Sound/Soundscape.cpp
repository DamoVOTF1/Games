#include "Sound/Soundscape.h"

#include <algorithm>
#include <cmath>

namespace collapse
{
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

	void Soundscape::Hear(const Simulation& Sim, const std::vector<Event>& Events, Mixer& Out)
	{
		const bool Ice = Sim.Plan.Theme == Biome::Ice;
		for (const Event& E : Events)
		{
			const auto Here = [&](const char* Name, float Volume = 1.f) { PlayAt(Name, Sim, E.Pos, Out, Volume); };
			switch (E.Kind)
			{
			case EventKind::BlockHit: Here(Ice ? "DigIce" : "Dig"); break;
			case EventKind::BlockBroken: Here(Ice ? "BreakIce" : "Break"); break;
			case EventKind::GoldFound: Here("Gold"); break;
			case EventKind::GemFound: Here("Gem"); break;
			case EventKind::Swung:
				Here(Sim.Leader().Skill >= 0 && (Sim.Rules.Skills.All[Sim.Leader().Skill].When == SkillWhen::Held || Sim.Leader().SkillLook >= 1) ? "SwingHeavy" : "Swing");
				break;
			case EventKind::Shot: Here(E.Amount == static_cast<int>(WeaponKind::Staff) ? "Staff" : "Bow"); break;
			case EventKind::EnemyHurt: Here("Hit"); break;
			case EventKind::HeroHurt: Here("HeroHurt"); break;
			case EventKind::HeroDown: Here("HeroDown"); break;
			case EventKind::XpGained: Here("Kill"); break;
			case EventKind::SpellCast:
				if (E.Amount >= 0 && E.Amount < static_cast<int>(Sim.Rules.Spells.size()))
				{
					Here(Sim.Rules.Spells[E.Amount].Id.c_str());
				}
				break;
			case EventKind::Exploded: Here("Explode"); break;
			case EventKind::Struck: Here(("Struck" + Sim.Rules.Spells[E.Amount].Id).c_str()); break;
			case EventKind::Blocked: Here("Blocked"); break;
			case EventKind::Knocked: Here("Knocked"); break;
			case EventKind::Refilled: Here("Potion"); break;
			case EventKind::Healed:
				// Spells bring their own sound.
				if (std::none_of(Events.begin(), Events.end(), [](const Event& Other) { return Other.Kind == EventKind::SpellCast; }))
				{
					Here("Potion");
				}
				break;
			case EventKind::LevelUp: Here("LevelUp"); break;
			case EventKind::SkillLearnt: Here("SkillLearnt"); break;
			case EventKind::SkillGrew: Here("SkillGrew"); break;
			case EventKind::Unleashed: Here("Ultimate"); break;
			case EventKind::ItemDropped: Here("ItemDrop"); break;
			case EventKind::ItemFound: Here("ItemFound"); break;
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
	}

	void Soundscape::Surround(const Simulation* Sim, float Dt, Mixer& Out)
	{
		Clock += Dt;
		const bool Walking = Sim && Sim->Walking();
		bool Fight = false;
		bool Telly = false;
		float Fire = 0.f;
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
		}
		const bool Resting = Sim && Sim->State == Phase::Rest;
		const bool Over = Sim && !Walking;
		// The card has its own fanfare, and the music comes in under the end of it.
		const bool Waiting = Fight && Sim->CardFor > 0.f;
		Loop("BossMusic", Fight ? (Waiting ? 0.25f : 1.f) : 0.f, Fight ? 0.6f : Fade, true, Out);
		Loop("RestMusic", Resting ? 1.f : 0.f, Fade, true, Out);
		Loop("TitleMusic", !Sim || Over ? 1.f : 0.f, Fade, true, Out);
		Loop("Cave", Fight ? 0.35f : 1.f, 1.f, false, Out);
		Loop("Fire", Fire, 0.3f, false, Out);
		Loop("Telly", Telly ? 1.f : 0.f, 0.5f, false, Out);
		Loop("Rumble", Walking && Sim->Collapsing() ? 1.f : 0.f, 1.5f, false, Out);
	}
}
