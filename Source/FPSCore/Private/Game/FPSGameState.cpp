#include "Game/FPSGameState.h"
#include "Game/FPSTeamState.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Net/UnrealNetwork.h"

void AFPSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSGameState, Teams);
	DOREPLIFETIME(AFPSGameState, CommandAbilities);
	DOREPLIFETIME(AFPSGameState, WinningTeamId);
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
