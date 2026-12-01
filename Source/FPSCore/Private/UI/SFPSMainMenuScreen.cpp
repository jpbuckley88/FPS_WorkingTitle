#include "SFPSMainMenuScreen.h"
#include "FPSMenuStyle.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSMatchMode.h"
#include "GeneralProjectSettings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFPSMainMenuScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	const FString LastAddress = Ctx.Menu.IsValid() ? Ctx.Menu->GetProfile()->LastJoinAddress : FString();

	// The match sizes the command hierarchy is built for.
	const TSharedRef<SHorizontalBox> Sizes = SNew(SHorizontalBox);
	for (const int32 Size : { 16, 32, 64 })
	{
		Sizes->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)
		[
			FPSMenuStyle::Button(FText::Format(INVTEXT("{0} v {0}"), FText::AsNumber(Size)),
				FOnClicked::CreateLambda([this, Size]()
				{
					TeamSize = Size;
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, Size]() { return TeamSize == Size; }))
		];
	}

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SBox).WidthOverride(460.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
				[
					FPSMenuStyle::Title(FText::FromString(GetDefault<UGeneralProjectSettings>()->ProjectName.ToUpper()))
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					FPSMenuStyle::Heading(INVTEXT("HOST A MATCH"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					Sizes
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)
				[
					// Each match size has its own mode.
					FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([this]()
					{
						return FFPSMatchModes::GetDisplayName(FFPSMatchModes::ForTeamSize(TeamSize));
					}), FPSMenuStyle::MutedColour)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SBox).HeightOverride(42.f)
					[
						FPSMenuStyle::Button(INVTEXT("Host"), FOnClicked::CreateLambda([this, Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->HostMatch(TeamSize);
							}
							return FReply::Handled();
						}))
					]
				]

				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
				[
					FPSMenuStyle::Heading(INVTEXT("JOIN A MATCH"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SAssignNew(AddressBox, SEditableTextBox)
					.Text(FText::FromString(LastAddress.IsEmpty() ? TEXT("127.0.0.1") : *LastAddress))
					.HintText(INVTEXT("Server address"))
					.Font(FPSMenuStyle::Font(12))
					.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type CommitType)
					{
						if (CommitType == ETextCommit::OnEnter)
						{
							Join();
						}
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SBox).HeightOverride(42.f)
					[
						FPSMenuStyle::Button(INVTEXT("Join"), FOnClicked::CreateSP(this, &SFPSMainMenuScreen::Join))
					]
				]

				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(FPSMenuStyle::Font(11))
					.AutoWrapText(true)
					.Text_Lambda([Ctx]() { return Ctx.Menu.IsValid() ? Ctx.Menu->GetFrontEndMessage() : FText::GetEmpty(); })
					.ColorAndOpacity_Lambda([Ctx]()
					{
						return FSlateColor(Ctx.Menu.IsValid() && Ctx.Menu->IsFrontEndMessageAnError() ? FPSMenuStyle::BadColour : FPSMenuStyle::MutedColour);
					})
				]

				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
				[
					SNew(SBox).HeightOverride(42.f)
					[
						FPSMenuStyle::Button(INVTEXT("Fittings"), FOnClicked::CreateLambda([Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->PushOverlay(EFPSMenuScreen::FittingEditor);
							}
							return FReply::Handled();
						}))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SBox).HeightOverride(42.f)
					[
						FPSMenuStyle::Button(INVTEXT("Quit"), FOnClicked::CreateLambda([Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->Quit();
							}
							return FReply::Handled();
						}))
					]
				]
			])
	];
}

FReply SFPSMainMenuScreen::Join()
{
	if (Context.Menu.IsValid())
	{
		Context.Menu->JoinMatch(AddressBox->GetText().ToString());
	}
	return FReply::Handled();
}
