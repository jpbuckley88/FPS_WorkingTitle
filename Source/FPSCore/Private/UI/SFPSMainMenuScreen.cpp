#include "SFPSMainMenuScreen.h"
#include "FPSMenuStyle.h"
#include "Backend/FPSBackendSubsystem.h"
#include "Clan/FPSClan.h"
#include "Economy/FPSEconomy.h"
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

	// Log in, or if already logged in ask again: a match just played has changed the balance.
	if (Ctx.Menu.IsValid())
	{
		Ctx.Menu->ConnectBackend();
	}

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
					// The player's account on the back end, or why there is none. Nothing with no back end.
					SNew(STextBlock)
					.Font(FPSMenuStyle::Font(11))
					.AutoWrapText(true)
					.Visibility_Lambda([Ctx]()
					{
						const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
						return Backend && Backend->IsEnabled() ? EVisibility::Visible : EVisibility::Collapsed;
					})
					.Text_Lambda([Ctx]()
					{
						const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
						if (!Backend)
						{
							return FText::GetEmpty();
						}
						switch (Backend->GetStatus())
						{
						case EFPSBackendStatus::Online:
							return FText::Format(INVTEXT("{0}  -  {1}"), FText::FromString(Backend->GetMe().Name),
								FFPSEconomy::FormatAmount(FFPSEconomy::ClampBalance(Backend->GetMe().Marks)));
						case EFPSBackendStatus::Failed:
							return FText::Format(INVTEXT("Not connected: {0} Matches are played on the starter fittings."), Backend->GetMessage());
						default:
							return INVTEXT("Connecting...");
						}
					})
					.ColorAndOpacity_Lambda([Ctx]()
					{
						const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
						return FSlateColor(Backend && Backend->GetStatus() == EFPSBackendStatus::Failed ? FPSMenuStyle::BadColour : FPSMenuStyle::MutedColour);
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([Ctx]()
					{
						const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
						return Backend && Backend->GetStatus() == EFPSBackendStatus::Failed ? EVisibility::Visible : EVisibility::Collapsed;
					})
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						FPSMenuStyle::Button(INVTEXT("Try again"), FOnClicked::CreateLambda([Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->ConnectBackend();
							}
							return FReply::Handled();
						}))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6.f, 0.f, 0.f, 0.f)
					[
						// Only when the back end has said it does not know this profile's account.
						SNew(SBox)
						.Visibility_Lambda([Ctx]()
						{
							const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
							return Backend && Backend->IsAccountRejected() ? EVisibility::Visible : EVisibility::Collapsed;
						})
						[
							FPSMenuStyle::Button(INVTEXT("Start a new account"), FOnClicked::CreateLambda([Ctx]()
							{
								if (Ctx.Menu.IsValid())
								{
									Ctx.Menu->ConnectBackend(true);
								}
								return FReply::Handled();
							}))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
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
						FPSMenuStyle::Button(
							TAttribute<FText>::CreateLambda([Ctx]()
							{
								const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
								const FFPSBackendClan* Clan = Backend && Backend->IsOnline() ? &Backend->GetMe().Clan : nullptr;
								return Clan && Clan->IsSet()
									? FText::Format(INVTEXT("Clan: {0}"), FText::FromString(FFPSClanRules::FormatClan(Clan->Tag, Clan->Name)))
									: INVTEXT("Clan");
							}),
							FOnClicked::CreateLambda([Ctx]()
							{
								if (Ctx.Menu.IsValid())
								{
									Ctx.Menu->PushOverlay(EFPSMenuScreen::Clan);
								}
								return FReply::Handled();
							}),
							// Clans are kept on the back end.
							TAttribute<bool>::CreateLambda([Ctx]()
							{
								const UFPSBackendSubsystem* Backend = Ctx.Menu.IsValid() ? Ctx.Menu->GetBackend() : nullptr;
								return Backend && Backend->IsOnline();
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
