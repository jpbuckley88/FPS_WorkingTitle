#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSEquipmentComponent.generated.h"

class UFPSEquipmentDef;
struct FFPSFitting;

USTRUCT(BlueprintType)
struct FPSCORE_API FFPSEquipmentSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	TObjectPtr<UFPSEquipmentDef> Def;

	/** Uses left this life. Hand tools ignore it. */
	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	int32 Charges = 0;
};

/** The equipment a character carries, taken from the equipment slots of its fitting. */
UCLASS(ClassGroup = "FPS", meta = (BlueprintSpawnableComponent))
class FPSCORE_API UFPSEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSEquipmentComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. */
	void SetEquipment(const FFPSFitting& Fitting);
	void SelectNext();

	/** Server only. Places the selected deployable at the location, facing Yaw, and spends a charge. */
	bool DeploySelected(const FVector& Location, float Yaw);

	/** The selected slot, or null if the character carries no equipment. */
	const FFPSEquipmentSlot* GetSelected() const;

	const TArray<FFPSEquipmentSlot>& GetSlots() const { return Slots; }

private:
	UPROPERTY(Replicated)
	TArray<FFPSEquipmentSlot> Slots;

	UPROPERTY(Replicated)
	int32 SelectedIndex = 0;
};
