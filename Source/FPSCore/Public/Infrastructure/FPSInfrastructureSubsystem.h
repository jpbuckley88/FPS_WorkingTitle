#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "FPSInfrastructureSubsystem.generated.h"

class AFPSInfrastructure;

/** Tracks every infrastructure actor in the world. Exists on server and clients. */
UCLASS()
class FPSCORE_API UFPSInfrastructureSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(AFPSInfrastructure* Infrastructure);
	void Unregister(AFPSInfrastructure* Infrastructure);

	/** True if the team holds at least one operational structure of this type. */
	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	bool TeamHasOperational(uint8 TeamId, FGameplayTag InfrastructureType) const;

	/** True if any team other than the given one holds an operational structure of this type. */
	UFUNCTION(BlueprintPure, Category = "Infrastructure")
	bool EnemyHasOperational(uint8 TeamId, FGameplayTag InfrastructureType) const;

	const TArray<TObjectPtr<AFPSInfrastructure>>& GetAll() const { return Infrastructure; }

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<AFPSInfrastructure>> Infrastructure;
};
