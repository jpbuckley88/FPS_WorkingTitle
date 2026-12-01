#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FPSPingSubsystem.generated.h"

/** A momentary map contact: where someone was when they gave their position away. */
struct FFPSMapPing
{
	TWeakObjectPtr<const AActor> Source;
	uint8 TeamId = 255;
	FVector Location = FVector::ZeroVector;
	double Time = 0.0;
};

/**
 * Client-side record of recent gunfire, for the minimap. Each shooter has at most one ping,
 * refreshed while they keep firing, which fades once they stop. The ping marks where the
 * shot was fired from and does not follow the shooter.
 */
UCLASS()
class FPSCORE_API UFPSPingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** How long a ping stays on the map after the last shot. */
	static constexpr double PingLifetime = 3.0;

	void ReportShot(const AActor* Shooter, uint8 TeamId, const FVector& Location);

	/** Live pings; expired ones are dropped first. */
	const TArray<FFPSMapPing>& GetPings();

private:
	TArray<FFPSMapPing> Pings;
};
