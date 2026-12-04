#pragma once

#include "CoreMinimal.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Fitting/FPSGrenadeDef.h"
#include "Fitting/FPSWeaponDef.h"
#include "FPSStarterFitting.generated.h"

/**
 * The free starter gear, defined in code so the game is playable with no content.
 * The class default objects (and their default subobjects) are used as the definitions,
 * which gives them stable names for replication. Placeholder numbers; replace with
 * authored data assets once there is a balance pass.
 */
UCLASS(NotBlueprintable)
class FPSCORE_API UFPSStarterFrameDef : public UFPSFrameDef
{
	GENERATED_BODY()

public:
	UFPSStarterFrameDef();
};

UCLASS(NotBlueprintable)
class FPSCORE_API UFPSStarterRifleDef : public UFPSWeaponDef
{
	GENERATED_BODY()

public:
	UFPSStarterRifleDef();
};

/** The starter equipment. */
UCLASS(NotBlueprintable)
class FPSCORE_API UFPSStarterEquipment : public UObject
{
	GENERATED_BODY()

public:
	UFPSStarterEquipment();

	UPROPERTY()
	TObjectPtr<UFPSEquipmentDef> RepairTool;

	UPROPERTY()
	TObjectPtr<UFPSEquipmentDef> AmmoKit;

	UPROPERTY()
	TObjectPtr<UFPSEquipmentDef> RepairKit;

	UPROPERTY()
	TObjectPtr<UFPSEquipmentDef> SpawnBeacon;

	UPROPERTY()
	TObjectPtr<UFPSEquipmentDef> Scanner;

	/** The grenade every starter fitting carries. */
	UPROPERTY()
	TObjectPtr<UFPSGrenadeDef> FragGrenade;
};
