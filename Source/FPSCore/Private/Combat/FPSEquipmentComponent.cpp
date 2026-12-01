#include "Combat/FPSEquipmentComponent.h"
#include "Deployable/FPSDeployable.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Fitting/FPSFittingTypes.h"
#include "Game/FPSPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

UFPSEquipmentComponent::UFPSEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSEquipmentComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSEquipmentComponent, Slots);
	DOREPLIFETIME(UFPSEquipmentComponent, SelectedIndex);
}

void UFPSEquipmentComponent::SetEquipment(const FFPSFitting& Fitting)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	Slots.Reset();
	SelectedIndex = 0;
	for (UFPSModuleDef* Module : Fitting.Modules)
	{
		if (UFPSEquipmentDef* Equipment = Cast<UFPSEquipmentDef>(Module))
		{
			FFPSEquipmentSlot& Slot = Slots.AddDefaulted_GetRef();
			Slot.Def = Equipment;
			Slot.Charges = Equipment->Charges;
		}
	}
}

void UFPSEquipmentComponent::SelectNext()
{
	if (GetOwner()->HasAuthority() && Slots.Num() > 0)
	{
		SelectedIndex = (SelectedIndex + 1) % Slots.Num();
	}
}

const FFPSEquipmentSlot* UFPSEquipmentComponent::GetSelected() const
{
	return Slots.IsValidIndex(SelectedIndex) ? &Slots[SelectedIndex] : nullptr;
}

bool UFPSEquipmentComponent::DeploySelected(const FVector& Location, float Yaw)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AFPSPlayerState* Player = Pawn ? Pawn->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (!Pawn || !Pawn->HasAuthority() || !Player || !Slots.IsValidIndex(SelectedIndex))
	{
		return false;
	}

	FFPSEquipmentSlot& Slot = Slots[SelectedIndex];
	if (!Slot.Def || !Slot.Def->DeployableClass || Slot.Charges <= 0)
	{
		return false;
	}

	const FTransform Transform(FRotator(0., Yaw, 0.), Location);
	AFPSDeployable* Deployable = GetWorld()->SpawnActorDeferred<AFPSDeployable>(Slot.Def->DeployableClass, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Deployable)
	{
		return false;
	}
	Deployable->InitDeployable(Player);
	Deployable->FinishSpawning(Transform);

	Player->RegisterDeployable(Deployable, Slot.Def->MaxActive);
	--Slot.Charges;
	return true;
}
