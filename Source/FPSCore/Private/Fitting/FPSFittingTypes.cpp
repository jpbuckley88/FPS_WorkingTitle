#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Fitting/FPSStarterFitting.h"

int32 FFPSLoadout::ConsumeCopy()
{
	if (!HasUnlimitedCopies())
	{
		Copies = FMath::Max(0, Copies - 1);
	}
	return Copies;
}

FFPSFittingStats UFPSFittingLibrary::GetFittingStats(const FFPSFitting& Fitting)
{
	FFPSFittingStats Stats;
	if (const UFPSFrameDef* Frame = Fitting.Frame)
	{
		Stats.MaxShield = Frame->BaseShield;
		Stats.MaxArmor = Frame->BaseArmor;
		for (const UFPSModuleDef* Module : Fitting.Modules)
		{
			if (Module)
			{
				Stats.MaxShield += Module->ShieldBonus;
				Stats.MaxArmor += Module->ArmorBonus;
			}
		}
		Stats.MaxShield = FMath::Max(0.f, Stats.MaxShield);
		Stats.MaxArmor = FMath::Max(1.f, Stats.MaxArmor);
	}
	return Stats;
}

void UFPSFittingLibrary::GetFittingBudgetUse(const FFPSFitting& Fitting, int32& OutProcessor, int32& OutPower)
{
	OutProcessor = 0;
	OutPower = 0;
	for (const UFPSModuleDef* Module : Fitting.Modules)
	{
		if (Module)
		{
			OutProcessor += Module->ProcessorCost;
			OutPower += Module->PowerCost;
		}
	}
}

UFPSWeaponDef* UFPSFittingLibrary::GetPrimaryWeapon(const FFPSFitting& Fitting)
{
	for (UFPSModuleDef* Module : Fitting.Modules)
	{
		if (Module && Module->SlotType == EFPSSlotType::Primary)
		{
			if (UFPSWeaponDef* Weapon = Cast<UFPSWeaponDef>(Module))
			{
				return Weapon;
			}
		}
	}
	return nullptr;
}

TArray<FFPSNamedFitting> UFPSFittingLibrary::GetStarterFittings()
{
	UFPSFrameDef* Frame = GetMutableDefault<UFPSStarterFrameDef>();
	UFPSModuleDef* Rifle = GetMutableDefault<UFPSStarterRifleDef>();
	const UFPSStarterEquipment* Equipment = GetDefault<UFPSStarterEquipment>();

	auto Make = [Frame, Rifle](const FText& Name, UFPSEquipmentDef* First, UFPSEquipmentDef* Second)
	{
		FFPSNamedFitting Named;
		Named.Name = Name;
		Named.Fitting.Frame = Frame;
		Named.Fitting.Modules = { Rifle, First, Second };
		return Named;
	};

	return {
		Make(INVTEXT("Militia Rifleman"), Equipment->RepairTool, Equipment->AmmoKit),
		Make(INVTEXT("Militia Support"), Equipment->RepairKit, Equipment->SpawnBeacon),
		Make(INVTEXT("Militia Scout"), Equipment->Scanner, Equipment->SpawnBeacon),
	};
}

FFPSFitting UFPSFittingLibrary::GetStarterFitting()
{
	return GetStarterFittings()[0].Fitting;
}

EFPSFittingError UFPSFittingLibrary::ValidateFitting(const FFPSFitting& Fitting, int32 MaxTier)
{
	const UFPSFrameDef* Frame = Fitting.Frame;
	if (!Frame)
	{
		return EFPSFittingError::NoFrame;
	}
	if (MaxTier > 0 && Frame->Tier > MaxTier)
	{
		return EFPSFittingError::TierCapExceeded;
	}

	TMap<EFPSSlotType, int32> Used;
	int32 Processor = 0;
	int32 Power = 0;
	for (const UFPSModuleDef* Module : Fitting.Modules)
	{
		if (!Module)
		{
			return EFPSFittingError::EmptyModule;
		}
		if (MaxTier > 0 && Module->Tier > MaxTier)
		{
			return EFPSFittingError::TierCapExceeded;
		}
		if (++Used.FindOrAdd(Module->SlotType) > Frame->Slots.FindRef(Module->SlotType))
		{
			return EFPSFittingError::TooManyInSlot;
		}
		Processor += Module->ProcessorCost;
		Power += Module->PowerCost;
	}

	if (Processor > Frame->ProcessorCapacity)
	{
		return EFPSFittingError::ProcessorExceeded;
	}
	if (Power > Frame->PowerCapacity)
	{
		return EFPSFittingError::PowerExceeded;
	}
	return EFPSFittingError::None;
}

int32 UFPSFittingLibrary::GetFittingPrice(const FFPSFitting& Fitting)
{
	int32 Total = Fitting.Frame ? Fitting.Frame->Price : 0;
	for (const UFPSModuleDef* Module : Fitting.Modules)
	{
		if (Module)
		{
			Total += Module->Price;
		}
	}
	return Total;
}
