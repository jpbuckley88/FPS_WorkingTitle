#pragma once

#include "CoreMinimal.h"
#include "FPSMenuContext.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;

/** The front end: host a match at one of the match sizes, join one by address, open the fittings or the clan, or quit. */
class SFPSMainMenuScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSMainMenuScreen) {}
		SLATE_ARGUMENT(FFPSMenuContext, Context)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Join();

	FFPSMenuContext Context;
	TSharedPtr<SEditableTextBox> AddressBox;

	/** Players per side of the match Host would start. */
	int32 TeamSize = 16;
};
