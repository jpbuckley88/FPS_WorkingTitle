#pragma once

#include "CoreMinimal.h"
#include "FPSVitals.generated.h"

/**
 * Two-layer health: a shield that recharges over an armour pool that does not.
 * Pure data so the damage rules can be unit tested without a world.
 */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSVitals
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float MaxShield = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float Shield = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float MaxArmor = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float Armor = 0.f;

	/** Sets both maximums and fills both pools. */
	void Reset(float InMaxShield, float InMaxArmor);

	/** Shield absorbs first; the remainder goes to armour. Returns the damage actually taken. */
	float ApplyDamage(float Amount);

	/** Returns the amount restored. Does nothing once dead. */
	float RechargeShield(float Amount);

	/** Returns the amount restored. Does nothing once dead. */
	float RestoreArmor(float Amount);

	bool IsDead() const { return Armor <= 0.f; }
	bool IsShieldFull() const { return Shield >= MaxShield; }
};
