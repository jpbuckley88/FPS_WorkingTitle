#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FPSProjectileSubsystem.generated.h"

class AController;
class UInstancedStaticMeshComponent;

/** One bullet leaving a gun. */
struct FFPSBulletShot
{
	/** The shooter's eye, which is where the flight starts so that it goes where they are looking. */
	FVector Origin = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float GravityScale = 1.f;

	/** The bullet is spent after travelling this far. */
	float MaxDistance = 20000.f;

	/** Zero for a bullet that is only drawn (a client's copy of a shot the server is flying). */
	float Damage = 0.f;

	/** Never hit by their own bullet. */
	TWeakObjectPtr<AActor> Shooter;
	TWeakObjectPtr<AController> Instigator;

	/**
	 * Where the tracer appears to start, relative to Origin: the muzzle. The offset fades out
	 * over the first few tens of metres, so the tracer leaves the gun but lands where the bullet does.
	 */
	FVector TracerOffset = FVector::ZeroVector;
};

/**
 * Flies every bullet in the world. Bullets are far too many and too short-lived to be actors:
 * each is a few numbers here, moved along its ballistic path once a frame and traced against
 * the world over the distance it covered.
 *
 * The server flies the bullets that do damage. Each client is told a shot was fired and flies
 * its own copy of it to draw the tracer and the impact.
 */
UCLASS()
class FPSCORE_API UFPSProjectileSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void FireBullet(const FFPSBulletShot& Shot);

	int32 GetNumBullets() const { return Bullets.Num(); }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FBullet
	{
		FFPSBulletShot Shot;
		FVector Position;
		float Age = 0.f;
		float Travelled = 0.f;
		bool bHadInstigator = false;
	};

	struct FImpact
	{
		FVector Location;
		float Age = 0.f;
	};

	/** The mark a bullet leaves on what it hit, which stays for a few seconds to show where shots landed. */
	struct FMark
	{
		FVector Location;
		FVector Normal;
		float Age = 0.f;
	};

	/** Moves one bullet. False when it has hit something or is spent. */
	bool Advance(FBullet& Bullet, float DeltaTime);

	/** Creates the tracer and impact meshes the first time something needs drawing. Never on a dedicated server. */
	bool EnsureRenderer();
	void UpdateRenderer(float DeltaTime);

	TArray<FBullet> Bullets;
	TArray<FImpact> Impacts;

	/** Oldest first. */
	TArray<FMark> Marks;

	UPROPERTY(Transient)
	TObjectPtr<AActor> Renderer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Tracers;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ImpactFlashes;

	/** A mark is a dark scorch with a pale chip at its centre, so it shows on light and dark surfaces alike. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MarkScorches;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MarkChips;

public:
	int32 GetNumMarks() const { return Marks.Num(); }
};
