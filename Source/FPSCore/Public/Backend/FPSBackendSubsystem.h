#pragma once

#include "CoreMinimal.h"
#include "Backend/FPSBackendTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FPSBackendSubsystem.generated.h"

DECLARE_DELEGATE_OneParam(FFPSOnBackendAccountCreated, const FFPSBackendCredentials&);

/**
 * The game's connection to the back end (the service in Backend/), which holds the accounts,
 * the marks and the clans. One per game instance, and it plays two parts:
 *
 * - For the local player it logs in with the account kept in their profile (making one the
 *   first time), keeps a copy of what the back end says about them (GetMe), asks for changes
 *   to their clan, and gets the ticket that proves to a match server who they are.
 * - For a match being hosted here it redeems those tickets and reports what players earn and
 *   spend. That needs the server key, which a real deployment gives only to dedicated servers.
 *   A listen server run by a player holds whatever key it was started with, so until matches
 *   run on dedicated servers the host is trusted as far as the key is.
 *
 * With no back end configured (the default) IsEnabled() is false, nothing here does anything,
 * and the game falls back to the wallet in the local profile and has no clans.
 *
 * Configured by -Backend=<url> on the command line, or BaseUrl under [FPSBackend] in the game
 * ini. The server key is -BackendServerKey=, the FPS_BACKEND_SERVER_KEY environment variable,
 * or ServerKey in the same section of a local, unversioned ini; never check one in.
 */
UCLASS()
class FPSCORE_API UFPSBackendSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	bool IsEnabled() const { return !BaseUrl.IsEmpty(); }

	/** True if this game can speak for a match it hosts: a back end and a server key. */
	bool CanActAsServer() const { return IsEnabled() && !ServerKey.IsEmpty(); }

	const FString& GetBaseUrl() const { return BaseUrl; }

	// ---- The local player ----

	EFPSBackendStatus GetStatus() const { return Status; }
	bool IsOnline() const { return Status == EFPSBackendStatus::Online; }

	/** The player's account as of the last answer. Only meaningful while online. */
	const FFPSBackendMe& GetMe() const { return Me; }

	/** Why logging in or the last request failed, for the player. Empty when all is well. */
	const FText& GetMessage() const { return Message; }

	/** True if logging in failed because the back end does not know the profile's account. */
	bool IsAccountRejected() const { return bAccountRejected; }

	/** Goes up whenever anything above changes, so screens built from it know to rebuild. */
	int32 GetRevision() const { return Revision; }

	/** True while a request the player made is in flight. */
	bool IsBusy() const { return PendingRequests > 0; }

	/**
	 * Logs in with the saved account, or makes a new one if there is none for this back end (or
	 * bNewAccount asks for one) and hands it to OnAccountCreated to be saved. Does nothing while
	 * disabled or already connecting.
	 */
	void Connect(const FFPSBackendCredentials& Saved, const FString& PlayerName, const FFPSOnBackendAccountCreated& OnAccountCreated, bool bNewAccount = false);

	/** Asks again for the player's account: the balance after a match, or the clan's members. */
	void RefreshMe();

	void FoundClan(const FString& Name, const FString& Tag);
	void JoinClan(const FString& InviteCode);
	void LeaveClan();

	/** Founder only. The old code stops working. */
	void RenewInviteCode();

	/** Founder only. */
	void KickClanMember(int64 AccountId);

	/** Gets a ticket to hand to a match server. OnDone is given an empty string on failure. */
	void RequestTicket(TFunction<void(const FString& Ticket)> OnDone);

	// ---- A match hosted here ----

	/** Asks the back end whose ticket this is. Each ticket can be redeemed once. */
	void RedeemTicket(const FString& Ticket, TFunction<void(bool bValid, const FFPSBackendPlayer& Player)> OnDone);

	/**
	 * Reports marks earned (or, if negative, spent) in a match. Sent again a few times if it
	 * does not get through; the back end applies each report once however often it arrives.
	 */
	void AdjustWallet(int64 AccountId, int32 Delta, const FString& Reason);

private:
	enum class EAuth : uint8 { None, Player, Server };

	/** StatusCode is 0 if there was no answer at all. */
	void Send(const TCHAR* Verb, const FString& Path, const FString& Body, EAuth Auth, TFunction<void(int32 StatusCode, const FString& Response)> OnDone);

	/** A request the player made from a menu: counted as busy, and its answer is their account. */
	void SendForMe(const TCHAR* Verb, const FString& Path, const FString& Body);

	void CreateAccount();
	void LogIn();
	void Fail(const FText& Why);
	void SendWalletAdjustment(const FString& Body, int32 AttemptsLeft);

	FString BaseUrl;
	FString ServerKey;

	EFPSBackendStatus Status = EFPSBackendStatus::Disabled;
	FFPSBackendCredentials Credentials;
	FString PlayerName;
	FFPSOnBackendAccountCreated AccountCreated;
	FString SessionToken;
	FFPSBackendMe Me;
	FText Message;
	bool bAccountRejected = false;
	int32 Revision = 0;
	int32 PendingRequests = 0;
};
