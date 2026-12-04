#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "FPSGrenade.generated.h"

class UFPSGrenadeDef;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/** One stretch of a grenade's flight, from the hand or from a bounce to whatever it hits next. */
USTRUCT()
struct FFPSGrenadeLeg
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 Origin;

	UPROPERTY()
	FVector_NetQuantize10 Velocity;

	/** 0 from the hand, one more after each bounce. */
	UPROPERTY()
	uint16 Index = 0;

	/** Lying where Origin is. */
	UPROPERTY()
	bool bAtRest = false;
};

/**
 * A grenade out of the hand: thrown, or dropped by a holder who died. It flies its ballistic
 * path, bounces off what it hits (FFPSGrenadeRules::Bounce) and explodes when its fuse runs
 * out, wherever it is. The fuse it is launched with is what was left after cooking.
 *
 * Like a shell it has no movement replication. The server sends the start of each leg; clients
 * fly the leg themselves and work out the bounces too, taking the server's leg when it arrives.
 */
UCLASS()
class FPSCORE_API AFPSGrenade : public AActor
{
	GENERATED_BODY()

public:
	AFPSGrenade();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server only. Holder is whoever had it in hand: the grenade passes through them until its
	 * first bounce. Thrower is who its damage is credited to.
	 */
	static AFPSGrenade* Launch(UWorld* World, UFPSGrenadeDef* Def, const FVector& Origin, const FVector& Velocity, float FuseSeconds,
		AController* Thrower, APawn* Holder);

	float GetFuseLeft() const { return FMath::Max(0.f, FuseSeconds - Age); }
	bool IsAtRest() const { return Leg.bAtRest; }
	int32 GetNumBounces() const { return Leg.Index; }

	/** Optional. Without it the grenade is a small sphere. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade")
	TSoftObjectPtr<UStaticMesh> Mesh;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Grenade")
	TObjectPtr<UStaticMeshComponent> Body;

	/** A light that blinks faster as the fuse runs down, so a grenade on the ground can be seen and judged. */
	UPROPERTY(VisibleAnywhere, Category = "Grenade")
	TObjectPtr<UStaticMeshComponent> Blink;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade")
	FLinearColor BlinkColor = FLinearColor(30.f, 2.f, 1.f);

	/** Blinks per second when thrown uncooked, and just before it goes off. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade", meta = (ClampMin = 0, Units = "Hz"))
	FVector2D BlinkRate = FVector2D(2., 12.);

private:
	void Fly(float DeltaSeconds);
	void Explode();

	UFUNCTION()
	void OnRep_ServerLeg();

	UPROPERTY(Replicated)
	TObjectPtr<UFPSGrenadeDef> Def;

	/** The fuse left when it left the hand. */
	UPROPERTY(Replicated)
	float FuseSeconds = 0.f;

	/** The leg the server has it on. */
	UPROPERTY(ReplicatedUsing = OnRep_ServerLeg)
	FFPSGrenadeLeg ServerLeg;

	/** The leg this machine is flying: the server's own, or a client's working-out of it. */
	FFPSGrenadeLeg Leg;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BlinkMaterial;

	TWeakObjectPtr<AController> Thrower;
	FVector RestNormal = FVector::UpVector;
	float Age = 0.f;
	float LegAge = 0.f;
	float BlinkPhase = 0.f;
	bool bExploded = false;
};
