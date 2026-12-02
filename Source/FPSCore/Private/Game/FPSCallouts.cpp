#include "Game/FPSCallouts.h"
#include "GameFramework/Actor.h"

FVector FFPSCallout::GetCurrentLocation() const
{
	const AActor* Actor = Target.Get();
	return Actor ? Actor->GetActorLocation() : FVector(Location);
}

double FFPSCalloutRules::GetLifetime(EFPSCalloutType Type)
{
	return Type == EFPSCalloutType::Enemy ? EnemyLifetime : LocationLifetime;
}

bool FFPSCalloutRules::IsValidType(EFPSCalloutType Type)
{
	return static_cast<uint8>(Type) <= static_cast<uint8>(EFPSCalloutType::NeedRepair);
}

bool FFPSCalloutRules::IsRequest(EFPSCalloutType Type)
{
	return Type == EFPSCalloutType::NeedAmmo || Type == EFPSCalloutType::NeedRepair;
}

FText FFPSCalloutRules::GetDisplayName(EFPSCalloutType Type)
{
	switch (Type)
	{
	case EFPSCalloutType::Enemy: return INVTEXT("Enemy");
	case EFPSCalloutType::Attack: return INVTEXT("Attack");
	case EFPSCalloutType::Defend: return INVTEXT("Defend");
	case EFPSCalloutType::NeedAmmo: return INVTEXT("Need ammo");
	case EFPSCalloutType::NeedRepair: return INVTEXT("Need repairs");
	default: return INVTEXT("Here");
	}
}

TConstArrayView<EFPSCalloutType> FFPSCalloutWheel::GetOptions()
{
	static const EFPSCalloutType Options[] =
	{
		EFPSCalloutType::Location,
		EFPSCalloutType::Enemy,
		EFPSCalloutType::Attack,
		EFPSCalloutType::NeedRepair,
		EFPSCalloutType::NeedAmmo,
		EFPSCalloutType::Defend,
	};
	return Options;
}

FVector2D FFPSCalloutWheel::MoveCursor(const FVector2D& Cursor, const FVector2D& Delta)
{
	return (Cursor + Delta).GetClampedToMaxSize(CursorRadius);
}

int32 FFPSCalloutWheel::GetSelection(const FVector2D& Cursor)
{
	if (Cursor.SizeSquared() < FMath::Square(DeadZone))
	{
		return INDEX_NONE;
	}
	// Degrees clockwise from straight up; each option owns the slice centred on it.
	const int32 Num = GetOptions().Num();
	const double Slice = 360.0 / Num;
	const double Degrees = FMath::RadiansToDegrees(FMath::Atan2(Cursor.X, -Cursor.Y));
	return FMath::FloorToInt32(FMath::Fmod(Degrees + 360.0 + Slice * 0.5, 360.0) / Slice) % Num;
}

FVector2D FFPSCalloutWheel::GetDirection(int32 Index)
{
	const double Radians = FMath::DegreesToRadians(Index * 360.0 / GetOptions().Num());
	return FVector2D(FMath::Sin(Radians), -FMath::Cos(Radians));
}

bool FFPSCalloutRules::CanCallOut(double Now, double LastCalloutTime)
{
	return Now - LastCalloutTime >= MinInterval;
}

bool FFPSCalloutRules::IsSeenBy(EFPSCalloutType Type, bool bSameTeam, bool bSameSquad)
{
	return bSameTeam && (Type == EFPSCalloutType::Enemy || bSameSquad);
}

bool FFPSCalloutRules::IsInAimCone(const FVector& Eye, const FVector& Aim, const FVector& Point, double& OutDegrees)
{
	const FVector To = Point - Eye;
	const double Distance = To.Size();
	if (Distance < UE_KINDA_SMALL_NUMBER || Distance > MaxRange)
	{
		return false;
	}
	OutDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Aim, To / Distance), -1.0, 1.0)));
	return OutDegrees <= AimConeDegrees;
}

void FFPSCalloutBoard::Add(const FFPSCallout& Callout, double Now)
{
	// A mark on a target replaces that target's mark, whoever made it. Anything else replaces
	// the same player's last one, with enemy markers kept apart from the rest.
	const bool bEnemy = Callout.Type == EFPSCalloutType::Enemy;
	const bool bTracks = bEnemy && Callout.Target.IsValid();
	Entries.RemoveAll([&Callout, bEnemy, bTracks](const FFPSCallout& Entry)
	{
		if (bTracks || Entry.bTracksTarget)
		{
			return bTracks && Entry.bTracksTarget && Entry.Target == Callout.Target;
		}
		return Entry.AuthorId == Callout.AuthorId && (Entry.Type == EFPSCalloutType::Enemy) == bEnemy;
	});

	FFPSCallout& Added = Entries.Add_GetRef(Callout);
	Added.Time = Now;
	Added.bTracksTarget = bTracks;
}

void FFPSCalloutBoard::Prune(double Now)
{
	Entries.RemoveAll([Now](const FFPSCallout& Entry)
	{
		return Now - Entry.Time > FFPSCalloutRules::GetLifetime(Entry.Type) || (Entry.bTracksTarget && !Entry.Target.IsValid());
	});
}
