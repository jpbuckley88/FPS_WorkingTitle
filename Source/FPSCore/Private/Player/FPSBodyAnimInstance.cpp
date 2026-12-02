#include "Player/FPSBodyAnimInstance.h"
#include "Player/FPSCharacter.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

namespace FPSBodyAnim
{
	const TCHAR* const Directory = TEXT("/Game/Characters/Mannequins/Anims");

	/** Clockwise from straight ahead, 45 degrees apart. */
	const TCHAR* const DirectionNames[FFPSBodyAnimSet::NumDirections] = {
		TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };

	const TCHAR* const DeathNames[] = {
		TEXT("MM_Death_Front_01"), TEXT("MM_Death_Front_02"), TEXT("MM_Death_Front_03"),
		TEXT("MM_Death_Back_01"), TEXT("MM_Death_Left_01"), TEXT("MM_Death_Right_01") };

	/** The speeds the walk and jog cycles were made for, as near as matters. */
	const float WalkSpeed = 200.f;
	const float JogSpeed = 450.f;

	/** How far the hips come down in a full crouch, and how far the back hunches over them. */
	const float CrouchDrop = 36.f;
	const float CrouchHunchDegrees = 14.f;

	const FName Pelvis(TEXT("pelvis"));
	const FName SpineBones[] = { TEXT("spine_01"), TEXT("spine_03"), TEXT("spine_05") };
	const FName LegBones[2][3] = { { TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l") }, { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") } };

	UAnimSequence* Find(const FString& Path)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/%s"), Directory, *Path), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	void Sample(const UAnimSequence* Sequence, float Time, FPoseContext& Out)
	{
		FAnimationPoseData Data(Out);
		Sequence->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), /*bExtractRootMotion*/ false));
	}

	void Advance(const UAnimSequence* Sequence, float& Time, float DeltaSeconds)
	{
		if (Sequence && Sequence->GetPlayLength() > 0.f)
		{
			Time = FMath::Fmod(Time + DeltaSeconds, Sequence->GetPlayLength());
		}
	}

	FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, FName Name)
	{
		const int32 MeshBone = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshBone == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshBone));
	}
}

void FFPSBodyAnimSet::Load()
{
	Idle = FPSBodyAnim::Find(TEXT("Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	Fall = FPSBodyAnim::Find(TEXT("Rifle/Jump/MM_Rifle_Jump_Fall_Loop.MM_Rifle_Jump_Fall_Loop"));
	for (int32 Index = 0; Index < NumDirections; ++Index)
	{
		const TCHAR* Direction = FPSBodyAnim::DirectionNames[Index];
		Walk[Index] = FPSBodyAnim::Find(FString::Printf(TEXT("Rifle/Walk/MF_Rifle_Walk_%s.MF_Rifle_Walk_%s"), Direction, Direction));
		Jog[Index] = FPSBodyAnim::Find(FString::Printf(TEXT("Rifle/Jog/MF_Rifle_Jog_%s.MF_Rifle_Jog_%s"), Direction, Direction));
	}
	Deaths.Reset();
	for (const TCHAR* Name : FPSBodyAnim::DeathNames)
	{
		if (UAnimSequence* Death = FPSBodyAnim::Find(FString::Printf(TEXT("Death/%s.%s"), Name, Name)))
		{
			Deaths.Add(Death);
		}
	}
}

const FFPSBodyAnimSet& UFPSBodyAnimInstance::GetAnims()
{
	UFPSBodyAnimInstance* Default = GetMutableDefault<UFPSBodyAnimInstance>();
	if (!Default->bAnimsLoaded)
	{
		Default->bAnimsLoaded = true;
		Default->LoadedAnims.Load();
	}
	return Default->LoadedAnims;
}

FAnimInstanceProxy* UFPSBodyAnimInstance::CreateAnimInstanceProxy()
{
	return new FFPSBodyAnimProxy(this);
}

void UFPSBodyAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FFPSBodyAnimProxy*>(InProxy);
}

void UFPSBodyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// The fitting preview has no pawn: it stands and idles.
	const AFPSCharacter* Character = Cast<AFPSCharacter>(TryGetPawnOwner());
	if (!Character)
	{
		State = FFPSBodyAnimState();
		return;
	}

	const FVector Velocity = Character->GetVelocity();
	State.LocalVelocity = FVector2D(Velocity | Character->GetActorForwardVector(), Velocity | Character->GetActorRightVector());
	State.AimPitch = FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch);
	State.bInAir = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
	State.bCrouched = Character->bIsCrouched;
	State.bDead = Character->IsDead();
	State.DeathIndex = static_cast<int32>(Character->GetUniqueID());
}

void FFPSBodyAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	Anims = &UFPSBodyAnimInstance::GetAnims();
	State = CastChecked<UFPSBodyAnimInstance>(InAnimInstance)->GetState();
	const USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
	MeshScale = Mesh ? FMath::Max(0.01f, static_cast<float>(Mesh->GetComponentScale().Z)) : 1.f;
}

void FFPSBodyAnimProxy::Update(float DeltaSeconds)
{
	if (!Anims)
	{
		return;
	}
	if (State.bDead)
	{
		DeathTime += DeltaSeconds;
		return;
	}
	DeathTime = 0.f;

	const float Speed = static_cast<float>(State.LocalVelocity.Size());
	MoveAlpha = FMath::FInterpTo(MoveAlpha, Speed > 20.f ? 1.f : 0.f, DeltaSeconds, 10.f);
	JogAlpha = FMath::FInterpTo(JogAlpha, FMath::SmoothStep(FPSBodyAnim::WalkSpeed + 30.f, FPSBodyAnim::JogSpeed - 50.f, Speed), DeltaSeconds, 8.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, State.bInAir ? 1.f : 0.f, DeltaSeconds, 10.f);
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, State.bCrouched ? 1.f : 0.f, DeltaSeconds, 10.f);
	AimPitch = FMath::FInterpTo(AimPitch, State.AimPitch, DeltaSeconds, 15.f);
	if (Speed > 20.f)
	{
		// Eased as a direction, not an angle, so turning through straight back does not spin the long way round.
		const FVector2D Target = State.LocalVelocity / Speed;
		Heading = FMath::Vector2DInterpTo(Heading, Target, DeltaSeconds, 10.f);
		if (Heading.IsNearlyZero(0.05))
		{
			Heading = Target;
		}
	}

	// Each cycle runs at the pace its feet were made for, quicker or slower as the body is.
	const float WalkRate = FMath::Clamp(Speed / FPSBodyAnim::WalkSpeed, 0.6f, 1.4f);
	const float JogRate = FMath::Clamp(Speed / FPSBodyAnim::JogSpeed, 0.7f, 1.6f);
	FPSBodyAnim::Advance(Anims->Idle, IdleTime, DeltaSeconds);
	FPSBodyAnim::Advance(Anims->Fall, FallTime, DeltaSeconds);
	for (int32 Index = 0; Index < FFPSBodyAnimSet::NumDirections; ++Index)
	{
		FPSBodyAnim::Advance(Anims->Walk[Index], WalkTimes[Index], DeltaSeconds * WalkRate);
		FPSBodyAnim::Advance(Anims->Jog[Index], JogTimes[Index], DeltaSeconds * JogRate);
	}
}

void FFPSBodyAnimProxy::GetDirections(int32& OutFirst, int32& OutSecond, float& OutBlend) const
{
	const float Degrees = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Heading.Y), static_cast<float>(Heading.X)));
	const float Sector = FMath::Fmod(Degrees + 360.f, 360.f) / 45.f;
	OutFirst = FMath::FloorToInt(Sector) % FFPSBodyAnimSet::NumDirections;
	OutSecond = (OutFirst + 1) % FFPSBodyAnimSet::NumDirections;
	OutBlend = FMath::Frac(Sector);
}

bool FFPSBodyAnimProxy::SampleGait(const TObjectPtr<UAnimSequence>* Gait, const float* Times, FPoseContext& Out) const
{
	int32 First = 0;
	int32 Second = 0;
	float Blend = 0.f;
	GetDirections(First, Second, Blend);
	if (!Gait[First] || !Gait[Second])
	{
		return false;
	}

	FPSBodyAnim::Sample(Gait[First], Times[First], Out);
	if (Blend > 0.01f)
	{
		FPoseContext Other(Out);
		FPSBodyAnim::Sample(Gait[Second], Times[Second], Other);
		FAnimationPoseData OutData(Out);
		const FAnimationPoseData OtherData(Other);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, OtherData, 1.f - Blend);
	}
	return true;
}

bool FFPSBodyAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Anims)
	{
		Output.ResetToRefPose();
		return true;
	}
	if (State.bDead && Anims->Deaths.Num() > 0)
	{
		// Played once and held on its last frame until the body is cleared away.
		const UAnimSequence* Death = Anims->Deaths[FMath::Abs(State.DeathIndex) % Anims->Deaths.Num()];
		FPSBodyAnim::Sample(Death, FMath::Min(DeathTime, Death->GetPlayLength() - 0.02f), Output);
		return true;
	}
	if (!Anims->Idle)
	{
		Output.ResetToRefPose();
		return true;
	}

	FPSBodyAnim::Sample(Anims->Idle, IdleTime, Output);

	auto BlendIn = [&Output](const FPoseContext& Pose, float Alpha)
	{
		FAnimationPoseData OutData(Output);
		const FAnimationPoseData PoseData(const_cast<FPoseContext&>(Pose));
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, PoseData, 1.f - Alpha);
	};

	if (MoveAlpha > 0.01f)
	{
		FPoseContext Moving(Output);
		bool bMoving = false;
		if (JogAlpha < 0.99f)
		{
			bMoving = SampleGait(Anims->Walk, WalkTimes, Moving);
		}
		if (JogAlpha > 0.01f)
		{
			FPoseContext Jogging(Output);
			if (SampleGait(Anims->Jog, JogTimes, Jogging))
			{
				if (bMoving)
				{
					FAnimationPoseData MovingData(Moving);
					const FAnimationPoseData JoggingData(Jogging);
					FAnimationRuntime::BlendTwoPosesTogetherInPlace(MovingData, JoggingData, 1.f - JogAlpha);
				}
				else
				{
					Moving = Jogging;
					bMoving = true;
				}
			}
		}
		if (bMoving)
		{
			BlendIn(Moving, MoveAlpha);
		}
	}

	if (AirAlpha > 0.01f && Anims->Fall)
	{
		FPoseContext Falling(Output);
		FPSBodyAnim::Sample(Anims->Fall, FallTime, Falling);
		BlendIn(Falling, AirAlpha);
	}

	// The rest is done on the whole skeleton at once: lean the spine to follow the aim, and crouch.
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);
	if (CrouchAlpha > 0.01f)
	{
		LowerHips(Pose, Bones, FPSBodyAnim::CrouchDrop * CrouchAlpha / MeshScale);
	}
	BendSpine(Pose, Bones, AimPitch);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
	Output.Pose.NormalizeRotations();
	return true;
}

void FFPSBodyAnimProxy::BendSpine(FCSPose<FCompactPose>& Pose, const FBoneContainer& Bones, float PitchDegrees) const
{
	// The mesh faces +Y with its left along +X, so a turn about +X tips the chest back to look up.
	// Spread over the spine so no one joint folds. A crouch hunches the lower back and straightens
	// again higher up, which leaves the shoulders, and the gun, pointing where they were.
	const int32 NumBones = UE_ARRAY_COUNT(FPSBodyAnim::SpineBones);
	const float Hunch = FPSBodyAnim::CrouchHunchDegrees * CrouchAlpha;
	for (int32 Index = 0; Index < NumBones; ++Index)
	{
		const FCompactPoseBoneIndex Bone = FPSBodyAnim::FindBone(Bones, FPSBodyAnim::SpineBones[Index]);
		if (Bone == INDEX_NONE)
		{
			continue;
		}
		const float Degrees = PitchDegrees / NumBones + (Index == 0 ? -Hunch : Index == NumBones - 1 ? Hunch : 0.f);
		FTransform Transform = Pose.GetComponentSpaceTransform(Bone);
		Transform.SetRotation(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)) * Transform.GetRotation());
		Pose.SafeSetCSBoneTransforms({ FBoneTransform(Bone, Transform) });
	}
}

void FFPSBodyAnimProxy::LowerHips(FCSPose<FCompactPose>& Pose, const FBoneContainer& Bones, float Drop) const
{
	const FCompactPoseBoneIndex Pelvis = FPSBodyAnim::FindBone(Bones, FPSBodyAnim::Pelvis);
	FCompactPoseBoneIndex Legs[2][3] = {
		{ FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) },
		{ FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) } };
	bool bComplete = Pelvis != INDEX_NONE;
	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			Legs[Leg][Joint] = FPSBodyAnim::FindBone(Bones, FPSBodyAnim::LegBones[Leg][Joint]);
			bComplete &= Legs[Leg][Joint] != INDEX_NONE;
		}
	}
	if (!bComplete)
	{
		return;
	}

	// Where the feet are now is where they stay.
	const FTransform Planted[2] = { Pose.GetComponentSpaceTransform(Legs[0][2]), Pose.GetComponentSpaceTransform(Legs[1][2]) };

	FTransform Hips = Pose.GetComponentSpaceTransform(Pelvis);
	Hips.AddToTranslation(FVector(0., 0., -Drop));
	Pose.SafeSetCSBoneTransforms({ FBoneTransform(Pelvis, Hips) });

	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		FTransform Thigh = Pose.GetComponentSpaceTransform(Legs[Leg][0]);
		FTransform Calf = Pose.GetComponentSpaceTransform(Legs[Leg][1]);
		FTransform Foot = Pose.GetComponentSpaceTransform(Legs[Leg][2]);

		// Knees go forwards and a little apart.
		const FVector KneeTarget = Calf.GetLocation() + FVector(Leg == 0 ? 30. : -30., 100., 0.);
		AnimationCore::SolveTwoBoneIK(Thigh, Calf, Foot, KneeTarget, Planted[Leg].GetLocation(), /*bAllowStretching*/ false, 1., 1.);
		Foot.SetRotation(Planted[Leg].GetRotation());
		Pose.SafeSetCSBoneTransforms({ FBoneTransform(Legs[Leg][0], Thigh), FBoneTransform(Legs[Leg][1], Calf), FBoneTransform(Legs[Leg][2], Foot) });
	}
}
