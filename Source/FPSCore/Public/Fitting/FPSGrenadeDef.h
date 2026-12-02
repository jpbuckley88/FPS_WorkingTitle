#pragma once

#include "CoreMinimal.h"
#include "Combat/FPSExplosion.h"
#include "Combat/FPSGrenadeRules.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSGrenadeDef.generated.h"

/**
 * What goes in the grenade slot. Holding the grenade key primes one and starts its fuse;
 * letting go throws it with whatever fuse is left.
 */
UCLASS(BlueprintType)
class FPSCORE_API UFPSGrenadeDef : public UFPSModuleDef
{
	GENERATED_BODY()

public:
	UFPSGrenadeDef();

	/** How many the player carries each life. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 1))
	int32 Count = 2;

	/** From priming to the explosion, wherever the grenade is by then. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0.5, Units = "s"))
	float FuseSeconds = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade")
	FFPSExplosionSpec Explosion;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade")
	FFPSGrenadeFlight Flight;
};
