#include "Game/FPSSpawnLibrary.h"
#include "Command/FPSCommandEffect.h"
#include "Deployable/FPSDeployable.h"
#include "Game/FPSPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"

bool FFPSSpawnLibrary::GetSpawnPointInfo(const AActor* Actor, FFPSSpawnPointInfo& OutInfo)
{
	if (const AFPSRallyPoint* Rally = Cast<AFPSRallyPoint>(Actor))
	{
		OutInfo.Kind = EFPSSpawnKind::RallyPoint;
		OutInfo.TeamId = Rally->GetTeamId();
		OutInfo.SquadIndex = Rally->GetSquadIndex();
		OutInfo.OwnerPlayerId = INDEX_NONE;
		return true;
	}
	if (const AFPSSpawnBeacon* Beacon = Cast<AFPSSpawnBeacon>(Actor))
	{
		const AFPSPlayerState* BeaconOwner = Beacon->GetOwningPlayer();
		OutInfo.Kind = EFPSSpawnKind::Beacon;
		OutInfo.TeamId = Beacon->GetTeamId();
		OutInfo.SquadIndex = BeaconOwner ? BeaconOwner->GetSquadIndex() : INDEX_NONE;
		OutInfo.OwnerPlayerId = BeaconOwner ? BeaconOwner->GetPlayerId() : INDEX_NONE;
		return true;
	}
	return false;
}

bool FFPSSpawnLibrary::CanPlayerUse(const AFPSPlayerState* Player, const AActor* SpawnPoint)
{
	if (!Player)
	{
		return false;
	}
	FFPSSpawnPointInfo Info;
	if (SpawnPoint && (!IsValid(SpawnPoint) || !GetSpawnPointInfo(SpawnPoint, Info)))
	{
		return false;
	}
	return FFPSSpawnRules::CanUse(Info, Player->GetTeamId(), Player->GetSquadIndex(), Player->GetPlayerId());
}

void FFPSSpawnLibrary::GetEligibleSpawns(const UWorld* World, const AFPSPlayerState* Player, TArray<AActor*>& OutSpawns)
{
	OutSpawns.Reset();
	if (!World || !Player)
	{
		return;
	}
	for (TActorIterator<AFPSRallyPoint> It(World); It; ++It)
	{
		if (CanPlayerUse(Player, *It))
		{
			OutSpawns.Add(*It);
		}
	}
	for (TActorIterator<AFPSSpawnBeacon> It(World); It; ++It)
	{
		if (CanPlayerUse(Player, *It))
		{
			OutSpawns.Add(*It);
		}
	}
}

FText FFPSSpawnLibrary::DescribeSpawn(const AActor* SpawnPoint)
{
	if (Cast<AFPSRallyPoint>(SpawnPoint))
	{
		return INVTEXT("Squad rally point");
	}
	if (const AFPSSpawnBeacon* Beacon = Cast<AFPSSpawnBeacon>(SpawnPoint))
	{
		const AFPSPlayerState* BeaconOwner = Beacon->GetOwningPlayer();
		return BeaconOwner
			? FText::Format(INVTEXT("Spawn beacon ({0})"), FText::FromString(BeaconOwner->GetPlayerName()))
			: INVTEXT("Spawn beacon");
	}
	return INVTEXT("Base");
}
