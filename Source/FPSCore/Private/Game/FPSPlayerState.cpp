#include "Game/FPSPlayerState.h"
#include "Deployable/FPSDeployable.h"
#include "Economy/FPSEconomy.h"
#include "Net/UnrealNetwork.h"

void AFPSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSPlayerState, TeamId);
	DOREPLIFETIME(AFPSPlayerState, SquadIndex);
	DOREPLIFETIME(AFPSPlayerState, Clan);
	DOREPLIFETIME(AFPSPlayerState, Kills);
	DOREPLIFETIME(AFPSPlayerState, Deaths);
	DOREPLIFETIME(AFPSPlayerState, Loadout);
	DOREPLIFETIME(AFPSPlayerState, StarterIndex);
	DOREPLIFETIME(AFPSPlayerState, NextDeployServerTime);
	DOREPLIFETIME(AFPSPlayerState, NextTeamSwitchServerTime);

	// Nobody else's business.
	DOREPLIFETIME_CONDITION(AFPSPlayerState, Marks, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AFPSPlayerState, bWalletLoaded, COND_OwnerOnly);
}

bool AFPSPlayerState::IsClanMateOf(const AFPSPlayerState* Other) const
{
	return Other && Other != this && Clan.IsSameClan(Other->Clan);
}

FString AFPSPlayerState::GetTaggedName() const
{
	return FFPSClanRules::FormatPlayerName(Clan.Tag, GetPlayerName());
}

void AFPSPlayerState::SetClan(const FFPSClanBadge& InClan)
{
	if (HasAuthority())
	{
		Clan = InClan;
		ForceNetUpdate();
	}
}

void AFPSPlayerState::SetAccountId(int64 InAccountId)
{
	if (HasAuthority())
	{
		AccountId = InAccountId;
	}
}

int32 AFPSPlayerState::TakeUnreportedMarks()
{
	if (!HasAuthority() || !bWalletLoaded)
	{
		return 0;
	}
	const int32 Unreported = Marks - ReportedMarks;
	ReportedMarks = Marks;
	return Unreported;
}

void AFPSPlayerState::LoadWallet(int32 SavedBalance)
{
	if (HasAuthority() && !bWalletLoaded)
	{
		// Anything earned before the balance arrived is on top of it, and not yet reported.
		bWalletLoaded = true;
		ReportedMarks = FFPSEconomy::ClampBalance(SavedBalance);
		Marks = FFPSEconomy::Add(Marks, ReportedMarks);
		ForceNetUpdate();
	}
}

void AFPSPlayerState::AddMarks(int32 Amount)
{
	if (HasAuthority())
	{
		Marks = FFPSEconomy::Add(Marks, Amount);
	}
}

void AFPSPlayerState::PayForDeploy()
{
	if (!HasAuthority())
	{
		return;
	}

	DropUnaffordableLoadout();
	DeployedValue = Loadout.IsSet() ? UFPSFittingLibrary::GetFittingPrice(Loadout.Fitting) : 0;
	FFPSEconomy::TrySpend(Marks, DeployedValue);
}

void AFPSPlayerState::RefundDeployedFitting()
{
	if (HasAuthority())
	{
		Marks = FFPSEconomy::Add(Marks, DeployedValue);
		DeployedValue = 0;
	}
}

void AFPSPlayerState::DropUnaffordableLoadout()
{
	if (Loadout.IsSet() && !FFPSEconomy::CanAfford(Marks, UFPSFittingLibrary::GetFittingPrice(Loadout.Fitting)))
	{
		Loadout = FFPSLoadout();
	}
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
	if (Loadout.IsSet())
	{
		return Loadout.Fitting;
	}
	const TArray<FFPSNamedFitting> Starters = UFPSFittingLibrary::GetStarterFittings();
	return Starters[StarterIndex % Starters.Num()].Fitting;
}

FText AFPSPlayerState::GetActiveFittingName() const
{
	if (Loadout.IsSet())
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
		DeployedValue = 0;
		DropUnaffordableLoadout();
	}
}

void AFPSPlayerState::RecordKill()
{
	if (HasAuthority())
	{
		++Kills;
	}
}
