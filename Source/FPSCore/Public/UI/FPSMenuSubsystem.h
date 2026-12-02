#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UI/FPSMenuTypes.h"
#include "FPSMenuSubsystem.generated.h"

class AFPSFittingPreview;
class APlayerController;
class SFPSMenuRoot;
class SWidget;
class UFPSBackendSubsystem;
class UFPSProfileSave;
class UGameViewportClient;
class UNetDriver;

/**
 * Owns one local player's menus: which screen is up, its Slate widgets, and the input mode
 * and cursor that go with it. The player controller reports the screen the player's situation
 * requires; overlays (opened by the player) sit on top of that and are closed with Escape.
 * Widgets are built in code, so the menus need no content.
 */
UCLASS()
class FPSCORE_API UFPSMenuSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** The screen the player must see right now. Cheap to call every frame. */
	void SetRequiredScreen(EFPSMenuScreen Screen);

	/** Opens a screen on top of whatever is showing. */
	void PushOverlay(EFPSMenuScreen Screen);
	void PopOverlay();
	void ClearOverlays();
	bool HasOverlay() const { return Overlays.Num() > 0; }

	/** The menu key: closes the top overlay, or opens the pause menu if there is none. */
	void ToggleMenu();

	/** Leaves the game. */
	void Quit();

	/** Starts a listen server on the default match map and joins it. */
	void HostMatch(int32 TeamSize);

	/** Connects to a server by address. False (with the message set) if the address is not one. */
	bool JoinMatch(const FString& Address);

	/** Back to the main menu. For the host this ends the match for everyone. */
	void LeaveMatch();

	/** What the main menu should tell the player: progress of a join, or why the last one failed. */
	const FText& GetFrontEndMessage() const { return FrontEndMessage; }
	bool IsFrontEndMessageAnError() const { return bFrontEndError; }

	/** The screen that should be visible: the top overlay, else the required screen. */
	EFPSMenuScreen GetTopScreen() const;

	APlayerController* GetPlayerController() const;

	/** The game's connection to the back end. Null only while shutting down. */
	UFPSBackendSubsystem* GetBackend() const;

	/**
	 * Logs in to the back end with the profile's account (making one the first time), or asks
	 * again for the player's account if already logged in. Does nothing with no back end.
	 * bNewAccount abandons the profile's account for a new one.
	 */
	void ConnectBackend(bool bNewAccount = false);

	/** The local player's saved fittings and settings. Loaded on first use; never null. */
	UFPSProfileSave* GetProfile();

	/** Writes the profile to disk after a change. */
	void SaveProfile();

	/** Goes up each time the profile is saved, so lists built from it know to rebuild. */
	int32 GetProfileRevision() const { return ProfileRevision; }

	/**
	 * The soldier the fitting screens show, made in the player's current world the first time a
	 * screen asks. Null with no world, or where nothing is ever drawn.
	 */
	AFPSFittingPreview* GetFittingPreview();

private:
	UPROPERTY(Transient)
	TObjectPtr<UFPSProfileSave> Profile;

	/** Belongs to the world it was made in, and goes with it. */
	TWeakObjectPtr<AFPSFittingPreview> FittingPreview;

	int32 ProfileRevision = 0;

	/** Shows the top screen and sets the input mode to match. */
	void Refresh();
	bool EnsureRoot();
	void RemoveRoot();
	TSharedRef<SWidget> MakeScreen(EFPSMenuScreen Screen);

	/** A failed join or a dropped connection: the engine returns to the front end, this says why. */
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	bool IsOwnClientWorld(const UWorld* World) const;
	void SetFrontEndMessage(const FText& Message, bool bError);

	FText FrontEndMessage;
	bool bFrontEndError = false;

	EFPSMenuScreen RequiredScreen = EFPSMenuScreen::None;
	TArray<EFPSMenuScreen> Overlays;

	/** What is actually on screen, which lags the above if the viewport was not ready. */
	EFPSMenuScreen ShownScreen = EFPSMenuScreen::None;

	/** The viewport was last put in UI input mode, and has to be put back before play. */
	bool bUIInputMode = false;

	TSharedPtr<SFPSMenuRoot> Root;
	TWeakObjectPtr<UGameViewportClient> RootViewport;
};
