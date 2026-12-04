#pragma once

#include "CoreMinimal.h"

/**
 * The flight of anything fired or dropped: bullets, shells and bombs. Pure maths, shared by the
 * server, which decides what is hit, and by clients, which draw the same flight.
 *
 * A projectile is described by where and how fast it started, and its position at any time
 * follows from that. Nothing is integrated step by step, so the path does not depend on the
 * frame rate. There is no drag.
 */
struct FPSCORE_API FFPSBallistics
{
	/** Downward acceleration at a gravity scale of 1. */
	static constexpr double Gravity = 980.0;

	static FVector GetPosition(const FVector& Origin, const FVector& Velocity, double GravityScale, double Seconds);
	static FVector GetVelocity(const FVector& Velocity, double GravityScale, double Seconds);

	/** The launch velocity that carries a projectile from From to To in exactly FlightSeconds. */
	static FVector GetLaunchVelocity(const FVector& From, const FVector& To, double GravityScale, double FlightSeconds);

	/**
	 * How long a shot from From to To is in the air when it is fired at ElevationDegrees above
	 * the horizontal. Never less than MinSeconds, which is also the answer when the angle
	 * cannot reach (the target is too far above, or straight overhead).
	 */
	static double GetFlightSecondsAtElevation(const FVector& From, const FVector& To, double GravityScale, double ElevationDegrees, double MinSeconds);

	/** How long something released at rest takes to fall Height. */
	static double GetFallSeconds(double Height, double GravityScale);
};
