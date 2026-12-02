#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Engine/NetSerialization.h"
#include "Fitting/FPSCatalog.h"
#include "FPSPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UFPSCommandAbilityDef;
struct FInputActionValue;

/**
 * Owns input. The actions and default key bindings are built in code, so the game is
 * playable with no input assets; swap in authored assets when rebinding is needed.
 */
UCLASS()
class FPSCORE_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void ReceivedPlayer() override;

	/** Abilities this player has the rank and side for, in roster order. */
	void GetAvailableCommandAbilities(TArray<const UFPSCommandAbilityDef*>& OutAbilities) const;

	/** The ability the command key will use; null if the player has none. */
	const UFPSCommandAbilityDef* GetSelectedCommandAbility() const;

	virtual void PlayerTick(float DeltaTime) override;

	/** Asks to join a team (a faction), or AFPSPlayerState::NoTeam to be auto-assigned. */
	UFUNCTION(Server, Reliable)
	void ServerRequestTeam(uint8 TeamId);

	/** Asks to move to another squad on the same team. */
	UFUNCTION(Server, Reliable)
	void ServerRequestSquad(int32 SquadIndex);

	/** Picks one of the free starter fittings for the next spawn. */
	UFUNCTION(Server, Reliable)
	void ServerSelectStarter(int32 Index);

	/**
	 * Picks a fitting the player built, for the next spawn. The server looks the ids up in its
	 * own catalogue and refuses a fitting that is invalid, above the match's gear-tier cap or
	 * more than the player can pay for.
	 */
	UFUNCTION(Server, Reliable)
	void ServerSelectFitting(const FFPSFittingSpec& Spec);

	/**
	 * Tells the server the balance in the local profile, once, on joining. The server takes it
	 * on trust: this is the one step a backend that holds the wallets would replace.
	 */
	UFUNCTION(Server, Reliable)
	void ServerReportWallet(int32 Balance);

	/** Asks to spawn at a rally point or spawn beacon, or at base if SpawnPoint is null. */
	UFUNCTION(Server, Reliable)
	void ServerRequestDeploy(AActor* SpawnPoint);

	/** Asks the server to use a command ability at a world location. */
	UFUNCTION(Server, Reliable)
	void ServerUseCommandAbility(const UFPSCommandAbilityDef* Ability, FVector_NetQuantize TargetLocation);

protected:
	virtual void SetupInputComponent() override;

private:
	void BuildInput();
	void AddMappingContext();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void JumpPressed();
	void JumpReleased();
	void SprintPressed();
	void SprintReleased();
	void AimPressed();
	void AimReleased();
	void CrouchPressed();
	void CrouchReleased();
	void FirePressed();
	void FireReleased();
	void ReloadPressed();
	void CommandPressed();
	void NextCommandPressed();
	void EquipmentPressed();
	void EquipmentReleased();
	void NextEquipmentPressed();
	void MenuPressed();

	/** Passes the sprint key on to the pawn's movement. Local players only. */
	void UpdateSprint();

	/** Tells the menu subsystem which screen this player's situation calls for. Local players only. */
	void UpdateMenu();

	/** Reports the saved balance to the server, then keeps the profile in step with what the server says. Local players only. */
	void UpdateWallet();

	bool bWalletReported = false;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CommandAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EquipmentAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextEquipmentAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextCommandAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;

	int32 SelectedCommandIndex = 0;

	bool bSprintHeld = false;
	bool bFireHeld = false;
	bool bAimHeld = false;
};
