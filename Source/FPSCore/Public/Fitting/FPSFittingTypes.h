#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FPSFittingTypes.generated.h"

UENUM(BlueprintType)
enum class EFPSSlotType : uint8
{
	Primary,
	Sidearm,
	Grenade,
	Equipment,
	/** Offensive / shield-side modules. */
	High,
	/** Defensive / armour-side modules. */
	Low
};

/** How much plate a frame carries. Cosmetic: it picks which of the faction's armour sets the wearer is shown in. */
UENUM(BlueprintType)
enum class EFPSArmourWeight : uint8
{
	Light,
	Medium,
	Heavy
};

/** A suit frame: the chassis a fitting is built on. Sets the slot layout and the two fitting budgets. */
UCLASS(BlueprintType)
class FPSCORE_API UFPSFrameDef : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting", meta = (ClampMin = 0))
	int32 ProcessorCapacity = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting", meta = (ClampMin = 0))
	int32 PowerCapacity = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting")
	TMap<EFPSSlotType, int32> Slots;

	/** Regenerating outer layer. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 0))
	float BaseShield = 0.f;

	/** Inner layer; does not regenerate. The wearer dies when it reaches zero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 1))
	float BaseArmor = 100.f;

	/** Gear tier, used for per-bracket gear caps. 1 = basic. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = 1))
	int32 Tier = 1;

	/** Cost in marks, paid each time a fitting built on this frame deploys. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = 0))
	int32 Price = 0;

	/** The armour the wearer is shown in, over their faction's body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cosmetic")
	EFPSArmourWeight ArmourWeight = EFPSArmourWeight::Medium;
};

/** Anything that goes in a slot: weapons, equipment and modules. */
UCLASS(BlueprintType)
class FPSCORE_API UFPSModuleDef : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting")
	EFPSSlotType SlotType = EFPSSlotType::High;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting", meta = (ClampMin = 0))
	int32 ProcessorCost = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fitting", meta = (ClampMin = 0))
	int32 PowerCost = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats")
	float ShieldBonus = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats")
	float ArmorBonus = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = 1))
	int32 Tier = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = 0))
	int32 Price = 0;
};

USTRUCT(BlueprintType)
struct FPSCORE_API FFPSFitting
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fitting")
	TObjectPtr<UFPSFrameDef> Frame;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fitting")
	TArray<TObjectPtr<UFPSModuleDef>> Modules;
};

/** What a fitting adds up to once it is worn. */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSFittingStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Fitting")
	float MaxShield = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Fitting")
	float MaxArmor = 0.f;
};

/**
 * The fitting a player has chosen to bring into a match in place of a free starter. Its price
 * is paid each time they deploy in it; when they cannot pay they fall back to the starter.
 */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSLoadout
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Fitting")
	FFPSFitting Fitting;

	/** False while the player is on a starter fitting. */
	bool IsSet() const { return Fitting.Frame != nullptr; }
};

/** A fitting with a name, for lists the player picks from. */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSNamedFitting
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Fitting")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Fitting")
	FFPSFitting Fitting;
};

class UFPSWeaponDef;

UENUM(BlueprintType)
enum class EFPSFittingError : uint8
{
	None,
	NoFrame,
	EmptyModule,
	TooManyInSlot,
	ProcessorExceeded,
	PowerExceeded,
	TierCapExceeded,
	/** Not a fault in the fitting: the player does not have the marks to deploy in it. */
	CannotAfford
};

UCLASS()
class FPSCORE_API UFPSFittingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Checks slot counts and both budgets. MaxTier > 0 also enforces a gear-tier cap,
	 * which is how low-bracket matches keep high-tier gear out.
	 */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static EFPSFittingError ValidateFitting(const FFPSFitting& Fitting, int32 MaxTier = 0);

	/** Marks paid to deploy in this fitting: the frame plus everything on it. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static int32 GetFittingPrice(const FFPSFitting& Fitting);

	UFUNCTION(BlueprintPure, Category = "Fitting")
	static FFPSFittingStats GetFittingStats(const FFPSFitting& Fitting);

	/** How much of each budget the fitting's modules draw. Compare with the frame's capacities. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static void GetFittingBudgetUse(const FFPSFitting& Fitting, int32& OutProcessor, int32& OutPower);

	/** The weapon in the primary slot, if any. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static UFPSWeaponDef* GetPrimaryWeapon(const FFPSFitting& Fitting);

	/** The free fittings everyone always has. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static TArray<FFPSNamedFitting> GetStarterFittings();

	/** The first starter fitting. */
	UFUNCTION(BlueprintPure, Category = "Fitting")
	static FFPSFitting GetStarterFitting();
};
