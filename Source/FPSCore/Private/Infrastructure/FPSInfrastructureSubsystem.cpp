#include "Infrastructure/FPSInfrastructureSubsystem.h"
#include "Infrastructure/FPSInfrastructure.h"

void UFPSInfrastructureSubsystem::Register(AFPSInfrastructure* InInfrastructure)
{
	if (InInfrastructure)
	{
		Infrastructure.AddUnique(InInfrastructure);
	}
}

void UFPSInfrastructureSubsystem::Unregister(AFPSInfrastructure* InInfrastructure)
{
	Infrastructure.Remove(InInfrastructure);
}

bool UFPSInfrastructureSubsystem::TeamHasOperational(uint8 TeamId, FGameplayTag InfrastructureType) const
{
	for (const AFPSInfrastructure* Item : Infrastructure)
	{
		if (Item && Item->GetTeamId() == TeamId && Item->IsOperational() && Item->GetInfrastructureType() == InfrastructureType)
		{
			return true;
		}
	}
	return false;
}

bool UFPSInfrastructureSubsystem::EnemyHasOperational(uint8 TeamId, FGameplayTag InfrastructureType) const
{
	for (const AFPSInfrastructure* Item : Infrastructure)
	{
		if (Item && Item->GetTeamId() != TeamId && Item->IsOperational() && Item->GetInfrastructureType() == InfrastructureType)
		{
			return true;
		}
	}
	return false;
}
