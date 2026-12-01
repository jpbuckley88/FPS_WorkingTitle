#include "Game/FPSMatchMode.h"

EFPSMatchMode FFPSMatchModes::ForTeamSize(int32 TeamSize)
{
	return TeamSize <= 16 ? EFPSMatchMode::TeamDeathmatch
		: TeamSize <= 32 ? EFPSMatchMode::KingOfTheHill
		: EFPSMatchMode::Domination;
}

FText FFPSMatchModes::GetDisplayName(EFPSMatchMode Mode)
{
	switch (Mode)
	{
	case EFPSMatchMode::TeamDeathmatch: return INVTEXT("Team Deathmatch");
	case EFPSMatchMode::KingOfTheHill: return INVTEXT("King of the Hill");
	case EFPSMatchMode::Domination: return INVTEXT("Domination");
	case EFPSMatchMode::AttackDefend: return INVTEXT("Attack / Defend");
	}
	return FText::GetEmpty();
}

bool FFPSMatchModes::Parse(const FString& Text, EFPSMatchMode& OutMode)
{
	static const TPair<const TCHAR*, EFPSMatchMode> Names[] =
	{
		{ TEXT("TDM"), EFPSMatchMode::TeamDeathmatch },
		{ TEXT("TeamDeathmatch"), EFPSMatchMode::TeamDeathmatch },
		{ TEXT("KOTH"), EFPSMatchMode::KingOfTheHill },
		{ TEXT("KingOfTheHill"), EFPSMatchMode::KingOfTheHill },
		{ TEXT("Dom"), EFPSMatchMode::Domination },
		{ TEXT("Domination"), EFPSMatchMode::Domination },
		{ TEXT("AttackDefend"), EFPSMatchMode::AttackDefend },
	};
	for (const TPair<const TCHAR*, EFPSMatchMode>& Name : Names)
	{
		if (Text.Equals(Name.Key, ESearchCase::IgnoreCase))
		{
			OutMode = Name.Value;
			return true;
		}
	}
	return false;
}

bool FFPSMatchModes::UsesScore(EFPSMatchMode Mode)
{
	return Mode == EFPSMatchMode::KingOfTheHill || Mode == EFPSMatchMode::Domination;
}

bool FFPSMatchModes::UsesObjectives(EFPSMatchMode Mode)
{
	return Mode != EFPSMatchMode::TeamDeathmatch;
}

int32 FFPSMatchModes::FindScoreWinner(TConstArrayView<int32> Scores, int32 Limit)
{
	int32 Best = INDEX_NONE;
	bool bTied = false;
	for (int32 Index = 0; Index < Scores.Num(); ++Index)
	{
		if (Best == INDEX_NONE || Scores[Index] > Scores[Best])
		{
			Best = Index;
			bTied = false;
		}
		else if (Scores[Index] == Scores[Best])
		{
			bTied = true;
		}
	}
	return Best != INDEX_NONE && !bTied && Scores[Best] >= Limit ? Best : INDEX_NONE;
}

int32 FFPSMatchModes::PickHill(TConstArrayView<FVector> ObjectiveLocations)
{
	if (ObjectiveLocations.IsEmpty())
	{
		return INDEX_NONE;
	}

	FVector Centre = FVector::ZeroVector;
	for (const FVector& Location : ObjectiveLocations)
	{
		Centre += Location;
	}
	Centre /= ObjectiveLocations.Num();

	int32 Best = 0;
	for (int32 Index = 1; Index < ObjectiveLocations.Num(); ++Index)
	{
		// The margin keeps a symmetric layout from being decided by rounding.
		if (FVector::DistSquared(ObjectiveLocations[Index], Centre) < FVector::DistSquared(ObjectiveLocations[Best], Centre) - 1.)
		{
			Best = Index;
		}
	}
	return Best;
}

bool FFPSCaptureState::Advance(uint8 CapturerTeamId, int32 NumCapturers, bool bContested, float DeltaSeconds, float CaptureSeconds, int32 MaxCapturers)
{
	if (bContested || CaptureSeconds <= 0.f)
	{
		return false;
	}

	const float Step = DeltaSeconds / CaptureSeconds;
	if (CapturerTeamId == NoTeam || CapturerTeamId == OwnerTeamId)
	{
		Progress = FMath::Max(0.f, Progress - Step);
		if (Progress <= 0.f)
		{
			CapturingTeamId = NoTeam;
		}
		return false;
	}

	const float Work = Step * FMath::Clamp(NumCapturers, 1, FMath::Max(1, MaxCapturers));
	if (CapturingTeamId != CapturerTeamId && Progress > 0.f)
	{
		// Somebody else's capture has to be undone first.
		Progress = FMath::Max(0.f, Progress - Work);
		if (Progress <= 0.f)
		{
			CapturingTeamId = CapturerTeamId;
		}
		return false;
	}

	CapturingTeamId = CapturerTeamId;
	Progress += Work;
	if (Progress < 1.f)
	{
		return false;
	}
	OwnerTeamId = CapturerTeamId;
	CapturingTeamId = NoTeam;
	Progress = 0.f;
	return true;
}
