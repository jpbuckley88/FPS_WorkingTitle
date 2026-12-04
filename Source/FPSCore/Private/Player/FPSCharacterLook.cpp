#include "Player/FPSCharacterLook.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Game/FPSFactionDef.h"
#include "Player/FPSBodyAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

const TCHAR* const FFPSCharacterLook::SkeletonPath = TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin");
const FName FFPSCharacterLook::WeaponHandBone(TEXT("hand_r"));

void FFPSCharacterLook::Dress(USkeletalMeshComponent* Body, USkeletalMeshComponent* Armour) const
{
	USkeletalMesh* BodyMesh = Faction ? Faction->BodyMesh.LoadSynchronous() : nullptr;

	// Armour only goes on a body, and only if it is made for the same skeleton.
	USkeletalMesh* ArmourMesh = nullptr;
	if (BodyMesh)
	{
		const TSoftObjectPtr<USkeletalMesh>* Set = Faction->ArmourMeshes.Find(Frame ? Frame->ArmourWeight : EFPSArmourWeight::Medium);
		ArmourMesh = Set ? Set->LoadSynchronous() : nullptr;
		if (ArmourMesh && ArmourMesh->GetSkeleton() != BodyMesh->GetSkeleton())
		{
			ArmourMesh = nullptr;
		}
	}

	if (Body->GetSkeletalMeshAsset() != BodyMesh)
	{
		Body->SetSkeletalMesh(BodyMesh);
	}
	if (Armour->GetSkeletalMeshAsset() != ArmourMesh)
	{
		Armour->SetSkeletalMesh(ArmourMesh);
	}
	Armour->SetLeaderPoseComponent(Body);
}

namespace
{
	/** Where a pose has a bone, in the space of the mesh. */
	bool GetBoneInPose(const UAnimSequence* Pose, const USkeleton* Skeleton, FName BoneName, FTransform& OutBone)
	{
		if (!Pose || !Skeleton || Pose->GetSkeleton() != Skeleton)
		{
			return false;
		}
		const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
		int32 Bone = Bones.FindBoneIndex(BoneName);
		if (Bone == INDEX_NONE)
		{
			return false;
		}
		OutBone = FTransform::Identity;
		for (; Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			FTransform Local;
			Pose->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(0.0), /*bUseRawData*/ false);
			OutBone = OutBone * Local;
		}
		return true;
	}
}

bool FFPSCharacterLook::GetGrip(const UFPSWeaponDef* Weapon, const USkeletalMesh* Body, FTransform& OutGrip)
{
	const UAnimSequence* HoldPose = Weapon ? Cast<UAnimSequence>(Weapon->ArmsHoldPose.LoadSynchronous()) : nullptr;
	const USkeleton* Skeleton = Body ? Body->GetSkeleton() : nullptr;

	// The hold pose is in the gun's space, so the hand's place in it, turned round, is the gun's place in the hand.
	FTransform Hand;
	if (!GetBoneInPose(HoldPose, Skeleton, WeaponHandBone, Hand))
	{
		return false;
	}
	OutGrip = Hand.Inverse();

	// That is right for the first-person arms. The body's animations turn the wrist their own way,
	// so there the gun keeps its place in the palm but is turned to point where the body faces
	// (the mesh's +Y) when it stands aiming.
	FTransform AimingHand;
	if (GetBoneInPose(UFPSBodyAnimInstance::GetAnims().Idle, Skeleton, WeaponHandBone, AimingHand))
	{
		const FQuat Level = FRotationMatrix::MakeFromXZ(FVector::YAxisVector, FVector::ZAxisVector).ToQuat();
		OutGrip.SetRotation(AimingHand.GetRotation().Inverse() * Level);
	}
	return true;
}

bool FFPSCharacterLook::AttachWeapon(USkeletalMeshComponent* Gun, USkeletalMeshComponent* Body, const UFPSWeaponDef* Weapon)
{
	FTransform Grip;
	if (!GetGrip(Weapon, Body->GetSkeletalMeshAsset(), Grip) || Body->GetBoneIndex(WeaponHandBone) == INDEX_NONE)
	{
		return false;
	}
	Gun->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponHandBone);
	Gun->SetRelativeTransform(Grip);
	return true;
}
