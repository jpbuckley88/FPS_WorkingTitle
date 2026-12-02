#include "Fitting/FPSCatalog.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Fitting/FPSStarterFitting.h"
#include "Fitting/FPSWeaponDef.h"

UFPSFrameDef* UFPSCatalog::AddFrame(const TCHAR* Id, const TCHAR* ObjectName, const FText& DisplayName)
{
	UFPSFrameDef* Frame = CreateDefaultSubobject<UFPSFrameDef>(ObjectName);
	Frame->DisplayName = DisplayName;
	// Every frame carries a weapon, a sidearm and a grenade; they differ in the rest.
	Frame->Slots.Add(EFPSSlotType::Primary, 1);
	Frame->Slots.Add(EFPSSlotType::Sidearm, 1);
	Frame->Slots.Add(EFPSSlotType::Grenade, 1);
	OwnFrames.Add(Frame);
	OwnFrameIds.Add(Id);
	return Frame;
}

template <typename DefType>
DefType* UFPSCatalog::AddModule(const TCHAR* Id, const TCHAR* ObjectName, const FText& DisplayName, EFPSSlotType SlotType, int32 Processor, int32 Power, int32 Price)
{
	DefType* Module = CreateDefaultSubobject<DefType>(ObjectName);
	Module->DisplayName = DisplayName;
	Module->SlotType = SlotType;
	Module->ProcessorCost = Processor;
	Module->PowerCost = Power;
	Module->Price = Price;
	OwnModules.Add(Module);
	OwnModuleIds.Add(Id);
	return Module;
}

UFPSCatalog::UFPSCatalog()
{
	// Light: shield-heavy, two high slots, little armour.
	UFPSFrameDef* Pathfinder = AddFrame(TEXT("Frame.Pathfinder"), TEXT("Pathfinder"), INVTEXT("Pathfinder Frame"));
	Pathfinder->ProcessorCapacity = 80;
	Pathfinder->PowerCapacity = 60;
	Pathfinder->BaseShield = 150.f;
	Pathfinder->BaseArmor = 80.f;
	Pathfinder->Price = 900;
	Pathfinder->ArmourWeight = EFPSArmourWeight::Light;
	Pathfinder->Slots.Add(EFPSSlotType::Equipment, 2);
	Pathfinder->Slots.Add(EFPSSlotType::High, 2);
	Pathfinder->Slots.Add(EFPSSlotType::Low, 1);

	// Heavy: armour-heavy, three low slots, one piece of equipment, short on power.
	UFPSFrameDef* Bulwark = AddFrame(TEXT("Frame.Bulwark"), TEXT("Bulwark"), INVTEXT("Bulwark Frame"));
	Bulwark->ProcessorCapacity = 120;
	Bulwark->PowerCapacity = 45;
	Bulwark->BaseShield = 60.f;
	Bulwark->BaseArmor = 300.f;
	Bulwark->Price = 1200;
	Bulwark->ArmourWeight = EFPSArmourWeight::Heavy;
	Bulwark->Slots.Add(EFPSSlotType::Equipment, 1);
	Bulwark->Slots.Add(EFPSSlotType::High, 1);
	Bulwark->Slots.Add(EFPSSlotType::Low, 3);

	UFPSWeaponDef* Longarm = AddModule<UFPSWeaponDef>(TEXT("Weapon.Longarm"), TEXT("Longarm"), INVTEXT("Longarm"), EFPSSlotType::Primary, 35, 8, 600);
	Longarm->Damage = 60.f;
	Longarm->RoundsPerMinute = 180.f;
	Longarm->SpreadDegrees = 0.1f;
	Longarm->MagazineSize = 10;
	Longarm->MaxReserveAmmo = 50;
	Longarm->bAutomatic = false;

	// One hard jolt up and to the left, with no weave. It settles in time for a paced second
	// shot; fired as fast as it will go, the kicks pile up.
	Longarm->Recoil.ClimbDegrees = 1.9f;
	Longarm->Recoil.MaxClimbDegrees = 7.f;
	Longarm->Recoil.DriftDegrees = -0.3f;
	Longarm->Recoil.SwayDegrees = 0.f;
	Longarm->Recoil.ScatterDegrees = 0.25f;
	Longarm->Recoil.AimMultiplier = 0.6f;
	Longarm->Recoil.RecoveryDelay = 0.08f;
	Longarm->Recoil.RecoveryRate = 6.f;

	AddModule<UFPSModuleDef>(TEXT("Module.ShieldExtender"), TEXT("ShieldExtender"), INVTEXT("Shield Extender"), EFPSSlotType::High, 20, 10, 150)
		->ShieldBonus = 40.f;
	AddModule<UFPSModuleDef>(TEXT("Module.ShieldBooster"), TEXT("ShieldBooster"), INVTEXT("Shield Booster"), EFPSSlotType::High, 35, 18, 300)
		->ShieldBonus = 70.f;

	// The one tier 2 item, so a tier-capped match has something to keep out.
	UFPSModuleDef* BoosterMk2 = AddModule<UFPSModuleDef>(TEXT("Module.ShieldBoosterMk2"), TEXT("ShieldBoosterMk2"), INVTEXT("Shield Booster Mk2"), EFPSSlotType::High, 40, 20, 650);
	BoosterMk2->ShieldBonus = 110.f;
	BoosterMk2->Tier = 2;

	AddModule<UFPSModuleDef>(TEXT("Module.ArmourPlate"), TEXT("ArmourPlate"), INVTEXT("Armour Plate"), EFPSSlotType::Low, 10, 5, 120)
		->ArmorBonus = 60.f;

	// More armour than a plate, at the cost of some shield and a lot of power.
	UFPSModuleDef* Reactive = AddModule<UFPSModuleDef>(TEXT("Module.ReactivePlate"), TEXT("ReactivePlate"), INVTEXT("Reactive Plate"), EFPSSlotType::Low, 15, 12, 280);
	Reactive->ArmorBonus = 100.f;
	Reactive->ShieldBonus = -20.f;
}

const UFPSCatalog& UFPSCatalog::Get()
{
	const UFPSCatalog* Catalog = GetDefault<UFPSCatalog>();
	Catalog->BuildIndex();
	return *Catalog;
}

void UFPSCatalog::BuildIndex() const
{
	if (bIndexBuilt)
	{
		return;
	}
	bIndexBuilt = true;

	auto IndexDef = [this](FName Id, UObject* Def)
	{
		DefsById.Add(Id, Def);
		IdsByDef.Add(Def, Id);
	};
	auto IndexFrame = [this, &IndexDef](FName Id, UFPSFrameDef* Frame)
	{
		Frames.Add(Frame);
		IndexDef(Id, Frame);
	};
	auto IndexModule = [this, &IndexDef](FName Id, UFPSModuleDef* Module)
	{
		Modules.Add(Module);
		IndexDef(Id, Module);
	};

	// The starter gear first, so it leads every list.
	const UFPSStarterEquipment* Equipment = GetDefault<UFPSStarterEquipment>();
	IndexFrame(TEXT("Frame.Militia"), GetMutableDefault<UFPSStarterFrameDef>());
	IndexModule(TEXT("Weapon.MilitiaRifle"), GetMutableDefault<UFPSStarterRifleDef>());
	IndexModule(TEXT("Equip.RepairTool"), Equipment->RepairTool);
	IndexModule(TEXT("Equip.AmmoKit"), Equipment->AmmoKit);
	IndexModule(TEXT("Equip.RepairKit"), Equipment->RepairKit);
	IndexModule(TEXT("Equip.SpawnBeacon"), Equipment->SpawnBeacon);
	IndexModule(TEXT("Equip.Scanner"), Equipment->Scanner);
	IndexModule(TEXT("Grenade.Frag"), Equipment->FragGrenade);

	for (int32 Index = 0; Index < OwnFrames.Num(); ++Index)
	{
		IndexFrame(OwnFrameIds[Index], OwnFrames[Index]);
	}
	for (int32 Index = 0; Index < OwnModules.Num(); ++Index)
	{
		IndexModule(OwnModuleIds[Index], OwnModules[Index]);
	}
}

const TArray<UFPSFrameDef*>& UFPSCatalog::GetFrames() const
{
	return Frames;
}

TArray<UFPSModuleDef*> UFPSCatalog::GetModules(EFPSSlotType SlotType) const
{
	return Modules.FilterByPredicate([SlotType](const UFPSModuleDef* Module) { return Module->SlotType == SlotType; });
}

UFPSFrameDef* UFPSCatalog::FindFrame(FName Id) const
{
	return Cast<UFPSFrameDef>(DefsById.FindRef(Id));
}

UFPSModuleDef* UFPSCatalog::FindModule(FName Id) const
{
	return Cast<UFPSModuleDef>(DefsById.FindRef(Id));
}

FName UFPSCatalog::GetId(const UObject* Def) const
{
	return IdsByDef.FindRef(Def);
}

bool UFPSCatalog::ResolveSpec(const FFPSFittingSpec& Spec, FFPSFitting& OutFitting, int32* OutMissing) const
{
	int32 Missing = 0;
	OutFitting = FFPSFitting();
	OutFitting.Frame = FindFrame(Spec.FrameId);
	Missing += OutFitting.Frame ? 0 : 1;

	for (const FName ModuleId : Spec.ModuleIds)
	{
		if (UFPSModuleDef* Module = FindModule(ModuleId))
		{
			OutFitting.Modules.Add(Module);
		}
		else
		{
			++Missing;
		}
	}

	if (OutMissing)
	{
		*OutMissing = Missing;
	}
	return Missing == 0;
}

FFPSFittingSpec UFPSCatalog::MakeSpec(const FFPSFitting& Fitting) const
{
	FFPSFittingSpec Spec;
	Spec.FrameId = GetId(Fitting.Frame);
	for (const UFPSModuleDef* Module : Fitting.Modules)
	{
		Spec.ModuleIds.Add(GetId(Module));
	}
	return Spec;
}

// ---------------------------------------------------------------------------------------------
// Draft

namespace
{
	const EFPSSlotType SlotOrder[] = {
		EFPSSlotType::Primary, EFPSSlotType::Sidearm, EFPSSlotType::Grenade,
		EFPSSlotType::Equipment, EFPSSlotType::High, EFPSSlotType::Low
	};
}

void FFPSFittingDraft::Load(const FFPSFitting& Fitting)
{
	Frame = Fitting.Frame;
	Slots.Reset();
	if (Frame)
	{
		for (const EFPSSlotType Type : SlotOrder)
		{
			for (int32 Index = 0; Index < Frame->Slots.FindRef(Type); ++Index)
			{
				Slots.Add({ Type, nullptr });
			}
		}
	}

	// Each module goes in the first empty slot of its type; those with none are dropped.
	for (UFPSModuleDef* Module : Fitting.Modules)
	{
		FSlot* Free = Module ? Slots.FindByPredicate([Module](const FSlot& Slot) { return !Slot.Module && Slot.Type == Module->SlotType; }) : nullptr;
		if (Free)
		{
			Free->Module = Module;
		}
	}
}

void FFPSFittingDraft::SetFrame(UFPSFrameDef* InFrame)
{
	FFPSFitting Carried = ToFitting();
	Carried.Frame = InFrame;
	Load(Carried);
}

bool FFPSFittingDraft::SetModule(int32 SlotIndex, UFPSModuleDef* Module)
{
	if (!Slots.IsValidIndex(SlotIndex) || (Module && Module->SlotType != Slots[SlotIndex].Type))
	{
		return false;
	}
	Slots[SlotIndex].Module = Module;
	return true;
}

FFPSFitting FFPSFittingDraft::ToFitting() const
{
	FFPSFitting Fitting;
	Fitting.Frame = Frame;
	for (const FSlot& Slot : Slots)
	{
		if (Slot.Module)
		{
			Fitting.Modules.Add(Slot.Module);
		}
	}
	return Fitting;
}
