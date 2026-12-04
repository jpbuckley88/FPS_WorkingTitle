#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/FPSExplosion.h"
#include "FPSShell.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Something heavy that flies and explodes where it lands: a mortar shell, an artillery shell,
 * an aircraft's bomb. Unlike bullets these are few and slow, so each is an actor.
 *
 * The server flies it along its ballistic path and detonates it on whatever it hits. Clients
 * are told only how it was launched and fly the same path themselves, so it moves smoothly
 * with no movement replication.
 */
UCLASS()
class FPSCORE_API AFPSShell : public AActor
{
	GENERATED_BODY()

public:
	AFPSShell();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server only. Launches a shell of the given class. It passes through IgnoredActor, which
	 * is whatever fired it.
	 */
	static AFPSShell* Launch(UWorld* World, TSubclassOf<AFPSShell> ShellClass, const FVector& Origin, const FVector& Velocity,
		const FFPSExplosionSpec& Explosion, AController* Instigator, AActor* IgnoredActor = nullptr);

	FVector GetLaunchVelocity() const { return LaunchVelocity; }
	float GetGravityScale() const { return GravityScale; }

	/** The model's nose points along +X. Optional: without it the shell is a stretched sphere. */
	UPROPERTY(EditDefaultsOnly, Category = "Shell")
	TSoftObjectPtr<UStaticMesh> Mesh;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Shell")
	TObjectPtr<UStaticMeshComponent> Body;

	/** A glowing streak behind the shell, so it can be seen coming. */
	UPROPERTY(VisibleAnywhere, Category = "Shell")
	TObjectPtr<UStaticMeshComponent> Trail;

	/** The streak's length, then width. Zero length for none. */
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (Units = "cm"))
	FVector2D TrailSize = FVector2D(350., 14.);

	UPROPERTY(EditDefaultsOnly, Category = "Shell")
	FLinearColor TrailColor = FLinearColor(14.f, 6.f, 1.5f);

	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = 0))
	float GravityScale = 1.f;

	/** A shell that has hit nothing in this long is removed without exploding. */
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = 1, Units = "s"))
	float MaxFlightSeconds = 30.f;

	/** The size of the stand-in when there is no model: length, then width. */
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (Units = "cm"))
	FVector2D PlaceholderSize = FVector2D(50., 12.);

private:
	UPROPERTY(Replicated)
	FVector_NetQuantize LaunchOrigin;

	UPROPERTY(Replicated)
	FVector_NetQuantize LaunchVelocity;

	FFPSExplosionSpec Explosion;
	TWeakObjectPtr<AController> ShellInstigator;
	TWeakObjectPtr<AActor> IgnoredActor;
	float Age = 0.f;
	bool bLanded = false;
};

/** Fired by a mortar battery. */
UCLASS()
class FPSCORE_API AFPSMortarShell : public AFPSShell
{
	GENERATED_BODY()

public:
	AFPSMortarShell();
};

/** Fired by an artillery emplacement. */
UCLASS()
class FPSCORE_API AFPSArtilleryShell : public AFPSShell
{
	GENERATED_BODY()

public:
	AFPSArtilleryShell();
};

/** Dropped by an aircraft. */
UCLASS()
class FPSCORE_API AFPSBomb : public AFPSShell
{
	GENERATED_BODY()

public:
	AFPSBomb();
};
