#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSGameMode.generated.h"

class AFPSPlayerState;
class AFPSObjective;
class UFPSCommandAbilityDef;

/**
 * Base game mode: builds the teams and their chain of command for the match size, assigns
 * joining players, and runs the death/respawn loop. Each death costs the victim a copy of
 * their fitting and their team one reserve; a team with no reserves loses. In an attack/defend
 * match the attackers also win by capturing every AFPSObjective on the map.
 *
 * Travel URL options: ?TeamSize=16|32|64, ?MaxTier=N (gear-tier cap for the bracket, 0 = none),
 * ?Attackers=N (which team attacks in an attack/defend match).
 */
UCLASS()
class FPSCORE_API AFPSGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AFPSGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Called by a pawn when it dies. Killer may be null (world damage) or the victim (suicide). */
	virtual void NotifyKilled(AController* Killer, AController* Victim);

	/** Called by an objective when the attackers capture it. */
	virtual void NotifyObjectiveCaptured(AFPSObjective* Objective);

	/** Respawns every dead player on the team immediately. */
	void RespawnTeamNow(uint8 TeamId);

	/**
	 * Sets the fitting a player brings into the match. Rejected if the fitting is invalid or
	 * above this match's gear-tier cap. Takes effect on the player's next spawn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Fitting")
	EFPSFittingError EquipLoadout(AFPSPlayerState* Player, const FFPSFitting& Fitting, int32 Copies);

protected:
	/**
	 * Finds a forward spawn for the player: their squad's rally point, then their own spawn
	 * beacon, then a squad mate's. Returns false if they should spawn at base. This stands in
	 * for a spawn-selection screen.
	 */
	bool FindForwardSpawn(const AController* Player, FTransform& OutTransform) const;

	/** Records the winner and ends the match. */
	void FinishMatch(uint8 WinningTeamId);

	/** Puts the player on the team with the fewest players. Returns false if every team is full. */
	bool AssignToTeam(AFPSPlayerState* Player);

	/** Players per side. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 1, ClampMax = 64))
	int32 TeamSize = 16;

	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 2))
	int32 NumTeams = 2;

	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 1))
	int32 SquadSize = 8;

	/** Attack/defend match: one team attacks, the rest defend, and some abilities belong to one side only. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams")
	bool bAttackDefend = true;

	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (EditCondition = "bAttackDefend", ClampMin = 0))
	int32 AttackingTeamId = 0;

	/** Each team starts with TeamSize x this many reserves, so match length is similar at every size. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1))
	int32 ReservesPerPlayer = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 0, Units = "s"))
	float RespawnDelay = 5.f;

	/** Command abilities available in this match. Empty = the built-in defaults. */
	UPROPERTY(EditDefaultsOnly, Category = "Command")
	TArray<TObjectPtr<UFPSCommandAbilityDef>> CommandAbilities;

	/** Highest gear tier allowed in this match. 0 = no cap. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 0))
	int32 MaxGearTier = 0;
};
