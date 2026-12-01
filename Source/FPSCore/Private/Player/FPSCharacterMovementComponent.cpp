#include "Player/FPSCharacterMovementComponent.h"
#include "GameFramework/Character.h"

namespace
{
	constexpr uint8 SprintFlag = FSavedMove_Character::FLAG_Custom_0;
	constexpr uint8 AimFlag = FSavedMove_Character::FLAG_Custom_1;
}

/** A client move that also remembers the sprint and aim keys and the locomotion state it started from. */
class FFPSSavedMove : public FSavedMove_Character
{
public:
	using Super = FSavedMove_Character;

	virtual void Clear() override
	{
		Super::Clear();
		bWantsToSprint = false;
		bWantsToAim = false;
		StartState = FFPSLocomotionState();
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
	{
		if (const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			bWantsToSprint = Movement->bWantsToSprint;
			bWantsToAim = Movement->bWantsToAim;
		}
		Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
	}

	virtual void SetInitialPosition(ACharacter* Character) override
	{
		Super::SetInitialPosition(Character);
		if (const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			StartState = Movement->GetLocomotionState();
		}
	}

	virtual uint8 GetCompressedFlags() const override
	{
		uint8 Flags = Super::GetCompressedFlags();
		if (bWantsToSprint)
		{
			Flags |= SprintFlag;
		}
		if (bWantsToAim)
		{
			Flags |= AimFlag;
		}
		return Flags;
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
	{
		// A change of state part-way through is a boundary the server must see as its own move.
		const FFPSSavedMove* New = static_cast<const FFPSSavedMove*>(NewMove.Get());
		if (StartState.bSprinting != New->StartState.bSprinting
			|| StartState.bSliding != New->StartState.bSliding
			|| StartState.Stamina.bExhausted != New->StartState.Stamina.bExhausted)
		{
			return false;
		}
		return Super::CanCombineWith(NewMove, Character, MaxDelta);
	}

	virtual void CombineWith(const FSavedMove_Character* OldMove, ACharacter* Character, APlayerController* PC, const FVector& OldStartLocation) override
	{
		Super::CombineWith(OldMove, Character, PC, OldStartLocation);

		// The combined move is simulated again from the old move's start, so start from its state too.
		if (UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()))
		{
			Movement->SetLocomotionState(static_cast<const FFPSSavedMove*>(OldMove)->StartState);
		}
	}

private:
	bool bWantsToSprint = false;
	bool bWantsToAim = false;
	FFPSLocomotionState StartState;
};

class FFPSNetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
public:
	explicit FFPSNetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement)
		: FNetworkPredictionData_Client_Character(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override
	{
		return FSavedMovePtr(new FFPSSavedMove());
	}
};

void FFPSMoveResponseDataContainer::ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment)
{
	FCharacterMoveResponseDataContainer::ServerFillResponseData(CharacterMovement, PendingAdjustment);
	if (const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(&CharacterMovement))
	{
		Locomotion = Movement->GetLocomotionState();
	}
}

bool FFPSMoveResponseDataContainer::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap)
{
	if (!FCharacterMoveResponseDataContainer::Serialize(CharacterMovement, Ar, PackageMap))
	{
		return false;
	}

	if (IsCorrection())
	{
		Ar << Locomotion.Stamina.Fraction;
		uint8 Bits = (Locomotion.Stamina.bExhausted ? 1 : 0) | (Locomotion.bSprinting ? 2 : 0) | (Locomotion.bSliding ? 4 : 0);
		Ar.SerializeBits(&Bits, 3);
		Locomotion.Stamina.bExhausted = (Bits & 1) != 0;
		Locomotion.bSprinting = (Bits & 2) != 0;
		Locomotion.bSliding = (Bits & 4) != 0;
	}
	return !Ar.IsError();
}

UFPSCharacterMovementComponent::UFPSCharacterMovementComponent()
{
	SetMoveResponseDataContainer(MoveResponse);

	// A jog, not the engine's default run; the sprint sits on top of it.
	MaxWalkSpeed = 450.f;
	MaxWalkSpeedCrouched = 200.f;
	MaxAcceleration = 1800.f;

	NavAgentProps.bCanCrouch = true;
	SetCrouchedHalfHeight(60.f);
	bCanWalkOffLedgesWhenCrouching = true;
}

bool UFPSCharacterMovementComponent::IsMovingForward() const
{
	// Within about 45 degrees of straight ahead: no sprinting sideways or backwards.
	const FVector Wish = Acceleration.GetSafeNormal2D();
	return !Wish.IsZero() && UpdatedComponent && (Wish | UpdatedComponent->GetForwardVector()) > 0.7;
}

float UFPSCharacterMovementComponent::GetMaxSpeed() const
{
	if (Locomotion.bSprinting && !IsCrouching() && (IsMovingOnGround() || IsFalling()))
	{
		return SprintSpeed;
	}
	if (IsAiming() && IsMovingOnGround())
	{
		return Super::GetMaxSpeed() * AimSpeedMultiplier;
	}
	return Super::GetMaxSpeed();
}

void UFPSCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// Simulated proxies only follow replicated movement; they do not run these rules.
	if (!CharacterOwner || CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
		return;
	}

	const bool bOnGround = IsMovingOnGround();
	const float Speed = Velocity.Size2D();

	if (Locomotion.bSliding && (!bOnGround || Speed <= SlideEndSpeed))
	{
		Locomotion.bSliding = false;
	}

	// Crouching at a sprint is a slide. Sprinting stops the moment the player is down, so
	// holding crouch cannot start a second one.
	if (!Locomotion.bSliding && Locomotion.bSprinting && bWantsToCrouch && bOnGround && Speed >= SlideMinStartSpeed
		&& Locomotion.Stamina.TrySpend(StaminaTuning.SlideCost))
	{
		Locomotion.bSliding = true;
	}

	// A jump keeps the sprint going; it is still being paid for in the air. Raising the sights ends it.
	Locomotion.bSprinting = bWantsToSprint && !bWantsToAim && !Locomotion.bSliding && !bWantsToCrouch && !IsCrouching()
		&& (bOnGround || IsFalling()) && IsMovingForward() && Locomotion.Stamina.CanSprint();

	if (Locomotion.bSprinting)
	{
		Locomotion.Stamina.Drain(DeltaSeconds, StaminaTuning);
	}
	else if (!Locomotion.bSliding)
	{
		Locomotion.Stamina.Recover(DeltaSeconds, StaminaTuning);
	}

	// A slide stays down whether or not the crouch key is still held. The key itself is left
	// alone, so the player ends the slide crouched if holding it and standing if not.
	const bool bCrouchKey = bWantsToCrouch;
	bWantsToCrouch = bCrouchKey || Locomotion.bSliding;
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	bWantsToCrouch = bCrouchKey;
}

void UFPSCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (!Locomotion.bSliding || !IsMovingOnGround())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}

	// A slide is momentum only: no steering and no pushing, just the ground slowing it down
	// and gravity pulling along any slope.
	FVector Slide = FVector(Velocity.X, Velocity.Y, 0.);
	if (CurrentFloor.IsWalkableFloor())
	{
		const FVector Downhill = FVector::VectorPlaneProject(FVector(0., 0., GetGravityZ()), CurrentFloor.HitResult.ImpactNormal);
		Slide += FVector(Downhill.X, Downhill.Y, 0.) * DeltaTime;
	}

	const double Speed = Slide.Size();
	const double NewSpeed = FMath::Clamp(Speed - SlideDeceleration * DeltaTime, 0., static_cast<double>(SlideMaxSpeed));
	Velocity = Speed > UE_KINDA_SMALL_NUMBER ? Slide * (NewSpeed / Speed) : FVector::ZeroVector;
}

void UFPSCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & SprintFlag) != 0;
	bWantsToAim = (Flags & AimFlag) != 0;
}

bool UFPSCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// Replaying saved moves leaves the sprint and aim keys as the last replayed move had them.
	const bool bSprintKey = bWantsToSprint;
	const bool bAimKey = bWantsToAim;
	const bool bResult = Super::ClientUpdatePositionAfterServerUpdate();
	bWantsToSprint = bSprintKey;
	bWantsToAim = bAimKey;
	return bResult;
}

void UFPSCharacterMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection)
{
	Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);

	// Take the server's state as of the corrected move; the unacknowledged moves replay from it.
	Locomotion = MoveResponse.Locomotion;
}

FNetworkPredictionData_Client* UFPSCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UFPSCharacterMovementComponent* MutableThis = const_cast<UFPSCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FFPSNetworkPredictionData_Client(*this);
	}
	return ClientPredictionData;
}
