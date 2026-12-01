#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class SVerticalBox;

/**
 * The list of fittings the player can spawn in: the free starters, then the ones they have
 * built. The chosen one is highlighted and described; choosing one applies to the next spawn.
 * Used on the deploy screen and from the pause menu.
 */
class SFPSFittingPicker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSFittingPicker) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Rebuild();
	FText GetDetails() const;

	/** What the list was last built from: the profile as saved, and the match's gear-tier cap. */
	uint32 GetListKey() const;

	FFPSMenuContext Context;
	TSharedPtr<SVerticalBox> List;
	uint32 ListKey = 0;
};
