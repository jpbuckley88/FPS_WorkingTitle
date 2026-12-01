#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FPSCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UFPSHealthComponent;
class UFPSWeaponComponent;
class UFPSEquipmentComponent;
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
	UFPSEquipmentComponent* GetEquipment() const { return Equipment; }

	UFUNCTION(BlueprintPure, Category = "Character")
	bool IsDead() const { return bDead; }

	/** Server only. Kills the character with no killer, at the usual cost of a death. */
	void KillSelf();

	/** The owning player's team, or AFPSPlayerState::NoTeam. */
	UFUNCTION(BlueprintPure, Category = "Character")
	uint8 GetTeamId() const;

	UFUNCTION(Server, Reliable)
	void ServerSetTriggerHeld(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerReload();

	/**
	 * The equipment key. Pressing it places the selected deployable where the player is
	 * looking; holding it with a repair tool selected repairs the friendly structure in view.
	 */
	UFUNCTION(Server, Reliable)
	void ServerSetEquipmentHeld(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerNextEquipment();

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

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSEquipmentComponent> Equipment;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** How far away equipment can be placed or a structure repaired. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0, Units = "cm"))
	float EquipmentRange = 400.f;

	bool bEquipmentHeld = false;

	/** How long the body stays after death. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0.1, Units = "s"))
	float CorpseLifetime = 3.f;
};
