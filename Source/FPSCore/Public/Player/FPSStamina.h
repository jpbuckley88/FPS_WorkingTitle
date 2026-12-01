#pragma once

#include "CoreMinimal.h"
#include "FPSStamina.generated.h"

/** How fast stamina is spent and recovered. */
USTRUCT()
struct FPSCORE_API FFPSStaminaTuning
{
	GENERATED_BODY()

	/** How long a full reserve lasts at a continuous sprint. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0.1, Units = "s"))
	float SprintSeconds = 12.f;

	/** How long an empty reserve takes to refill while not sprinting. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0.1, Units = "s"))
	float RecoverySeconds = 10.f;

	/** After running dry, how much must come back before the player can sprint again. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0, ClampMax = 1))
	float ExhaustedRecoveryFraction = 0.3f;

	/** What starting a slide costs, as a fraction of the full reserve. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0, ClampMax = 1))
	float SlideCost = 0.08f;
};

/**
 * A player's stamina. Pure data, so the server and the predicting client run the same rules.
 * There is no meter; the player learns the state from how the character behaves and sounds.
 */
struct FPSCORE_API FFPSStamina
{
	/** 1 is fresh, 0 is spent. */
	float Fraction = 1.f;

	/** Ran dry, and has not yet recovered enough to sprint again. */
	bool bExhausted = false;

	bool CanSprint() const { return !bExhausted && Fraction > 0.f; }

	/** Spends stamina for DeltaSeconds of sprinting. */
	void Drain(float DeltaSeconds, const FFPSStaminaTuning& Tuning);

	/** Recovers stamina for DeltaSeconds of not sprinting. */
	void Recover(float DeltaSeconds, const FFPSStaminaTuning& Tuning);

	/** Spends a lump of stamina if there is enough; false, and nothing spent, if there is not. */
	bool TrySpend(float Cost);

	bool operator==(const FFPSStamina& Other) const { return Fraction == Other.Fraction && bExhausted == Other.bExhausted; }
};
