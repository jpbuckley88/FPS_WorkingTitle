#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FPSObjective.generated.h"

class UStaticMeshComponent;

/**
 * A point the defenders hold in an attack/defend match. Attackers capture it by standing in
 * its radius with no living defender inside; once captured it stays captured. The attackers
 * win when every objective on the map is captured.
 */
UCLASS(Blueprintable)
class FPSCORE_API AFPSObjective : public AActor
{
	GENERATED_BODY()

public:
	AFPSObjective();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Objective")
	const FString& GetObjectiveName() const { return ObjectiveName; }

	/** 0..1. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	float GetProgress() const { return Progress; }

	UFUNCTION(BlueprintPure, Category = "Objective")
	bool IsCaptured() const { return bCaptured; }

protected:
	/** Short label shown on the HUD, e.g. "A". */
	UPROPERTY(EditAnywhere, Replicated, Category = "Objective")
	FString ObjectiveName = TEXT("A");

	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1, Units = "cm"))
	float CaptureRadius = 800.f;

	/** Time for one attacker to capture it unopposed. More attackers are faster, up to MaxCapturers. */
	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1, Units = "s"))
	float CaptureSeconds = 30.f;

	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1))
	int32 MaxCapturers = 3;

	UPROPERTY(Replicated)
	float Progress = 0.f;

	UPROPERTY(Replicated)
	bool bCaptured = false;

	/** Placeholder marker until there is real art. */
	UPROPERTY(VisibleAnywhere, Category = "Objective")
	TObjectPtr<UStaticMeshComponent> Marker;
};
