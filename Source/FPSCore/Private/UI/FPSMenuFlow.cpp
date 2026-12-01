#include "UI/FPSMenuTypes.h"

EFPSMenuScreen FPSMenuFlow::GetRequiredScreen(const FFPSMenuFlowState& State)
{
	if (!State.bReady || State.bAutoDeploy || State.bMatchEnded)
	{
		return EFPSMenuScreen::None;
	}
	if (!State.bHasTeam)
	{
		return EFPSMenuScreen::FactionSelect;
	}
	return State.bHasPawn ? EFPSMenuScreen::None : EFPSMenuScreen::Deploy;
}
