#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "Command/FPSTeamRoster.h"
#include "Command/FPSCommandCooldowns.h"
#include "FPSTeamState.generated.h"

class AFPSPlayerState;
class APlayerState;
class AController;
class UFPSCommandAbilityDef;
class UFPSFactionDef;

/** Replicated state of one team: its roster and chain of command. */
UCLASS()
class FPSCORE_API AFPSTeamState : public AInfo
{
	GENERATED_BODY()

public:
	AFPSTeamState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. */
	void InitTeam(uint8 InTeamId, const FFPSCommandStructure& Structure, EFPSTeamRole InRole, const UFPSFactionDef* InFaction);
	bool AddPlayer(AFPSPlayerState* Player);
	void RemovePlayer(AFPSPlayerState* Player);
	bool MovePlayerToSquad(AFPSPlayerState* Player, int32 SquadIndex);
	bool AppointSquadLeader(int32 SquadIndex, const APlayerState* Player);
	bool AppointPlatoonLeader(int32 PlatoonIndex, const APlayerState* Player);
	bool AppointCompanyLeader(const APlayerState* Player);

	UFUNCTION(BlueprintPure, Category = "Team")
	uint8 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintPure, Category = "Team")
	EFPSTeamRole GetRole() const { return TeamRole; }

	/** The faction this side fights as. May be null briefly on clients. */
	UFUNCTION(BlueprintPure, Category = "Team")
	const UFPSFactionDef* GetFaction() const { return Faction; }

	/** The faction's name, or "Team N" if it has none. */
	UFUNCTION(BlueprintPure, Category = "Team")
	FText GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Team")
	FLinearColor GetColour() const;

	UFUNCTION(BlueprintPure, Category = "Team")
	int32 GetNumPlayers() const { return Roster.GetNumPlayers(); }

	const FFPSTeamRoster& GetRoster() const { return Roster; }

	/** Respawns the team has left. The team loses when they run out. */
	UFUNCTION(BlueprintPure, Category = "Team")
	int32 GetReserves() const { return Reserves; }

	/** Server only. */
	void SetReserves(int32 InReserves);

	/** Server only. Spends one reserve and returns how many are left. */
	int32 ConsumeReserve();

	/** Points earned from control points, in the modes that score them. */
	UFUNCTION(BlueprintPure, Category = "Team")
	int32 GetScore() const { return Score; }

	/** Server only. */
	void AddScore(int32 Points);

	UFUNCTION(BlueprintPure, Category = "Command")
	bool HasCommandAuthority(const APlayerState* Player, EFPSCommandTier Tier) const;

	/** Rank, infrastructure and cooldown, in that order. Works on server and clients. */
	UFUNCTION(BlueprintPure, Category = "Command")
	EFPSCommandAbilityStatus GetCommandAbilityStatus(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const;

	UFUNCTION(BlueprintPure, Category = "Command")
	bool CanUseCommandAbility(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const;

	/** Seconds until the player may use the ability again; 0 when ready. */
	UFUNCTION(BlueprintPure, Category = "Command")
	float GetCommandCooldownRemaining(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const;

	/** Server only. Checks the ability is ready, spawns its effect at the target and starts the cooldown. */
	bool UseCommandAbility(AController* Leader, const UFPSCommandAbilityDef* Ability, const FVector& TargetLocation);

private:
	UPROPERTY(Replicated)
	uint8 TeamId = 0;

	UPROPERTY(Replicated)
	FFPSTeamRoster Roster;

	UPROPERTY(Replicated)
	EFPSTeamRole TeamRole = EFPSTeamRole::None;

	UPROPERTY(Replicated)
	TObjectPtr<const UFPSFactionDef> Faction;

	UPROPERTY(Replicated)
	int32 Reserves = 0;

	UPROPERTY(Replicated)
	int32 Score = 0;

	UPROPERTY(Replicated)
	FFPSCommandCooldowns Cooldowns;

	double GetServerTime() const;
};
