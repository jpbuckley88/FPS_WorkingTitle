#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "FPSInfrastructure.generated.h"

class AFPSInfrastructure;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EFPSInfrastructureState : uint8
{
	Operational,
	/** Knocked out. Its ability is offline until the owning team repairs it back to full integrity. */
	Disabled
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFPSInfrastructureStateChanged, AFPSInfrastructure*, Infrastructure, EFPSInfrastructureState, NewState);

/**
 * A structure on the map that powers a command ability for the team holding it.
 * Enemies shoot it down to zero integrity to disable it, and the leaders who depend on it
 * lose that ability until their team repairs it back to full.
 */
UCLASS(Blueprintable)
class FPSCORE_API AFPSInfrastructure : public AActor
{
	GENERATED_BODY()

public:
	AFPSInfrastructure();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	float GetIntegrity() const { return Integrity; }

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	float GetMaxIntegrity() const { return MaxIntegrity; }

	/** Short name for the HUD, taken from the type tag (e.g. "MortarBattery"). */
	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	FString GetShortName() const;

	/** Server only. Restores integrity; a disabled structure comes back online at full. Returns the amount restored. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infrastructure")
	float Repair(float Amount);

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	FGameplayTag GetInfrastructureType() const { return InfrastructureType; }

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	uint8 GetTeamId() const { return TeamId; }

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	EFPSInfrastructureState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	bool IsOperational() const { return State == EFPSInfrastructureState::Operational; }

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infrastructure")
	void SetState(EFPSInfrastructureState NewState);

	/** Hands the structure to another team (capture). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Infrastructure")
	void SetTeamId(uint8 NewTeamId);

	UPROPERTY(BlueprintAssignable, Category = "Infrastructure")
	FFPSInfrastructureStateChanged OnStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_State();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Infrastructure", meta = (Categories = "Infrastructure"))
	FGameplayTag InfrastructureType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Infrastructure")
	uint8 TeamId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly, Category = "Infrastructure")
	EFPSInfrastructureState State = EFPSInfrastructureState::Operational;

	/** Damage it takes before it is disabled. Its own team cannot damage it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infrastructure", meta = (ClampMin = 1))
	float MaxIntegrity = 1500.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Infrastructure")
	float Integrity = 0.f;

	/** Placeholder body until there are real meshes. Also the hit volume. */
	UPROPERTY(VisibleAnywhere, Category = "Infrastructure")
	TObjectPtr<UStaticMeshComponent> Body;
};
