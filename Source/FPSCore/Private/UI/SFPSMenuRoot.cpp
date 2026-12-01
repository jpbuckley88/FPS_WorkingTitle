#include "SFPSMenuRoot.h"
#include "FPSMenuStyle.h"
#include "InputCoreTypes.h"
#include "Widgets/Layout/SBorder.h"

void SFPSMenuRoot::Construct(const FArguments& InArgs)
{
	OnMenuKey = InArgs._OnMenuKey;

	ChildSlot
	[
		SAssignNew(Backdrop, SBorder)
		.BorderImage(FPSMenuStyle::Brush())
		.BorderBackgroundColor(FPSMenuStyle::DimColour)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(40.f)
	];
}

void SFPSMenuRoot::SetContent(const TSharedRef<SWidget>& Content)
{
	Backdrop->SetContent(Content);
}

FReply SFPSMenuRoot::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	// F10 as well as Escape, because Escape stops play-in-editor before the game sees it.
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::F10)
	{
		OnMenuKey.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

FReply SFPSMenuRoot::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// A click on the backdrop must not fall through to the game viewport, which would take
	// focus (and the mouse) away from the menu.
	return FReply::Handled().SetUserFocus(AsShared(), EFocusCause::Mouse);
}
