#pragma once

#include "CoreMinimal.h"
#include "Command/FPSCommandTypes.h"
#include "FPSTeamRoster.generated.h"

USTRUCT()
struct FPSCORE_API FFPSSquadRoster
{
	GENERATED_BODY()

	/** APlayerState::GetPlayerId() of each member. */
	UPROPERTY()
	TArray<int32> Members;

	UPROPERTY()
	int32 LeaderId = INDEX_NONE;
};

/**
 * Who is in which squad and who holds which leader post, for one team. Pure data keyed by
 * player id, so it replicates as a plain struct and can be unit tested without a world.
 *
 * Squads are stored flat; squad i belongs to platoon i / SquadsPerPlatoon.
 * A player may hold several posts at once (e.g. squad leader and platoon leader).
 */
USTRUCT()
struct FPSCORE_API FFPSTeamRoster
{
	GENERATED_BODY()

	UPROPERTY()
	FFPSCommandStructure Structure;

	UPROPERTY()
	TArray<FFPSSquadRoster> Squads;

	UPROPERTY()
	TArray<int32> PlatoonLeaderIds;

	UPROPERTY()
	int32 CompanyLeaderId = INDEX_NONE;

	void Init(const FFPSCommandStructure& InStructure);

	int32 GetNumPlayers() const;
	bool IsFull() const { return GetNumPlayers() >= Structure.GetTeamCapacity(); }
	int32 FindSquadOf(int32 PlayerId) const;

	/**
	 * Puts the player in the squad with room that holds the most of their companions (clan
	 * mates already on the team), otherwise in the first squad with room. The first member of
	 * a squad leads it.
	 */
	bool AddPlayer(int32 PlayerId, int32& OutSquadIndex, TConstArrayView<int32> Companions = TConstArrayView<int32>());

	/** Removes the player and vacates their posts. A leaderless squad promotes its next member. */
	bool RemovePlayer(int32 PlayerId);

	bool MovePlayer(int32 PlayerId, int32 NewSquadIndex);

	/** Leader must be a member of the unit they lead. Pass INDEX_NONE to vacate a platoon or company post. */
	bool SetSquadLeader(int32 SquadIndex, int32 PlayerId);
	bool SetPlatoonLeader(int32 PlatoonIndex, int32 PlayerId);
	bool SetCompanyLeader(int32 PlayerId);

	/**
	 * Gives every vacant platoon post to the leader of the first occupied squad in that platoon,
	 * and a vacant company post to the first platoon leader, so no tier is ever leaderless while
	 * the unit has players. Explicit appointments are left alone. Returns true if anything changed.
	 */
	bool FillVacantPosts();

	/** True if the player is appointed to a post at exactly this tier. */
	bool HoldsPost(int32 PlayerId, EFPSCommandTier Tier) const;

	/** True if the player may use abilities of this tier, including tiers inherited by the top leader. */
	bool HasAuthorityAt(int32 PlayerId, EFPSCommandTier Tier) const;

private:
	void RemoveFromSquad(int32 SquadIndex, int32 PlayerId);
};
