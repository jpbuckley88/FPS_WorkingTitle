#include "UI/FPSMenuSubsystem.h"
#include "UI/FPSFittingPreview.h"
#include "Misc/App.h"
#include "FPSMenuContext.h"
#include "SFPSMenuRoot.h"
#include "SFPSFactionSelectScreen.h"
#include "SFPSDeployScreen.h"
#include "SFPSPauseScreen.h"
#include "SFPSSquadScreen.h"
#include "SFPSMainMenuScreen.h"
#include "SFPSFittingEditorScreen.h"
#include "SFPSClanScreen.h"
#include "FPSCore.h"
#include "Backend/FPSBackendSubsystem.h"
#include "Engine/PendingNetGame.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSTravel.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SNullWidget.h"

bool UFPSMenuSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void UFPSMenuSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (GEngine)
	{
		GEngine->OnTravelFailure().AddUObject(this, &UFPSMenuSubsystem::HandleTravelFailure);
		GEngine->OnNetworkFailure().AddUObject(this, &UFPSMenuSubsystem::HandleNetworkFailure);
	}
}

void UFPSMenuSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnTravelFailure().RemoveAll(this);
		GEngine->OnNetworkFailure().RemoveAll(this);
	}
	RemoveRoot();
	Super::Deinitialize();
}

void UFPSMenuSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	// A new controller means a new map or match. Viewport widgets and the viewport's input
	// mode outlive the old one, so put both back to "playing" and let the new controller ask.
	RequiredScreen = EFPSMenuScreen::None;
	Overlays.Reset();
	Refresh();
}

APlayerController* UFPSMenuSubsystem::GetPlayerController() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->PlayerController : nullptr;
}

UFPSBackendSubsystem* UFPSMenuSubsystem::GetBackend() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UFPSBackendSubsystem>() : nullptr;
}

void UFPSMenuSubsystem::ConnectBackend(bool bNewAccount)
{
	UFPSBackendSubsystem* Backend = GetBackend();
	if (!Backend || !Backend->IsEnabled())
	{
		return;
	}
	if (Backend->IsOnline() && !bNewAccount)
	{
		Backend->RefreshMe();
		return;
	}

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	Backend->Connect(GetProfile()->Backend, LocalPlayer ? LocalPlayer->GetNickname() : FString(),
		FFPSOnBackendAccountCreated::CreateWeakLambda(this, [this](const FFPSBackendCredentials& Credentials)
		{
			GetProfile()->Backend = Credentials;
			SaveProfile();
		}), bNewAccount);
}

UFPSProfileSave* UFPSMenuSubsystem::GetProfile()
{
	if (!Profile)
	{
		Profile = UFPSProfileSave::LoadOrCreate();
	}
	return Profile;
}

AFPSFittingPreview* UFPSMenuSubsystem::GetFittingPreview()
{
	const APlayerController* Controller = GetPlayerController();
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	if (!World || !FApp::CanEverRender())
	{
		return nullptr;
	}
	if (!FittingPreview.IsValid() || FittingPreview->GetWorld() != World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		FittingPreview = World->SpawnActor<AFPSFittingPreview>(AFPSFittingPreview::StageLocation, FRotator::ZeroRotator, Params);
	}
	return FittingPreview.Get();
}

void UFPSMenuSubsystem::SaveProfile()
{
	if (!GetProfile()->Save())
	{
		UE_LOG(LogFPSCore, Warning, TEXT("Could not save the player profile."));
	}
	++ProfileRevision;
}

EFPSMenuScreen UFPSMenuSubsystem::GetTopScreen() const
{
	return Overlays.Num() > 0 ? Overlays.Last() : RequiredScreen;
}

void UFPSMenuSubsystem::SetRequiredScreen(EFPSMenuScreen Screen)
{
	RequiredScreen = Screen;
	if (GetTopScreen() != ShownScreen)
	{
		Refresh();
	}
}

void UFPSMenuSubsystem::PushOverlay(EFPSMenuScreen Screen)
{
	if (Screen != EFPSMenuScreen::None)
	{
		Overlays.Add(Screen);
		Refresh();
	}
}

void UFPSMenuSubsystem::PopOverlay()
{
	if (Overlays.Num() > 0)
	{
		Overlays.Pop();
		Refresh();
	}
}

void UFPSMenuSubsystem::ClearOverlays()
{
	if (Overlays.Num() > 0)
	{
		Overlays.Reset();
		Refresh();
	}
}

void UFPSMenuSubsystem::ToggleMenu()
{
	if (HasOverlay())
	{
		PopOverlay();
	}
	else if (RequiredScreen != EFPSMenuScreen::MainMenu)
	{
		PushOverlay(EFPSMenuScreen::Pause);
	}
}

void UFPSMenuSubsystem::HostMatch(int32 TeamSize)
{
	if (APlayerController* Controller = GetPlayerController())
	{
		SetFrontEndMessage(FText::GetEmpty(), false);

		// Absolute, so none of the front end's URL options (its game mode) carry into the match.
		Controller->ClientTravel(FFPSTravel::BuildHostURL(FFPSTravel::GetMatchMap(TeamSize), TeamSize), TRAVEL_Absolute);
	}
}

bool UFPSMenuSubsystem::JoinMatch(const FString& Address)
{
	FString URL;
	if (!FFPSTravel::ParseJoinAddress(Address, URL))
	{
		SetFrontEndMessage(INVTEXT("Enter a server address, such as 192.168.1.20 or 192.168.1.20:7777."), true);
		return false;
	}
	if (APlayerController* Controller = GetPlayerController())
	{
		GetProfile()->LastJoinAddress = URL;
		SaveProfile();
		SetFrontEndMessage(FText::Format(INVTEXT("Connecting to {0}..."), FText::FromString(URL)), false);
		Controller->ClientTravel(URL, TRAVEL_Absolute);
	}
	return true;
}

void UFPSMenuSubsystem::LeaveMatch()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr)
	{
		SetFrontEndMessage(FText::GetEmpty(), false);
		GameInstance->ReturnToMainMenu();
	}
}

void UFPSMenuSubsystem::SetFrontEndMessage(const FText& Message, bool bError)
{
	FrontEndMessage = Message;
	bFrontEndError = bError;
}

bool UFPSMenuSubsystem::IsOwnClientWorld(const UWorld* World) const
{
	// Failures on a server are about somebody else's connection, not this player's.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return World && LocalPlayer && World->GetGameInstance() == LocalPlayer->GetGameInstance()
		&& World->GetNetMode() != NM_ListenServer && World->GetNetMode() != NM_DedicatedServer;
}

void UFPSMenuSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (IsOwnClientWorld(World))
	{
		// The engine's own text is for the log, which already has it.
		SetFrontEndMessage(FText::Format(INVTEXT("Could not join the match ({0})."), FText::FromString(ETravelFailure::ToString(FailureType))), true);
	}
}

void UFPSMenuSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// A connection still being made has no world yet; it is this player's if it is the one their game is waiting on.
	bool bOwnPendingConnection = false;
	if (!World && NetDriver && GEngine)
	{
		const ULocalPlayer* LocalPlayer = GetLocalPlayer();
		const FWorldContext* WorldContext = LocalPlayer && LocalPlayer->GetWorld() ? GEngine->GetWorldContextFromWorld(LocalPlayer->GetWorld()) : nullptr;
		bOwnPendingConnection = WorldContext && WorldContext->PendingNetGame && WorldContext->PendingNetGame->NetDriver == NetDriver;
	}

	if (bOwnPendingConnection || IsOwnClientWorld(World))
	{
		FText Message;
		switch (bOwnPendingConnection ? ENetworkFailure::PendingConnectionFailure : FailureType)
		{
		case ENetworkFailure::ConnectionLost:
		case ENetworkFailure::ConnectionTimeout:
			Message = INVTEXT("Lost connection to the host.");
			break;
		case ENetworkFailure::PendingConnectionFailure:
			Message = INVTEXT("Could not reach a match at that address.");
			break;
		case ENetworkFailure::OutdatedClient:
		case ENetworkFailure::OutdatedServer:
			Message = INVTEXT("The host is running a different version of the game.");
			break;
		default:
			Message = FText::Format(INVTEXT("Connection failed ({0})."), FText::FromString(ENetworkFailure::ToString(FailureType)));
			break;
		}
		SetFrontEndMessage(Message, true);
	}
}

void UFPSMenuSubsystem::Quit()
{
	if (APlayerController* Controller = GetPlayerController())
	{
		Controller->ConsoleCommand(TEXT("quit"));
	}
}

void UFPSMenuSubsystem::Refresh()
{
	const EFPSMenuScreen Top = GetTopScreen();
	APlayerController* Controller = GetPlayerController();

	if (Top == EFPSMenuScreen::None)
	{
		RemoveRoot();
		if (Controller && bUIInputMode)
		{
			Controller->SetInputMode(FInputModeGameOnly());
			Controller->SetShowMouseCursor(false);
			bUIInputMode = false;
		}
		ShownScreen = EFPSMenuScreen::None;
		return;
	}

	if (!Controller || !EnsureRoot())
	{
		return;
	}
	Root->SetContent(MakeScreen(Top));
	ShownScreen = Top;

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Root);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller->SetInputMode(Mode);
	Controller->SetShowMouseCursor(true);
	bUIInputMode = true;
}

bool UFPSMenuSubsystem::EnsureRoot()
{
	if (Root.IsValid() && RootViewport.IsValid())
	{
		return true;
	}

	// No Slate when running with no window (automation, a server); the menus are then simply absent.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	if (!Viewport || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	Root = SNew(SFPSMenuRoot).OnMenuKey(FSimpleDelegate::CreateUObject(this, &UFPSMenuSubsystem::ToggleMenu));
	RootViewport = Viewport;
	Viewport->AddViewportWidgetContent(Root.ToSharedRef(), 100);
	return true;
}

void UFPSMenuSubsystem::RemoveRoot()
{
	if (Root.IsValid() && RootViewport.IsValid())
	{
		RootViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
	Root.Reset();
	RootViewport.Reset();
}

TSharedRef<SWidget> UFPSMenuSubsystem::MakeScreen(EFPSMenuScreen Screen)
{
	const FFPSMenuContext Context{ this };
	switch (Screen)
	{
	case EFPSMenuScreen::MainMenu:
		return SNew(SFPSMainMenuScreen).Context(Context);
	case EFPSMenuScreen::FactionSelect:
		return SNew(SFPSFactionSelectScreen).Context(Context);
	case EFPSMenuScreen::Deploy:
		return SNew(SFPSDeployScreen).Context(Context);
	case EFPSMenuScreen::Pause:
		return SNew(SFPSPauseScreen).Context(Context);
	case EFPSMenuScreen::Squads:
		return SNew(SFPSSquadScreen).Context(Context);
	case EFPSMenuScreen::Loadout:
		return SNew(SFPSLoadoutScreen).Context(Context);
	case EFPSMenuScreen::FittingEditor:
		return SNew(SFPSFittingEditorScreen).Context(Context);
	case EFPSMenuScreen::Clan:
		return SNew(SFPSClanScreen).Context(Context);
	default:
		return SNullWidget::NullWidget;
	}
}
