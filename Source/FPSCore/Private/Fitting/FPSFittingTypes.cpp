#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Fitting/FPSStarterFitting.h"

int32 FFPSLoadout::ConsumeCopy()
{
	Copies = FMath::Max(0, Copies - 1);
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

FFPSFitting UFPSFittingLibrary::GetStarterFitting()
{
	FFPSFitting Fitting;
	Fitting.Frame = GetMutableDefault<UFPSStarterFrameDef>();
	Fitting.Modules.Add(GetMutableDefault<UFPSStarterRifleDef>());
	return Fitting;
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
