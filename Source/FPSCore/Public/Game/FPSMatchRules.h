#pragma once

#include "CoreMinimal.h"

/**
 * Rules for joining a team and deploying, as pure functions. The server enforces them and the
 * menus use the same functions to decide what to offer, so a greyed-out button and a refused
 * request always agree. No world needed, so they are unit tested directly.
 */
struct FPSCORE_API FFPSTeamBalance
{
	/**
	 * True if a player may join the team at index Target. Counts holds the current number of
	 * players on each team; Current is the index of the team the player is on now, or
	 * INDEX_NONE. A move may not leave Target more than MaxImbalance players ahead of the
	 * smallest other team (0 = no limit).
	 */
	static bool CanJoin(TConstArrayView<int32> Counts, int32 Capacity, int32 Target, int32 Current, int32 MaxImbalance);

	/** The team with the fewest players that has room; ties go to the lowest index. INDEX_NONE if all are full. */
	static int32 PickAuto(TConstArrayView<int32> Counts, int32 Capacity);

	/**
	 * Auto-assignment for a player with companions (clan mates) already in the match. Companions
	 * holds how many are on each team. The team with the most of them that CanJoin still allows,
	 * the smaller on a tie; keeping a group together never beats the balance rule. With no
	 * companions on a team the player may join, the same as PickAuto.
	 */
	static int32 PickAutoWithCompanions(TConstArrayView<int32> Counts, int32 Capacity, TConstArrayView<int32> Companions, int32 MaxImbalance);
};

enum class EFPSSpawnKind : uint8
{
	/** The team's base. Always available. */
	Base,
	/** A squad leader's rally point. */
	RallyPoint,
	/** A spawn beacon a player placed. */
	Beacon
};

/** What the rules need to know about a place a player could deploy. */
struct FFPSSpawnPointInfo
{
	EFPSSpawnKind Kind = EFPSSpawnKind::Base;
	uint8 TeamId = 255;
	/** The squad a rally point serves, or the squad of a beacon's owner. */
	int32 SquadIndex = INDEX_NONE;
	/** Player id of a beacon's owner. */
	int32 OwnerPlayerId = INDEX_NONE;
};

struct FPSCORE_API FFPSSpawnRules
{
	/**
	 * Base: anyone on a team. Rally point: the squad it was called for. Beacon: its owner and
	 * the owner's squad mates.
	 */
	static bool CanUse(const FFPSSpawnPointInfo& Point, uint8 TeamId, int32 SquadIndex, int32 PlayerId);

	/** True if a player in this state may deploy at ServerNow. */
	static bool CanDeployNow(bool bMatchInProgress, bool bHasTeam, bool bHasPawn, double ServerNow, double NextDeployTime);
};
