#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FPSHUD.generated.h"

/** Canvas-drawn placeholder HUD: crosshair, shield/armour, ammo, team reserves. To be replaced with UMG. */
UCLASS()
class FPSCORE_API AFPSHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color);
};
