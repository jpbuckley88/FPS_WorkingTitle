#pragma once

#include "CoreMinimal.h"
#include "FPSBackendTypes.generated.h"

// What the back end says, as it arrives. Each struct is read straight from the JSON of one
// response, matching fields by name, so a field renamed in Backend/FPSBackend/Contracts.cs
// must be renamed here too. A field the response leaves out keeps its default.

/** Where the game stands with the back end. */
enum class EFPSBackendStatus : uint8
{
	/** No back end is configured: wallets are local and there are no clans. */
	Disabled,
	/** Configured, not yet tried. */
	Offline,
	Connecting,
	/** Logged in; GetMe() is the player's account. */
	Online,
	/** Could not log in; GetMessage() says why. */
	Failed
};

/**
 * The player's account, as their profile keeps it. The secret is all that proves the account
 * is theirs until it can be tied to a store account, so losing the profile loses the account.
 */
USTRUCT()
struct FPSCORE_API FFPSBackendCredentials
{
	GENERATED_BODY()

	/** The back end the account is on. An account means nothing to any other. */
	UPROPERTY()
	FString Url;

	UPROPERTY()
	int64 AccountId = 0;

	UPROPERTY()
	FString Secret;

	bool IsSetFor(const FString& InUrl) const { return AccountId != 0 && !Secret.IsEmpty() && Url == InUrl; }
};

USTRUCT()
struct FPSCORE_API FFPSBackendClanMember
{
	GENERATED_BODY()

	UPROPERTY()
	int64 AccountId = 0;

	UPROPERTY()
	FString Name;

	/** "founder" or "member". */
	UPROPERTY()
	FString Role;

	bool IsFounder() const { return Role == TEXT("founder"); }
};

USTRUCT()
struct FPSCORE_API FFPSBackendClan
{
	GENERATED_BODY()

	/** 0 = no clan. */
	UPROPERTY()
	int64 ClanId = 0;

	UPROPERTY()
	FString Name;

	UPROPERTY()
	FString Tag;

	/** The player's own role: "founder" or "member". */
	UPROPERTY()
	FString Role;

	/** Only the founder is told it. */
	UPROPERTY()
	FString InviteCode;

	/** Founder first, then in the order they joined. Not sent to match servers. */
	UPROPERTY()
	TArray<FFPSBackendClanMember> Members;

	bool IsSet() const { return ClanId != 0; }
	bool IsFounder() const { return Role == TEXT("founder"); }
};

/** The player's own account: GET /v1/me, and the answer to every clan request. */
USTRUCT()
struct FPSCORE_API FFPSBackendMe
{
	GENERATED_BODY()

	UPROPERTY()
	int64 AccountId = 0;

	UPROPERTY()
	FString Name;

	UPROPERTY()
	int64 Marks = 0;

	/** What founding a clan costs. The back end sets it and charges it. */
	UPROPERTY()
	int64 ClanFoundingPrice = 0;

	UPROPERTY()
	FFPSBackendClan Clan;
};

/** What a match server learns by redeeming a player's ticket. */
USTRUCT()
struct FPSCORE_API FFPSBackendPlayer
{
	GENERATED_BODY()

	UPROPERTY()
	int64 AccountId = 0;

	UPROPERTY()
	FString Name;

	UPROPERTY()
	int64 Marks = 0;

	UPROPERTY()
	FFPSBackendClan Clan;
};

USTRUCT()
struct FPSCORE_API FFPSBackendAccountCreated
{
	GENERATED_BODY()

	UPROPERTY()
	int64 AccountId = 0;

	UPROPERTY()
	FString Secret;
};

USTRUCT()
struct FPSCORE_API FFPSBackendSession
{
	GENERATED_BODY()

	UPROPERTY()
	FString Token;
};

USTRUCT()
struct FPSCORE_API FFPSBackendTicket
{
	GENERATED_BODY()

	UPROPERTY()
	FString Ticket;
};

/** Any refusal: a code for the game and a sentence for the player. */
USTRUCT()
struct FPSCORE_API FFPSBackendError
{
	GENERATED_BODY()

	UPROPERTY()
	FString Error;

	UPROPERTY()
	FString Message;
};

/** Reading and writing the back end's JSON. Pure, so it is unit tested against real responses. */
struct FPSCORE_API FFPSBackendJson
{
	static bool Parse(const FString& Json, FFPSBackendMe& Out);
	static bool Parse(const FString& Json, FFPSBackendPlayer& Out);
	static bool Parse(const FString& Json, FFPSBackendAccountCreated& Out);
	static bool Parse(const FString& Json, FFPSBackendSession& Out);
	static bool Parse(const FString& Json, FFPSBackendTicket& Out);

	/** The sentence a refusal carries, or a general one if the response is not one of the back end's. */
	static FText DescribeError(int32 StatusCode, const FString& Json);

	/** A request body: {"key": value, ...}. Numbers are whole. */
	static FString MakeBody(const TMap<FString, FString>& Strings, const TMap<FString, int64>& Numbers = TMap<FString, int64>());

	/** A configured address with no trailing slash, or empty if it is not an http(s) address. */
	static FString CleanBaseUrl(const FString& Url);
};
