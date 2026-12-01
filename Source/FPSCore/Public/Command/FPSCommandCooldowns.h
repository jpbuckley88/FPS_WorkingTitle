#pragma once

#include "CoreMinimal.h"
#include "FPSCommandCooldowns.generated.h"

class UFPSCommandAbilityDef;

USTRUCT()
struct FPSCORE_API FFPSCommandCooldown
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UFPSCommandAbilityDef> Ability;

	UPROPERTY()
	int32 PlayerId = INDEX_NONE;

	/** Server world time at which the ability is ready again. */
	UPROPERTY()
	double ReadyTime = 0.0;
};

/**
 * Command ability cooldowns for one team, tracked per leader per ability so one squad
 * leader's fire mission does not lock out another's. Pure data; times are server world seconds.
 */
USTRUCT()
struct FPSCORE_API FFPSCommandCooldowns
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FFPSCommandCooldown> Entries;

	/** Seconds until the player may use the ability again; 0 when ready. */
	double GetRemaining(const UFPSCommandAbilityDef* Ability, int32 PlayerId, double Now) const;

	/** Starts (or restarts) the cooldown and drops entries that have already expired. */
	void Start(const UFPSCommandAbilityDef* Ability, int32 PlayerId, double Now, double Duration);
};
