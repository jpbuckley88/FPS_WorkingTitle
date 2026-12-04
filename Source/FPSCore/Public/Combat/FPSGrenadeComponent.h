#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSGrenadeComponent.generated.h"

class AFPSGrenade;
class UFPSGrenadeDef;
struct FFPSFitting;

/**
 * The grenades a character carries, from the grenade slot of its fitting, and the one in its
 * hand. Server-side like the weapon: the client only reports whether the grenade key is held.
 *
 * Pressing the key primes a grenade and starts its fuse (cooking). Letting go throws it with
 * the fuse that is left. Held to the end of the fuse it goes off in the hand, and if the holder
 * dies first it drops where they fell, still counting down.
 */
UCLASS(ClassGroup = "FPS", meta = (BlueprintSpawnableComponent))
class FPSCORE_API UFPSGrenadeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSGrenadeComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server only. Fills up with the grenade in the fitting, if it has one. */
	void SetGrenades(const FFPSFitting& Fitting);

	/** Server only. Primes a grenade, if there is one and none is in hand already. */
	bool StartCooking();

	/** Server only. Throws the grenade in hand where the holder is looking. Null if none was in hand. */
	AFPSGrenade* Throw();

	/** Server only. Lets the grenade in hand fall where the holder is, as when they die. */
	AFPSGrenade* Drop();

	UFUNCTION(BlueprintPure, Category = "Grenade")
	const UFPSGrenadeDef* GetGrenade() const { return Grenade; }

	UFUNCTION(BlueprintPure, Category = "Grenade")
	int32 GetCount() const { return Count; }

	/** A grenade is primed and in the hand. */
	UFUNCTION(BlueprintPure, Category = "Grenade")
	bool IsCooking() const { return bCooking; }

	/** Seconds until the grenade in hand goes off; the whole fuse when none is. */
	UFUNCTION(BlueprintPure, Category = "Grenade")
	float GetFuseLeft() const;

private:
	void ExplodeInHand();

	/** Takes the grenade out of the hand and off the count. False if none was in hand. */
	bool EndCooking(float& OutFuseLeft);

	/** The server's clock, which clients know through the game state. */
	double GetServerTime() const;

	UPROPERTY(Replicated)
	TObjectPtr<UFPSGrenadeDef> Grenade;

	UPROPERTY(Replicated)
	int32 Count = 0;

	UPROPERTY(Replicated)
	bool bCooking = false;

	/** Server time at which the grenade in hand was primed. */
	UPROPERTY(Replicated)
	double PrimedTime = 0.0;

	FTimerHandle FuseTimer;
};
