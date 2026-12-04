#include "FPSMenuStyle.h"
#include "Economy/FPSEconomy.h"
#include "Fitting/FPSFittingTypes.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

FSlateFontInfo FPSMenuStyle::Font(int32 Size, bool bBold)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

const FSlateBrush* FPSMenuStyle::Brush()
{
	static const FSlateColorBrush White(FLinearColor::White);
	return &White;
}

const FButtonStyle& FPSMenuStyle::ButtonStyle()
{
	// Greys, so the button's own colour (base or accent) shows through as a tint.
	static const FButtonStyle Style = FButtonStyle()
		.SetNormal(FSlateColorBrush(FLinearColor(0.7f, 0.7f, 0.7f)))
		.SetHovered(FSlateColorBrush(FLinearColor::White))
		.SetPressed(FSlateColorBrush(FLinearColor(0.5f, 0.5f, 0.5f)))
		.SetDisabled(FSlateColorBrush(FLinearColor(0.3f, 0.3f, 0.3f, 0.6f)))
		.SetNormalPadding(FMargin(16.f, 8.f))
		.SetPressedPadding(FMargin(16.f, 9.f, 16.f, 7.f));
	return Style;
}

TSharedRef<STextBlock> FPSMenuStyle::Title(const TAttribute<FText>& InText)
{
	return SNew(STextBlock).Text(InText).Font(Font(26, true)).ColorAndOpacity(TextColour);
}

TSharedRef<STextBlock> FPSMenuStyle::Heading(const TAttribute<FText>& InText)
{
	return SNew(STextBlock).Text(InText).Font(Font(10, true)).ColorAndOpacity(MutedColour);
}

TSharedRef<STextBlock> FPSMenuStyle::Text(const TAttribute<FText>& InText, const TAttribute<FSlateColor>& Colour, int32 Size)
{
	return SNew(STextBlock).Text(InText).Font(Font(Size)).ColorAndOpacity(Colour);
}

TSharedRef<SButton> FPSMenuStyle::Button(const TAttribute<FText>& Label, const FOnClicked& OnClicked,
	const TAttribute<bool>& bEnabled, const TAttribute<bool>& bSelected)
{
	return SNew(SButton)
		.ButtonStyle(&ButtonStyle())
		.ButtonColorAndOpacity_Lambda([bSelected]() { return FSlateColor(bSelected.Get() ? AccentColour : ButtonColour); })
		.IsEnabled(bEnabled)
		.OnClicked(OnClicked)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(Font(12, true)).ColorAndOpacity(TextColour)
		];
}

FText FPSMenuStyle::DescribeFitting(const FFPSFitting& Fitting)
{
	if (!Fitting.Frame)
	{
		return FText::GetEmpty();
	}

	const FFPSFittingStats Stats = UFPSFittingLibrary::GetFittingStats(Fitting);
	int32 Processor = 0;
	int32 Power = 0;
	UFPSFittingLibrary::GetFittingBudgetUse(Fitting, Processor, Power);

	FString Lines = FString::Printf(TEXT("%s\nShield %.0f   Armour %.0f\nProcessor %d / %d   Power %d / %d\nEach deploy: %s"),
		*Fitting.Frame->DisplayName.ToString(), Stats.MaxShield, Stats.MaxArmor,
		Processor, Fitting.Frame->ProcessorCapacity, Power, Fitting.Frame->PowerCapacity,
		*DescribePrice(UFPSFittingLibrary::GetFittingPrice(Fitting)).ToString());
	for (const UFPSModuleDef* Module : Fitting.Modules)
	{
		if (Module)
		{
			Lines += TEXT("\n  ") + Module->DisplayName.ToString();
		}
	}
	return FText::FromString(Lines);
}

FText FPSMenuStyle::DescribePrice(int32 Price)
{
	return Price > 0 ? FFPSEconomy::FormatAmount(Price) : INVTEXT("free");
}

FText FPSMenuStyle::DescribeFittingError(EFPSFittingError Error)
{
	switch (Error)
	{
	case EFPSFittingError::CannotAfford: return FText::Format(INVTEXT("Not enough {0}."), FFPSEconomy::GetCurrencyName().ToLower());
	case EFPSFittingError::NoFrame: return INVTEXT("Choose a frame.");
	case EFPSFittingError::EmptyModule: return INVTEXT("Something on this fitting is no longer available.");
	case EFPSFittingError::TooManyInSlot: return INVTEXT("The frame does not have enough slots.");
	case EFPSFittingError::ProcessorExceeded: return INVTEXT("Over the frame's processor capacity.");
	case EFPSFittingError::PowerExceeded: return INVTEXT("Over the frame's power capacity.");
	case EFPSFittingError::TierCapExceeded: return INVTEXT("Above this match's gear tier.");
	default: return FText::GetEmpty();
	}
}

TSharedRef<SBorder> FPSMenuStyle::Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding)
{
	return SNew(SBorder)
		.BorderImage(Brush())
		.BorderBackgroundColor(PanelColour)
		.Padding(Padding)
		[
			Content
		];
}
