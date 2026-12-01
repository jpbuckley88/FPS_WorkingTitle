#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FPSHUD.generated.h"

/** Canvas-drawn placeholder HUD: crosshair, vitals, ammo, reserves, abilities, markers and minimap. To be replaced with UMG. */
UCLASS()
class FPSCORE_API AFPSHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color);

	/**
	 * Top-right minimap centred on the player with their facing up. Shows teammates,
	 * structures, objectives and friendly deployables, plus enemies who are revealed by
	 * recon or a scanner (live) or who have just fired (a fading ping where they shot from).
	 */
	void DrawMinimap();

	/** Friendly, enemy or neutral, by who holds it. */
	FLinearColor GetObjectiveColour(const class AFPSObjective& Objective) const;

	/** World distance from the centre to the edge of the minimap. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = 100, Units = "cm"))
	float MinimapRange = 6000.f;

	/** Width and height on screen, in pixels. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = 50))
	float MinimapSize = 240.f;
};
