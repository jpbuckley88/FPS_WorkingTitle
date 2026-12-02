#include "Combat/FPSGrenadeRules.h"

FVector FFPSGrenadeRules::GetHandLocation(const FVector& Eye, const FRotator& View)
{
	const FRotationMatrix Axes(View);
	return Eye + Axes.GetUnitAxis(EAxis::X) * 35. + Axes.GetUnitAxis(EAxis::Y) * 14. - Axes.GetUnitAxis(EAxis::Z) * 12.;
}

FVector FFPSGrenadeRules::GetThrowVelocity(const FFPSGrenadeFlight& Flight, const FRotator& View, const FVector& ThrowerVelocity)
{
	// Lofted, but never past straight up.
	FRotator Throw(FMath::Min(FRotator::NormalizeAxis(View.Pitch) + Flight.LoftDegrees, 89.), View.Yaw, 0.);
	return Throw.Vector() * Flight.ThrowSpeed + ThrowerVelocity * Flight.InheritVelocity;
}

FVector FFPSGrenadeRules::Bounce(const FFPSGrenadeFlight& Flight, const FVector& Velocity, const FVector& SurfaceNormal, bool& bOutAtRest)
{
	bOutAtRest = false;
	const FVector Normal = SurfaceNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const double Into = Velocity | Normal;
	if (Into >= 0.)
	{
		// Already moving away from it.
		return Velocity;
	}

	const FVector Along = Velocity - Normal * Into;
	const FVector Out = Along * (1. - Flight.Friction) - Normal * (Into * Flight.Restitution);
	bOutAtRest = Normal.Z >= MinRestNormalZ && Out.SizeSquared() < FMath::Square(Flight.RestSpeed);
	return Out;
}

double FFPSGrenadeRules::GetFuseLeft(double FuseSeconds, double PrimedTime, double Now)
{
	return FMath::Clamp(FuseSeconds - (Now - PrimedTime), 0., FuseSeconds);
}
