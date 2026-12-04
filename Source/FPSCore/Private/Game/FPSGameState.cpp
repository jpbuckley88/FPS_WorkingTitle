#include "Game/FPSGameState.h"
#include "Game/FPSTeamState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSMatchRules.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Net/UnrealNetwork.h"

void AFPSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSGameState, Teams);
	DOREPLIFETIME(AFPSGameState, CommandAbilities);
	DOREPLIFETIME(AFPSGameState, WinningTeamId);
	DOREPLIFETIME(AFPSGameState, MaxGearTier);
	DOREPLIFETIME(AFPSGameState, bAutoDeploy);
	DOREPLIFETIME(AFPSGameState, MaxTeamImbalance);
	DOREPLIFETIME(AFPSGameState, MatchMode);
	DOREPLIFETIME(AFPSGameState, ScoreLimit);
}

void AFPSGameState::SetMatchMode(EFPSMatchMode InMode, int32 InScoreLimit)
{
	if (HasAuthority())
	{
		MatchMode = InMode;
		ScoreLimit = FFPSMatchModes::UsesScore(InMode) ? FMath::Max(1, InScoreLimit) : 0;
	}
}

void AFPSGameState::SetMatchRules(int32 InMaxGearTier, bool bInAutoDeploy, int32 InMaxTeamImbalance)
{
	if (HasAuthority())
	{
		MaxGearTier = InMaxGearTier;
		bAutoDeploy = bInAutoDeploy;
		MaxTeamImbalance = InMaxTeamImbalance;
	}
}

namespace
{
	/** Player counts in Teams order, and the team capacity. */
	struct FTeamCounts
	{
		TArray<int32, TInlineAllocator<4>> Counts;
		int32 Capacity = 0;

		explicit FTeamCounts(const TArray<TObjectPtr<AFPSTeamState>>& Teams)
		{
			for (const AFPSTeamState* Team : Teams)
			{
				// A team that has not replicated yet counts as full, so nobody is sent to it.
				Counts.Add(Team ? Team->GetNumPlayers() : MAX_int32);
				Capacity = Team ? Team->GetRoster().Structure.GetTeamCapacity() : Capacity;
			}
		}
	};

	int32 FindTeamIndex(const TArray<TObjectPtr<AFPSTeamState>>& Teams, uint8 TeamId)
	{
		return Teams.IndexOfByPredicate([TeamId](const AFPSTeamState* Team) { return Team && Team->GetTeamId() == TeamId; });
	}
}

bool AFPSGameState::CanPlayerJoinTeam(const AFPSPlayerState* Player, uint8 TeamId) const
{
	if (!Player)
	{
		return false;
	}
	const FTeamCounts Counts(Teams);
	return FFPSTeamBalance::CanJoin(Counts.Counts, Counts.Capacity, FindTeamIndex(Teams, TeamId),
		FindTeamIndex(Teams, Player->GetTeamId()), MaxTeamImbalance);
}

int32 AFPSGameState::CountClanMates(const AFPSPlayerState* Player, uint8 TeamId) const
{
	int32 Count = 0;
	if (Player && Player->GetClan().IsSet())
	{
		for (const APlayerState* Other : PlayerArray)
		{
			const AFPSPlayerState* FPSOther = Cast<AFPSPlayerState>(Other);
			Count += FPSOther && FPSOther->GetTeamId() == TeamId && Player->IsClanMateOf(FPSOther) ? 1 : 0;
		}
	}
	return Count;
}

uint8 AFPSGameState::PickAutoTeam(const AFPSPlayerState* Player) const
{
	const FTeamCounts Counts(Teams);
	TArray<int32, TInlineAllocator<4>> ClanMates;
	for (const AFPSTeamState* Team : Teams)
	{
		ClanMates.Add(Team ? CountClanMates(Player, Team->GetTeamId()) : 0);
	}
	const int32 Index = FFPSTeamBalance::PickAutoWithCompanions(Counts.Counts, Counts.Capacity, ClanMates, MaxTeamImbalance);
	return Teams.IsValidIndex(Index) && Teams[Index] ? Teams[Index]->GetTeamId() : AFPSPlayerState::NoTeam;
}

void AFPSGameState::AddTeam(AFPSTeamState* Team)
{
	if (HasAuthority() && Team)
	{
		Teams.Add(Team);
		ForceNetUpdate();
	}
}

AFPSTeamState* AFPSGameState::GetTeam(uint8 TeamId) const
{
	for (AFPSTeamState* Team : Teams)
	{
		if (Team && Team->GetTeamId() == TeamId)
		{
			return Team;
		}
	}
	return nullptr;
}

void AFPSGameState::SetCommandAbilities(const TArray<UFPSCommandAbilityDef*>& InAbilities)
{
	if (HasAuthority())
	{
		CommandAbilities.Reset();
		for (UFPSCommandAbilityDef* Ability : InAbilities)
		{
			if (Ability)
			{
				CommandAbilities.AddUnique(Ability);
			}
		}
	}
}

void AFPSGameState::SetWinningTeamId(uint8 InTeamId)
{
	if (HasAuthority())
	{
		WinningTeamId = InTeamId;
		ForceNetUpdate();
	}
}
