#include "Party/CollapseParty.h"

#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Models/CollapseStyle.h"
#include "Party/CollapseSteam.h"
#include "Party/CollapseWire.h"

std::string FCollapseParty::Version()
{
	FString Out;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Out, GGameIni);
	return std::string(TCHAR_TO_UTF8(*Out));
}

TUniquePtr<FCollapseParty> FCollapseParty::Host(const collapse::Tuning& Tune, const FString& Name, int32 Start, FString& Why)
{
	const int32 Port = Tune.Whole("Online", "Together", "Port");
	std::unique_ptr<collapse::Wire> Wire = FCollapseWire::Host(Port, Why);
	const bool bAddress = Wire != nullptr;
	if (std::unique_ptr<collapse::Wire> Steam = FCollapseSteam::Wire(0))
	{
		// By address and by invitation, whichever suits whom. Either will do on its own.
		Wire = bAddress ? std::make_unique<FCollapseBoth>(std::move(Wire), std::move(Steam)) : std::move(Steam);
		FCollapseSteam::Get().OpenRoom(Tune.Whole("Online", "Together", "Players"), FString(UTF8_TO_TCHAR(Version().c_str())));
	}
	if (!Wire)
	{
		return nullptr;
	}
	TUniquePtr<FCollapseParty> Out(new FCollapseParty(std::make_unique<collapse::Session>(Tune, std::move(Wire), Version(), std::string(TCHAR_TO_UTF8(*Name)), Start, Tune.Whole("Online", "Together", "Players"))));
	Out->Address = bAddress ? FCollapseWire::Here() : FString();
	return Out;
}

TUniquePtr<FCollapseParty> FCollapseParty::Join(const collapse::Tuning& Tune, const FString& Address, const FString& Name, int32 Start, FString& Why, uint64 SteamHost)
{
	std::unique_ptr<collapse::Wire> Wire = SteamHost != 0 ? FCollapseSteam::Wire(SteamHost) : FCollapseWire::Join(Address, Tune.Whole("Online", "Together", "Port"), Why);
	if (!Wire)
	{
		return nullptr;
	}
	// The same for as long as the game is open, so that they know us again if the line goes.
	static const uint32 Key = GetTypeHash(FGuid::NewGuid()) | 1u;
	return TUniquePtr<FCollapseParty>(new FCollapseParty(std::make_unique<collapse::Session>(Tune, std::move(Wire), Version(), std::string(TCHAR_TO_UTF8(*Name)), Start, Key)));
}

FCollapseParty::~FCollapseParty()
{
	if (Net->Now() != collapse::Session::Stage::Lost)
	{
		Net->Leave();
	}
	FCollapseSteam::Get().LeaveRoom();
}

void FCollapseParty::Poll()
{
	Net->Poll(FPlatformTime::Seconds());
	for (const collapse::Session::Line& Line : Net->TakeLines())
	{
		Lines.Add(FLine{Line.From, CollapseStyle::ToFString(Line.Text), FPlatformTime::Seconds()});
		bNews = true;
	}
	if (Lines.Num() > 60)
	{
		Lines.RemoveAt(0, Lines.Num() - 60);
	}
}

void FCollapseParty::Hurry(float DeltaSeconds)
{
	Owed = FMath::Min(Owed + DeltaSeconds * Net->Speed() / 60.f, 0.25f);
}

void FCollapseParty::Step(collapse::PlayerInput Input)
{
	Owed -= collapse::Session::TickTime;
	if (Wishes.Num() > 0)
	{
		Input.Wants = Wishes[0];
		Wishes.RemoveAt(0);
	}
	Net->Tick(Input);
}

void FCollapseParty::WatchNext()
{
	Wanted = Net->Shown().NextToWatch(Watching);
}

collapse::Simulation* FCollapseParty::Look()
{
	collapse::Dungeon& All = Net->Shown();
	const int32 Me = Net->Me();
	int32 Who = Me;
	if (!All.IsPlaying(Me))
	{
		// Nothing left to do but watch, if there is anybody.
		const int32 Other = Wanted >= 0 && Wanted < All.Players() && All.IsPlaying(Wanted) ? Wanted : All.NextToWatch(Me);
		Who = Other >= 0 ? Other : Me;
	}
	else
	{
		Wanted = -1;
		// A fight behind closed doors is for everybody to see.
		const collapse::Simulation& Ours = All.PlaceOf(Me);
		if (Ours.Together && Ours.FightRoom() >= 0 && Ours.Map.ArenaAt(Ours.Units[Me].Pos) != Ours.FightRoom())
		{
			for (int32 P = 0; P < All.Players(); ++P)
			{
				if (Ours.IsUp(P) && Ours.Map.ArenaAt(Ours.Units[P].Pos) == Ours.FightRoom())
				{
					Who = P;
					break;
				}
			}
		}
	}
	collapse::Simulation& Out = All.PlaceOf(Who);
	const uint32 Now = static_cast<uint32>(Net->Game()) * 1000u + static_cast<uint32>(Out.MapNumber) * 2u + (&Out == &All.Cave ? 1u : 0u);
	bNewPlace = Now != Place;
	bNewFace = !bNewPlace && Who != Watching;
	Place = Now;
	Watching = Who;
	Out.ShowTo(Who);
	if (bNewPlace)
	{
		Drawn.Reset();
	}
	return &Out;
}

FString FCollapseParty::NameOf(int32 Player) const
{
	const std::vector<collapse::Session::Guest>& All = Net->Guests();
	return Player >= 0 && Player < static_cast<int32>(All.size()) ? CollapseStyle::ToFString(All[Player].Name) : FString();
}

std::vector<collapse::Event> FCollapseParty::TakeEvents()
{
	using collapse::EventKind;
	const collapse::Dungeon& All = Net->Shown();
	std::vector<collapse::Event> Out;
	for (const collapse::Event& Event : Net->TakeEvents(&All.PlaceOf(Watching) == &All.Cave))
	{
		bool bOurs = Event.By == Watching;
		switch (Event.Kind)
		{
		case EventKind::Asked:
		case EventKind::TeamedUp:
		case EventKind::Helping:
			bOurs = bOurs || Event.Amount == Watching;
			break;
		case EventKind::TooDear: case EventKind::Bought: case EventKind::ItemFound: case EventKind::MapFound: case EventKind::LevelUp: case EventKind::SkillLearnt: case EventKind::SkillGrew:
		case EventKind::XpGained: case EventKind::GoldFound: case EventKind::GemFound: case EventKind::Spoke: case EventKind::RoomEntered: case EventKind::Ticketed: case EventKind::Robbed:
		case EventKind::Traded: case EventKind::Worked: case EventKind::GoldBurnt: case EventKind::Welded: case EventKind::Honed: case EventKind::Ascended: case EventKind::Swung: case EventKind::Shot: case EventKind::Unleashed: case EventKind::Refilled:
			break;
		default:
			bOurs = true; // there for anybody to see
			break;
		}
		if (bOurs)
		{
			Out.push_back(Event);
		}
	}
	return Out;
}

std::vector<int> FCollapseParty::TakeChanged()
{
	std::vector<int> Out;
	const collapse::Simulation& Sim = Net->Shown().PlaceOf(Watching);
	const int32 Count = static_cast<int32>(Sim.Map.Cells.size());
	const bool bFirst = Drawn.Num() != Count;
	Drawn.SetNum(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		const collapse::Cell& Cell = Sim.Map.Cells[I];
		const FDrawn Now{Cell.Kind, Cell.Health, Cell.Seen, Cell.Kind == collapse::Tile::Gate && Sim.Map.Solid(I)};
		const FDrawn& Was = Drawn[I];
		if (bFirst || Now.Kind != Was.Kind || Now.Health != Was.Health || Now.bSeen != Was.bSeen || Now.bGateShut != Was.bGateShut)
		{
			Out.push_back(I);
			Drawn[I] = Now;
		}
	}
	return bFirst ? std::vector<int>() : Out; // the whole floor has only just been drawn
}
