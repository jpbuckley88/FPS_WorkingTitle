#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "FPSMenuGameMode.generated.h"

/**
 * The front end: no pawn, no HUD, just a controller that puts the main menu up. The game
 * boots into an empty engine map with this mode (see GameMapsSettings in DefaultEngine.ini),
 * so the front end needs no map of its own.
 */
UCLASS()
class FPSCORE_API AFPSMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFPSMenuGameMode();
};

UCLASS()
class FPSCORE_API AFPSMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;
};
