#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraShakeBase.h"
#include "FPSExplosion.generated.h"

class AController;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** How hard an explosion hits. Its look is sized from the same radius. */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSExplosionSpec
{
	GENERATED_BODY()

	/** Damage at the centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = 0))
	float Damage = 150.f;

	/** Damage falls off linearly to zero at this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 400.f;
};

/**
 * The content the built-in effects are made from. The sphere is the engine's; the materials are
 * made by Art/Effects/build_effects.py. Anything missing is simply not drawn.
 */
struct FPSCORE_API FFPSEffectAssets
{
	static const TCHAR* const SpherePath;

	/** Unlit and translucent. Parameters: Color (HDR), Opacity, EdgePower (how soft the outline is), Rim (1 shows only the outline). */
	static const TCHAR* const GlowMaterialPath;

	/** Lit and translucent, for smoke. Parameters: Color, Opacity, EdgePower. */
	static const TCHAR* const SmokeMaterialPath;

	static const FName ColorParameter;
	static const FName OpacityParameter;
	static const FName EdgePowerParameter;
	static const FName RimParameter;
};

/**
 * An explosion: the damage, done once on the server, and the fireball, shock wave, sparks,
 * smoke, flash and camera shake that every client plays for itself. Everything a shell, bomb
 * or (later) grenade does on landing goes through Detonate.
 *
 * The look is built from scaled spheres animated in code, standing in for a particle system.
 */
UCLASS()
class FPSCORE_API AFPSExplosion : public AActor
{
	GENERATED_BODY()

public:
	AFPSExplosion();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server only. Damages everything in the radius with a line of sight to the centre, and
	 * shows the explosion to everyone. SurfaceNormal points away from whatever was hit.
	 */
	static AFPSExplosion* Detonate(UWorld* World, const FVector& Location, const FVector& SurfaceNormal, const FFPSExplosionSpec& Spec,
		AController* Instigator, AActor* Causer);

	float GetRadius() const { return Radius; }

protected:
	virtual void BeginPlay() override;

	/** The whole effect is over, and the actor removed, after this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = 0.5, Units = "s"))
	float Duration = 3.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = 0))
	int32 NumSmokePuffs = 9;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = 0))
	int32 NumSparks = 16;

	/** The fireball at its hottest and as it dies. HDR, so it blooms. */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion")
	FLinearColor HotColor = FLinearColor(40.f, 26.f, 9.f);

	UPROPERTY(EditDefaultsOnly, Category = "Explosion")
	FLinearColor EmberColor = FLinearColor(9.f, 3.f, 0.4f);

	UPROPERTY(EditDefaultsOnly, Category = "Explosion")
	FLinearColor SmokeColor = FLinearColor(0.2f, 0.185f, 0.17f);

	/** Players nearer than this many radii feel the blast shake their view. */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = 1))
	float ShakeRadii = 5.f;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UStaticMeshComponent> Fireball;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UStaticMeshComponent> ShockWave;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UInstancedStaticMeshComponent> Sparks;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UPointLightComponent> Flash;

private:
	struct FPuff
	{
		FVector Drift;
		float Size;
		float Rise;
	};

	/** Sets up the pieces that are scattered at random. Cosmetic, so each client rolls its own. */
	void StartEffect();

	UPROPERTY(Replicated)
	float Radius = 400.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FireballMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShockMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SmokeMaterial;

	TArray<FPuff> Puffs;
	TArray<FVector> SparkVelocities;
	FVector Centre = FVector::ZeroVector;
	float Age = 0.f;
};

/** A short, decaying rattle of the view. */
UCLASS()
class FPSCORE_API UFPSExplosionShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = 0.05, Units = "s"))
	float Duration = 0.5f;

	/** The largest swing of the view, at full scale. */
	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = 0, Units = "deg"))
	float Degrees = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = 0, Units = "Hz"))
	float Frequency = 17.f;

private:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;

	float Elapsed = 0.f;
	FVector Phase = FVector::ZeroVector;
};

/** What a nearby explosion does to a player's view. */
UCLASS()
class FPSCORE_API UFPSExplosionShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UFPSExplosionShake(const FObjectInitializer& ObjectInitializer);
};
