#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/FunctionFwd.h"
#include "FPSDeployable.generated.h"

class AFPSCharacter;
class AFPSPlayerState;
class UStaticMeshComponent;

/**
 * A piece of equipment a player has placed in the world. Belongs to the placing player's
 * team, outlives the player's death, and can be shot out by the enemy. Bodies are
 * placeholder cubes that players can walk through.
 */
UCLASS(Abstract)
class FPSCORE_API AFPSDeployable : public AActor
{
	GENERATED_BODY()

public:
	AFPSDeployable();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Server only. Called before BeginPlay. */
	void InitDeployable(AFPSPlayerState* InOwner);

	UFUNCTION(BlueprintPure, Category = "Deployable")
	uint8 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintPure, Category = "Deployable")
	AFPSPlayerState* GetOwningPlayer() const { return OwningPlayer; }

	UFUNCTION(BlueprintPure, Category = "Deployable")
	const FString& GetDisplayName() const { return DisplayName; }

protected:
	virtual void BeginPlay() override;

	/** Called on the server every PulseInterval seconds. */
	virtual void Pulse() {}

	/** Runs the function for each living friendly character within Radius. */
	void ForEachFriendlyInRadius(TFunctionRef<void(AFPSCharacter&)> Function) const;

	UPROPERTY(VisibleAnywhere, Category = "Deployable")
	TObjectPtr<UStaticMeshComponent> Body;

	FString DisplayName = TEXT("Deployable");

	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 1))
	float MaxHealth = 150.f;

	/** Removed after this long. 0 = stays until destroyed or replaced. */
	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 0, Units = "s"))
	float Lifetime = 0.f;

	/** 0 = never pulses. */
	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 0, Units = "s"))
	float PulseInterval = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 0, Units = "cm"))
	float Radius = 400.f;

private:
	UPROPERTY(Replicated)
	uint8 TeamId = 255;

	UPROPERTY(Replicated)
	TObjectPtr<AFPSPlayerState> OwningPlayer;

	float Health = 0.f;
	FTimerHandle PulseTimer;
};

/** The placing player, and their squad mates, respawn here instead of at base. */
UCLASS()
class FPSCORE_API AFPSSpawnBeacon : public AFPSDeployable
{
	GENERATED_BODY()

public:
	AFPSSpawnBeacon();
};

/** Refills the reserve ammunition of friendly infantry near it. */
UCLASS()
class FPSCORE_API AFPSAmmoKit : public AFPSDeployable
{
	GENERATED_BODY()

public:
	AFPSAmmoKit();

protected:
	virtual void Pulse() override;

	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 0))
	int32 RoundsPerPulse = 15;
};

/** Restores the armour of friendly infantry near it. */
UCLASS()
class FPSCORE_API AFPSRepairKit : public AFPSDeployable
{
	GENERATED_BODY()

public:
	AFPSRepairKit();

protected:
	virtual void Pulse() override;

	UPROPERTY(EditDefaultsOnly, Category = "Deployable", meta = (ClampMin = 0))
	float ArmorPerPulse = 15.f;
};

/** Reveals enemy infantry within its radius to the owning team's HUD. */
UCLASS()
class FPSCORE_API AFPSScanner : public AFPSDeployable
{
	GENERATED_BODY()

public:
	AFPSScanner();

	float GetScanRadius() const { return Radius; }
};
