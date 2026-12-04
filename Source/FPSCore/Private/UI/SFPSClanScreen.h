#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class UFPSBackendSubsystem;

/**
 * The player's clan, from the main menu. With no clan: join one by invite code, or found one
 * for the price the back end sets. In one: its members, and for the founder the invite code
 * and who to remove. Everything here is a request to the back end, which decides; the buttons
 * are greyed by the same rules it applies.
 */
class SFPSClanScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSClanScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	/** The view for where the player stands: not connected, in no clan, or in one. */
	TSharedRef<SWidget> MakeBody();
	TSharedRef<SWidget> MakeMemberView();
	TSharedRef<SWidget> MakeJoinView();

	UFPSBackendSubsystem* GetBackend() const;

	/** True if the back end would take a request now. */
	bool IsReady() const;
	bool CanFound() const;
	bool CanJoin() const;

	FFPSMenuContext Context;
	TSharedPtr<SBox> Body;

	/** What has been typed, kept here because the views are rebuilt when the back end answers. */
	FString DraftName;
	FString DraftTag;
	FString DraftCode;

	/** UFPSBackendSubsystem::GetRevision() when the body was last built. */
	int32 BuiltRevision = INDEX_NONE;
};
