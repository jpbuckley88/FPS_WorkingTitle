#include "FPSMenuContext.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Player/FPSPlayerController.h"
#include "Engine/World.h"

AFPSPlayerController* FFPSMenuContext::GetController() const
{
	return Menu.IsValid() ? Cast<AFPSPlayerController>(Menu->GetPlayerController()) : nullptr;
}

AFPSPlayerState* FFPSMenuContext::GetPlayerState() const
{
	const AFPSPlayerController* Controller = GetController();
	return Controller ? Controller->GetPlayerState<AFPSPlayerState>() : nullptr;
}

AFPSGameState* FFPSMenuContext::GetGameState() const
{
	const AFPSPlayerController* Controller = GetController();
	const UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	return World ? World->GetGameState<AFPSGameState>() : nullptr;
}

AFPSTeamState* FFPSMenuContext::GetTeam() const
{
	const AFPSGameState* GameState = GetGameState();
	const AFPSPlayerState* Player = GetPlayerState();
	return GameState && Player ? GameState->GetTeam(Player->GetTeamId()) : nullptr;
}

float FFPSMenuContext::GetServerTime() const
{
	const AFPSGameState* GameState = GetGameState();
	return GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;
}
