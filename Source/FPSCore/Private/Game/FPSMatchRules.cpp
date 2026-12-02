#include "Game/FPSMatchRules.h"

namespace
{
	constexpr uint8 NoTeam = 255;
}

bool FFPSTeamBalance::CanJoin(TConstArrayView<int32> Counts, int32 Capacity, int32 Target, int32 Current, int32 MaxImbalance)
{
	if (!Counts.IsValidIndex(Target) || Target == Current)
	{
		return false;
	}
	if (Counts[Target] >= Capacity)
	{
		return false;
	}
	if (MaxImbalance <= 0 || Counts.Num() < 2)
	{
		return true;
	}

	// Compare against the smallest other team as it will be once the player has left it.
	int32 SmallestOther = MAX_int32;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (Index != Target)
		{
			SmallestOther = FMath::Min(SmallestOther, Counts[Index] - (Index == Current ? 1 : 0));
		}
	}
	return Counts[Target] + 1 - SmallestOther <= MaxImbalance;
}

int32 FFPSTeamBalance::PickAuto(TConstArrayView<int32> Counts, int32 Capacity)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (Counts[Index] < Capacity && (Best == INDEX_NONE || Counts[Index] < Counts[Best]))
		{
			Best = Index;
		}
	}
	return Best;
}

int32 FFPSTeamBalance::PickAutoWithCompanions(TConstArrayView<int32> Counts, int32 Capacity, TConstArrayView<int32> Companions, int32 MaxImbalance)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Counts.Num(); ++Index)
	{
		if (!Companions.IsValidIndex(Index) || Companions[Index] <= 0 || !CanJoin(Counts, Capacity, Index, INDEX_NONE, MaxImbalance))
		{
			continue;
		}
		if (Best == INDEX_NONE || Companions[Index] > Companions[Best]
			|| (Companions[Index] == Companions[Best] && Counts[Index] < Counts[Best]))
		{
			Best = Index;
		}
	}
	return Best != INDEX_NONE ? Best : PickAuto(Counts, Capacity);
}

bool FFPSSpawnRules::CanUse(const FFPSSpawnPointInfo& Point, uint8 TeamId, int32 SquadIndex, int32 PlayerId)
{
	if (TeamId == NoTeam)
	{
		return false;
	}
	switch (Point.Kind)
	{
	case EFPSSpawnKind::Base:
		return true;
	case EFPSSpawnKind::RallyPoint:
		return Point.TeamId == TeamId && SquadIndex != INDEX_NONE && Point.SquadIndex == SquadIndex;
	case EFPSSpawnKind::Beacon:
		return Point.TeamId == TeamId
			&& ((PlayerId != INDEX_NONE && Point.OwnerPlayerId == PlayerId)
				|| (SquadIndex != INDEX_NONE && Point.SquadIndex == SquadIndex));
	}
	return false;
}

bool FFPSSpawnRules::CanDeployNow(bool bMatchInProgress, bool bHasTeam, bool bHasPawn, double ServerNow, double NextDeployTime)
{
	return bMatchInProgress && bHasTeam && !bHasPawn && ServerNow >= NextDeployTime;
}
