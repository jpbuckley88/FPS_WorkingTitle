#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Clan/FPSClan.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSPlayerState.generated.h"

class AFPSDeployable;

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

	/** The player's clan, as everyone in the match sees it. Unset if they have none. */
	const FFPSClanBadge& GetClan() const { return Clan; }

	/** True if both are in the same clan. A player is not their own clan mate. */
	bool IsClanMateOf(const AFPSPlayerState* Other) const;

	/** The player's name with their clan tag before it: "[TAG] Name". */
	FString GetTaggedName() const;

	/** Server only. The clan the back end says the player is in. */
	void SetClan(const FFPSClanBadge& InClan);

	/** Server only. The player's account on the back end, or 0 if they have not shown the server one. */
	int64 GetAccountId() const { return AccountId; }
	void SetAccountId(int64 InAccountId);

	/**
	 * Server only. What the player has earned (or, if negative, spent) since the back end was
	 * last told, which this counts as telling it. 0 until their balance has been loaded.
	 */
	int32 TakeUnreportedMarks();

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetKills() const { return Kills; }

	UFUNCTION(BlueprintPure, Category = "Score")
	int32 GetDeaths() const { return Deaths; }

	UFUNCTION(BlueprintPure, Category = "Fitting")
	const FFPSLoadout& GetLoadout() const { return Loadout; }

	/** The player's marks. Replicated to the player only. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	int32 GetMarks() const { return Marks; }

	/** True once the server has the player's saved balance; until then the balance is only what this match has paid. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	bool IsWalletLoaded() const { return bWalletLoaded; }

	/** Server only. Adds the balance the player brought to anything already earned. Only the first call counts. */
	void LoadWallet(int32 SavedBalance);

	/** Server only. A negative amount is a charge; the balance stops at zero. */
	void AddMarks(int32 Amount);

	/**
	 * Server only, as the player deploys. Charges the price of the chosen fitting; a player who
	 * cannot pay is put back on their starter.
	 */
	void PayForDeploy();

	/** Server only. Gives back what the fitting being worn cost, for a player who outlived the match. */
	void RefundDeployedFitting();

	/** The fitting the player spawns in: the one they chose, otherwise the free starter. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	FFPSFitting GetActiveFitting() const;

	/** Which free starter fitting the player spawns in when they have chosen no other. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	int32 GetStarterIndex() const { return StarterIndex; }

	/** Name of the fitting the player will spawn in next. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	FText GetActiveFittingName() const;

	/** Server only. Picks a starter fitting; takes effect on the next spawn. */
	void SetStarterIndex(int32 Index);

	/** Server time from which the player may deploy. In the past when they are free to. */
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetNextDeployServerTime() const { return NextDeployServerTime; }

	/** Server time from which the player may change faction again. */
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetNextTeamSwitchServerTime() const { return NextTeamSwitchServerTime; }

	/** Server only. */
	void SetNextDeployServerTime(float Time);
	void SetNextTeamSwitchServerTime(float Time);

	/** Server only. Tracks a deployable this player placed and removes their oldest of that kind beyond MaxActive. */
	void RegisterDeployable(AFPSDeployable* Deployable, int32 MaxActive);

	/** Server only. Removes everything this player has placed. */
	void DestroyDeployables();

	/** Server only. Called by the team state, which owns the roster. */
	void SetAssignment(uint8 InTeamId, int32 InSquadIndex);

	/** Server only. The game mode validates the fitting before calling this. */
	void SetLoadout(const FFPSLoadout& InLoadout);

	/** Server only. Counts the death; the fitting that was worn is lost, and one the player can no longer pay for is dropped. */
	void RecordDeath();
	void RecordKill();

private:
	UPROPERTY(Replicated)
	uint8 TeamId = NoTeam;

	UPROPERTY(Replicated)
	int32 SquadIndex = INDEX_NONE;

	UPROPERTY(Replicated)
	FFPSClanBadge Clan;

	/** Server only. */
	int64 AccountId = 0;

	/** The balance as the back end has it. Server only. */
	int32 ReportedMarks = 0;

	UPROPERTY(Replicated)
	int32 Kills = 0;

	UPROPERTY(Replicated)
	int32 Deaths = 0;

	UPROPERTY(Replicated)
	FFPSLoadout Loadout;

	UPROPERTY(Replicated)
	int32 StarterIndex = 0;

	UPROPERTY(Replicated)
	float NextDeployServerTime = 0.f;

	UPROPERTY(Replicated)
	float NextTeamSwitchServerTime = 0.f;

	UPROPERTY(Replicated)
	int32 Marks = 0;

	UPROPERTY(Replicated)
	bool bWalletLoaded = false;

	/** What the fitting being worn cost. Zero when dead or on a free fitting. Server only. */
	int32 DeployedValue = 0;

	/** Back to the starter if the chosen fitting costs more than the player has. */
	void DropUnaffordableLoadout();

	/** Oldest first. Server only. */
	TArray<TWeakObjectPtr<AFPSDeployable>> Deployables;
};
