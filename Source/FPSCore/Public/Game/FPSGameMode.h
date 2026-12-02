#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "Fitting/FPSFittingTypes.h"
#include "Game/FPSMatchMode.h"
#include "FPSGameMode.generated.h"

class AFPSPlayerState;
class AFPSObjective;
class UFPSCommandAbilityDef;
class UFPSFactionDef;

/**
 * Base game mode: builds the teams and their chain of command for the match size, lets
 * joining players choose a side and deploy, and runs the death/respawn loop. A player pays
 * for their fitting in marks as they deploy and loses it when they die, which also costs
 * their team one reserve; a team with no reserves loses. Kills, captures and finishing the
 * match pay marks (FFPSEconomy).
 *
 * The match size decides the mode (FFPSMatchModes::ForTeamSize): 16 a side is team deathmatch,
 * 32 king of the hill, 64 domination. In the two control-point modes a team also wins by
 * reaching the score limit. Attack/defend is not tied to a size and is only played on request.
 *
 * Travel URL options: ?TeamSize=16|32|64, ?Mode=TDM|KOTH|Domination|AttackDefend (overrides the
 * mode for the size), ?MaxTier=N (gear-tier cap for the bracket, 0 = none), ?Attackers=N (which
 * team attacks in an attack/defend match), ?AutoDeploy=1 (no menus).
 */
UCLASS()
class FPSCORE_API AFPSGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AFPSGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;

	/** Called by a pawn when it dies. Killer may be null (world damage) or the victim (suicide). */
	virtual void NotifyKilled(AController* Killer, AController* Victim);

	/** Called by an objective when it changes hands. */
	virtual void NotifyObjectiveCaptured(AFPSObjective* Objective);

	/** Lets every dead player on the team deploy immediately (and does it for them when auto-deploying). */
	void RespawnTeamNow(uint8 TeamId);

	/**
	 * A player's request to join a team (choose a faction), or to switch to another.
	 * AFPSPlayerState::NoTeam asks for auto-assignment. Refused if it breaks the balance rule
	 * or the player switched too recently. Switching while alive costs a death.
	 */
	bool RequestJoinTeam(APlayerController* Player, uint8 TeamId);

	/**
	 * A player's request to spawn at a spawn point they chose (a rally point or beacon), or at
	 * base if SpawnPoint is null. Refused if they are still waiting to respawn or may not use it.
	 */
	bool RequestDeploy(APlayerController* Player, AActor* SpawnPoint);

	/**
	 * Sets the fitting a player brings into the match. Rejected if the fitting is invalid, above
	 * this match's gear-tier cap, or costs more marks than the player has. Takes effect on the
	 * player's next spawn, which is when it is paid for.
	 */
	UFUNCTION(BlueprintCallable, Category = "Fitting")
	EFPSFittingError EquipLoadout(AFPSPlayerState* Player, const FFPSFitting& Fitting);

protected:
	/**
	 * Finds a forward spawn for the player: their squad's rally point, then their own spawn
	 * beacon, then a squad mate's. Returns false if they should spawn at base. Used when
	 * auto-deploying; otherwise the player chooses on the deploy screen.
	 */
	bool FindForwardSpawn(const AController* Player, FTransform& OutTransform) const;

	/** Records the winner and ends the match. */
	void FinishMatch(uint8 WinningTeamId);

	/** Puts the player on the team auto-assignment picks for them. Returns false if every team is full. */
	bool AssignToTeam(AFPSPlayerState* Player);

	/**
	 * Tells the back end what the player has earned and spent since it was last told. Does
	 * nothing with no back end, or for a player who has not shown the server an account.
	 */
	void ReportWallet(AFPSPlayerState* Player);

	/** ReportWallet for everyone: every few seconds, and when the match or the map ends. */
	void ReportWallets();

	FTimerHandle WalletReportTimer;

	/** Seconds between reports of what players have earned and spent to the back end. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1, Units = "s"))
	float WalletReportInterval = 10.f;

	/** Switches the map's objectives on or off to suit the mode. */
	void SetUpObjectives();

	/** Once a second: a point to each team for every objective scoring for it, then the win check. */
	void AwardScore();

	/** Chosen in InitGame from the match size or the ?Mode= option. */
	EFPSMatchMode MatchMode = EFPSMatchMode::TeamDeathmatch;

	FTimerHandle ScoreTimer;

	/** Players per side. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 1, ClampMax = 64))
	int32 TeamSize = 16;

	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 2))
	int32 NumTeams = 2;

	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 1))
	int32 SquadSize = 8;

	/** Attack/defend only: this team attacks, the rest defend, and some abilities belong to one side only. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 0))
	int32 AttackingTeamId = 0;

	/** King of the hill: seconds a team must hold the hill in total to win. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1))
	int32 KingOfTheHillScoreLimit = 240;

	/** Domination: points to win. Each control point is worth one a second to its owner. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1))
	int32 DominationScoreLimit = 600;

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

	/**
	 * Skips the menus: players are put on the smallest team, respawn after RespawnDelay and
	 * spawn at the best forward spawn. For quick tests and anything with no screen.
	 */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Match")
	bool bAutoDeploy = false;

	/** A player may not join a team that would then be this many ahead of the smallest. 0 = no limit. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 0))
	int32 MaxTeamImbalance = 2;

	/** Time a player must wait between changes of faction. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams", meta = (ClampMin = 0, Units = "s"))
	float TeamSwitchCooldown = 30.f;

	/** The faction of each team, in team order, repeating if there are more teams. Empty = the built-in defaults. */
	UPROPERTY(EditDefaultsOnly, Category = "Teams")
	TArray<TObjectPtr<UFPSFactionDef>> Factions;
};
