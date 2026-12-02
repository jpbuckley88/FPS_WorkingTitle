#pragma once

#include "CoreMinimal.h"

/** Builds and checks the travel URLs the main menu uses. Pure, so it is unit tested directly. */
struct FPSCORE_API FFPSTravel
{
	/** The map a hosted match of this size is played on, until there is a map list to choose from. */
	static const TCHAR* GetMatchMap(int32 TeamSize);

	/** URL that starts a listen server on the map for the given team size. */
	static FString BuildHostURL(const FString& Map, int32 TeamSize);

	/**
	 * Tidies what the player typed as a server address ("host" or "host:port") into a travel
	 * URL. False if it is empty or holds anything that could smuggle in a map or URL options.
	 */
	static bool ParseJoinAddress(const FString& Input, FString& OutURL);
};
