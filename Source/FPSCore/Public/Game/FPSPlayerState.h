#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSPlayerState.generated.h"

UCLASS()
class FPSCORE_API AFPSPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	static constexpr uint8 NoTeam = 255;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Team")
	uint8 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintPure, Category = "Team")
	int32 GetSquadIndex() const { return SquadIndex; }

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetKills() const { return Kills; }

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetDeaths() const { return Deaths; }

	UFUNCTION(BlueprintPure, Category = "Fitting")
	const FFPSLoadout& GetLoadout() const { return Loadout; }

	/** The fitting the player spawns in: their loadout while copies remain, otherwise the free starter. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	FFPSFitting GetActiveFitting() const;

	/** Server only. Called by the team state, which owns the roster. */
	void SetAssignment(uint8 InTeamId, int32 InSquadIndex);

	/** Server only. The game mode validates the fitting before calling this. */
	void SetLoadout(const FFPSLoadout& InLoadout);

	/** Server only. Counts the death and consumes one copy of the loadout fitting. */
	void RecordDeath();
	void RecordKill();

private:
	UPROPERTY(Replicated)
	uint8 TeamId = NoTeam;

	UPROPERTY(Replicated)
	int32 SquadIndex = INDEX_NONE;

	UPROPERTY(Replicated)
	int32 Kills = 0;

	UPROPERTY(Replicated)
	int32 Deaths = 0;

	UPROPERTY(Replicated)
	FFPSLoadout Loadout;
};
