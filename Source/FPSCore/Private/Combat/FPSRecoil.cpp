#include "Combat/FPSRecoil.h"

FVector2D FFPSRecoilProfile::GetKick(int32 ShotIndex, bool bAiming, const FVector2D& Luck) const
{
	// The sideways kick follows a cosine, so the gun's position follows a sine: out to the right first.
	const float Phase = UE_TWO_PI * static_cast<float>(ShotIndex) / static_cast<float>(FMath::Max(1, SwayShots));
	const FVector2D Kick(
		DriftDegrees + SwayDegrees * FMath::Cos(Phase) + ScatterDegrees * Luck.X,
		ClimbDegrees + ScatterDegrees * 0.5 * Luck.Y);
	return Kick * (bAiming ? AimMultiplier : 1.f);
}

FVector2D FFPSRecoilState::GetTarget(const FFPSRecoilProfile& Profile, double Now) const
{
	const double Settling = Now - LastShotTime - Profile.RecoveryDelay;
	if (Settling <= 0.)
	{
		return OffsetAtLastShot;
	}
	const FVector2D Offset = OffsetAtLastShot * FMath::Exp(-Profile.RecoveryRate * Settling);

	// The decay never quite arrives; call it done once nobody could see the difference.
	return Offset.SizeSquared() < FMath::Square(0.005) ? FVector2D::ZeroVector : Offset;
}

FVector2D FFPSRecoilState::GetOffset(const FFPSRecoilProfile& Profile, double Now) const
{
	const FVector2D Target = GetTarget(Profile, Now);
	const double Since = Now - LastShotTime;
	if (Profile.KickSeconds <= 0.f || Since >= Profile.KickSeconds || Since < 0.)
	{
		return Target;
	}

	// The kick is still arriving: most of it at once, the rest easing in, like a gun driving
	// back into the shoulder rather than the view teleporting.
	const double Left = 1. - Since / Profile.KickSeconds;
	return Target - RisingAtLastShot * (Left * Left);
}

FVector2D FFPSRecoilState::AddShot(const FFPSRecoilProfile& Profile, double Now, bool bAiming, const FVector2D& Luck)
{
	if (Now - LastShotTime > Profile.RecoveryDelay)
	{
		ShotsInBurst = 0;
	}
	const FVector2D Kick = Profile.GetKick(ShotsInBurst, bAiming, Luck);
	++ShotsInBurst;
	AddKick(Profile, Now, Kick);
	return Kick;
}

void FFPSRecoilState::AddKick(const FFPSRecoilProfile& Profile, double Now, const FVector2D& Kick)
{
	// The view carries on from wherever it has got to, towards everything it was owed plus this kick.
	const FVector2D Current = GetOffset(Profile, Now);
	OffsetAtLastShot = GetTarget(Profile, Now) + Kick;
	OffsetAtLastShot.Y = FMath::Min(OffsetAtLastShot.Y, static_cast<double>(Profile.MaxClimbDegrees));
	RisingAtLastShot = OffsetAtLastShot - Current;
	LastShotTime = Now;
}
