#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/FPSMatchMode.h"
#include "FPSObjective.generated.h"

class UStaticMeshComponent;

/**
 * A point on the map that teams fight over. A team captures it by standing in its radius with
 * no living enemy inside. What that is worth depends on the match mode:
 *
 * - Domination: every objective is a control point that scores for its owner.
 * - King of the hill: only one objective is in play (the game mode picks the most central), and
 *   its owner scores only while standing on it unopposed.
 * - Attack/defend: only attackers capture, a captured objective stays captured, and the
 *   attackers win when they hold them all.
 * - Team deathmatch: objectives are switched off.
 */
UCLASS(Blueprintable)
class FPSCORE_API AFPSObjective : public AActor
{
	GENERATED_BODY()

public:
	AFPSObjective();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Objective")
	const FString& GetObjectiveName() const { return ObjectiveName; }

	/** False if this objective is not part of the match being played; it is then hidden and inert. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	bool IsActive() const { return bActive; }

	/** Server only. */
	void SetActive(bool bInActive);

	/** The team that holds the point, or AFPSPlayerState::NoTeam (255) while it is neutral. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	uint8 GetOwnerTeamId() const { return Capture.OwnerTeamId; }

	/** The team part-way through capturing it, or AFPSPlayerState::NoTeam (255). */
	UFUNCTION(BlueprintPure, Category = "Objective")
	uint8 GetCapturingTeamId() const { return Capture.CapturingTeamId; }

	/** Progress of the capture under way, 0..1. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	float GetProgress() const { return Capture.Progress; }

	/** Attack/defend only: true once the attackers have taken it for good. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	bool IsCaptured() const { return bCaptured; }

	/** Server only. The team this point is earning score for right now, or AFPSPlayerState::NoTeam (255). */
	uint8 GetScoringTeamId() const { return ScoringTeamId; }

protected:
	/** Short label shown on the HUD, e.g. "A". */
	UPROPERTY(EditAnywhere, Replicated, Category = "Objective")
	FString ObjectiveName = TEXT("A");

	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1, Units = "cm"))
	float CaptureRadius = 800.f;

	/** Time for one player to capture it unopposed. More are faster, up to MaxCapturers. */
	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1, Units = "s"))
	float CaptureSeconds = 30.f;

	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = 1))
	int32 MaxCapturers = 3;

	UPROPERTY(Replicated)
	FFPSCaptureState Capture;

	UPROPERTY(Replicated)
	bool bCaptured = false;

	UPROPERTY(Replicated)
	bool bActive = true;

	uint8 ScoringTeamId = FFPSCaptureState::NoTeam;

	/** Placeholder marker until there is real art. */
	UPROPERTY(VisibleAnywhere, Category = "Objective")
	TObjectPtr<UStaticMeshComponent> Marker;
};
