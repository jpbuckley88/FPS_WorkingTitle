#pragma once

#include "CoreMinimal.h"
#include "Fitting/FPSWeaponDef.h"
#include "FPSStarterFitting.generated.h"

/**
 * The free starter fitting, defined in code so the game is playable with no content.
 * The class default objects are used as the definitions (see UFPSFittingLibrary::GetStarterFitting).
 * Placeholder numbers; replace with authored data assets once there is a balance pass.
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
