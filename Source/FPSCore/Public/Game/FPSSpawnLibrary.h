#pragma once

#include "CoreMinimal.h"
#include "Game/FPSMatchRules.h"

class AActor;
class AFPSPlayerState;
class UWorld;

/**
 * Reads spawn points out of the world for FFPSSpawnRules. Used by the server to validate a
 * deploy request and by the deploy screen to list the choices. A null actor always means base.
 */
struct FPSCORE_API FFPSSpawnLibrary
{
	/** False if the actor is not a spawn point. */
	static bool GetSpawnPointInfo(const AActor* Actor, FFPSSpawnPointInfo& OutInfo);

	/** True if the player may deploy at the actor (null = base). */
	static bool CanPlayerUse(const AFPSPlayerState* Player, const AActor* SpawnPoint);

	/** Forward spawn points the player may use, rally points first. Base is not included. */
	static void GetEligibleSpawns(const UWorld* World, const AFPSPlayerState* Player, TArray<AActor*>& OutSpawns);

	static FText DescribeSpawn(const AActor* SpawnPoint);
};
