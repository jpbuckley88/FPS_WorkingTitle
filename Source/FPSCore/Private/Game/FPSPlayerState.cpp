#include "Game/FPSPlayerState.h"
#include "Deployable/FPSDeployable.h"
#include "Net/UnrealNetwork.h"

void AFPSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSPlayerState, TeamId);
	DOREPLIFETIME(AFPSPlayerState, SquadIndex);
	DOREPLIFETIME(AFPSPlayerState, Kills);
	DOREPLIFETIME(AFPSPlayerState, Deaths);
	DOREPLIFETIME(AFPSPlayerState, Loadout);
	DOREPLIFETIME(AFPSPlayerState, StarterIndex);
	DOREPLIFETIME(AFPSPlayerState, NextDeployServerTime);
	DOREPLIFETIME(AFPSPlayerState, NextTeamSwitchServerTime);
}

void AFPSPlayerState::SetNextDeployServerTime(float Time)
{
	if (HasAuthority())
	{
		NextDeployServerTime = Time;
		ForceNetUpdate();
	}
}

void AFPSPlayerState::SetNextTeamSwitchServerTime(float Time)
{
	if (HasAuthority())
	{
		NextTeamSwitchServerTime = Time;
	}
}

FFPSFitting AFPSPlayerState::GetActiveFitting() const
{
	if (Loadout.HasCopies())
	{
		return Loadout.Fitting;
	}
	const TArray<FFPSNamedFitting> Starters = UFPSFittingLibrary::GetStarterFittings();
	return Starters[StarterIndex % Starters.Num()].Fitting;
}

FText AFPSPlayerState::GetActiveFittingName() const
{
	if (Loadout.HasCopies())
	{
		return Loadout.Fitting.Frame->DisplayName;
	}
	const TArray<FFPSNamedFitting> Starters = UFPSFittingLibrary::GetStarterFittings();
	return Starters[StarterIndex % Starters.Num()].Name;
}

void AFPSPlayerState::SetStarterIndex(int32 Index)
{
	if (HasAuthority())
	{
		StarterIndex = FMath::Clamp(Index, 0, UFPSFittingLibrary::GetStarterFittings().Num() - 1);
	}
}

void AFPSPlayerState::RegisterDeployable(AFPSDeployable* Deployable, int32 MaxActive)
{
	if (!HasAuthority() || !Deployable)
	{
		return;
	}

	Deployables.RemoveAll([](const TWeakObjectPtr<AFPSDeployable>& Item) { return !Item.IsValid(); });
	Deployables.Add(Deployable);

	int32 SameKind = 0;
	for (const TWeakObjectPtr<AFPSDeployable>& Item : Deployables)
	{
		SameKind += Item->GetClass() == Deployable->GetClass() ? 1 : 0;
	}
	for (int32 Index = 0; Index < Deployables.Num() && SameKind > FMath::Max(1, MaxActive); ++Index)
	{
		if (Deployables[Index]->GetClass() == Deployable->GetClass())
		{
			Deployables[Index]->Destroy();
			Deployables.RemoveAt(Index--);
			--SameKind;
		}
	}
}

void AFPSPlayerState::DestroyDeployables()
{
	for (const TWeakObjectPtr<AFPSDeployable>& Item : Deployables)
	{
		if (Item.IsValid())
		{
			Item->Destroy();
		}
	}
	Deployables.Reset();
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
