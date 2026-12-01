#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "FPSGameState.generated.h"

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

private:
	UPROPERTY(Replicated)
	TArray<TObjectPtr<AFPSTeamState>> Teams;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<UFPSCommandAbilityDef>> CommandAbilities;

	UPROPERTY(Replicated)
	uint8 WinningTeamId = 255;
};
