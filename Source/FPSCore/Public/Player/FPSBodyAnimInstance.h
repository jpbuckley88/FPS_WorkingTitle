#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "FPSBodyAnimInstance.generated.h"

class UAnimSequence;

/**
 * The mannequin animations a soldier's body plays, found by path like the effects content. Any
 * that are missing are simply not played; with no idle the body stands in its reference pose.
 */
USTRUCT()
struct FPSCORE_API FFPSBodyAnimSet
{
	GENERATED_BODY()

	/** Compass points a moving body can be heading relative to where it faces, clockwise from straight ahead. */
	static constexpr int32 NumDirections = 8;

	/** Standing with the rifle up. */
	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Fall;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Walk[NumDirections];

	UPROPERTY()
	TObjectPtr<UAnimSequence> Jog[NumDirections];

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Deaths;

	void Load();
};

/** What the body is doing, as its owner tells it each frame. */
struct FFPSBodyAnimState
{
	/** Speed ahead and to the right of where the body faces. */
	FVector2D LocalVelocity = FVector2D::ZeroVector;

	/** Where the soldier is looking, up from level. */
	float AimPitch = 0.f;

	bool bInAir = false;
	bool bCrouched = false;
	bool bDead = false;

	/** Which death to play; any number. */
	int32 DeathIndex = 0;
};

/**
 * Works the pose out in code, off the game thread: there is no animation blueprint, so the body
 * needs no assets but the sequences themselves. Idle, eight-way walk and jog, falling and a death
 * are blended by hand; aiming up and down bends the spine, and crouching lowers the hips and
 * re-plants the feet.
 */
struct FFPSBodyAnimProxy : public FAnimInstanceProxy
{
	FFPSBodyAnimProxy() = default;
	explicit FFPSBodyAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	/** The two neighbouring directions the body is moving between, and how far towards the second. */
	void GetDirections(int32& OutFirst, int32& OutSecond, float& OutBlend) const;

	/** One gait's pose for the current heading. False if its animations are missing. */
	bool SampleGait(const TObjectPtr<UAnimSequence>* Gait, const float* Times, FPoseContext& Out) const;

	void BendSpine(FCSPose<FCompactPose>& Pose, const FBoneContainer& Bones, float PitchDegrees) const;
	void LowerHips(FCSPose<FCompactPose>& Pose, const FBoneContainer& Bones, float Drop) const;

	/** The class default object's, which outlives every proxy. */
	const FFPSBodyAnimSet* Anims = nullptr;
	FFPSBodyAnimState State;

	/** The component's scale, so distances in the world can be turned into distances on the mesh. */
	float MeshScale = 1.f;

	float IdleTime = 0.f;
	float FallTime = 0.f;
	float DeathTime = 0.f;
	float WalkTimes[FFPSBodyAnimSet::NumDirections] = {};
	float JogTimes[FFPSBodyAnimSet::NumDirections] = {};

	/** Eased, so nothing snaps: how much of the pose is movement, jogging rather than walking, falling, crouching. */
	float MoveAlpha = 0.f;
	float JogAlpha = 0.f;
	float AirAlpha = 0.f;
	float CrouchAlpha = 0.f;
	float AimPitch = 0.f;
	FVector2D Heading = FVector2D(1., 0.);
};

/** The animation of a soldier's body as others see it. Reads what to do from the AFPSCharacter that owns the mesh; with no owner it idles. */
UCLASS(Transient, NotBlueprintable)
class FPSCORE_API UFPSBodyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The shared animations, loaded once and kept for the life of the game. */
	static const FFPSBodyAnimSet& GetAnims();

	const FFPSBodyAnimState& GetState() const { return State; }

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	/** Only filled in on the class default object. */
	UPROPERTY(Transient)
	FFPSBodyAnimSet LoadedAnims;

	bool bAnimsLoaded = false;

	FFPSBodyAnimState State;
};
