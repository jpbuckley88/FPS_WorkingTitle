#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Fitting/FPSFittingTypes.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

class AFPSFittingPreview;

/**
 * A picture of the player's soldier wearing a fitting (AFPSFittingPreview), which turns when
 * dragged. It shows the faction of the player's team, or the first faction before they have one.
 * With no body to show (no content, or nothing is being drawn) it is an empty panel.
 */
class SFPSFittingPreview : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSFittingPreview) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
		/** The fitting to show; asked every frame. */
		SLATE_ATTRIBUTE(FFPSFitting, Fitting)
		SLATE_ARGUMENT(float, Width)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	FFPSMenuContext Context;
	TAttribute<FFPSFitting> Fitting;
	float Width = 260.f;

	TWeakObjectPtr<AFPSFittingPreview> Preview;

	/** Points at the preview's picture while there is one. */
	FSlateBrush PictureBrush;
};
