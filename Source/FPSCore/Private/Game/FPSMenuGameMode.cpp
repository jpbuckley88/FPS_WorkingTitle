#include "Game/FPSMenuGameMode.h"
#include "UI/FPSMenuSubsystem.h"
#include "Engine/LocalPlayer.h"

AFPSMenuGameMode::AFPSMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = AFPSMenuPlayerController::StaticClass();
	bStartPlayersAsSpectators = true;
}

void AFPSMenuPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr)
	{
		Menu->SetRequiredScreen(EFPSMenuScreen::MainMenu);
	}
}
