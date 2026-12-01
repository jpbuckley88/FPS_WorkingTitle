#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/FPSVitals.h"
#include "FPSHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFPSVitalsChanged);

/** Replicated shield and armour. The server applies damage and recharges the shield. */
UCLASS(ClassGroup = "FPS", meta = (BlueprintSpawnableComponent))
class FPSCORE_API UFPSHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSHealthComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Server only. Sets the maximums and fills both pools. */
	void InitVitals(float MaxShield, float MaxArmor);

	/** Server only. Returns the damage actually taken. The caller checks IsDead() afterwards. */
	float ApplyDamage(float Amount);

	/** Server only. Returns the armour actually restored. */
	float RestoreArmor(float Amount);

	UFUNCTION(BlueprintPure, Category = "Vitals")
	const FFPSVitals& GetVitals() const { return Vitals; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsDead() const { return Vitals.IsDead(); }

	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FFPSVitalsChanged OnVitalsChanged;

	/** Time without taking damage before the shield starts to recharge. */
	UPROPERTY(EditDefaultsOnly, Category = "Vitals", meta = (ClampMin = 0, Units = "s"))
	float ShieldRechargeDelay = 4.f;

	/** Shield restored per second. */
	UPROPERTY(EditDefaultsOnly, Category = "Vitals", meta = (ClampMin = 0))
	float ShieldRechargeRate = 25.f;

private:
	UFUNCTION()
	void OnRep_Vitals();

	UPROPERTY(ReplicatedUsing = OnRep_Vitals)
	FFPSVitals Vitals;

	float RechargeDelayRemaining = 0.f;
};
