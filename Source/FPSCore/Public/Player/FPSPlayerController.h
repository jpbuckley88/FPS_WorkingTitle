#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Engine/NetSerialization.h"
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

	/** Picks the next free starter fitting for the next spawn. Stands in for a loadout screen. */
	UFUNCTION(Server, Reliable)
	void ServerCycleStarterFitting();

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
	void FirePressed();
	void FireReleased();
	void ReloadPressed();
	void CommandPressed();
	void NextCommandPressed();
	void EquipmentPressed();
	void EquipmentReleased();
	void NextEquipmentPressed();
	void NextFittingPressed();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CommandAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EquipmentAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextEquipmentAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextFittingAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextCommandAction;

	int32 SelectedCommandIndex = 0;
};
