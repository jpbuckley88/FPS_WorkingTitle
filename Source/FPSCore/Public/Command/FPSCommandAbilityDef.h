#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "Command/FPSCommandTypes.h"
#include "FPSCommandAbilityDef.generated.h"

class AFPSCommandEffect;

/**
 * Describes one leader ability: who may use it, what map infrastructure it runs on, and
 * the effect actor that carries it out.
 */
UCLASS(BlueprintType)
class FPSCORE_API UFPSCommandAbilityDef : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command")
	EFPSCommandTier RequiredTier = EFPSCommandTier::Squad;

	/** Restricts the ability to attackers or defenders in an attack/defend match. None = both sides. Ignored in symmetric modes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command")
	EFPSTeamRole RequiredRole = EFPSTeamRole::None;

	/** The leader's team must hold an operational structure of this type. Leave empty for no requirement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command", meta = (Categories = "Infrastructure"))
	FGameplayTag RequiredInfrastructure;

	/** An operational enemy structure of this type blocks the ability (e.g. anti-air blocks air strikes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command", meta = (Categories = "Infrastructure"))
	FGameplayTag BlockedByEnemyInfrastructure;

	/** Per leader. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command", meta = (ClampMin = 0, Units = "s"))
	float CooldownSeconds = 60.f;

	/** Spawned on the server at the target location, facing the way the leader faces, when the ability is used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Command")
	TSubclassOf<AFPSCommandEffect> EffectClass;
};

/**
 * The default ability roster, defined in code so command abilities work with no content.
 * The definitions are default subobjects of this class's default object, which gives them
 * stable names for replication. Placeholder numbers; replace with authored data assets
 * (set on the game mode) after a balance pass.
 */
UCLASS(NotBlueprintable)
class FPSCORE_API UFPSBuiltInAbilities : public UObject
{
	GENERATED_BODY()

public:
	UFPSBuiltInAbilities();

	static const TArray<TObjectPtr<UFPSCommandAbilityDef>>& Get();

	UPROPERTY()
	TArray<TObjectPtr<UFPSCommandAbilityDef>> Abilities;
};
