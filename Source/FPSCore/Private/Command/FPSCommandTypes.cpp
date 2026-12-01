#include "Command/FPSCommandTypes.h"

EFPSCommandTier FFPSCommandStructure::GetHighestTier() const
{
	if (bHasCompanyLeader && PlatoonsPerCompany > 1)
	{
		return EFPSCommandTier::Company;
	}
	if (SquadsPerPlatoon > 1 || PlatoonsPerCompany > 1)
	{
		return EFPSCommandTier::Platoon;
	}
	return EFPSCommandTier::Squad;
}

FFPSCommandStructure FFPSCommandStructure::ForTeamSize(int32 TeamSize, int32 InSquadSize)
{
	FFPSCommandStructure Result;
	Result.SquadSize = FMath::Max(1, InSquadSize);

	const int32 NumSquads = FMath::Max(1, FMath::DivideAndRoundUp(TeamSize, Result.SquadSize));
	Result.bHasCompanyLeader = NumSquads > 4;
	if (NumSquads <= 2)
	{
		Result.PlatoonsPerCompany = 1;
		Result.SquadsPerPlatoon = NumSquads;
	}
	else if (NumSquads <= 4)
	{
		Result.PlatoonsPerCompany = 2;
		Result.SquadsPerPlatoon = FMath::DivideAndRoundUp(NumSquads, 2);
	}
	else
	{
		Result.SquadsPerPlatoon = 4;
		Result.PlatoonsPerCompany = FMath::DivideAndRoundUp(NumSquads, 4);
	}
	return Result;
}
