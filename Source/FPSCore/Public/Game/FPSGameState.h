#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "Game/FPSMatchMode.h"
#include "FPSGameState.generated.h"

class AFPSPlayerState;
class AFPSTeamState;
class UFPSCommandAbilityDef;

UCLASS()
class FPSCORE_API AFPSGameState : public AGameState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. */
	void AddTeam(AFPSTeamState* Team);

	UFUNCTION(BlueprintPure, Category = "Team")
	AFPSTeamState* GetTeam(uint8 TeamId) const;

	const TArray<TObjectPtr<AFPSTeamState>>& GetTeams() const { return Teams; }

	/** The team that won, or AFPSPlayerState::NoTeam (255) while the match is undecided. */
	UFUNCTION(BlueprintPure, Category = "Team")
	uint8 GetWinningTeamId() const { return WinningTeamId; }

	/** Server only. */
	void SetWinningTeamId(uint8 InTeamId);

	/** Server only. */
	void SetCommandAbilities(const TArray<UFPSCommandAbilityDef*>& InAbilities);

	/** Command abilities available in this match. */
	const TArray<TObjectPtr<UFPSCommandAbilityDef>>& GetCommandAbilities() const { return CommandAbilities; }

	/** Server only. */
	void SetMatchRules(int32 InMaxGearTier, bool bInAutoDeploy, int32 InMaxTeamImbalance);

	/** Server only. */
	void SetMatchMode(EFPSMatchMode InMode, int32 InScoreLimit);

	UFUNCTION(BlueprintPure, Category = "Match")
	EFPSMatchMode GetMatchMode() const { return MatchMode; }

	/** Score a team needs to win, in the modes that score control points. 0 otherwise. */
	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetScoreLimit() const { return ScoreLimit; }

	/** Highest gear tier allowed in this match. 0 = no cap. */
	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetMaxGearTier() const { return MaxGearTier; }

	/** True if players are put on a team and respawned automatically, with no menus. */
	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsAutoDeploy() const { return bAutoDeploy; }

	/**
	 * True if the player may join (or switch to) the team under the balance rules. Works on
	 * server and clients; does not include the switch cooldown.
	 */
	bool CanPlayerJoinTeam(const AFPSPlayerState* Player, uint8 TeamId) const;

	/**
	 * The team auto-assign would pick for the player, or AFPSPlayerState::NoTeam (255) if all are
	 * full: the side their clan mates are on if the balance rule allows it, otherwise the smallest.
	 */
	uint8 PickAutoTeam(const AFPSPlayerState* Player) const;

	/** How many of the player's clan mates are on the team. Works on server and clients. */
	int32 CountClanMates(const AFPSPlayerState* Player, uint8 TeamId) const;

private:
	UPROPERTY(Replicated)
	EFPSMatchMode MatchMode = EFPSMatchMode::TeamDeathmatch;

	UPROPERTY(Replicated)
	int32 ScoreLimit = 0;

	UPROPERTY(Replicated)
	int32 MaxGearTier = 0;

	UPROPERTY(Replicated)
	bool bAutoDeploy = false;

	/** 0 = no limit. */
	UPROPERTY(Replicated)
	int32 MaxTeamImbalance = 0;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<AFPSTeamState>> Teams;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<UFPSCommandAbilityDef>> CommandAbilities;

	UPROPERTY(Replicated)
	uint8 WinningTeamId = 255;
};
