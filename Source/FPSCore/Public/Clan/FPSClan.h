#pragma once

#include "CoreMinimal.h"
#include "FPSClan.generated.h"

/**
 * What everybody in a match is told about a player's clan. The match server gets it from the
 * back end when it redeems the player's ticket, never from the player.
 */
USTRUCT()
struct FPSCORE_API FFPSClanBadge
{
	GENERATED_BODY()

	/** The back end's id for the clan. 0 = no clan. */
	UPROPERTY()
	int64 ClanId = 0;

	UPROPERTY()
	FString Name;

	/** The short form shown before a member's name. */
	UPROPERTY()
	FString Tag;

	bool IsSet() const { return ClanId != 0; }

	/** False if either has no clan. */
	bool IsSameClan(const FFPSClanBadge& Other) const { return IsSet() && ClanId == Other.ClanId; }
};

/**
 * What a clan may be called and how its members are shown, as pure functions. The back end
 * holds the clans and has the last word (ClanRules.cs there is the same rules); the menus use
 * these to grey out a name before asking.
 */
struct FPSCORE_API FFPSClanRules
{
	static constexpr int32 MinNameLength = 3;
	static constexpr int32 MaxNameLength = 24;
	static constexpr int32 MinTagLength = 2;
	static constexpr int32 MaxTagLength = 4;

	/** Letters, digits and single spaces, trimmed and cut to MaxNameLength. */
	static FString CleanName(const FString& Name);

	/** Letters and digits in capitals, cut to MaxTagLength. */
	static FString CleanTag(const FString& Tag);

	/** True for a name and tag that are already clean and long enough. */
	static bool IsValidName(const FString& Name);
	static bool IsValidTag(const FString& Tag);

	/** True if what the player typed would clean up into a name and tag a clan can have. */
	static bool CanFound(const FString& Name, const FString& Tag);

	/** An invite code as the back end issues it: what was typed or pasted, letters and digits only, in capitals. */
	static FString CleanInviteCode(const FString& Code);

	/** "[TAG] Clan Name". */
	static FString FormatClan(const FString& Tag, const FString& Name);

	/** "[TAG] Player", or just the player's name with no tag. */
	static FString FormatPlayerName(const FString& Tag, const FString& PlayerName);
};
