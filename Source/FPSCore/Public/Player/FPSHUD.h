#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Game/FPSCallouts.h"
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

	/** All HUD text: outlined in black, so it reads over a bright floor, clouds or sky. */
	void DrawLabel(const FString& Text, const FLinearColor& Color, float X, float Y, float Scale = 1.f);

	/** True if a world marker at this screen position would be drawn across the minimap. */
	bool IsUnderMinimap(const FVector& Screen) const;

	/**
	 * Top-right minimap centred on the player with their facing up. Shows teammates,
	 * structures, objectives and friendly deployables, plus enemies who are revealed by
	 * recon or a scanner (live) or who have just fired (a fading ping where they shot from),
	 * and the callouts made with the callout key.
	 */
	void DrawMinimap();

	/** The wheel of callouts, in the middle of the screen while the callout key is held. */
	void DrawCalloutWheel();

	/**
	 * The wheel of the player's command abilities, each with its state (ready, cooling down,
	 * structure offline), in the middle of the screen while the command key is held. Nothing
	 * about abilities is drawn otherwise.
	 */
	void DrawCommandWheel();

	/**
	 * The grenades carried, and while one is cooking in the hand its fuse and the arc a throw
	 * would take from here, up to the first thing it would hit.
	 */
	void DrawGrenade(const class AFPSCharacter& Character);

	/** What both wheels share: the round backing, and the cursor on its line from the centre. */
	void DrawWheelBase(const FVector2D& Cursor, float Radius, bool bNothingSelected);

	/** The colour of a callout's marker, on the HUD, the minimap and the wheel. */
	static FLinearColor GetCalloutColour(EFPSCalloutType Type);

	/** Friendly, enemy or neutral, by who holds it. */
	FLinearColor GetObjectiveColour(const class AFPSObjective& Objective) const;

	/** World distance from the centre to the edge of the minimap. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = 100, Units = "cm"))
	float MinimapRange = 6000.f;

	/** Width and height on screen, in pixels. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = 50))
	float MinimapSize = 240.f;
};
