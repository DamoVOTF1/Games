#include "Gameplay/Simulation.h"
#include "Rules/Exact.h"

#include <algorithm>

namespace collapse
{
	int Simulation::DigTarget(const Unit& U, Vec Aim) const
	{
		const float Reach = Tune.Number("Gameplay", "Digging", "Reach");
		const Vec Offset = Aim - U.Pos;
		const Vec Way = Offset.Unit();
		// The first block along the aim line, never past the cursor by more than half a block.
		const float Far = std::min(Reach, Offset.Length() + 0.5f);
		for (float D = 0.f; D <= Far; D += 0.05f)
		{
			const Vec P = U.Pos + Way * D;
			if (Map.SolidAt(P))
			{
				const int Block = Map.IndexAt(P);
				return Block;
			}
		}
		return -1;
	}

	void Simulation::Dig(Unit& U, int CellIndex)
	{
		Cell& C = Map.Cells[CellIndex];
		const Vec P = Map.CenterOf(CellIndex);
		if (C.Kind == Tile::Brick)
		{
			HitWall(U, CellIndex);
			return;
		}
		if (KeptForLater(C.Kind))
		{
			Emit(EventKind::BlockHit, P);
			return;
		}
		if (!Map.Diggable(CellIndex))
		{
			// Too hard to dig, but it rings like any other block, so it gives nothing away.
			Emit(EventKind::BlockHit, P);
			if (++Stubborn >= Tune.Whole("Gameplay", "Obsidian", "After") && StubbornIn <= 0.f && SayingFor <= 0.f)
			{
				Stubborn = 0;
				StubbornIn = Tune.Number("Gameplay", "Obsidian", "Every");
				SayOnce("Stubborn");
			}
			return;
		}
		Stubborn = 0;
		const bool Clean = Sheets[U.Type].Can(ItemSkill::KeepDigging) && Rng.Unit() < SkillNumber(ItemSkill::KeepDigging, "Chance");
		C.Health -= Clean ? C.Health : Sheets[U.Type].Digging;
		if (C.Buried && C.Health <= 0.f && Map.Arenas[C.Arena].State != ArenaState::Cleared)
		{
			if (Map.Arenas[C.Arena].State == ArenaState::Sealed)
			{
				FreeChild(CellIndex);
				return;
			}
			C.Health = 0.01f; // nobody comes out before the gate is shut
		}
		if (C.Health > 0.f)
		{
			Emit(EventKind::BlockHit, P);
			return;
		}
		C.Buried = false;
		if (C.Kind == Tile::Gold)
		{
			Emit(EventKind::GoldFound, P, Purse.EarnGold(Tune, "GoldPerBlock", Plan.Number, GoldTimes()));
		}
		else if (C.Kind == Tile::Gem)
		{
			Emit(EventKind::GemFound, P, Purse.EarnGems(Tune, "GemsPerBlock"));
		}
		GainXp(Tune.Whole("Characters", "Levelling", "XpPerBlock"));
		if (C.Kind == Tile::Rock && C.Made == Soil::Sand)
		{
			U.Sandy = std::min(Tune.Number("Gameplay", "Sand", "Most"), U.Sandy + Tune.Number("Gameplay", "Sand", "Slow"));
		}
		C.Kind = Tile::Floor;
		C.Dug = true;
		C.Health = 0.f;
		Emit(EventKind::BlockBroken, P);
		Changed.push_back(CellIndex);
		ThinkIn = 0.f; // paths and light change straight away
	}

	/** Somebody was walled up in there. */
	void Simulation::FreeChild(int CellIndex)
	{
		Cell& C = Map.Cells[CellIndex];
		C.Kind = Tile::Floor;
		C.Dug = true;
		C.Buried = false;
		C.Health = 0.f;
		Changed.push_back(CellIndex);
		ThinkIn = 0.f;
		const Vec P = Map.CenterOf(CellIndex);
		Emit(EventKind::BlockBroken, P);
		Emit(EventKind::ChildFreed, P);
		Unit Child = MakeHostile(UnitKind::Friend, Cast.FindEnemy("Child"), P);
		Child.Awake = true;
		Child.Arena = C.Arena;
		Child.Facing = (Map.Arenas[C.Arena].Center - P).Unit();
		Arrivals.push_back(Child);
		if (Unit* Father = BossIn(C.Arena))
		{
			// He stops whatever he was doing.
			Father->StunFor = Own(*Father, "Stares");
			Father->Facing = (P - Father->Pos).Unit();
			if (Map.BuriedIn(C.Arena).empty())
			{
				Father->Stage = 2;
				Father->StunFor = 0.f;
				Father->SpecialFor = Own(*Father, "Stares") + 1.f;
				Father->Pose = Posture::Up;
				Slams.clear();
				Shots.clear();
				Announce("They are all out", 3.f);
			}
			else
			{
				Announce("Somebody small climbs out of the wall", 3.f);
			}
		}
	}

	void Simulation::Fire(const Unit& U, Vec Direction, float Speed)
	{
		Speed *= Tune.Number("Gameplay", "Pace", "Shots") * (U.Kind == UnitKind::Hero ? 1.f : Tune.Number("Gameplay", "Pace", "MonsterShots"));
		const Stats& S = StatsOf(U);
		Shot B;
		B.Id = NextId++;
		B.Pos = B.From = U.Pos + Direction * S.Radius;
		B.Vel = Direction * Speed;
		B.Damage = S.Damage * U.Power;
		B.Blast = S.Blast;
		B.FromHero = U.Kind == UnitKind::Hero;
		B.By = Controlled;
		B.Magic = B.FromHero && Sheets[U.Type].HeldKind(Rules) == WeaponKind::Staff;
		B.Mild = B.Magic && Rules.Gear.Items[Sheets[U.Type].InHand(Rules).Item].Rank == Tier::Common;
		B.Coated = B.FromHero && Sheets[U.Type].HeldKind(Rules) == WeaponKind::Bow && U.ArrowsFor > 0.f ? U.Arrows : -1;
		B.Life = (std::max(S.Range, 6.f) + 1.5f) / Speed;
		B.Chill = S.Chill;
		B.Burn = S.Burn;
		if (U.Kind == UnitKind::Enemy && S.Does == Manner::Fines)
		{
			B.Look = ShotLook::Ticket;
			B.Fine = static_cast<int>(Quirk(U, "Fine"));
			B.CarriesHealth = Quirk(U, "Clamps");
			Cry(U);
		}
		if (B.FromHero && Sheets[U.Type].InHand(Rules).Returns)
		{
			B.Comes = true;
			B.Life = S.Range / Speed;
		}
		Shots.push_back(B);
	}

	bool Simulation::Thrown() const
	{
		return Sheet().InHand(Rules).Returns && std::any_of(Shots.begin(), Shots.end(), [](const Shot& B) { return B.Comes; });
	}

	/** Far enough. Everybody it has been past gets another go. */
	void Simulation::TurnRound(Shot& B)
	{
		B.Back = true;
		B.Turning = 0.f;
		B.Life = 6.f; // it will be home long before that
		B.Struck.clear();
	}

	int Simulation::SkillNow(const Unit& U, Vec Move, float Still) const
	{
		const SkillRules& All = Rules.Skills;
		if (Airborne(U))
		{
			return All.Find(U.Leaping ? SkillWhen::Leap : SkillWhen::Air);
		}
		if (Move.Length() > 0.1f)
		{
			return Move.Unit().Dot(U.Facing) < -0.6f ? All.Find(SkillWhen::Retreat) : U.Sprinting ? All.Find(SkillWhen::Run) : -1;
		}
		return Still >= All.StandTime ? All.Find(SkillWhen::Still) : -1;
	}

	/** One attack by a hero, with whatever skill goes with it. */
	void Simulation::Swing(Unit& U, int Skill)
	{
		HeroSheet& Sheet = Sheets[U.Type];
		U.Wants = false;
		Noise(Tune.Number("Rooms", "Rooms", "SwingNoise"));
		if (Sheet.Empty)
		{
			if (Sheet.HeldKind(Rules) == WeaponKind::Bow)
			{
				Sheet.BreathIn = Tune.Number("Characters", "Dexterity", "AfterShot"); // it comes back when you stop
			}
			if (EmptyIn <= 0.f)
			{
				EmptyIn = Tune.Number("Weapons", "Empty", "SayEvery");
				Announce(Tune.Text("Weapons", "Empty", Sheet.HeldKind(Rules) == WeaponKind::Staff ? "SayMana" : "SayStamina"), Tune.Number("Weapons", "Empty", "SayFor"));
			}
		}
		else if (StatsOf(U).Projectile > 0.f)
		{
			Sheet.PoolOf(Sheet.HeldKind(Rules)) -= Sheet.InHand(Rules).Cost;
			if (Sheet.HeldKind(Rules) == WeaponKind::Staff)
			{
				Sheet.ManaIn = Tune.Number("Characters", "Intelligence", "ManaBackAfter");
			}
			else
			{
				Sheet.BreathIn = Tune.Number("Characters", "Dexterity", "AfterShot");
			}
		}
		U.Skill = Skill;
		U.SkillLook = Skill >= 0 && Sheet.Skills[Skill].Level > 0 ? Rules.Skills.Look(Sheet.Skills[Skill].Level) : -1;
		Emit(StatsOf(U).Projectile > 0.f ? EventKind::Shot : EventKind::Swung, U.Pos, static_cast<int>(Sheet.HeldKind(Rules)));
		if (Sheet.Can(ItemSkill::UnexpectedItem) && ++Shoots % static_cast<int>(SkillNumber(ItemSkill::UnexpectedItem, "Every")) == 0)
		{
			std::vector<int> Nasty;
			for (int I = 0; I < static_cast<int>(Rules.Spells.size()); ++I)
			{
				if (Rules.Spells[I].Kind <= SpellKind::Storm)
				{
					Nasty.push_back(I);
				}
			}
			Conjure(U, Nasty[Rng.Int(0, static_cast<int>(Nasty.size()) - 1)], U.Pos + U.Facing * 4.f);
		}
		if (Attack(U, U.Facing, Skill) && Sheet.Weapons[Sheet.Held] < 0 && Sheet.Punched < Rules.Skills.BareShows)
		{
			Announce(Tune.Text("Gameplay", "Punch", "Say"), Tune.Number("Gameplay", "Punch", "SayFor"));
		}
	}

	void Simulation::SwingPickaxe(Unit& U, int Block, int Skill)
	{
		const WeaponDef& Pickaxe = Rules.Gear.Weapons[Rules.Gear.Pickaxe];
		U.Skill = U.SkillLook = -1;
		U.SinceDig = 0.f;
		Noise(Tune.Number("Rooms", "Rooms", "SwingNoise"));
		if (DigBoss(U))
		{
			U.AttackIn = Pickaxe.Interval;
			U.SinceSwing = 0.f;
			return;
		}
		if (Block < 0)
		{
			Emit(EventKind::Swung, U.Pos, static_cast<int>(Pickaxe.Kind));
		}
		if (Attack(U, U.Facing, Skill, &Pickaxe) && EtherealIn <= 0.f)
		{
			EtherealIn = Tune.Number("Gameplay", "Ethereal", "Every");
			Announce(Tune.Text("Gameplay", "Ethereal", "Say"), Tune.Number("Gameplay", "Ethereal", "SayFor"));
		}
		if (Block >= 0)
		{
			// Digging keeps the pickaxe's own pace: Attacks is only for hitting monsters.
			U.AttackIn = Pickaxe.Interval * Tune.Number("Gameplay", "Pace", "Attacks");
			if (U.Hurrying)
			{
				HeroSheet& Digger = Sheets[U.Type];
				U.AttackIn *= Tune.Number("Gameplay", "Digging", "HurryTimes");
				Digger.SprintLeft = std::max(0.f, Digger.SprintLeft - Tune.Number("Gameplay", "Digging", "HurryCost"));
				Digger.Winded = Digger.SprintLeft <= 0.f;
			}
			const Vec Here = Map.CenterOf(Block);
			Dig(U, Block);
			if (Sheets[U.Type].Get(Attribute::Strength) >= Tune.Whole("Gameplay", "Digging", "TwoTilesAt"))
			{
				// Straight on through into the one behind.
				const int Behind = Map.Find(Here + (Here - U.Pos).Unit() * Hex::Width);
				if (Behind >= 0 && Behind != Block && Map.Diggable(Behind))
				{
					Dig(U, Behind);
				}
			}
		}
	}

	/** What a skill does once it is an ultimate, on top of the attack itself. */
	void Simulation::Unleash(Unit& U, int Skill, Vec Direction, float Damage)
	{
		const SkillDef& S = Rules.Skills.All[Skill];
		Sheets[U.Type].UltimateIn = Rules.Skills.UltimateEvery;
		Emit(EventKind::Unleashed, U.Pos, Skill);
		if (S.Shape == SkillShape::Fan)
		{
			const int Count = std::max(2, static_cast<int>(S.Size));
			for (int I = 0; I < Count; ++I)
			{
				const float Turn = -0.85f + 1.7f * static_cast<float>(I) / static_cast<float>(Count - 1);
				Fire(U, {Direction.X * Exact::Cos(Turn) - Direction.Y * Exact::Sin(Turn), Direction.X * Exact::Sin(Turn) + Direction.Y * Exact::Cos(Turn)}, 13.f);
				Shots.back().Damage = Damage * S.Share;
				Shots.back().Skill = Skill;
				Shots.back().SkillLook = 3;
			}
			return;
		}
		const Vec From = U.Pos;
		const Vec Middle = From + Direction * (S.When == SkillWhen::Held ? 0.f : 1.2f);
		for (size_t I = 0; I < Units.size(); ++I)
		{
			Unit& Other = Units[I];
			if (!Other.Alive || Other.Kind == UnitKind::Hero || Other.Kind == UnitKind::Friend || !Map.ClearLine(From, Other.Pos))
			{
				continue;
			}
			const float Wide = StatsOf(Other).Radius;
			const Vec Off = Other.Pos - From;
			const float Along = Off.Dot(Direction);
			const float Across = std::fabs(Off.X * Direction.Y - Off.Y * Direction.X);
			if (S.Shape == SkillShape::Ring ? (Other.Pos - Middle).Length() < S.Size + Wide : Along > 0.f && Along < S.Size + Wide && Across < 0.8f + Wide)
			{
				Hurt(Other, Damage * S.Share);
			}
		}
		if (S.When == SkillWhen::Run)
		{
			Slide(U, Direction * (S.Size * 0.5f)); // goes through with it
		}
	}

	/** A kill made with a skill, or the one that teaches it. */
	void Simulation::Practise(int Skill, int Worth)
	{
		const SkillRules& All = Rules.Skills;
		SkillProgress& Own = Sheets[Units[Controlled].Type].Skills[Skill];
		const int Before = Own.Level;
		if (Own.Level == 0)
		{
			Own.Level = 1; // the kill that teaches it does not count towards the next level
		}
		else if (Own.Level < All.Ultimate)
		{
			Own.Kills += Worth;
			while (Own.Level < All.Ultimate && Own.Kills >= All.KillsFor(Own.Level))
			{
				Own.Kills -= All.KillsFor(Own.Level);
				++Own.Level;
			}
		}
		if (Own.Level != Before)
		{
			LastSkill = Skill;
			LastSkillFor = 5.f;
			Emit(Before == 0 ? EventKind::SkillLearnt : EventKind::SkillGrew, Units[Controlled].Pos, Skill);
		}
	}

	bool Simulation::Attack(Unit& U, Vec Direction, int Skill, const WeaponDef* With)
	{
		Stats S = StatsOf(U);
		if (With)
		{
			S.Damage = With->Damage;
			S.Range = With->Range;
			S.Interval = With->Interval;
			S.Projectile = With->Projectile;
		}
		U.AttackIn = S.Interval;
		U.SinceSwing = 0.f;
		U.Facing = Direction;
		const int Level = Skill >= 0 ? Sheets[U.Type].Skills[Skill].Level : 0;
		const float Damage = S.Damage * U.Power * (Skill >= 0 ? Rules.Skills.All[Skill].Power * Rules.Skills.Times(Level) : 1.f);
		const float Reach = S.Range * (1.f + Rules.Skills.ReachPerLook * static_cast<float>(Rules.Skills.Look(Level)));
		const int Before = Using;
		Using = Skill;
		const bool ByHero = U.Kind == UnitKind::Hero;
		Bare = ByHero && !With && Sheets[U.Type].Weapons[Sheets[U.Type].Held] < 0;
		if (Level >= Rules.Skills.Ultimate && Sheets[U.Type].UltimateIn <= 0.f)
		{
			Unleash(U, Skill, Direction, Damage);
		}
		if (S.Projectile > 0.f)
		{
			Fire(U, Direction, S.Projectile);
			Shots.back().Damage = Damage;
			Shots.back().Skill = Skill;
			Shots.back().SkillLook = Level > 0 ? Rules.Skills.Look(Level) : -1;
			Using = Before;
			Bare = false;
			return true;
		}
		bool Hit = false;
		for (size_t I = 0; I < Units.size(); ++I)
		{
			Unit& Other = Units[I];
			if (!Other.Alive || Other.Kind == UnitKind::Friend || (Other.Kind == UnitKind::Hero) == ByHero)
			{
				continue;
			}
			const Vec Offset = Other.Pos - U.Pos;
			const bool InReach = Offset.Length() <= Reach + StatsOf(Other).Radius;
			if (InReach && Offset.Unit().Dot(Direction) > 0.3f && Map.ClearLine(U.Pos, Other.Pos))
			{
				Hurt(Other, Damage);
				Hit = true;
				if (!ByHero)
				{
					const TraitDef Odd = U.Trait >= 0 ? Cast.Traits[U.Trait] : TraitDef();
					Afflict(Other, std::max(S.Chill, Odd.Chill), std::max(S.Burn, Odd.Burn), Damage);
					U.Health = std::min(U.MaxHealth, U.Health + Damage * Odd.Drain);
				}
				if (ByHero && !With)
				{
					AlsoOnHit(Other, Damage, false);
				}
				else if (!ByHero && Sheets[Other.Type].Can(ItemSkill::PersonalSpace))
				{
					Hurt(U, Damage * SkillNumber(ItemSkill::PersonalSpace, "Share"));
				}
			}
		}
		Using = Before;
		Bare = false;
		if (Hit && ByHero && !With && Sheets[U.Type].Can(ItemSkill::SuctionCup) && ++Swings % static_cast<int>(SkillNumber(ItemSkill::SuctionCup, "Every")) == 0)
		{
			const float Wide = SkillNumber(ItemSkill::SuctionCup, "Reach");
			Emit(EventKind::Knocked, U.Pos, static_cast<int>(Wide));
			for (Unit& Other : Units)
			{
				const Vec Off = U.Pos - Other.Pos;
				if (Other.Alive && Other.Kind == UnitKind::Enemy && Off.Length() < Wide + StatsOf(Other).Radius && Map.ClearLine(U.Pos, Other.Pos))
				{
					// Up against you, and nobody bites while they are being pulled along.
					Slide(Other, Off.Unit() * std::max(0.f, Off.Length() - 1.f));
					Other.BiteIn = 0.f;
					Other.AttackIn = std::max(Other.AttackIn, 0.5f);
				}
			}
		}
		if (Hit && ByHero && !With && Sheets[U.Type].Can(ItemSkill::KnockThrough) && ++Swings % static_cast<int>(SkillNumber(ItemSkill::KnockThrough, "Every")) == 0)
		{
			const float Wide = SkillNumber(ItemSkill::KnockThrough, "Reach");
			Emit(EventKind::Knocked, U.Pos, static_cast<int>(Wide));
			for (Unit& Other : Units)
			{
				if (Other.Alive && Other.Kind != UnitKind::Friend && Other.Kind != UnitKind::Hero && (Other.Pos - U.Pos).Length() < Wide + StatsOf(Other).Radius && Map.ClearLine(U.Pos, Other.Pos))
				{
					Hurt(Other, Damage);
				}
			}
		}
		return Hit;
	}

	bool Simulation::CanCast(int Spell) const
	{
		if (Spell < 0 || Spell >= static_cast<int>(Rules.Spells.size()))
		{
			return false;
		}
		if (Rules.Spells[Spell].Kind >= SpellKind::Hop && ShutIn())
		{
			return false;
		}
		return Sheet().SpellIn[Spell] <= 0.f && (Sheet().CanCastUnaided(Rules, Spell) || Sheet().Scrolls[Spell] > 0);
	}

	void Simulation::CastSpell(Unit& U, int Spell, Vec Aim)
	{
		HeroSheet& Sheet = Sheets[U.Type];
		const SpellDef& S = Rules.Spells[Spell];
		if (Sheet.CanCastUnaided(Rules, Spell))
		{
			Sheet.Mana -= S.Mana;
		}
		else
		{
			Sheet.UseScroll(Rules, Spell);
		}
		Sheet.SpellIn[Spell] = S.Wait * (Sheet.Can(ItemSkill::SkipTheBoringBits) ? 1.f - SkillNumber(ItemSkill::SkipTheBoringBits, "Share") : 1.f);
		Sheet.ManaIn = Tune.Number("Characters", "Intelligence", "ManaBackAfter");
		U.SinceSwing = 0.f;
		Noise(Tune.Number("Rooms", "Rooms", "SpellNoise"));
		Conjure(U, Spell, Aim);
	}

	void Simulation::Conjure(Unit& U, int Spell, Vec Aim)
	{
		const SpellDef& S = Rules.Spells[Spell];
		const float Power = Sheets[U.Type].SpellPower(Rules, S);
		Emit(EventKind::SpellCast, U.Pos, Spell);
		switch (S.Kind)
		{
		case SpellKind::Heal:
			U.Health = std::min(U.MaxHealth, U.Health + U.MaxHealth * Power);
			Emit(EventKind::Healed, U.Pos, static_cast<int>(U.MaxHealth * Power));
			Mended(U);
			break;
		case SpellKind::Shield:
			U.ShieldLeft = Power;
			U.ShieldFor = S.Span;
			break;
		case SpellKind::Safe: U.SafeFor = Power; break;
		case SpellKind::Haste: U.HasteFor = Power; break;
		case SpellKind::Arrows:
			// One or the other. They do not get on.
			U.Arrows = Spell;
			U.ArrowsFor = Power;
			break;
		case SpellKind::Slow: SlowFor = Power; break;
		case SpellKind::Light:
			FlareFor = ForGood; // until the next floor
			ThinkIn = 0.f;
			break;
		case SpellKind::Find:
			for (const int Near : Map.Near(U.Pos, S.Reach))
			{
				if (Map.Cells[Near].Kind == Tile::Gold || Map.Cells[Near].Kind == Tile::Gem)
				{
					Show(Near, Controlled);
				}
			}
			break;
		case SpellKind::Blink: Blink(U, Spot(U, Aim, S.Reach)); break;
		case SpellKind::Hop: Blink(U, U.Pos + (Aim - U.Pos).Unit() * std::min(S.Reach, (Aim - U.Pos).Length())); break;
		case SpellKind::Start: Blink(U, Map.Start); break;
		case SpellKind::Leave:
		{
			// Beside it, so that going through is still up to you.
			Blink(U, Map.Exit - FloorMap::Inwards * Hex::Width);
			break;
		}
		case SpellKind::Anywhere:
			for (int Try = 0; Try < 400; ++Try)
			{
				const int Next = Rng.Int(0, Map.Count() - 1);
				if (Map.Cells[Next].Kind == Tile::Floor && Map.Cells[Next].Arena < 0 && (Map.CenterOf(Next) - U.Pos).Length() > 8.f)
				{
					Blink(U, Map.CenterOf(Next));
					break;
				}
			}
			break;
		case SpellKind::Tunnel:
			for (float Far = 0.f; Far <= S.Reach; Far += 0.25f)
			{
				const Vec P = U.Pos + U.Facing * Far;
				const int Block = Map.IndexAt(P);
				if (Map.SolidAt(P) && !Map.Diggable(Block))
				{
					break;
				}
				if (Map.Diggable(Block))
				{
					Map.Cells[Block].Health = 0.f;
					Dig(U, Block);
				}
			}
			break;
		case SpellKind::Chain: Zap(U, S, Spell, Power); break;
		case SpellKind::Rain:
		case SpellKind::Storm:
		{
			const Vec Middle = S.Kind == SpellKind::Storm ? U.Pos : Spot(U, Aim, S.Reach);
			for (int I = 0; I < S.Count; ++I)
			{
				Strike Next;
				Next.Id = NextId++;
				Next.Spell = Spell;
				Next.By = Controlled;
				const float Turn = Rng.Unit() * 6.2832f;
				const float Out = std::sqrt(Rng.Unit()) * (S.Kind == SpellKind::Storm ? S.Reach * 0.7f : S.Spread);
				Next.Pos = Middle + Vec{Exact::Cos(Turn), Exact::Sin(Turn)} * Out;
				Next.LandsIn = S.Delay + S.Span * static_cast<float>(I) / static_cast<float>(S.Count);
				Next.Damage = Power;
				Strikes.push_back(Next);
			}
			break;
		}
		default:
		{
			Shot B;
			B.Damage = Power;
			B.From = U.Pos;
			B.Blast = S.Radius;
			B.FromHero = true;
			B.Spell = Spell;
			B.By = Controlled;
			B.Mild = S.Rank == Tier::Common;
			B.Pos = U.Pos;
			if (S.Kind == SpellKind::Burst)
			{
				Explode(B);
				break;
			}
			B.Id = NextId++;
			B.Pos = U.Pos + U.Facing * StatsOf(U).Radius;
			const float Speed = S.Speed * Tune.Number("Gameplay", "Pace", "Shots");
			B.Vel = U.Facing * Speed;
			B.Life = 9.f / Speed;
			B.Magic = true;
			Shots.push_back(B);
		}
		}
	}

	Vec Simulation::Spot(const Unit& U, Vec Aim, float Reach) const
	{
		const Vec Off = Aim - U.Pos;
		const float Far = std::min(Reach, Off.Length());
		Vec Best = U.Pos;
		for (float D = 0.1f; D <= Far; D += 0.1f)
		{
			const Vec P = U.Pos + Off.Unit() * D;
			if (Map.SolidAt(P))
			{
				break;
			}
			Best = P;
		}
		return Best;
	}

	void Simulation::Blink(Unit& U, Vec Goal)
	{
		// The furthest place on the way that is wide enough to stand in, and not on fire.
		const Vec From = U.Pos;
		const float Far = (Goal - From).Length();
		for (float D = Far; D > 0.3f; D -= 0.1f)
		{
			const Vec P = From + (Goal - From).Unit() * D;
			Vec Away;
			if (Map.Overlap(P, StatsOf(U).Radius, Away) <= 0.f && Map.Cells[Map.IndexAt(P)].Kind != Tile::Pool)
			{
				U.Pos = P;
				U.Vel = Vec{};
				break;
			}
		}
		Emit(EventKind::Blinked, U.Pos);
		Events.back().From = From;
		ThinkIn = 0.f;
	}

	/** Lightning, from one thing to the next. */
	void Simulation::Zap(Unit& U, const SpellDef& S, int Spell, float Damage)
	{
		std::vector<int> Hit;
		Vec From = U.Pos;
		for (int Jump = 0; Jump < S.Count; ++Jump)
		{
			Unit* Next = nullptr;
			float Nearest = Jump == 0 ? S.Reach : S.Radius;
			for (Unit& Other : Units)
			{
				const Vec Off = Other.Pos - From;
				const float Gap = Off.Length() - StatsOf(Other).Radius;
				const bool Ahead = Jump > 0 || Off.Unit().Dot(U.Facing) > 0.5f;
				if (Other.Alive && !Other.Hidden && (Other.Kind == UnitKind::Enemy || Other.Kind == UnitKind::Boss) && Gap < Nearest && Ahead &&
					std::find(Hit.begin(), Hit.end(), Other.Id) == Hit.end() && Map.ClearLine(From, Other.Pos))
				{
					Nearest = Gap;
					Next = &Other;
				}
			}
			const Vec To = Next ? Next->Pos : From + U.Facing * (S.Reach * 0.5f);
			if (Next || Jump == 0)
			{
				Emit(EventKind::Zapped, To, Spell);
				Events.back().From = From;
			}
			if (!Next)
			{
				return;
			}
			Hit.push_back(Next->Id);
			From = To;
			Hurt(*Next, Damage);
			Damage *= Tune.Number("Spells", "Effects", "ChainFade");
		}
	}

	void Simulation::LandStrikes(float Dt)
	{
		for (Strike& Now : Strikes)
		{
			Now.LandsIn -= Dt;
			if (Now.LandsIn > 0.f)
			{
				continue;
			}
			const Turn Theirs(*this, Now.By);
			const SpellDef& S = Rules.Spells[Now.Spell];
			if (S.Kind == SpellKind::Storm)
			{
				// Lightning looks for somebody.
				std::vector<Vec> Near;
				for (const Unit& U : Units)
				{
					if (U.Alive && U.Awake && !U.Hidden && (U.Kind == UnitKind::Enemy || U.Kind == UnitKind::Boss) && (U.Pos - Leader().Pos).Length() < S.Reach && Map.ClearLine(Leader().Pos, U.Pos))
					{
						Near.push_back(U.Pos);
					}
				}
				Now.Pos = Near.empty() ? Now.Pos : Near[Rng.Int(0, static_cast<int>(Near.size()) - 1)];
			}
			Emit(EventKind::Struck, Now.Pos, Now.Spell);
			Dispel(Now.Pos, S.Radius + 0.4f, Tune.Number("Rooms", "Rooms", "SpellTimes"));
			for (Unit& U : Units)
			{
				if (U.Alive && (U.Kind == UnitKind::Enemy || U.Kind == UnitKind::Boss) && (U.Pos - Now.Pos).Length() < S.Radius + StatsOf(U).Radius)
				{
					U.ChillFor = std::max(U.ChillFor, S.Chill);
					Hurt(U, Now.Damage);
					AlsoBlasts(U, S, Now.Pos, S.Radius, Now.Damage);
				}
			}
			BreakRound(Now.Pos, S.Breaks);
		}
		Strikes.erase(std::remove_if(Strikes.begin(), Strikes.end(), [](const Strike& Now) { return Now.LandsIn <= 0.f; }), Strikes.end());
	}

	void Simulation::Explode(const Shot& B)
	{
		Emit(EventKind::Exploded, B.Pos, B.Spell);
		Events.back().Damage = B.Blast;
		if (B.FromHero && (B.Magic || B.Spell >= 0))
		{
			Dispel(B.Pos, B.Blast + 0.4f, B.Spell >= 0 ? Tune.Number("Rooms", "Rooms", "SpellTimes") : 1.f);
		}
		for (Unit& U : Units)
		{
			if (U.Alive && U.Kind != UnitKind::Friend && (U.Kind == UnitKind::Hero) != B.FromHero && (U.Pos - B.Pos).Length() < B.Blast + StatsOf(U).Radius)
			{
				Hurt(U, B.Damage);
				if (B.Spell >= 0)
				{
					AlsoBlasts(U, Rules.Spells[B.Spell], B.Pos, B.Blast, B.Damage);
				}
			}
		}
		if (B.Spell >= 0)
		{
			BreakRound(B.Pos, Rules.Spells[B.Spell].Breaks);
		}
	}

	void Simulation::AlsoBlasts(Unit& U, const SpellDef& S, Vec At, float Radius, float Damage)
	{
		if (!U.Alive || U.Kind == UnitKind::Hero)
		{
			return;
		}
		if (S.Burn > 0.f)
		{
			Coat(U, S, Damage);
		}
		U.ChillFor = std::max(U.ChillFor, S.Chill);
		if (S.Push > 0.f && U.Kind == UnitKind::Enemy)
		{
			// Less of it the further out you are.
			const Vec Off = U.Pos - At;
			Slide(U, Off.Unit() * (S.Push * std::max(0.35f, 1.f - 0.65f * Off.Length() / std::max(0.1f, Radius))));
		}
	}

	void Simulation::BreakRound(Vec At, float Radius)
	{
		if (Radius <= 0.f)
		{
			return;
		}
		Unit& Who = Units[Controlled];
		for (const int Near : Map.Near(At, Radius))
		{
			// Not a boss's walls, nor anybody's front door.
			const Cell& C = Map.Cells[Near];
			if (C.Arena < 0 && C.Chamber < 0 && C.Kind != Tile::Brick && Map.Diggable(Near))
			{
				Map.Cells[Near].Health = 0.f;
				Dig(Who, Near);
			}
		}
	}

	void Simulation::MoveShots(float RealDt)
	{
		const int Ring = Together ? FightRoom() : -1;
		for (Shot& B : Shots)
		{
			if (Ring >= 0 && Map.ArenaAt(B.Pos) != Ring)
			{
				continue; // held up, like everything else out there
			}
			const Turn Theirs(*this, B.FromHero ? B.By : Controlled);
			const float Dt = B.FromHero ? RealDt : RealDt * WorldSpeed();
			Using = B.Skill;
			Hitting = B.Comes ? Blow::Thrown : B.Magic ? Blow::Magic : Blow::Arrow;
			Mild = B.Mild && B.SkillLook < 0; // a skill that has been learnt can do what it likes
			float Pace = 1.f;
			if (B.Comes)
			{
				// Slows down as it turns, and then makes for wherever you have got to, over the top of whatever is in the way.
				const Unit& Home = Units[Controlled];
				B.Turning += Dt;
				Pace = std::max(0.25f, std::min(1.f, (B.Back ? B.Turning : B.Life) / Tune.Number("Weapons", "Returning", "Slows")));
				if (B.Back)
				{
					const Vec Off = Home.Pos - B.Pos;
					if (!Home.Alive || Off.Length() < StatsOf(Home).Radius + B.Vel.Length() * Dt)
					{
						B.Life = 0.f;
						Emit(EventKind::Caught, Home.Pos);
						continue;
					}
					B.Vel = Off.Unit() * B.Vel.Length();
				}
			}
			const int Hops = std::max(1, static_cast<int>(std::ceil(B.Vel.Length() * Dt / 0.2f)));
			for (int Hop = 0; Hop < Hops && B.Life > 0.f; ++Hop)
			{
				const Vec Before = B.Pos;
				B.Pos = B.Pos + B.Vel * (Pace * Dt / static_cast<float>(Hops));
				if (Map.SolidAt(B.Pos))
				{
					if (B.Back)
					{
						continue;
					}
					if (B.Comes)
					{
						B.Pos = Before;
						TurnRound(B);
						break;
					}
					if (B.Magic && B.FromHero && B.Blast <= 0.f)
					{
						Dispel(Map.CenterOf(Map.IndexAt(B.Pos)), 0.1f, B.Spell >= 0 ? Tune.Number("Rooms", "Rooms", "SpellTimes") : 1.f);
					}
					B.Pos = Before;
					B.Life = 0.f;
					break;
				}
				for (Unit& U : Units)
				{
					if (U.Alive && !U.Hidden && U.Pose != Posture::Down && U.Kind != UnitKind::Friend && (U.Kind == UnitKind::Hero) != B.FromHero && (U.Pos - B.Pos).Length() < StatsOf(U).Radius + (B.Comes ? 0.3f : 0.15f))
					{
						if (B.Comes)
						{
							if (std::find(B.Struck.begin(), B.Struck.end(), U.Id) != B.Struck.end())
							{
								continue;
							}
							B.Struck.push_back(U.Id);
						}
						if (B.Spell >= 0)
						{
							const SpellDef& S = Rules.Spells[B.Spell];
							U.ChillFor = std::max(U.ChillFor, S.Chill);
							if (S.Drain > 0.f)
							{
								Unit& Hero = Units[Controlled];
								Hero.Health = std::min(Hero.MaxHealth, Hero.Health + S.Drain);
								Emit(EventKind::Healed, Hero.Pos, static_cast<int>(S.Drain));
								Mended(Hero);
							}
						}
						const Turn Whose(*this, U.Kind == UnitKind::Hero ? U.Type : Controlled);
						BlowAt = B.Pos - B.Vel.Unit() * 0.4f;
						if (B.Fine > 0 && U.Kind == UnitKind::Hero && U.SafeFor <= 0.f)
						{
							const int Paid = std::min(Purse.Gold, B.Fine);
							Purse.Gold -= Paid;
							U.ClampFor = std::max(U.ClampFor, B.CarriesHealth);
							Emit(EventKind::Ticketed, U.Pos, Paid);
							Announce("You have been clamped. That is " + std::to_string(Paid) + " gold.", 3.f);
						}
						if (B.Blast <= 0.f)
						{
							const bool Own = B.FromHero && B.Spell < 0;
							float Damage = B.Damage;
							if (Own && Sheet().Can(ItemSkill::GrowFonder))
							{
								Damage *= 1.f + std::min(SkillNumber(ItemSkill::GrowFonder, "Most"), SkillNumber(ItemSkill::GrowFonder, "PerBlock") * (B.Pos - B.From).Length());
							}
							Hurt(U, Damage);
							Afflict(U, B.Chill, B.Burn, Damage);
							if (B.Coated >= 0)
							{
								Coat(U, Rules.Spells[B.Coated], Damage);
							}
							if (Own)
							{
								AlsoOnHit(U, Damage, true);
							}
						}
						if (B.Comes)
						{
							continue; // on to the next one
						}
						B.Life = 0.f;
						break;
					}
				}
			}
			B.Life -= Dt;
			if (B.Comes && !B.Back && B.Life <= 0.f)
			{
				TurnRound(B);
			}
			if (B.Life <= 0.f && B.Carries >= 0)
			{
				// Lands on his feet, more or less.
				Unit Thrown_ = MakeHostile(UnitKind::Enemy, B.Carries, B.Pos);
				Slide(Thrown_, B.Vel.Unit() * -0.2f);
				Thrown_.Health = B.CarriesHealth;
				Thrown_.Awake = true;
				Thrown_.StunFor = 1.f;
				Arrivals.push_back(Thrown_);
			}
			if (B.Life <= 0.f && B.Blast > 0.f)
			{
				Explode(B);
			}
			else if (B.Life <= 0.f && B.FromHero && B.Magic && !B.Comes)
			{
				Emit(EventKind::Landed, B.Pos, B.Spell);
				Events.back().From = B.Vel.Unit();
			}
		}
		Hitting = Blow::Hand;
		Using = -1;
		Mild = false;
		Shots.erase(std::remove_if(Shots.begin(), Shots.end(), [](const Shot& B) { return B.Life <= 0.f; }), Shots.end());
	}

	void Simulation::AlsoOnHit(Unit& Target, float Damage, bool Shot)
	{
		const HeroSheet& Hero = Sheet();
		if (Hero.Can(ItemSkill::ReadReceipt))
		{
			Target.MarkedFor = SkillNumber(ItemSkill::ReadReceipt, "Time");
		}
		if (Hero.Can(ItemSkill::ItsNotYou) && Target.Alive && Target.Kind == UnitKind::Enemy)
		{
			Slide(Target, (Target.Pos - Leader().Pos).Unit() * SkillNumber(ItemSkill::ItsNotYou, "Back"));
		}
		if (Shot && Hero.Can(ItemSkill::PauseLive) && ++Pauses % static_cast<int>(SkillNumber(ItemSkill::PauseLive, "Every")) == 0)
		{
			FreezeAround(Leader().Pos, SkillNumber(ItemSkill::PauseLive, "Reach"), SkillNumber(ItemSkill::PauseLive, "Time"));
		}
		if (!Shot && Hero.Can(ItemSkill::StraightFromTheOven) && Target.Alive && StatsOf(Target).Burn <= 0.f && StatsOf(Target).Style != BossStyle::Furnace)
		{
			Target.BurntBy = Controlled;
			Target.BurnHurts = std::max(Target.BurnFor > 0.f ? Target.BurnHurts : 0.f, Damage * SkillNumber(ItemSkill::StraightFromTheOven, "Share"));
			Target.BurnIn = Target.BurnFor > 0.f ? Target.BurnIn : Tune.Number("Spells", "Effects", "BurnEvery");
			Target.BurnFor = std::max(Target.BurnFor, SkillNumber(ItemSkill::StraightFromTheOven, "Time"));
		}
		if (!Shot && Hero.Can(ItemSkill::SecondHelping) && Target.Alive && Rng.Chance(SkillNumber(ItemSkill::SecondHelping, "Chance")))
		{
			Hurt(Target, Damage);
		}
		if (Hero.Can(ItemSkill::SnoozeButton) && Rng.Unit() < SkillNumber(ItemSkill::SnoozeButton, "Chance"))
		{
			Freeze(Target, SkillNumber(ItemSkill::SnoozeButton, "Time"));
		}
		const ItemSkill Spreads = Hero.Can(ItemSkill::ReplyAll) ? ItemSkill::ReplyAll : Hero.Can(ItemSkill::ThreesACrowd) ? ItemSkill::ThreesACrowd : ItemSkill::ShockingBehaviour;
		if (!Shot || !Hero.Can(Spreads))
		{
			return;
		}
		int Left = Spreads == ItemSkill::ReplyAll ? 1000 : static_cast<int>(SkillNumber(Spreads, "Count"));
		const float Reach = SkillNumber(Spreads, "Reach");
		const Vec From = Target.Pos;
		for (Unit& Other : Units)
		{
			if (Left > 0 && &Other != &Target && Other.Alive && !Other.Hidden && (Other.Kind == UnitKind::Enemy || Other.Kind == UnitKind::Boss) &&
				(Other.Pos - From).Length() < Reach && Map.ClearLine(From, Other.Pos))
			{
				--Left;
				Emit(EventKind::Zapped, Other.Pos, -1);
				Events.back().From = From;
				if (Hero.Can(ItemSkill::ReadReceipt))
				{
					Other.MarkedFor = Target.MarkedFor;
				}
				Hurt(Other, Damage * SkillNumber(Spreads, "Share"));
			}
		}
	}

	void Simulation::Freeze(Unit& U, float Seconds) const
	{
		// Bosses shake it off in half the time.
		U.FrozenFor = std::max(U.FrozenFor, Seconds * (U.Kind == UnitKind::Boss ? 0.5f : 1.f));
	}

	void Simulation::FreezeAround(Vec Where, float Reach, float Seconds)
	{
		Emit(EventKind::Knocked, Where, static_cast<int>(Reach));
		for (Unit& U : Units)
		{
			if (U.Alive && (U.Kind == UnitKind::Enemy || U.Kind == UnitKind::Boss) && (U.Pos - Where).Length() < Reach + StatsOf(U).Radius)
			{
				Freeze(U, Seconds);
			}
		}
	}

	void Simulation::Drink(Unit& U, ItemSlot Sort)
	{
		HeroSheet& Hero = Sheets[U.Type];
		const bool Health = Sort == ItemSlot::HealthPotion;
		const float Missing = Health ? 1.f - U.Health / U.MaxHealth : 1.f - Hero.Mana / std::max(1.f, Hero.MaxMana);
		const int Potion = Hero.NextPotion(Rules, Sort, Health ? std::max(0.01f, Missing - U.Mending / U.MaxHealth) : Missing);
		if (Potion < 0 || Missing <= 0.f || Hero.PotionReady(Health ? 0 : 1) < 0)
		{
			return;
		}
		Hero.PotionIn[Health ? 0 : 1][Hero.PotionReady(Health ? 0 : 1)] = Hero.PotionWait[Health ? 0 : 1];
		--Hero.Potions[Potion];
		const float Share = Rules.Gear.Items[Potion].Gives;
		if (Health)
		{
			const float Later = U.MaxHealth * Share * (1.f - Rules.Gear.AtOnce);
			U.Health = std::min(U.MaxHealth, U.Health + U.MaxHealth * Share * Rules.Gear.AtOnce);
			U.Mending += Later;
			U.MendsAt += Later / Rules.Gear.RestOver;
			Emit(EventKind::Healed, U.Pos, static_cast<int>(U.MaxHealth * Share));
			Mended(U);
		}
		else
		{
			Hero.Mana = std::min(Hero.MaxMana, Hero.Mana + Hero.MaxMana * Share);
			Emit(EventKind::Refilled, U.Pos, static_cast<int>(Hero.MaxMana * Share));
		}
	}

	bool Simulation::ShutIn() const
	{
		const int Room = Map.ArenaAt(Leader().Pos);
		return Room >= 0 && (Map.Arenas[Room].State == ArenaState::Sealed || Map.Arenas[Room].State == ArenaState::Closing);
	}

	float Simulation::FightIn() const
	{
		const int Room = Map.ArenaAt(Leader().Pos);
		return Walking() && Room >= 0 && Map.Arenas[Room].State == ArenaState::Closing ? std::max(0.f, Map.Arenas[Room].SealIn) : 0.f;
	}

	void Simulation::LandSlams(float Dt)
	{
		for (Slam& S : Slams)
		{
			S.LandsIn -= Dt;
			if (S.LandsIn > 0.f)
			{
				continue;
			}
			Emit(EventKind::SlamLanded, S.Pos);
			Events.back().From = Vec{S.Inner, S.Radius};
			for (int I = 0; I < Heroes; ++I)
			{
				if (Units[I].Alive && !Airborne(Units[I]) && (Units[I].Pos - S.Pos).Length() < S.Radius && (Units[I].Pos - S.Pos).Length() >= S.Inner)
				{
					Hurt(Units[I], S.Damage);
				}
			}
		}
		Slams.erase(std::remove_if(Slams.begin(), Slams.end(), [](const Slam& S) { return S.LandsIn <= 0.f; }), Slams.end());
	}

	/** What an arrow with something on it leaves behind. */
	void Simulation::Coat(Unit& U, const SpellDef& With, float Damage)
	{
		U.ChillFor = std::max(U.ChillFor, With.Chill);
		// It is no use setting fire to something that is on fire for a living.
		if (With.Burn > 0.f && U.Alive && StatsOf(U).Burn <= 0.f && StatsOf(U).Style != BossStyle::Furnace)
		{
			U.BurntBy = Controlled;
			U.BurnHurts = U.BurnFor > 0.f ? std::max(U.BurnHurts, Damage * With.Scorch) : Damage * With.Scorch;
			U.BurnIn = U.BurnFor > 0.f ? U.BurnIn : Tune.Number("Spells", "Effects", "BurnEvery");
			U.BurnFor = std::max(U.BurnFor, With.Burn);
		}
	}

	/** A monster on fire. It hurts now and then, not all the time, so that you can see how much. */
	void Simulation::Smoulder(Unit& U, float Dt)
	{
		U.BurnIn -= Dt;
		if (U.BurnIn > 0.f)
		{
			return;
		}
		const float Every = Tune.Number("Spells", "Effects", "BurnEvery");
		U.BurnIn += Every;
		Hitting = Blow::Fire;
		Hurt(U, U.BurnHurts * Every);
		Hitting = Blow::Hand;
	}

	void Simulation::Afflict(Unit& U, float Chill, float Burn, float Damage)
	{
		if (!U.Alive || U.Kind != UnitKind::Hero || U.SafeFor > 0.f || U.ShieldLeft > 0.f || Sheets[U.Type].Can(ItemSkill::Toasty))
		{
			return;
		}
		U.ChillFor = std::max(U.ChillFor, Chill);
		if (Burn > 0.f)
		{
			U.BurnFor = std::max(U.BurnFor, Burn);
			U.BurnHurts = Damage * Tune.Number("Gameplay", "Hazards", "BurnShare");
		}
	}

	void Simulation::Hurt(Unit& U, float Amount, bool Exact)
	{
		if (Together)
		{
			// It is about whoever is being hurt, or whoever is doing it. The more of them there are, the harder it gets.
			const Turn Theirs(*this, U.Kind == UnitKind::Hero ? U.Type : Controlled);
			const float Many = Tougher(U.Kind == UnitKind::Hero ? "Damage" : "Health", static_cast<int>(Company().size()));
			U.After = U.Kind == UnitKind::Hero ? U.After : Controlled;
			HurtOne(U, U.Kind == UnitKind::Hero ? Amount * (Exact ? 1.f : Many) : Amount, Exact, U.Kind == UnitKind::Hero ? 1.f : 1.f / Many);
			return;
		}
		HurtOne(U, Amount, Exact, 1.f);
	}

	/** Takes is the share of it that somebody with company to deal with really feels. The number that comes up is for the whole blow. */
	void Simulation::HurtOne(Unit& U, float Amount, bool Exact, float Takes)
	{
		// Bosses cannot be picked off from outside before the gate seals.
		if (!U.Alive || U.Hidden || U.Guest >= 0 || U.Pose == Posture::Down || (U.Kind == UnitKind::Boss && !U.Awake))
		{
			return;
		}
		if (U.Kind == UnitKind::Hero ? RoomFor > 0.f : U.Room >= 0 && !RoomTakes(U, Amount))
		{
			return;
		}
		if (U.Kind == UnitKind::Enemy && U.Arena < 0 && U.Room < 0 && !OddTakes(U, Amount))
		{
			return;
		}
		if (U.Kind != UnitKind::Hero && !Exact && Sheet().Can(ItemSkill::FeelTheBenefit) && FloorTime < SkillNumber(ItemSkill::FeelTheBenefit, "Time"))
		{
			Amount *= 1.f + SkillNumber(ItemSkill::FeelTheBenefit, "Damage");
		}
		if (Mild && U.Kind == UnitKind::Enemy && StatsOf(U).Health > 1.f)
		{
			Amount = std::min(Amount, U.MaxHealth * Tune.Number("Spells", "Effects", "CommonMost"));
		}
		if (U.Kind == UnitKind::Hero && Sheets[U.Type].Can(ItemSkill::HoldingItAllUp) && U.Health < U.MaxHealth * SkillNumber(ItemSkill::HoldingItAllUp, "Below"))
		{
			Amount *= SkillNumber(ItemSkill::HoldingItAllUp, "Share");
		}
		if (U.SafeFor > 0.f || U.ShieldLeft > 0.f)
		{
			const float Stopped = U.SafeFor > 0.f ? Amount : std::min(Amount, U.ShieldLeft);
			U.ShieldLeft -= U.SafeFor > 0.f ? 0.f : Stopped;
			Amount -= Stopped;
			if (Stopped >= 1.f)
			{
				Emit(EventKind::Blocked, U.Pos);
			}
			if (Amount <= 0.f)
			{
				return;
			}
		}
		if (U.Kind == UnitKind::Boss && !Exact)
		{
			Amount = BossTakes(U, Amount);
		}
		if (U.Kind == UnitKind::Hero && !Exact && Amount >= 1.f)
		{
			if (Sheets[U.Type].Can(ItemSkill::Diversion) && Rng.Chance(SkillNumber(ItemSkill::Diversion, "Chance")))
			{
				Emit(EventKind::Blocked, U.Pos);
				return;
			}
			if (Sheets[U.Type].Can(ItemSkill::TomorrowsProblem))
			{
				const float Later = Amount * SkillNumber(ItemSkill::TomorrowsProblem, "Share");
				Amount -= Later;
				U.Owed += Later;
				U.OwedEach = U.Owed / std::max(0.1f, SkillNumber(ItemSkill::TomorrowsProblem, "Time"));
			}
		}
		if (U.Kind != UnitKind::Hero && !Exact && U.Health >= U.MaxHealth && Sheet().Can(ItemSkill::FirstImpression))
		{
			Amount *= SkillNumber(ItemSkill::FirstImpression, "Times");
		}
		U.Health -= Amount * Takes;
		if (U.Kind != UnitKind::Hero && !Exact && Amount > 0.f && Sheet().Can(ItemSkill::BecauseISaidSo) && !InLesson() &&
			U.Health < U.MaxHealth * SkillNumber(ItemSkill::BecauseISaidSo, U.Kind == UnitKind::Boss ? "BelowBoss" : "Below"))
		{
			U.Health = 0.f;
		}
		if (U.Kind == UnitKind::Hero)
		{
			Sheets[U.Type].HealthIn = Tune.Number("Characters", "Strength", "HealthBackAfter");
		}
		U.Awake = true;
		// Burning a little every frame does not count as a blow.
		if (Amount >= (U.Kind == UnitKind::Hero ? 1.f : 0.2f))
		{
			U.SinceHurt = 0.f;
			Emit(U.Kind == UnitKind::Hero ? EventKind::HeroHurt : EventKind::EnemyHurt, U.Pos, std::max(1, static_cast<int>(std::lround(Amount))));
			Events.back().Damage = Amount;
			Events.back().With = Hitting;
			Sheets[Leader().Type].ManaIn = Tune.Number("Characters", "Intelligence", "ManaBackAfter"); // whoever hit whom, it is a fight
		}
		if (U.Kind == UnitKind::Hero && U.Health < U.MaxHealth * 0.99f && Sheets[U.Type].Can(ItemSkill::AssistanceRequired) && AssistIn <= 0.f &&
			U.Health < U.MaxHealth * SkillNumber(ItemSkill::AssistanceRequired, "Below"))
		{
			AssistIn = SkillNumber(ItemSkill::AssistanceRequired, "Wait");
			FreezeAround(U.Pos, SkillNumber(ItemSkill::AssistanceRequired, "Reach"), SkillNumber(ItemSkill::AssistanceRequired, "Time"));
		}
		if (InLesson() && (U.Kind == UnitKind::Hero || StatsOf(U).Id == "Gary"))
		{
			U.Health = std::max(1.f, U.Health); // the paperwork would be dreadful
		}
		if (U.Health > 0.f)
		{
			return;
		}
		if (U.Kind == UnitKind::Hero && Sheets[U.Type].Can(ItemSkill::NotToday) && !SavedHere)
		{
			SavedHere = true;
			Announce("Not today", 4.f);
			U.Health = U.MaxHealth * SkillNumber(ItemSkill::NotToday, "Share");
			Emit(EventKind::Saved, U.Pos, static_cast<int>(U.Health));
			if (Sheets[U.Type].Can(ItemSkill::ToldYouSo))
			{
				FreezeAround(U.Pos, SkillNumber(ItemSkill::ToldYouSo, "Reach"), SkillNumber(ItemSkill::ToldYouSo, "Time"));
			}
			return;
		}
		U.Health = 0.f;
		if (U.Lives > 0)
		{
			// Not for long. See RunBoss.
			--U.Lives;
			U.Heat += 1.f;
			U.Pose = Posture::Down;
			U.StunFor = Own(U, "DownFor");
			U.Vel = Vec{};
			Emit(EventKind::BossFell, U.Pos);
			return;
		}
		U.Alive = false;
		if (U.Kind == UnitKind::Hero)
		{
			KillHero(U);
		}
		else
		{
			KillHostile(U);
		}
	}

	void Simulation::KillHostile(Unit& U)
	{
		++Kills;
		if (U.Room >= 0)
		{
			RoomDeath(U);
		}
		if (U.Arena >= 0 && U.Kind == UnitKind::Enemy)
		{
			Shatter(U, true);
		}
		OddDeath(U);
		Regret(U);
		Mourn(U);
		const bool IsBoss = U.Kind == UnitKind::Boss;
		const bool Counts = IsBoss || U.Arena < 0; // whatever a boss calls in is worth nothing
		const std::vector<int> Sharing = Company(); // everybody who was in on it
		if (Counts)
		{
			for (const int H : Sharing)
			{
				const Turn Theirs(*this, H);
				const float Cut = Sheet().Can(ItemSkill::TakesItsCut) ? SkillNumber(ItemSkill::TakesItsCut, "Times") : 1.f;
				Emit(EventKind::GoldFound, U.Pos, Purse.EarnGold(Tune, IsBoss ? "BossGold" : U.Trait >= 0 ? "EliteGold" : "EnemyGold", Plan.Number, GoldTimes() * Cut));
			}
		}
		if (IsBoss)
		{
			for (const int H : Sharing)
			{
				const Turn Theirs(*this, H);
				++BossesBeaten;
				Emit(EventKind::GemFound, U.Pos + Vec{0.6f, 0.6f}, Purse.EarnGems(Tune, "BossGems"));
			}
			const bool Left = StatsOf(U).Style == BossStyle::Couch && U.Stage == 2;
			TellAll(StatsOf(U).Label + (Left ? " has got up off the sofa and gone home with his kids" : " has fallen"), Left ? 6.f : 4.f);
			Arena& Room = Map.Arenas[U.Arena];
			Room.State = ArenaState::Cleared;
			Changed.insert(Changed.end(), Room.GateCells.begin(), Room.GateCells.end());
			ThinkIn = 0.f;
			Slams.clear();
			Patches.erase(std::remove_if(Patches.begin(), Patches.end(), [](const Patch& P) { return P.Kind != PatchKind::Web; }), Patches.end()); // nobody is going to clean up after her
			if (U.Stolen > 0)
			{
				// What he has not spent yet.
				const int Back = static_cast<int>(std::lround(static_cast<float>(U.Stolen) * Own(U, "GivesBack"))) / static_cast<int>(Sharing.size());
				for (const int H : Sharing)
				{
					const Turn Theirs(*this, H);
					Verdict = Tune.Text("Gameplay", "Points", "SpentIt");
					Purse.Gold += Back;
					Emit(EventKind::GoldFound, U.Pos + Vec{-0.6f, 0.6f}, Back);
				}
			}
			Emit(EventKind::GateOpened, Room.Center);
			for (Unit& Other : Units)
			{
				// Anything the boss summoned goes with it.
				if (Other.Alive && (Other.Kind == UnitKind::Enemy || Other.Kind == UnitKind::Friend) && Other.Arena == U.Arena)
				{
					Other.Alive = false;
					if (Other.Kind == UnitKind::Friend)
					{
						Emit(EventKind::WentHome, Other.Pos, Other.Id);
					}
				}
			}
		}
		for (const int H : Sharing)
		{
			const Turn Theirs(*this, H);
			const int Earned = !Counts ? 0 : static_cast<int>(std::lround(static_cast<float>(StatsOf(U).Xp) * U.Size * (1.f + (Sheet().Can(ItemSkill::DoublePoints) ? SkillNumber(ItemSkill::DoublePoints, "Xp") : 0.f))));
			Emit(EventKind::XpGained, U.Pos, Earned);
			GainXp(Earned);
		}
		if (Using >= 0 && Counts)
		{
			Practise(Using, IsBoss ? Rules.Skills.BossWorth : 1);
		}
		if (Bare && Counts && !InLesson())
		{
			CountPunched();
		}
		Unit& Killer = Units[Controlled];
		if (Killer.Alive && Counts && Sheet().Can(ItemSkill::YouLookThin))
		{
			Killer.Health = std::min(Killer.MaxHealth, Killer.Health + Killer.MaxHealth * SkillNumber(ItemSkill::YouLookThin, "Share"));
		}
		if (Killer.Alive && Counts && Sheet().Can(ItemSkill::RushHour))
		{
			Killer.Rush = std::min(SkillNumber(ItemSkill::RushHour, "Most"), Killer.Rush + SkillNumber(ItemSkill::RushHour, "Speed"));
			Killer.RushFor = SkillNumber(ItemSkill::RushHour, "Time");
		}
		if (Killer.Alive && Counts && Sheet().Can(ItemSkill::WasntMe) && Killer.WasntIn <= 0.f)
		{
			Killer.SafeFor = std::max(Killer.SafeFor, SkillNumber(ItemSkill::WasntMe, "Time"));
			Killer.WasntIn = SkillNumber(ItemSkill::WasntMe, "Wait");
		}
		if (Killer.Alive && Counts && Sheet().Can(ItemSkill::GetYouBack))
		{
			Killer.Health = std::min(Killer.MaxHealth, Killer.Health + SkillNumber(ItemSkill::GetYouBack, "Health"));
		}
		if (Counts && Sheet().Can(ItemSkill::CompulsoryPurchase))
		{
			for (const int Near : Map.Near(U.Pos, SkillNumber(ItemSkill::CompulsoryPurchase, "Reach")))
			{
				if ((Map.Cells[Near].Kind == Tile::Gold || Map.Cells[Near].Kind == Tile::Gem) && Map.Diggable(Near))
				{
					Map.Cells[Near].Health = 0.f;
					Dig(Killer, Near);
				}
			}
		}
		DropLoot(U);
		for (size_t I = 1; I < Sharing.size() && IsBoss; ++I)
		{
			// One each, but only one map.
			const Turn Theirs(*this, Sharing[I]);
			Unit Again = U;
			Again.Pos = U.Pos + Vec{-0.9f, 0.9f} * static_cast<float>(I);
			DropLoot(Again, false);
		}
	}

	void Simulation::DropLoot(const Unit& From, bool First)
	{
		const bool IsBoss = From.Kind == UnitKind::Boss;
		if (!IsBoss && From.Arena >= 0)
		{
			return; // summoned by a boss
		}
		const auto Drop = [this](Vec Where, int Item)
		{
			// Not down the back of the sofa.
			Vec Away;
			for (int Nudge = 0; Nudge < 12; ++Nudge)
			{
				const float Deep = Map.Overlap(Where, 0.3f, Away);
				Where = Deep > 0.f ? Where + Away * (Deep + 0.02f) : Where;
			}
			Loot Gift;
			Gift.Id = NextId++;
			Gift.Pos = Where;
			Gift.Item = Item;
			Drops.push_back(Gift);
			Emit(EventKind::ItemDropped, Where, Item);
		};
		const bool Free = ++Counted % static_cast<int>(SkillNumber(ItemSkill::EveryTenth, "Every")) == 0 && Sheet().Can(ItemSkill::EveryTenth);
		const bool IsElite = From.Trait >= 0;
		if (Rng.Unit() < (IsElite ? Tune.Number("Rooms", "Rooms", "EliteDrop") : Tune.Number("Items", "Drops", IsBoss ? "Boss" : "Monster")) || Free)
		{
			const float Floor = static_cast<float>(Plan.Number) + (IsBoss ? Tune.Number("Items", "Drops", "BossFloors") : IsElite ? Tune.Number("Rooms", "Rooms", "EliteFloors") : 0.f);
			Drop(From.Pos, Rules.Gear.RollDrop(Floor, Sheet().Found, Rules.Classes[Sheet().Class].Kind, Rng));
		}
		if (First && IsBoss && Rng.Unit() < Tune.Number("Items", "Drops", "BossMap"))
		{
			// Beside the item, on the side with room for it.
			const Vec Inward = (Map.Arenas[From.Arena].Center - From.Pos).Unit();
			Drop(From.Pos + (Inward.Length() > 0.f ? Inward : Vec{1.f, 0.f}) * 1.1f, -1);
		}
	}

	void Simulation::PickUpLoot(float Dt)
	{
		const float Reach = Tune.Number("Items", "Drops", "PickUp");
		for (size_t I = 0; I < Drops.size();)
		{
			// Lies there long enough to be seen first.
			Drops[I].Age += Dt;
			Unit* Finder = nullptr;
			for (int H = 0; H < Heroes && !Finder && Drops[I].Age > 0.6f; ++H)
			{
				Finder = IsUp(H) && (Units[H].Pos - Drops[I].Pos).Length() < Reach ? &Units[H] : nullptr;
			}
			if (!Finder)
			{
				++I;
				continue;
			}
			const Loot Found = Drops[I];
			const Turn Theirs(*this, Finder->Type);
			Drops.erase(Drops.begin() + static_cast<long>(I));
			if (Found.Item >= 0)
			{
				GiveItem(*Finder, Found.Item);
			}
			else if (Found.Item == Loot::Money)
			{
				Purse.Gold += Found.Gold;
				Purse.Gems += Found.Gems;
				if (Found.Gold > 0)
				{
					Emit(EventKind::GoldFound, Found.Pos, Found.Gold);
				}
				if (Found.Gems > 0)
				{
					Emit(EventKind::GemFound, Found.Pos + Vec{0.5f, 0.5f}, Found.Gems);
				}
				Announce(Found.Whose == Controlled ? std::string("You have your money back") : "You have picked up everything " + NameOfHero(Found.Whose) + " had", 4.f);
			}
			else
			{
				HasMap = true;
				Announce("You found a map of this floor", 4.f);
				for (int H = 0; H < Heroes; ++H)
				{
					if (H != Controlled && SameTeam(H, Controlled))
					{
						Of(H).HasMap = true;
						Of(H).Banner = NameOfHero(Controlled) + " has found a map of this floor";
						Of(H).BannerFor = 4.f;
					}
				}
				Emit(EventKind::MapFound, Found.Pos);
			}
		}
	}

	void Simulation::KillHero(Unit& U)
	{
		if (Together)
		{
			Perish(U, "You died in the dark.");
			return;
		}
		U.Vel = Vec{};
		Emit(EventKind::HeroDown, U.Pos);
		for (int I = 0; I < Heroes; ++I)
		{
			if (Units[I].Alive)
			{
				return;
			}
		}
		Lose("You died in the dark.");
	}

	void Simulation::GiveItem(Unit& U, int Item)
	{
		HeroSheet& Hero = Sheets[U.Type];
		const ItemDef& Gift = Rules.Gear.Items[Item];
		const bool Potion = Gift.Slot == ItemSlot::HealthPotion || Gift.Slot == ItemSlot::ManaPotion;
		if (Hero.Has(Rules, Item) || (Potion && Hero.PotionCount(Rules, Gift.Slot) >= Tune.Whole("Items", "Potions", "Most")))
		{
			const int Paid = SellPrice(Item);
			Purse.Gold += Paid;
			Purse.GoldEarned += Paid;
			Emit(EventKind::GoldFound, U.Pos, Paid);
			Announce(Potion ? "You cannot carry another " + Gift.Label + ". You sell it for " + std::to_string(Paid) + " gold." : "You already have " + Gift.Label + ". You sell the spare for " + std::to_string(Paid) + " gold.", 3.f);
			return;
		}
		if ((!Gift.Scroll || Gift.Once) && !Potion)
		{
			Hero.Found.push_back(Item);
		}
		LastItem = Item;
		LastItemFor = 7.f;
		if (Potion)
		{
			++Hero.Potions[Item];
			LastSlot = Gift.Slot == ItemSlot::HealthPotion ? WithHealth : WithMana;
		}
		else if (Gift.Weapon >= 0)
		{
			LastSlot = Hero.TakeWeapon(Rules, Gift.Weapon);
			// Swap to it straight away if it is the better one.
			Hero.Held = Hero.Beats(Rules, LastSlot, Hero.Held) ? LastSlot : Hero.Held;
			LastSlot = LastSlot < 0 ? InBag : LastSlot;
		}
		else if (Gift.Spell >= 0 && !Gift.Scroll)
		{
			Hero.Bag.push_back(Item); // it has to be read first
			LastSlot = InBag;
		}
		else if (Gift.Spell >= 0)
		{
			const int Slot = Hero.TakeSpell(Rules, Gift.Spell, Gift.Scroll);
			LastSlot = Slot < 0 ? InBag : Slot < SpellSlots ? QuickSlots + Slot : Slot - SpellSlots;
		}
		else
		{
			LastSlot = Hero.PutOn(Rules, Item) ? PutOn : InBag;
		}
		const float Before = U.MaxHealth;
		RefreshHero(U);
		if (U.Alive)
		{
			U.Health += std::max(0.f, U.MaxHealth - Before);
		}
		Emit(EventKind::ItemFound, U.Pos, Item);
	}

	void Simulation::GainXp(int Amount)
	{
		HeroSheet& Hero = Sheets[Leader().Type];
		Hero.Xp += Amount;
		while (Hero.Xp >= Hero.XpToLevel(Tune))
		{
			Hero.Xp -= Hero.XpToLevel(Tune);
			++Hero.Level;
			Hero.Unspent += Tune.Whole("Characters", "Levelling", "PointsPerLevel") +
				(Hero.Can(ItemSkill::RoomToGrow) ? static_cast<int>(SkillNumber(ItemSkill::RoomToGrow, "Points")) : 0);
			Emit(EventKind::LevelUp, Leader().Pos, Hero.Level);
		}
	}
}
