#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Input/Reply.h"
#include "Styling/SlateTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class SBorder;
class SButton;
class STextBlock;
class SWidget;
enum class EFPSFittingError : uint8;
struct FFPSFitting;
struct FSlateBrush;

/**
 * The look of the placeholder menus: flat colours and the engine's default font, built in
 * code so no style assets are needed. Replace when there is real UI art.
 */
namespace FPSMenuStyle
{
	const FLinearColor DimColour(0.f, 0.f, 0.f, 0.65f);
	const FLinearColor PanelColour(0.03f, 0.035f, 0.045f, 0.95f);
	const FLinearColor CardColour(0.06f, 0.065f, 0.08f, 1.f);
	const FLinearColor ButtonColour(0.12f, 0.14f, 0.18f, 1.f);
	const FLinearColor AccentColour(0.1f, 0.45f, 0.75f, 1.f);
	const FLinearColor TextColour(0.92f, 0.93f, 0.95f, 1.f);
	const FLinearColor MutedColour(0.55f, 0.58f, 0.62f, 1.f);
	const FLinearColor BadColour(0.9f, 0.3f, 0.25f, 1.f);
	const FLinearColor GoodColour(0.35f, 0.8f, 0.45f, 1.f);
	/** Members of the player's clan in a list of players. */
	const FLinearColor ClanColour(0.95f, 0.75f, 0.3f, 1.f);

	FSlateFontInfo Font(int32 Size, bool bBold = false);

	/** A solid white brush; tint it. */
	const FSlateBrush* Brush();

	const FButtonStyle& ButtonStyle();

	TSharedRef<STextBlock> Title(const TAttribute<FText>& Text);

	/** A small capitalised label above a group. */
	TSharedRef<STextBlock> Heading(const TAttribute<FText>& Text);

	TSharedRef<STextBlock> Text(const TAttribute<FText>& Text, const TAttribute<FSlateColor>& Colour = TextColour, int32 Size = 12);

	/** bSelected highlights the button, for lists where one entry is the current choice. */
	TSharedRef<SButton> Button(const TAttribute<FText>& Label, const FOnClicked& OnClicked,
		const TAttribute<bool>& bEnabled = true, const TAttribute<bool>& bSelected = false);

	TSharedRef<SBorder> Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(24.f));

	/** Several lines: frame, shield and armour, budget use, the cost to deploy, then each module. */
	FText DescribeFitting(const FFPSFitting& Fitting);

	/** "1,250 Marks", or "free". */
	FText DescribePrice(int32 Price);

	/** Why a fitting cannot be used, in a sentence. Empty for EFPSFittingError::None. */
	FText DescribeFittingError(EFPSFittingError Error);
}
