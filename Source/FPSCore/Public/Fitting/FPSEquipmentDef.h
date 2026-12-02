#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSEquipmentDef.generated.h"

class AFPSDeployable;

/**
 * Something carried in an equipment slot: either a deployable the player places in the
 * world, or a hand tool that repairs friendly structures while held. Grenades have a slot
 * and a definition of their own (UFPSGrenadeDef).
 */
UCLASS(BlueprintType)
class FPSCORE_API UFPSEquipmentDef : public UFPSModuleDef
{
	GENERATED_BODY()

public:
	UFPSEquipmentDef();

	/** Placed in the world when used. Leave empty for a hand tool. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment")
	TSubclassOf<AFPSDeployable> DeployableClass;

	/** How many the player carries each life. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = 1))
	int32 Charges = 2;

	/** How many one player may have in the world at once. Placing another removes the oldest. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = 1))
	int32 MaxActive = 1;

	/** Structure integrity restored per second while held. Above zero makes this a repair tool. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = 0))
	float StructureRepairRate = 0.f;

	bool IsRepairTool() const { return StructureRepairRate > 0.f; }
};
