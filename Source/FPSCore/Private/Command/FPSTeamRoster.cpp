#include "Command/FPSTeamRoster.h"

void FFPSTeamRoster::Init(const FFPSCommandStructure& InStructure)
{
	Structure = InStructure;
	Squads.Reset();
	Squads.SetNum(Structure.GetNumSquads());
	PlatoonLeaderIds.Init(INDEX_NONE, Structure.GetNumPlatoons());
	CompanyLeaderId = INDEX_NONE;
}

int32 FFPSTeamRoster::GetNumPlayers() const
{
	int32 Count = 0;
	for (const FFPSSquadRoster& Squad : Squads)
	{
		Count += Squad.Members.Num();
	}
	return Count;
}

int32 FFPSTeamRoster::FindSquadOf(int32 PlayerId) const
{
	if (PlayerId != INDEX_NONE)
	{
		for (int32 Index = 0; Index < Squads.Num(); ++Index)
		{
			if (Squads[Index].Members.Contains(PlayerId))
			{
				return Index;
			}
		}
	}
	return INDEX_NONE;
}

bool FFPSTeamRoster::AddPlayer(int32 PlayerId, int32& OutSquadIndex, TConstArrayView<int32> Companions)
{
	OutSquadIndex = INDEX_NONE;
	if (PlayerId == INDEX_NONE || FindSquadOf(PlayerId) != INDEX_NONE)
	{
		return false;
	}

	int32 Best = INDEX_NONE;
	int32 BestCompanions = 0;
	for (int32 Index = 0; Index < Squads.Num(); ++Index)
	{
		const FFPSSquadRoster& Squad = Squads[Index];
		if (Squad.Members.Num() >= Structure.SquadSize)
		{
			continue;
		}

		int32 NumCompanions = 0;
		for (const int32 MemberId : Squad.Members)
		{
			NumCompanions += Companions.Contains(MemberId) ? 1 : 0;
		}
		if (Best == INDEX_NONE || NumCompanions > BestCompanions)
		{
			Best = Index;
			BestCompanions = NumCompanions;
		}
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}

	FFPSSquadRoster& Squad = Squads[Best];
	Squad.Members.Add(PlayerId);
	if (Squad.LeaderId == INDEX_NONE)
	{
		Squad.LeaderId = PlayerId;
	}
	OutSquadIndex = Best;
	return true;
}

void FFPSTeamRoster::RemoveFromSquad(int32 SquadIndex, int32 PlayerId)
{
	FFPSSquadRoster& Squad = Squads[SquadIndex];
	Squad.Members.Remove(PlayerId);
	if (Squad.LeaderId == PlayerId)
	{
		Squad.LeaderId = Squad.Members.Num() > 0 ? Squad.Members[0] : INDEX_NONE;
	}
}

bool FFPSTeamRoster::RemovePlayer(int32 PlayerId)
{
	const int32 SquadIndex = FindSquadOf(PlayerId);
	if (SquadIndex == INDEX_NONE)
	{
		return false;
	}

	RemoveFromSquad(SquadIndex, PlayerId);
	for (int32& PlatoonLeaderId : PlatoonLeaderIds)
	{
		if (PlatoonLeaderId == PlayerId)
		{
			PlatoonLeaderId = INDEX_NONE;
		}
	}
	if (CompanyLeaderId == PlayerId)
	{
		CompanyLeaderId = INDEX_NONE;
	}
	return true;
}

bool FFPSTeamRoster::MovePlayer(int32 PlayerId, int32 NewSquadIndex)
{
	const int32 OldSquadIndex = FindSquadOf(PlayerId);
	if (OldSquadIndex == INDEX_NONE || !Squads.IsValidIndex(NewSquadIndex))
	{
		return false;
	}
	if (OldSquadIndex == NewSquadIndex)
	{
		return true;
	}

	FFPSSquadRoster& NewSquad = Squads[NewSquadIndex];
	if (NewSquad.Members.Num() >= Structure.SquadSize)
	{
		return false;
	}

	RemoveFromSquad(OldSquadIndex, PlayerId);

	// A platoon leader who leaves the platoon gives up the post.
	const int32 OldPlatoon = Structure.GetPlatoonOfSquad(OldSquadIndex);
	if (OldPlatoon != Structure.GetPlatoonOfSquad(NewSquadIndex) && PlatoonLeaderIds[OldPlatoon] == PlayerId)
	{
		PlatoonLeaderIds[OldPlatoon] = INDEX_NONE;
	}

	NewSquad.Members.Add(PlayerId);
	if (NewSquad.LeaderId == INDEX_NONE)
	{
		NewSquad.LeaderId = PlayerId;
	}
	return true;
}

bool FFPSTeamRoster::SetSquadLeader(int32 SquadIndex, int32 PlayerId)
{
	if (!Squads.IsValidIndex(SquadIndex) || !Squads[SquadIndex].Members.Contains(PlayerId))
	{
		return false;
	}
	Squads[SquadIndex].LeaderId = PlayerId;
	return true;
}

bool FFPSTeamRoster::SetPlatoonLeader(int32 PlatoonIndex, int32 PlayerId)
{
	if (!PlatoonLeaderIds.IsValidIndex(PlatoonIndex))
	{
		return false;
	}
	if (PlayerId != INDEX_NONE)
	{
		const int32 SquadIndex = FindSquadOf(PlayerId);
		if (SquadIndex == INDEX_NONE || Structure.GetPlatoonOfSquad(SquadIndex) != PlatoonIndex)
		{
			return false;
		}
	}
	PlatoonLeaderIds[PlatoonIndex] = PlayerId;
	return true;
}

bool FFPSTeamRoster::SetCompanyLeader(int32 PlayerId)
{
	// A team with no company post cannot be given a commander.
	if (PlayerId != INDEX_NONE && (FindSquadOf(PlayerId) == INDEX_NONE || Structure.GetHighestTier() != EFPSCommandTier::Company))
	{
		return false;
	}
	CompanyLeaderId = PlayerId;
	return true;
}

bool FFPSTeamRoster::HoldsPost(int32 PlayerId, EFPSCommandTier Tier) const
{
	if (PlayerId == INDEX_NONE)
	{
		return false;
	}

	switch (Tier)
	{
	case EFPSCommandTier::Squad:
		return Squads.ContainsByPredicate([PlayerId](const FFPSSquadRoster& Squad) { return Squad.LeaderId == PlayerId; });
	case EFPSCommandTier::Platoon:
		return PlatoonLeaderIds.Contains(PlayerId);
	case EFPSCommandTier::Company:
		return CompanyLeaderId == PlayerId;
	default:
		return false;
	}
}

bool FFPSTeamRoster::HasAuthorityAt(int32 PlayerId, EFPSCommandTier Tier) const
{
	if (Tier == EFPSCommandTier::None)
	{
		return false;
	}
	if (HoldsPost(PlayerId, Tier))
	{
		return true;
	}
	// The commander's abilities are never passed down; without a commander nobody has them.
	if (Structure.bTopLeaderInheritsHigherTiers && Tier != EFPSCommandTier::Company)
	{
		const EFPSCommandTier Top = Structure.GetHighestTier();
		return Tier > Top && HoldsPost(PlayerId, Top);
	}
	return false;
}

bool FFPSTeamRoster::FillVacantPosts()
{
	bool bChanged = false;
	for (int32 Platoon = 0; Platoon < PlatoonLeaderIds.Num(); ++Platoon)
	{
		if (PlatoonLeaderIds[Platoon] != INDEX_NONE)
		{
			continue;
		}
		for (int32 Squad = Platoon * Structure.SquadsPerPlatoon; Squad < (Platoon + 1) * Structure.SquadsPerPlatoon && Squads.IsValidIndex(Squad); ++Squad)
		{
			if (Squads[Squad].LeaderId != INDEX_NONE)
			{
				PlatoonLeaderIds[Platoon] = Squads[Squad].LeaderId;
				bChanged = true;
				break;
			}
		}
	}

	if (CompanyLeaderId == INDEX_NONE && Structure.GetHighestTier() == EFPSCommandTier::Company)
	{
		for (const int32 PlatoonLeaderId : PlatoonLeaderIds)
		{
			if (PlatoonLeaderId != INDEX_NONE)
			{
				CompanyLeaderId = PlatoonLeaderId;
				bChanged = true;
				break;
			}
		}
	}
	return bChanged;
}
