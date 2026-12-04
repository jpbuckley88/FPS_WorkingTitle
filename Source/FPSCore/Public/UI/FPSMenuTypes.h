#pragma once

#include "CoreMinimal.h"

/** The menu screens. */
enum class EFPSMenuScreen : uint8
{
	/** No menu: the player is playing. */
	None,
	/** The front end: host, join, quit. */
	MainMenu,
	/** Choose a faction, which is choosing a side. */
	FactionSelect,
	/** Choose a fitting and a spawn point, then deploy. */
	Deploy,
	/** Opened by the player during a match: resume, change things, leave. */
	Pause,
	/** The squads on the player's team, to see and switch. */
	Squads,
	/** Choose the fitting for the next spawn, without deploying. */
	Loadout,
	/** Build fittings from the catalogue and save them. */
	FittingEditor,
	/** Found, join or leave a clan. */
	Clan
};

/** Everything that decides which screen a player must be shown. */
struct FFPSMenuFlowState
{
	/** The game state and the player's own state have arrived. */
	bool bReady = false;
	/** The match puts players on teams and spawns them itself. */
	bool bAutoDeploy = false;
	bool bHasTeam = false;
	bool bHasPawn = false;
	bool bMatchEnded = false;
};

namespace FPSMenuFlow
{
	/**
	 * The screen the player's situation calls for: a faction if they have none, then the
	 * deploy screen until they have a pawn. Pure, so it is unit tested directly.
	 */
	FPSCORE_API EFPSMenuScreen GetRequiredScreen(const FFPSMenuFlowState& State);
}
