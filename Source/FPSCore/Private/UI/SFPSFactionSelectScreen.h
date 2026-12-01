#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class SHorizontalBox;

/**
 * One card per side of the match. Joining a faction joins that team; the server has the last
 * word, and the buttons are greyed by the same balance rule it applies.
 */
class SFPSFactionSelectScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSFactionSelectScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void RebuildCards();
	TSharedRef<SWidget> MakeCard(AFPSTeamState* Team);

	/** True if the local player may join the team now, cooldown included. */
	bool CanJoin(uint8 TeamId) const;
	float GetSwitchWait() const;
	FReply Join(uint8 TeamId);

	FFPSMenuContext Context;
	TSharedPtr<SHorizontalBox> Cards;

	/** Changes when the teams or their factions do (they arrive over a few frames on a client). */
	uint32 CardsKey = 0;
};
