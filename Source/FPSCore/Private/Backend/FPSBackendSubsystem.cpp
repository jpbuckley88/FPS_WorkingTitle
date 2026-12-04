#include "Backend/FPSBackendSubsystem.h"
#include "FPSCore.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"

namespace
{
	const TCHAR* BackendConfigSection = TEXT("FPSBackend");

	/** How often a wallet report is tried before it is given up on. */
	constexpr int32 WalletReportAttempts = 4;

	bool IsSuccess(int32 StatusCode)
	{
		return StatusCode >= 200 && StatusCode < 300;
	}
}

void UFPSBackendSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString Url;
	if (!FParse::Value(FCommandLine::Get(), TEXT("-Backend="), Url) && GConfig)
	{
		GConfig->GetString(BackendConfigSection, TEXT("BaseUrl"), Url, GGameIni);
	}
	BaseUrl = FFPSBackendJson::CleanBaseUrl(Url);
	if (!Url.TrimStartAndEnd().IsEmpty() && BaseUrl.IsEmpty())
	{
		UE_LOG(LogFPSCore, Warning, TEXT("'%s' is not an http(s) address; running with no back end."), *Url);
	}

	if (!FParse::Value(FCommandLine::Get(), TEXT("-BackendServerKey="), ServerKey))
	{
		ServerKey = FPlatformMisc::GetEnvironmentVariable(TEXT("FPS_BACKEND_SERVER_KEY"));
		if (ServerKey.IsEmpty() && GConfig)
		{
			GConfig->GetString(BackendConfigSection, TEXT("ServerKey"), ServerKey, GGameIni);
		}
	}

	Status = IsEnabled() ? EFPSBackendStatus::Offline : EFPSBackendStatus::Disabled;
	if (IsEnabled())
	{
		UE_LOG(LogFPSCore, Log, TEXT("Back end: %s (%s)."), *BaseUrl, CanActAsServer() ? TEXT("with a server key") : TEXT("no server key"));
	}
}

void UFPSBackendSubsystem::Send(const TCHAR* Verb, const FString& Path, const FString& Body, EAuth Auth, TFunction<void(int32 StatusCode, const FString& Response)> OnDone)
{
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetVerb(Verb);
	Request->SetURL(BaseUrl + Path);
	Request->SetTimeout(15.f);
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	if (!Body.IsEmpty())
	{
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Request->SetContentAsString(Body);
	}
	if (Auth == EAuth::Player)
	{
		Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + SessionToken);
	}
	else if (Auth == EAuth::Server)
	{
		Request->SetHeader(TEXT("X-Server-Key"), ServerKey);
	}

	Request->OnProcessRequestComplete().BindWeakLambda(this,
		[OnDone = MoveTemp(OnDone)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			if (OnDone)
			{
				const bool bAnswered = bConnected && Response.IsValid();
				OnDone(bAnswered ? Response->GetResponseCode() : 0, bAnswered ? Response->GetContentAsString() : FString());
			}
		});
	Request->ProcessRequest();
}

void UFPSBackendSubsystem::Fail(const FText& Why)
{
	Status = EFPSBackendStatus::Failed;
	Message = Why;
	SessionToken.Reset();
	++Revision;
	UE_LOG(LogFPSCore, Warning, TEXT("Back end: %s"), *Why.ToString());
}

void UFPSBackendSubsystem::Connect(const FFPSBackendCredentials& Saved, const FString& InPlayerName, const FFPSOnBackendAccountCreated& OnAccountCreated, bool bNewAccount)
{
	if (!IsEnabled() || Status == EFPSBackendStatus::Connecting)
	{
		return;
	}

	Status = EFPSBackendStatus::Connecting;
	Message = FText::GetEmpty();
	bAccountRejected = false;
	PlayerName = InPlayerName;
	AccountCreated = OnAccountCreated;
	++Revision;

	if (!bNewAccount && Saved.IsSetFor(BaseUrl))
	{
		Credentials = Saved;
		LogIn();
	}
	else
	{
		CreateAccount();
	}
}

void UFPSBackendSubsystem::CreateAccount()
{
	Send(TEXT("POST"), TEXT("/v1/accounts"), FFPSBackendJson::MakeBody({ { TEXT("name"), PlayerName } }), EAuth::None,
		[this](int32 StatusCode, const FString& Response)
		{
			FFPSBackendAccountCreated Created;
			if (!IsSuccess(StatusCode) || !FFPSBackendJson::Parse(Response, Created))
			{
				Fail(FFPSBackendJson::DescribeError(StatusCode, Response));
				return;
			}

			Credentials.Url = BaseUrl;
			Credentials.AccountId = Created.AccountId;
			Credentials.Secret = Created.Secret;
			AccountCreated.ExecuteIfBound(Credentials);
			UE_LOG(LogFPSCore, Log, TEXT("Back end: made account %lld."), Credentials.AccountId);
			LogIn();
		});
}

void UFPSBackendSubsystem::LogIn()
{
	const FString Body = FFPSBackendJson::MakeBody({ { TEXT("secret"), Credentials.Secret }, { TEXT("name"), PlayerName } }, { { TEXT("accountId"), Credentials.AccountId } });
	Send(TEXT("POST"), TEXT("/v1/sessions"), Body, EAuth::None,
		[this](int32 StatusCode, const FString& Response)
		{
			FFPSBackendSession Session;
			if (!IsSuccess(StatusCode) || !FFPSBackendJson::Parse(Response, Session))
			{
				// Told no, rather than not answered: the account is not one this back end has.
				bAccountRejected = StatusCode == 401;
				Fail(FFPSBackendJson::DescribeError(StatusCode, Response));
				return;
			}

			SessionToken = Session.Token;
			RefreshMe();
		});
}

void UFPSBackendSubsystem::RefreshMe()
{
	if (!IsEnabled() || SessionToken.IsEmpty())
	{
		return;
	}

	Send(TEXT("GET"), TEXT("/v1/me"), FString(), EAuth::Player,
		[this](int32 StatusCode, const FString& Response)
		{
			if (IsSuccess(StatusCode) && FFPSBackendJson::Parse(Response, Me))
			{
				Status = EFPSBackendStatus::Online;
				++Revision;
			}
			else if (StatusCode == 401 && Status == EFPSBackendStatus::Online)
			{
				// The session ran out. Once: a second refusal fails like any other.
				Status = EFPSBackendStatus::Connecting;
				++Revision;
				LogIn();
			}
			else if (Status != EFPSBackendStatus::Online)
			{
				Fail(FFPSBackendJson::DescribeError(StatusCode, Response));
			}
			// Otherwise the back end did not answer this time: keep what is known and stay online.
		});
}

void UFPSBackendSubsystem::SendForMe(const TCHAR* Verb, const FString& Path, const FString& Body)
{
	if (!IsOnline())
	{
		return;
	}

	++PendingRequests;
	Message = FText::GetEmpty();
	++Revision;
	Send(Verb, Path, Body, EAuth::Player,
		[this](int32 StatusCode, const FString& Response)
		{
			--PendingRequests;
			if (!IsSuccess(StatusCode) || !FFPSBackendJson::Parse(Response, Me))
			{
				Message = FFPSBackendJson::DescribeError(StatusCode, Response);
			}
			++Revision;
		});
}

void UFPSBackendSubsystem::FoundClan(const FString& Name, const FString& Tag)
{
	SendForMe(TEXT("POST"), TEXT("/v1/clans"), FFPSBackendJson::MakeBody({ { TEXT("name"), Name }, { TEXT("tag"), Tag } }));
}

void UFPSBackendSubsystem::JoinClan(const FString& InviteCode)
{
	SendForMe(TEXT("POST"), TEXT("/v1/clans/join"), FFPSBackendJson::MakeBody({ { TEXT("inviteCode"), InviteCode } }));
}

void UFPSBackendSubsystem::LeaveClan()
{
	SendForMe(TEXT("POST"), TEXT("/v1/clans/leave"), FString());
}

void UFPSBackendSubsystem::RenewInviteCode()
{
	SendForMe(TEXT("POST"), TEXT("/v1/clans/invite-code"), FString());
}

void UFPSBackendSubsystem::KickClanMember(int64 AccountId)
{
	SendForMe(TEXT("POST"), TEXT("/v1/clans/kick"), FFPSBackendJson::MakeBody({}, { { TEXT("accountId"), AccountId } }));
}

void UFPSBackendSubsystem::RequestTicket(TFunction<void(const FString& Ticket)> OnDone)
{
	if (!IsOnline())
	{
		OnDone(FString());
		return;
	}

	Send(TEXT("POST"), TEXT("/v1/tickets"), FString(), EAuth::Player,
		[OnDone = MoveTemp(OnDone)](int32 StatusCode, const FString& Response)
		{
			FFPSBackendTicket Ticket;
			if (!IsSuccess(StatusCode) || !FFPSBackendJson::Parse(Response, Ticket))
			{
				UE_LOG(LogFPSCore, Warning, TEXT("Back end: no ticket (%d)."), StatusCode);
			}
			OnDone(Ticket.Ticket);
		});
}

void UFPSBackendSubsystem::RedeemTicket(const FString& Ticket, TFunction<void(bool bValid, const FFPSBackendPlayer& Player)> OnDone)
{
	if (!CanActAsServer())
	{
		OnDone(false, FFPSBackendPlayer());
		return;
	}

	Send(TEXT("POST"), TEXT("/v1/server/tickets/redeem"), FFPSBackendJson::MakeBody({ { TEXT("ticket"), Ticket } }), EAuth::Server,
		[OnDone = MoveTemp(OnDone)](int32 StatusCode, const FString& Response)
		{
			FFPSBackendPlayer Player;
			const bool bValid = IsSuccess(StatusCode) && FFPSBackendJson::Parse(Response, Player);
			if (!bValid)
			{
				UE_LOG(LogFPSCore, Warning, TEXT("Back end: a ticket was not redeemed (%d). %s"), StatusCode,
					StatusCode == 401 ? TEXT("The server key was refused.") : TEXT(""));
			}
			OnDone(bValid, Player);
		});
}

void UFPSBackendSubsystem::AdjustWallet(int64 AccountId, int32 Delta, const FString& Reason)
{
	if (CanActAsServer() && AccountId != 0 && Delta != 0)
	{
		// The id is made once and sent with every attempt, which is what lets the back end count it once.
		const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		SendWalletAdjustment(FFPSBackendJson::MakeBody({ { TEXT("id"), Id }, { TEXT("reason"), Reason } },
			{ { TEXT("accountId"), AccountId }, { TEXT("delta"), Delta } }), WalletReportAttempts);
	}
}

void UFPSBackendSubsystem::SendWalletAdjustment(const FString& Body, int32 AttemptsLeft)
{
	Send(TEXT("POST"), TEXT("/v1/server/wallets/adjust"), Body, EAuth::Server,
		[this, Body, AttemptsLeft](int32 StatusCode, const FString& Response)
		{
			if (IsSuccess(StatusCode))
			{
				return;
			}
			// No answer or a fault at the other end is worth another go; a refusal is not.
			if ((StatusCode == 0 || StatusCode >= 500) && AttemptsLeft > 1)
			{
				SendWalletAdjustment(Body, AttemptsLeft - 1);
				return;
			}
			UE_LOG(LogFPSCore, Error, TEXT("Back end: a wallet report was lost (%d): %s"), StatusCode, *Body);
		});
}
