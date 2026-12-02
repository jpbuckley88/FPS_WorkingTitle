#include "SFPSFittingPreview.h"
#include "FPSMenuStyle.h"
#include "Game/FPSFactionDef.h"
#include "Game/FPSTeamState.h"
#include "UI/FPSFittingPreview.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Rendering/DrawElements.h"

namespace
{
	/** Degrees the soldier turns for each pixel the mouse is dragged. */
	const float PreviewTurnPerPixel = 0.6f;
}

void SFPSFittingPreview::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	Fitting = InArgs._Fitting;
	Width = InArgs._Width;
	SetCanTick(true);
}

FVector2D SFPSFittingPreview::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(Width, Width * AFPSFittingPreview::PictureSize.Y / AFPSFittingPreview::PictureSize.X);
}

void SFPSFittingPreview::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SLeafWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (!Preview.IsValid() && Context.Menu.IsValid())
	{
		Preview = Context.Menu->GetFittingPreview();
	}

	UTextureRenderTarget2D* Picture = nullptr;
	if (AFPSFittingPreview* Actor = Preview.Get())
	{
		// The side the player is on, or any side before they have chosen: the fitting is the same.
		const AFPSTeamState* Team = Context.GetTeam();
		const UFPSFactionDef* Faction = Team ? Team->GetFaction() : nullptr;
		if (!Faction && UFPSBuiltInFactions::Get().Num() > 0)
		{
			Faction = UFPSBuiltInFactions::Get()[0];
		}
		Actor->SetFitting(Faction, Fitting.Get());
		Actor->KeepDrawing();
		Picture = Actor->GetPicture();
	}

	if (PictureBrush.GetResourceObject() != Picture)
	{
		PictureBrush = FSlateBrush();
		if (Picture)
		{
			PictureBrush.SetResourceObject(Picture);
			PictureBrush.ImageSize = FVector2D(AFPSFittingPreview::PictureSize);
		}
	}
}

int32 SFPSFittingPreview::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), FPSMenuStyle::Brush(), ESlateDrawEffect::None,
		FPSMenuStyle::CardColour * InWidgetStyle.GetColorAndOpacityTint());

	// The preview may have gone with its world since the last tick.
	if (Preview.IsValid() && PictureBrush.GetResourceObject())
	{
		// The capture leaves the picture's alpha empty, so it is drawn as if it had none.
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), &PictureBrush,
			ESlateDrawEffect::IgnoreTextureAlpha, InWidgetStyle.GetColorAndOpacityTint());
	}
	return LayerId + 1;
}

FReply SFPSFittingPreview::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	return MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled().CaptureMouse(SharedThis(this)) : FReply::Unhandled();
}

FReply SFPSFittingPreview::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply SFPSFittingPreview::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	if (AFPSFittingPreview* Actor = Preview.Get())
	{
		// Dragging right brings the soldier's left side round, as if turning them by the shoulder.
		Actor->AddTurn(-static_cast<float>(MouseEvent.GetCursorDelta().X) * PreviewTurnPerPixel);
	}
	return FReply::Handled();
}
