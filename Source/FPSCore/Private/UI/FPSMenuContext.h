#pragma once

#include "CoreMinimal.h"
#include "UI/FPSMenuSubsystem.h"

class AFPSGameState;
class AFPSPlayerController;
class AFPSPlayerState;
class AFPSTeamState;

/**
 * What a screen needs to reach the game: handed to each screen and copied into its lambdas.
 * Every accessor may return null (the menus outlive map changes by a frame or two).
 */
struct FFPSMenuContext
{
	TWeakObjectPtr<UFPSMenuSubsystem> Menu;

	AFPSPlayerController* GetController() const;
	AFPSPlayerState* GetPlayerState() const;
	AFPSGameState* GetGameState() const;

	/** The local player's team. */
	AFPSTeamState* GetTeam() const;

	float GetServerTime() const;
};
