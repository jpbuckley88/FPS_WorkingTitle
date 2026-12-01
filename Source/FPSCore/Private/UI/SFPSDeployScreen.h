#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class AActor;
class SVerticalBox;

/**
 * Shown whenever the player has a side but no pawn: on joining and after each death.
 * They pick a fitting and a spawn point and, once the respawn delay has run out, deploy.
 */
class SFPSDeployScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSDeployScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void RebuildSpawns();

	bool CanDeploy() const;
	FReply Deploy();
	FText GetStatusText() const;

	FFPSMenuContext Context;
	TSharedPtr<SVerticalBox> SpawnList;

	/** The forward spawns on offer, as last listed. Base is always offered and is not in here. */
	TArray<TWeakObjectPtr<AActor>> Spawns;

	/** Null = base. */
	TWeakObjectPtr<AActor> SelectedSpawn;
};
