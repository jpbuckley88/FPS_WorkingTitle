#pragma once

#include "CoreMinimal.h"
#include "Fitting/FPSFittingTypes.h"
#include "Combat/FPSRecoil.h"
#include "FPSWeaponDef.generated.h"

class UAnimationAsset;
class USkeletalMesh;

/** A gun. It fires bullets that take time to arrive and drop as they fly (UFPSProjectileSubsystem). */
UCLASS(BlueprintType)
class FPSCORE_API UFPSWeaponDef : public UFPSModuleDef
{
	GENERATED_BODY()

public:
	UFPSWeaponDef();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	float Damage = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 1))
	float RoundsPerMinute = 600.f;

	/** A bullet is spent after flying this far. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "cm"))
	float Range = 20000.f;

	/** How fast the bullet leaves the barrel. It keeps this speed; there is no drag. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 1000, Units = "cm/s"))
	float MuzzleVelocity = 60000.f;

	/** How strongly gravity pulls the bullet down. 0 flies dead straight. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	float BulletGravityScale = 1.f;

	/** Half-angle of the cone shots scatter in, fired from the hip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "deg"))
	float SpreadDegrees = 0.5f;

	/** Aiming down the sights narrows the cone to this fraction of SpreadDegrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Aim", meta = (ClampMin = 0, ClampMax = 1))
	float AimSpreadMultiplier = 0.3f;

	/** The view's horizontal field of view when fully aimed. Lower zooms in more. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Aim", meta = (ClampMin = 10, ClampMax = 120, Units = "deg"))
	float AimFieldOfView = 65.f;

	/** How long it takes to bring the sights up or lower them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Aim", meta = (ClampMin = 0.01, Units = "s"))
	float AimSeconds = 0.2f;

	/** The cone a shot scatters in, which depends on whether it was aimed. The server and any UI share this. */
	float GetSpreadDegrees(bool bAiming) const { return bAiming ? SpreadDegrees * AimSpreadMultiplier : SpreadDegrees; }

	/** How the gun kicks. Each gun's is its own. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FFPSRecoilProfile Recoil;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 1))
	int32 MagazineSize = 30;

	/** Spare rounds carried besides the loaded magazine. Refilled by ammo kits and supply drops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	int32 MaxReserveAmmo = 120;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0, Units = "s"))
	float ReloadSeconds = 2.f;

	/** Keeps firing while the trigger is held. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	bool bAutomatic = true;

	/**
	 * The gun's model, shown in the holder's hands and on their body for everyone else. Optional:
	 * a weapon with no mesh, or whose mesh is missing, still works. Its root is the grip, with the
	 * barrel along +X, and it has a Muzzle bone or socket.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cosmetic")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Where the grip sits relative to the camera in first person. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cosmetic", meta = (Units = "cm"))
	FVector ViewOffset = FVector(32., 12., -18.);

	/**
	 * Where the grip sits relative to the camera when aiming: Y is zero and Z is minus the height
	 * of the sight line above the grip, so the sights sit on the centre of the screen; X is how
	 * far the grip is from the eye.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cosmetic", meta = (Units = "cm"))
	FVector AimViewOffset = FVector(25., 0., -13.4);

	/**
	 * How this gun is held: a pose of the shared character skeleton with the gun's root at the
	 * origin, the barrel along +X, and both hands on it. In first person the holder's arms
	 * (UFPSFactionDef::ArmsMesh) play it on the gun; in third person the gun is put in the body's
	 * right hand the way the pose has it (FFPSCharacterLook::AttachWeapon). Optional: with none
	 * there are no first-person arms, and the gun floats beside the body.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Cosmetic")
	TSoftObjectPtr<UAnimationAsset> ArmsHoldPose;

	/** The bone or socket on Mesh that tracers start from. */
	static const FName MuzzleSocketName;

	float GetFireInterval() const { return 60.f / FMath::Max(1.f, RoundsPerMinute); }
};
