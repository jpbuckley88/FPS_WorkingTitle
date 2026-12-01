#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "Player/FPSStamina.h"
#include "FPSCharacterMovementComponent.generated.h"

/** The movement state the client predicts on top of what the engine already tracks. */
struct FFPSLocomotionState
{
	FFPSStamina Stamina;
	bool bSprinting = false;
	bool bSliding = false;
};

/** Sends the server's locomotion state along with a movement correction. */
struct FFPSMoveResponseDataContainer : public FCharacterMoveResponseDataContainer
{
	virtual void ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap) override;

	FFPSLocomotionState Locomotion;
};

/**
 * Infantry movement: jog, sprint, crouch and slide.
 *
 * Sprinting needs forward movement and spends stamina; running dry stops the sprint until some
 * has come back. Crouching at a sprint drops into a slide, which carries the sprint's momentum
 * and bleeds it off against the ground. Aiming down the sights slows the jog and rules out a
 * sprint. Sprint, slide, stamina and aiming are all client-predicted: the sprint and aim keys
 * travel in the move's flags, and both ends derive everything else from the moves.
 */
UCLASS()
class FPSCORE_API UFPSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UFPSCharacterMovementComponent();

	/** The sprint key. Sprinting itself also needs stamina, forward movement and footing. */
	void SetWantsToSprint(bool bWants) { bWantsToSprint = bWants; }

	/** The aim key. The server learns it from the client's moves, so it needs no call of its own. */
	void SetWantsToAim(bool bWants) { bWantsToAim = bWants; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSprinting() const { return Locomotion.bSprinting; }

	/** Sights up: the aim key is held and the player is not sliding. Only meaningful on the server and the owning client. */
	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsAiming() const { return bWantsToAim && !Locomotion.bSliding; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSliding() const { return Locomotion.bSliding; }

	/** 1 is fresh, 0 is spent. Only meaningful on the server and the owning client. */
	UFUNCTION(BlueprintPure, Category = "Movement")
	float GetStaminaFraction() const { return Locomotion.Stamina.Fraction; }

	/** Ran dry and cannot sprint yet. Only meaningful on the server and the owning client. */
	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsExhausted() const { return Locomotion.Stamina.bExhausted; }

	const FFPSLocomotionState& GetLocomotionState() const { return Locomotion; }
	void SetLocomotionState(const FFPSLocomotionState& State) { Locomotion = State; }

	virtual float GetMaxSpeed() const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	UPROPERTY(EditAnywhere, Category = "Movement|Sprint", meta = (ClampMin = 0, Units = "cm/s"))
	float SprintSpeed = 740.f;

	UPROPERTY(EditAnywhere, Category = "Movement|Sprint")
	FFPSStaminaTuning StaminaTuning;

	/** Ground speed while aiming, as a fraction of the usual speed for the stance. */
	UPROPERTY(EditAnywhere, Category = "Movement|Aim", meta = (ClampMin = 0.1, ClampMax = 1))
	float AimSpeedMultiplier = 0.6f;

	/** A slide can only start at or above this speed, so it takes a real sprint to get one. */
	UPROPERTY(EditAnywhere, Category = "Movement|Slide", meta = (ClampMin = 0, Units = "cm/s"))
	float SlideMinStartSpeed = 600.f;

	/** The slide ends when it has slowed to this speed. */
	UPROPERTY(EditAnywhere, Category = "Movement|Slide", meta = (ClampMin = 0, Units = "cm/s"))
	float SlideEndSpeed = 260.f;

	/** How fast the ground slows a slide, in cm/s per second. Slopes add to or take from it. */
	UPROPERTY(EditAnywhere, Category = "Movement|Slide", meta = (ClampMin = 0))
	float SlideDeceleration = 600.f;

	/** A slide down a slope cannot go faster than this. */
	UPROPERTY(EditAnywhere, Category = "Movement|Slide", meta = (ClampMin = 0, Units = "cm/s"))
	float SlideMaxSpeed = 900.f;

protected:
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	using UCharacterMovementComponent::OnClientCorrectionReceived;
	virtual void OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection) override;

private:
	friend class FFPSSavedMove;

	bool IsMovingForward() const;

	FFPSLocomotionState Locomotion;
	bool bWantsToSprint = false;
	bool bWantsToAim = false;

	FFPSMoveResponseDataContainer MoveResponse;
};
