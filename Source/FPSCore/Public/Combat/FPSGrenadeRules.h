#pragma once

#include "CoreMinimal.h"
#include "FPSGrenadeRules.generated.h"

/** How a grenade leaves the hand and what it does when it lands. */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSGrenadeFlight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 1, Units = "cm/s"))
	float ThrowSpeed = 1600.f;

	/** The throw leaves this far above the line of sight, so a level look still lobs it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float LoftDegrees = 12.f;

	/** How much of the thrower's own velocity the grenade keeps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0, ClampMax = 1))
	float InheritVelocity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0))
	float GravityScale = 1.f;

	/** How much of its speed into a surface it comes back off with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0, ClampMax = 1))
	float Restitution = 0.35f;

	/** How much of its speed along a surface each landing takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0, ClampMax = 1))
	float Friction = 0.3f;

	/** Slower than this after landing on something it can lie on, it stays there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = 0, Units = "cm/s"))
	float RestSpeed = 120.f;
};

/**
 * The rules of throwing a grenade. Pure, and shared by the server, which throws it, the clients,
 * which fly their own copy of it, and the HUD, which draws where a throw would go.
 */
struct FPSCORE_API FFPSGrenadeRules
{
	/** A grenade's centre is held this far off whatever it bounces from. */
	static constexpr double Radius = 5.0;

	/** A surface whose normal has less Z than this is too steep to lie on. */
	static constexpr double MinRestNormalZ = 0.3;

	/** Where the throwing hand is: ahead of the eye, to the right and a little below it. */
	static FVector GetHandLocation(const FVector& Eye, const FRotator& View);

	static FVector GetThrowVelocity(const FFPSGrenadeFlight& Flight, const FRotator& View, const FVector& ThrowerVelocity);

	/**
	 * The velocity a grenade leaves a surface with. bOutAtRest is set when it has too little
	 * left to bounce again and the surface is one it can lie on.
	 */
	static FVector Bounce(const FFPSGrenadeFlight& Flight, const FVector& Velocity, const FVector& SurfaceNormal, bool& bOutAtRest);

	/** The fuse runs from the moment the grenade is primed, in the hand or out of it. Never negative. */
	static double GetFuseLeft(double FuseSeconds, double PrimedTime, double Now);
};
