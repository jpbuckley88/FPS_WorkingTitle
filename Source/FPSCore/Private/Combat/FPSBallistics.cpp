#include "Combat/FPSBallistics.h"

FVector FFPSBallistics::GetPosition(const FVector& Origin, const FVector& Velocity, double GravityScale, double Seconds)
{
	return Origin + Velocity * Seconds - FVector(0., 0., 0.5 * Gravity * GravityScale * Seconds * Seconds);
}

FVector FFPSBallistics::GetVelocity(const FVector& Velocity, double GravityScale, double Seconds)
{
	return Velocity - FVector(0., 0., Gravity * GravityScale * Seconds);
}

FVector FFPSBallistics::GetLaunchVelocity(const FVector& From, const FVector& To, double GravityScale, double FlightSeconds)
{
	const double Seconds = FMath::Max(FlightSeconds, UE_KINDA_SMALL_NUMBER);
	return (To - From) / Seconds + FVector(0., 0., 0.5 * Gravity * GravityScale * Seconds);
}

double FFPSBallistics::GetFlightSecondsAtElevation(const FVector& From, const FVector& To, double GravityScale, double ElevationDegrees, double MinSeconds)
{
	// Fired at angle a over a horizontal distance d, the shot is at height d.tan(a) - g.t^2/2 when it arrives.
	const double Distance = FVector::Dist2D(From, To);
	const double Rise = Distance * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(ElevationDegrees, 0., 89.))) - (To.Z - From.Z);
	const double Acceleration = Gravity * GravityScale;
	if (Rise <= 0. || Acceleration <= 0.)
	{
		return MinSeconds;
	}
	return FMath::Max(MinSeconds, FMath::Sqrt(2. * Rise / Acceleration));
}

double FFPSBallistics::GetFallSeconds(double Height, double GravityScale)
{
	const double Acceleration = Gravity * GravityScale;
	return Height > 0. && Acceleration > 0. ? FMath::Sqrt(2. * Height / Acceleration) : 0.;
}
