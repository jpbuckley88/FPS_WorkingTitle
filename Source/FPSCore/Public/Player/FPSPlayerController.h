#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Engine/NetSerialization.h"
#include "Clan/FPSClan.h"
#include "Fitting/FPSCatalog.h"
#include "Game/FPSCallouts.h"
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

	/**
	 * True while the command key is held: the wheel of this player's abilities is up, and
	 * letting go uses the one the cursor is over where the player is looking. Local players only.
	 */
	bool IsCommandWheelOpen() const { return bCommandWheelOpen; }

	/** Where the command wheel's cursor is, from its centre, in pixels with Y down the screen. */
	const FVector2D& GetCommandWheelCursor() const { return CommandWheelCursor; }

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
	 * Tells the server the balance in the local profile, once, on joining. Only for play with
	 * no back end, where the server has to take it on trust; a server with one ignores this
	 * and waits for a ticket.
	 */
	UFUNCTION(Server, Reliable)
	void ServerReportWallet(int32 Balance);

	/**
	 * Hands the server the ticket the back end gave this player, once, on joining. The server
	 * redeems it to learn who they are, what they have and what clan they are in.
	 */
	UFUNCTION(Server, Reliable)
	void ServerPresentTicket(const FString& Ticket);

	/** Asks to spawn at a rally point or spawn beacon, or at base if SpawnPoint is null. */
	UFUNCTION(Server, Reliable)
	void ServerRequestDeploy(AActor* SpawnPoint);

	/** Asks the server to use a command ability at a world location. */
	UFUNCTION(Server, Reliable)
	void ServerUseCommandAbility(const UFPSCommandAbilityDef* Ability, FVector_NetQuantize TargetLocation);

	/**
	 * The callout key: makes a callout of the given type at Location, or for an enemy on the
	 * Target seen at Location. The server checks the caller can see it, then tells the team
	 * (an enemy) or the squad (anything else). A request for ammo or repairs goes on the caller.
	 */
	UFUNCTION(Server, Reliable)
	void ServerCallOut(EFPSCalloutType Type, FVector_NetQuantize Location, AActor* Target);

	/** True while the callout key is held long enough to bring the wheel up. Local players only. */
	bool IsCalloutWheelOpen() const { return bCalloutWheelOpen; }

	/** Where the wheel's cursor is, from its centre, in pixels with Y down the screen. */
	const FVector2D& GetCalloutWheelCursor() const { return CalloutWheelCursor; }

	/** A callout this player is meant to see. */
	UFUNCTION(Client, Reliable)
	void ClientReceiveCallout(const FFPSCallout& Callout);

	/** Callouts to draw for this player, with the finished ones dropped. Local players only. */
	const TArray<FFPSCallout>& GetCallouts();

	/** True for a living enemy soldier or an enemy deployable: the things that can be marked. */
	static bool IsCalloutTarget(const AActor* Actor, uint8 CallerTeamId);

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
	void CommandReleased();
	void EquipmentPressed();
	void EquipmentReleased();
	void NextEquipmentPressed();
	void GrenadePressed();
	void GrenadeReleased();
	void CalloutPressed();
	void CalloutReleased();
	void MenuPressed();

	/** Asks the server to use the ability where the player is looking, if it is ready. */
	void UseCommandAbilityAtAim(const UFPSCommandAbilityDef* Ability);

	/**
	 * Opens the callout wheel once the key has been held long enough, and shuts either wheel
	 * when there is no pawn to use it from. Local players only.
	 */
	void UpdateWheels();

	/**
	 * Asks the server for a callout where the player is looking. With no type given it is
	 * whatever is under the crosshair: an enemy, or else the place.
	 */
	void CallOutAtAim(TOptional<EFPSCalloutType> Type);

	/** Passes the sprint key on to the pawn's movement. Local players only. */
	void UpdateSprint();

	/** Tells the menu subsystem which screen this player's situation calls for. Local players only. */
	void UpdateMenu();

	/**
	 * Shows the server who this player is and what they have: a ticket from the back end, or
	 * with no back end the saved balance, which the profile is then kept in step with. Local
	 * players only.
	 */
	void UpdateWallet();

	bool bWalletReported = false;

	/** Server only: a ticket is taken once. */
	bool bTicketPresented = false;

	/** What this player has been told about. Local players only. */
	FFPSCalloutBoard Callouts;

	/** Server world time of this player's last callout. */
	double LastCalloutTime = -1000.0;

	/** The callout key is down, since this real time. */
	bool bCalloutHeld = false;
	double CalloutPressTime = 0.0;

	/** While the wheel is open the mouse moves its cursor instead of the view. */
	bool bCalloutWheelOpen = false;
	FVector2D CalloutWheelCursor = FVector2D::ZeroVector;

	/** The command key is down and the ability wheel is up. Only one wheel is open at a time. */
	bool bCommandWheelOpen = false;
	FVector2D CommandWheelCursor = FVector2D::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CalloutAction;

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
	TObjectPtr<UInputAction> GrenadeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;

	bool bSprintHeld = false;
	bool bFireHeld = false;
	bool bAimHeld = false;
	bool bGrenadeHeld = false;
};
