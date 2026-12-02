#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Player/FPSCharacterLook.h"
#include "FPSFittingPreview.generated.h"

class UPointLightComponent;
class USceneCaptureComponent2D;
class USceneComponent;
class USkeletalMeshComponent;
class UTextureRenderTarget2D;
class UFPSWeaponDef;
struct FFPSFitting;

/**
 * The soldier the fitting screens show: a body dressed like the pawn would be (FFPSCharacterLook)
 * holding the fitting's gun, with its own lights and a camera that draws it into a texture for
 * the menu. It lives far above the map, on a lighting channel of its own, so the level neither
 * lights it nor is lit by it. Local to one machine; made by UFPSMenuSubsystem when a screen first
 * asks, and it only draws while one is asking.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class FPSCORE_API AFPSFittingPreview : public AActor
{
	GENERATED_BODY()

public:
	AFPSFittingPreview();

	virtual void Tick(float DeltaSeconds) override;

	/** Dresses the soldier in the fitting's frame and puts its primary weapon in their hands. */
	void SetFitting(const UFPSFactionDef* Faction, const FFPSFitting& Fitting);

	/** Turns the soldier on the spot. */
	void AddTurn(float Degrees);

	/** Call every frame the picture is on screen; it stops being drawn soon after the calls stop. */
	void KeepDrawing();

	/** The picture, or null if there is nothing to show: no body for the faction, or nothing can be drawn. */
	UTextureRenderTarget2D* GetPicture() const;

	/** The picture's size in pixels; it is taller than it is wide. */
	static const FIntPoint PictureSize;

	/** Where in the world the preview stands. */
	static const FVector StageLocation;

protected:
	virtual void BeginPlay() override;

private:
	UPointLightComponent* AddLight(const TCHAR* Name, const FVector& Location, const FLinearColor& Colour, float Intensity);

	UPROPERTY()
	TObjectPtr<USceneComponent> Stage;

	/** What AddTurn turns. */
	UPROPERTY()
	TObjectPtr<USceneComponent> Turntable;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Armour;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Gun;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Picture;

	FFPSCharacterLook Look;
	TWeakObjectPtr<const UFPSWeaponDef> Weapon;

	/** Real time of the last KeepDrawing. */
	double LastAsked = -1.;
};
