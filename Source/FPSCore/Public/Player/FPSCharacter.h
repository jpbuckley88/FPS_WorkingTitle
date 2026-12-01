#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FPSCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UFPSHealthComponent;
class UFPSWeaponComponent;
struct FFPSFitting;

/** The infantry pawn. Its stats and weapon come from the fitting its player brought. */
UCLASS()
class FPSCORE_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Server only. Sets shield, armour and weapon from the fitting. */
	void ApplyFitting(const FFPSFitting& Fitting);

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSWeaponComponent* GetWeaponComponent() const { return Weapon; }

	UFUNCTION(BlueprintPure, Category = "Character")
	bool IsDead() const { return bDead; }

	/** The owning player's team, or AFPSPlayerState::NoTeam. */
	UFUNCTION(BlueprintPure, Category = "Character")
	uint8 GetTeamId() const;

	UFUNCTION(Server, Reliable)
	void ServerSetTriggerHeld(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerReload();

	/** While held, repairs the friendly structure the player is looking at. */
	UFUNCTION(Server, Reliable)
	void ServerSetRepairing(bool bHeld);

protected:
	void Die(AController* Killer);

	UFUNCTION()
	void OnRep_Dead();

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UCameraComponent> Camera;

	/** Placeholder body so other players are visible until there is a real mesh. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSWeaponComponent> Weapon;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/**
	 * Integrity restored per second while repairing. Every infantry can repair by hand for
	 * now; this moves to a repair tool in the equipment slot later.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0))
	float RepairRate = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0, Units = "cm"))
	float RepairRange = 400.f;

	bool bRepairing = false;

	/** How long the body stays after death. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0.1, Units = "s"))
	float CorpseLifetime = 3.f;
};
