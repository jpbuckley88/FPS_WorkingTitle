#pragma once

#include "CoreMinimal.h"
#include "FPSRecoil.generated.h"

/**
 * How one gun kicks. Every gun has its own (UFPSWeaponDef::Recoil), and the numbers are what
 * make them handle differently: a steady climb with a slow weave, a single hard jolt, a pull
 * to one side.
 */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSRecoilProfile
{
	GENERATED_BODY()

	/** How far each shot throws the view up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "deg"))
	float ClimbDegrees = 0.5f;

	/** The view climbs no higher than this however long the burst; after that the gun only wanders sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "deg"))
	float MaxClimbDegrees = 6.f;

	/** A steady sideways pull on every shot. Positive is to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (Units = "deg"))
	float DriftDegrees = 0.f;

	/** The gun also weaves from side to side through a burst. This is the sideways kick of a shot at the weave's fastest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "deg"))
	float SwayDegrees = 0.15f;

	/** Shots in one full weave, out to the right, across to the left and back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 1))
	int32 SwayShots = 10;

	/** The part of a kick that is luck: up to this far sideways either way, and half as far up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "deg"))
	float ScatterDegrees = 0.08f;

	/** Aiming down the sights scales every kick by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, ClampMax = 1))
	float AimMultiplier = 0.7f;

	/**
	 * How long a kick takes to arrive. The view is thrown up over this long, fast at first and
	 * easing in, instead of jumping there in one frame. Zero is an instant jump. Shorter than
	 * the fire interval, so each shot's kick has landed before the next is fired.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "s"))
	float KickSeconds = 0.07f;

	/**
	 * How long the view holds after a shot before it starts to settle back. A shot fired after
	 * that starts the weave again, so this should be longer than an automatic's fire interval.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0, Units = "s"))
	float RecoveryDelay = 0.14f;

	/** How quickly the view settles back once it starts: the share of what is left that goes each second, roughly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = 0.1))
	float RecoveryRate = 9.f;

	/**
	 * The kick of one shot, in degrees: X to the right, Y up. ShotIndex counts from zero through
	 * the burst. Luck is the roll for the scatter, each part from -1 to 1.
	 */
	FVector2D GetKick(int32 ShotIndex, bool bAiming, const FVector2D& Luck) const;
};

/**
 * How far recoil has thrown a gun off its holder's aim. Pure data. The offset is added to the
 * holder's view (AFPSCharacter::GetViewRotation), so it moves both what they see and where the
 * next bullet goes, and they fight it by pulling the other way. The server keeps the real one;
 * the owning client keeps a copy, fed the server's kicks, to show it.
 *
 * Only the offset as of the last shot is stored. It settles back on its own, and where it has
 * got to is worked out from the time when asked, so nothing needs to tick.
 */
struct FPSCORE_API FFPSRecoilState
{
	/** Where the last shot's kick takes the view, in degrees: X to the right, Y up. */
	FVector2D OffsetAtLastShot = FVector2D::ZeroVector;

	/** How much of that was still to come at the moment of the shot; it arrives over the profile's KickSeconds. */
	FVector2D RisingAtLastShot = FVector2D::ZeroVector;

	double LastShotTime = -1000.0;

	/** Shots so far in this burst, which is the next shot's place in the weave. */
	int32 ShotsInBurst = 0;

	/** The offset now. */
	FVector2D GetOffset(const FFPSRecoilProfile& Profile, double Now) const;

	/** Server: a shot was fired. Returns its kick, for the owning client's AddKick. */
	FVector2D AddShot(const FFPSRecoilProfile& Profile, double Now, bool bAiming, const FVector2D& Luck);

	/** Applies a kick the server already worked out. */
	void AddKick(const FFPSRecoilProfile& Profile, double Now, const FVector2D& Kick);

private:
	/** Where the view is heading: the offset with every kick fully arrived, settling back after the delay. */
	FVector2D GetTarget(const FFPSRecoilProfile& Profile, double Now) const;
};
