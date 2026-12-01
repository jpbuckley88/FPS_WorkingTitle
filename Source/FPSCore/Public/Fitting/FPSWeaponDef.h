#pragma once

#include "CoreMinimal.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSWeaponDef.generated.h"

/** A hitscan weapon module. */
UCLASS(BlueprintType)
class FPSCORE_API UFPSWeaponDef : public UFPSModuleDef
{
	GENERATED_BODY()

public:
	UFPSWeaponDef();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	float Damage = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 1))
	float RoundsPerMinute = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "cm"))
	float Range = 20000.f;

	/** Half-angle of the cone shots scatter in. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "deg"))
	float SpreadDegrees = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 1))
	int32 MagazineSize = 30;

	/** Spare rounds carried besides the loaded magazine. Refilled by ammo kits and supply drops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	int32 MaxReserveAmmo = 120;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "s"))
	float ReloadSeconds = 2.f;

	/** Keeps firing while the trigger is held. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	bool bAutomatic = true;

	float GetFireInterval() const { return 60.f / FMath::Max(1.f, RoundsPerMinute); }
};
