#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The in-match menu, opened with Escape (F10 in the editor). The game carries on behind it;
 * nothing is paused in a multiplayer match.
 */
class SFPSPauseScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSPauseScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
};

/** The fitting picker on its own, for changing loadout while alive. Takes effect on the next spawn. */
class SFPSLoadoutScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSLoadoutScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
};
