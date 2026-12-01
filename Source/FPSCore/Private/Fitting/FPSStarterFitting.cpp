#include "Fitting/FPSStarterFitting.h"

UFPSWeaponDef::UFPSWeaponDef()
{
	SlotType = EFPSSlotType::Primary;
}

UFPSStarterFrameDef::UFPSStarterFrameDef()
{
	DisplayName = INVTEXT("Militia Frame");
	ProcessorCapacity = 100;
	PowerCapacity = 50;
	Slots.Add(EFPSSlotType::Primary, 1);
	Slots.Add(EFPSSlotType::Sidearm, 1);
	Slots.Add(EFPSSlotType::Grenade, 1);
	Slots.Add(EFPSSlotType::Equipment, 1);
	Slots.Add(EFPSSlotType::High, 1);
	Slots.Add(EFPSSlotType::Low, 1);
	BaseShield = 100.f;
	BaseArmor = 150.f;
}

UFPSStarterRifleDef::UFPSStarterRifleDef()
{
	DisplayName = INVTEXT("Militia Rifle");
	ProcessorCost = 30;
	PowerCost = 5;
	Damage = 22.f;
	RoundsPerMinute = 600.f;
	MagazineSize = 30;
}
