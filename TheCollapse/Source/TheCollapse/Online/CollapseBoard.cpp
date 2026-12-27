#include "Online/CollapseBoard.h"

#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Models/CollapseStyle.h"
#include "Options/CollapseOptions.h"

namespace
{
	const TCHAR* const BoardSection = TEXT("TheCollapse.Board");

	/** Who this is, as far as the board knows: a number made up the first time, and nothing to do with Steam. */
	FString PlayerNumber()
	{
		FString Number;
		if (!GConfig->GetString(BoardSection, TEXT("Player"), Number, GGameUserSettingsIni) || Number.Len() != 32)
		{
			Number = FGuid::NewGuid().ToString(EGuidFormats::Digits);
			GConfig->SetString(BoardSection, TEXT("Player"), *Number, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		return Number;
	}

	/** The run that has not got through yet. There is only ever one, because only the best is kept anyway. */
	FString Waiting()
	{
		FString Run;
		GConfig->GetString(BoardSection, TEXT("Unsent"), Run, GGameUserSettingsIni);
		return Run;
	}

	void SetWaiting(const FString& Run)
	{
		GConfig->SetString(BoardSection, TEXT("Unsent"), *Run, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	FString Parcel(const FString& Run)
	{
		FString Version;
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
		return PlayerNumber() + TEXT("|") + Version + TEXT("|") + Run;
	}
}

FCollapseBoard::FCollapseBoard()
	: News(MakeShared<FNews>())
{
}

void FCollapseBoard::Setup(const collapse::Tuning& Tune, bool bShares)
{
	News->Patience = FMath::Max(1.f, Tune.Number("Online", "Leaderboard", "Patience"));
	const FString Told = CollapseStyle::Text(Tune, "Online", "Leaderboard", "Address").TrimStartAndEnd();
	if (!Told.IsEmpty())
	{
		News->Address = Told;
	}
	if (!News->Address.IsEmpty())
	{
		if (bShares)
		{
			SendWaiting(News);
		}
		return;
	}
	const FString Signpost = CollapseStyle::Text(Tune, "Online", "Leaderboard", "Signpost").TrimStartAndEnd();
	if (Signpost.IsEmpty())
	{
		return;
	}
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Letter = FHttpModule::Get().CreateRequest();
	Letter->SetURL(Signpost);
	Letter->SetVerb(TEXT("GET"));
	Letter->SetTimeout(News->Patience);
	const TWeakPtr<FNews> Whose = News;
	Letter->OnProcessRequestComplete().BindLambda([Whose, bShares](FHttpRequestPtr, FHttpResponsePtr Reply, bool bCame)
	{
		const TSharedPtr<FNews> Now = Whose.Pin();
		const FString Says = bCame && Reply.IsValid() && Reply->GetResponseCode() == 200 ? Reply->GetContentAsString().TrimStartAndEnd() : FString();
		// Anything but an address means that there is no board at the moment.
		if (Now.IsValid() && Says.StartsWith(TEXT("https://")) && Says.Len() < 200 && !Says.Contains(TEXT("\n")))
		{
			Now->Address = Says;
			if (bShares)
			{
				SendWaiting(Now.ToSharedRef());
			}
		}
	});
	Letter->ProcessRequest();
}

void FCollapseBoard::SendWaiting(const TSharedRef<FNews>& News)
{
	const FString Run = Waiting();
	if (!Run.IsEmpty())
	{
		Request(News, Parcel(Run));
	}
}

void FCollapseBoard::Ask()
{
	Request(News, FString());
}

void FCollapseBoard::Send(const collapse::RunScore& Run, bool bShares)
{
	if (!bShares)
	{
		Ask();
		return;
	}
	// Kept even if there is no board yet, so that it is on there from the day there is one.
	collapse::RunScore Before;
	const FString Old = Waiting();
	if (Old.IsEmpty() || !collapse::RunScore::FromLine(TCHAR_TO_UTF8(*Old), Before) || Run.Beats(Before))
	{
		SetWaiting(CollapseStyle::ToFString(Run.ToLine()));
	}
	SendWaiting(News);
}

void FCollapseBoard::Request(const TSharedRef<FNews>& News, const FString& Body)
{
	if (News->Address.IsEmpty())
	{
		return;
	}
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Letter = FHttpModule::Get().CreateRequest();
	Letter->SetURL(FString::Printf(TEXT("%s?most=%d"), *News->Address, FCollapseOptions::MostScores));
	Letter->SetVerb(Body.IsEmpty() ? TEXT("GET") : TEXT("POST"));
	Letter->SetTimeout(News->Patience);
	if (!Body.IsEmpty())
	{
		Letter->SetHeader(TEXT("Content-Type"), TEXT("text/plain; charset=utf-8"));
		Letter->SetContentAsString(Body);
	}
	News->How = EBoard::Asking;
	const int32 Mine = ++News->Asked;
	const bool bSent = !Body.IsEmpty();
	const TWeakPtr<FNews> Whose = News;
	Letter->OnProcessRequestComplete().BindLambda([Whose, Mine, bSent, Body](FHttpRequestPtr, FHttpResponsePtr Reply, bool bCame)
	{
		const TSharedPtr<FNews> Now = Whose.Pin();
		const int32 Code = bCame && Reply.IsValid() ? Reply->GetResponseCode() : 0;
		const FString Unsent = Waiting();
		if (bSent && (Code == 200 || Code == 400) && !Unsent.IsEmpty() && Body.EndsWith(Unsent, ESearchCase::CaseSensitive))
		{
			SetWaiting(FString()); // it is there, or never will be
		}
		if (Now.IsValid() && Now->Asked == Mine)
		{
			Now->How = Code == 200 && Read(Reply->GetContentAsString(), *Now) ? EBoard::Here : EBoard::Silent;
		}
	});
	Letter->ProcessRequest();
}

bool FCollapseBoard::Read(const FString& Answer, FNews& Into)
{
	TArray<FString> Lines;
	Answer.ParseIntoArrayLines(Lines);
	std::vector<collapse::RunScore> Best;
	for (const FString& Line : Lines)
	{
		collapse::RunScore Run;
		if (Line.StartsWith(TEXT("#")))
		{
			Into.Place = FCString::Atoi(*Line + 1);
		}
		else if (collapse::RunScore::FromLine(TCHAR_TO_UTF8(*Line), Run))
		{
			Best.push_back(Run); // in the right order already
		}
		else
		{
			return false; // some other page altogether, such as the one a hotel puts in the way
		}
	}
	Into.Best = Best;
	return true;
}

FString FCollapseBoard::Note() const
{
	switch (News->How)
	{
	case EBoard::Asking: return TEXT("Asking how everybody else is doing...");
	case EBoard::Here: return TEXT("The best run of everybody who shares theirs, under their name. The options say whether you do");
	case EBoard::Silent: return TEXT("The shared leaderboard did not answer. These are the runs on this PC");
	default: return TEXT("The runs on this PC");
	}
}
