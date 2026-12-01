#include "Game/FPSPlayerState.h"
#include "Net/UnrealNetwork.h"

void AFPSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSPlayerState, TeamId);
	DOREPLIFETIME(AFPSPlayerState, SquadIndex);
	DOREPLIFETIME(AFPSPlayerState, Kills);
	DOREPLIFETIME(AFPSPlayerState, Deaths);
	DOREPLIFETIME(AFPSPlayerState, Loadout);
}

FFPSFitting AFPSPlayerState::GetActiveFitting() const
{
	return Loadout.HasCopies() ? Loadout.Fitting : UFPSFittingLibrary::GetStarterFitting();
}

void AFPSPlayerState::SetAssignment(uint8 InTeamId, int32 InSquadIndex)
{
	if (HasAuthority())
	{
		TeamId = InTeamId;
		SquadIndex = InSquadIndex;
		ForceNetUpdate();
	}
}

void AFPSPlayerState::SetLoadout(const FFPSLoadout& InLoadout)
{
	if (HasAuthority())
	{
		Loadout = InLoadout;
	}
}

void AFPSPlayerState::RecordDeath()
{
	if (HasAuthority())
	{
		++Deaths;
		Loadout.ConsumeCopy();
	}
}

void AFPSPlayerState::RecordKill()
{
	if (HasAuthority())
	{
		++Kills;
	}
}
