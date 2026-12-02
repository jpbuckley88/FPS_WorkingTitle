#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "Combat/FPSRecoil.h"
#include "FPSWeaponComponent.generated.h"

class UFPSWeaponDef;

/**
 * The weapon a character is holding. Firing is fully server-side for now: the client only
 * reports whether the trigger is held, and the server launches each bullet from the pawn's
 * view and flies it (UFPSProjectileSubsystem). Clients fly their own copy to draw the tracer.
 * Client-side prediction and lag compensation come later.
 */
UCLASS(ClassGroup = "FPS", meta = (BlueprintSpawnableComponent))
class FPSCORE_API UFPSWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSWeaponComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server only. Equips the weapon with a full magazine. Null disarms. */
	void SetWeapon(UFPSWeaponDef* InWeapon);

	/** Server only. */
	void SetTriggerHeld(bool bHeld);
	void StartReload();

	/** Server only. Returns the rounds actually added. */
	int32 AddReserveAmmo(int32 Rounds);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	const UFPSWeaponDef* GetWeapon() const { return Weapon; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetAmmoInMagazine() const { return AmmoInMagazine; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetReserveAmmo() const { return ReserveAmmo; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsReloading() const { return bReloading; }

	/**
	 * How far recoil has the gun off its holder's aim right now, in degrees: X to the right,
	 * Y up. Only known on the server and the owning client; zero for everyone else.
	 */
	FVector2D GetRecoilOffset() const;

	/** Fires on the server and on clients whenever a different weapon (or none) is equipped. */
	FSimpleMulticastDelegate OnWeaponChanged;

private:
	void FireShot();
	void FinishReload();

	/** Tells the owner how far the server's shot kicked, so their view shows where the next bullet will go. */
	UFUNCTION(Client, Unreliable)
	void ClientShotKicked(FVector2D Kick);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotFired(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction);

	/** Hands a bullet to the projectile subsystem. Damage is zero for a client's cosmetic copy. */
	void LaunchBullet(const FVector& Origin, const FVector& Direction, float Damage) const;

	UFUNCTION()
	void OnRep_Weapon();

	UPROPERTY(ReplicatedUsing = OnRep_Weapon)
	TObjectPtr<UFPSWeaponDef> Weapon;

	UPROPERTY(Replicated)
	int32 AmmoInMagazine = 0;

	UPROPERTY(Replicated)
	int32 ReserveAmmo = 0;

	UPROPERTY(Replicated)
	bool bReloading = false;

	/** The server's is the real one; the owning client's is a copy fed by ClientShotKicked. */
	FFPSRecoilState RecoilState;

	bool bTriggerHeld = false;
	double LastShotTime = -1000.0;
	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
};
