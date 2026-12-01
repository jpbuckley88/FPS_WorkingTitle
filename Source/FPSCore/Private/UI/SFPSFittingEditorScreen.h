#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Fitting/FPSCatalog.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
class SVerticalBox;

/**
 * Builds a fitting: pick a frame, fill its slots from the catalogue, watch the processor and
 * power budgets, and save it under a name. Saved fittings appear in the fitting picker.
 * Opened from the main menu and from the picker; inside a match it also checks the fitting
 * against the match's gear-tier cap.
 */
class SFPSFittingEditorScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSFittingEditorScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	void RebuildSaved();
	void RebuildFrames();
	void RebuildSlots();
	void RebuildModules();

	void LoadSaved(int32 Index);
	void NewFitting();
	FReply Save();
	FReply Delete();

	int32 GetMaxTier() const;
	EFPSFittingError GetError() const;
	FString GetName() const;
	TSharedRef<SWidget> MakeBudgetRow(const FText& Label, bool bProcessor);

	FFPSMenuContext Context;
	FFPSFittingDraft Draft;

	/** The slot whose choices the module list shows. */
	int32 ActiveSlot = 0;

	TSharedPtr<SVerticalBox> SavedList;
	TSharedPtr<SVerticalBox> FrameList;
	TSharedPtr<SVerticalBox> SlotList;
	TSharedPtr<SVerticalBox> ModuleList;
	TSharedPtr<SEditableTextBox> NameBox;
};
