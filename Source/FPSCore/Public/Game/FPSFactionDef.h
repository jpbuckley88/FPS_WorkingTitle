#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSFactionDef.generated.h"

class USkeletalMesh;

/**
 * A faction: the identity of one side of a match. Choosing a faction when joining is
 * choosing that team.
 */
UCLASS(BlueprintType)
class FPSCORE_API UFPSFactionDef : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable id, for save data and analytics. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction")
	FName FactionId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction")
	FText ShortName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction")
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Faction")
	FLinearColor Colour = FLinearColor::White;

	/**
	 * The faction's soldier: undersuit, helmet, boots and gloves. Like everything a soldier wears
	 * it is skinned to the shared skeleton (FFPSCharacterLook::SkeletonPath). Optional: a soldier
	 * with no body is drawn as the placeholder.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cosmetic")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	/** The plates worn over the body, by the weight of the wearer's frame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cosmetic")
	TMap<EFPSArmourWeight, TSoftObjectPtr<USkeletalMesh>> ArmourMeshes;

	/** The body's forearms and hands alone, which is all the player sees of themselves in first person. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cosmetic")
	TSoftObjectPtr<USkeletalMesh> ArmsMesh;
};

/**
 * The default factions, defined in code so matches work with no content. The definitions are
 * default subobjects of this class's default object, which gives them stable names for
 * replication. Placeholder names; replace with authored data assets (set on the game mode).
 */
UCLASS(NotBlueprintable)
class FPSCORE_API UFPSBuiltInFactions : public UObject
{
	GENERATED_BODY()

public:
	UFPSBuiltInFactions();

	static const TArray<TObjectPtr<UFPSFactionDef>>& Get();

	UPROPERTY()
	TArray<TObjectPtr<UFPSFactionDef>> Factions;
};
