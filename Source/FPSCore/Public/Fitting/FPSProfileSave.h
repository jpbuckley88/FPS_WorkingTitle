#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Economy/FPSEconomy.h"
#include "Fitting/FPSCatalog.h"
#include "FPSProfileSave.generated.h"

USTRUCT()
struct FPSCORE_API FFPSSavedFitting
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	UPROPERTY()
	FFPSFittingSpec Spec;
};

/**
 * What the game remembers about the local player between sessions: the fittings they have
 * built, their marks and the last server they joined. Kept on this machine only. The server
 * validates every fitting it is sent, but it has to take the balance on trust until there is a
 * backend to hold it (AFPSPlayerController::ServerReportWallet). Fittings are stored as
 * catalogue ids, so one that names something no longer in the catalogue is kept but cannot be
 * used.
 */
UCLASS()
class FPSCORE_API UFPSProfileSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxFittingNameLength = 24;

	/** Loads the profile from disk, or returns a new empty one. Never null. */
	static UFPSProfileSave* LoadOrCreate();

	/** Writes the profile to disk. */
	bool Save();

	/** Trimmed and cut to MaxFittingNameLength. Empty if nothing usable is left. */
	static FString CleanFittingName(const FString& Name);

	/** Names are compared ignoring case. INDEX_NONE if there is none. */
	int32 FindFitting(const FString& Name) const;

	/** Adds the fitting, or replaces the one with the same name. False if the name is empty. */
	bool SetFitting(const FString& Name, const FFPSFittingSpec& Spec);

	bool RemoveFitting(const FString& Name);

	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	TArray<FFPSSavedFitting> Fittings;

	/** The balance as of the last match. A profile saved before marks existed loads with the starting balance. */
	UPROPERTY()
	int32 Marks = FFPSEconomy::StartingBalance;

	UPROPERTY()
	FString LastJoinAddress;
};
