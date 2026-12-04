#pragma once

#include "CoreMinimal.h"
#include "FPSCharacterLook.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UFPSFactionDef;
class UFPSFrameDef;
class UFPSWeaponDef;

/**
 * What a soldier looks like: the side they fight for gives the body, the frame they wear gives
 * the armour over it. Shared by the pawn and the fitting preview, so the menu shows exactly what
 * the match will.
 *
 * Every body, armour set and pair of arms is skinned to one skeleton, Epic's mannequin, so they
 * share its animations and each other's. A mesh may move a bone but never turn one.
 */
USTRUCT()
struct FPSCORE_API FFPSCharacterLook
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UFPSFactionDef> Faction;

	UPROPERTY()
	TObjectPtr<const UFPSFrameDef> Frame;

	bool operator==(const FFPSCharacterLook& Other) const { return Faction == Other.Faction && Frame == Other.Frame; }
	bool operator!=(const FFPSCharacterLook& Other) const { return !(*this == Other); }

	/** The skeleton every character mesh is skinned to. */
	static const TCHAR* const SkeletonPath;

	/** The bone a held gun hangs from. */
	static const FName WeaponHandBone;

	/**
	 * Puts the faction's body on Body and the frame's armour on Armour, which follows Body's pose.
	 * Leaves both empty when the faction has no body or its content is missing.
	 */
	void Dress(USkeletalMeshComponent* Body, USkeletalMeshComponent* Armour) const;

	/**
	 * Where a gun's root sits relative to the right hand bone of a body holding it. Its place in
	 * the palm is read from the gun's hold pose; it is turned to point ahead when the body stands
	 * aiming. False when the gun has no pose or the pose is for another skeleton.
	 */
	static bool GetGrip(const UFPSWeaponDef* Weapon, const USkeletalMesh* Body, FTransform& OutGrip);

	/** Puts a gun in a body's right hand. False, leaving the gun where it was, when GetGrip fails. */
	static bool AttachWeapon(USkeletalMeshComponent* Gun, USkeletalMeshComponent* Body, const UFPSWeaponDef* Weapon);
};
