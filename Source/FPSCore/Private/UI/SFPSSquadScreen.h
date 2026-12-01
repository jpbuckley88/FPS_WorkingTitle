#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class SVerticalBox;
struct FFPSTeamRoster;

/**
 * The player's team as its chain of command: one row per platoon, one column per squad, with
 * each squad's members and leaders. The player can move to any squad with room. The layout
 * comes from the roster's structure, so it fits every match size.
 */
class SFPSSquadScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSSquadScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Rebuild();
	TSharedRef<SWidget> MakeSquad(const FFPSTeamRoster& Roster, int32 SquadIndex);

	FFPSMenuContext Context;
	TSharedPtr<SVerticalBox> Platoons;

	/** Changes when the roster, the names in it or the player's own squad do. */
	uint32 RosterKey = 0;
};
