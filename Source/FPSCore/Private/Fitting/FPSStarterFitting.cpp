#include "Fitting/FPSStarterFitting.h"
#include "Deployable/FPSDeployable.h"
#include "Animation/AnimationAsset.h"
#include "Engine/SkeletalMesh.h"

const FName UFPSWeaponDef::MuzzleSocketName(TEXT("Muzzle"));

UFPSWeaponDef::UFPSWeaponDef()
{
	SlotType = EFPSSlotType::Primary;
}

UFPSEquipmentDef::UFPSEquipmentDef()
{
	SlotType = EFPSSlotType::Equipment;
}

UFPSGrenadeDef::UFPSGrenadeDef()
{
	SlotType = EFPSSlotType::Grenade;
}

UFPSStarterFrameDef::UFPSStarterFrameDef()
{
	DisplayName = INVTEXT("Militia Frame");
	ProcessorCapacity = 100;
	PowerCapacity = 50;
	Slots.Add(EFPSSlotType::Primary, 1);
	Slots.Add(EFPSSlotType::Sidearm, 1);
	Slots.Add(EFPSSlotType::Grenade, 1);
	Slots.Add(EFPSSlotType::Equipment, 2);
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
	MaxReserveAmmo = 120;

	// An easy gun to learn: a steady climb that tops out early, with a slow weave to ride.
	Recoil.ClimbDegrees = 0.42f;
	Recoil.MaxClimbDegrees = 5.5f;
	Recoil.DriftDegrees = 0.04f;
	Recoil.SwayDegrees = 0.2f;
	Recoil.SwayShots = 9;
	Recoil.ScatterDegrees = 0.08f;
	Recoil.AimMultiplier = 0.7f;
	Recoil.RecoveryDelay = 0.14f;
	Recoil.RecoveryRate = 9.f;

	// Stand-in until each faction has its own weapons and arms: everyone's starter rifle looks like the Cinder one.
	ArmsMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Arms/Cinder/SK_Cinder_Arms.SK_Cinder_Arms")));
	ArmsHoldPose = TSoftObjectPtr<UAnimationAsset>(FSoftObjectPath(TEXT("/Game/Characters/Arms/Cinder/A_Cinder_Arms_RifleHold.A_Cinder_Arms_RifleHold")));
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Weapons/Cinder/Rifle/SK_Cinder_Rifle.SK_Cinder_Rifle")));
}

UFPSStarterEquipment::UFPSStarterEquipment()
{
	auto Make = [this](const TCHAR* Name, const FText& DisplayName, UClass* Deployable, int32 Charges)
	{
		UFPSEquipmentDef* Def = CreateDefaultSubobject<UFPSEquipmentDef>(Name);
		Def->DisplayName = DisplayName;
		Def->ProcessorCost = 15;
		Def->PowerCost = 5;
		Def->DeployableClass = Deployable;
		Def->Charges = Charges;
		return Def;
	};

	RepairTool = Make(TEXT("RepairTool"), INVTEXT("Repair Tool"), nullptr, 1);
	RepairTool->StructureRepairRate = 100.f;

	AmmoKit = Make(TEXT("AmmoKit"), INVTEXT("Ammo Kit"), AFPSAmmoKit::StaticClass(), 2);
	RepairKit = Make(TEXT("RepairKit"), INVTEXT("Repair Kit"), AFPSRepairKit::StaticClass(), 2);
	SpawnBeacon = Make(TEXT("SpawnBeacon"), INVTEXT("Spawn Beacon"), AFPSSpawnBeacon::StaticClass(), 2);
	Scanner = Make(TEXT("Scanner"), INVTEXT("Scanner"), AFPSScanner::StaticClass(), 2);

	FragGrenade = CreateDefaultSubobject<UFPSGrenadeDef>(TEXT("FragGrenade"));
	FragGrenade->DisplayName = INVTEXT("Frag Grenade");
	FragGrenade->ProcessorCost = 10;
	FragGrenade->PowerCost = 3;
	FragGrenade->Count = 2;
	FragGrenade->FuseSeconds = 4.f;
	// Kills a soldier on a starter fitting it lands beside, and only hurts one a few steps away.
	FragGrenade->Explosion.Damage = 300.f;
	FragGrenade->Explosion.Radius = 650.f;
}
