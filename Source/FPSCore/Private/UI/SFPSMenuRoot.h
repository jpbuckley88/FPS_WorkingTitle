#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SBorder;

/**
 * The full-screen layer every menu screen sits in. Dims the game behind it, centres the
 * screen, and keeps keyboard focus so the menu key reaches the menu while input is UI-only.
 */
class SFPSMenuRoot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSMenuRoot) {}
		/** Escape or F10 was pressed. */
		SLATE_EVENT(FSimpleDelegate, OnMenuKey)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetContent(const TSharedRef<SWidget>& Content);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	FSimpleDelegate OnMenuKey;
	TSharedPtr<SBorder> Backdrop;
};
