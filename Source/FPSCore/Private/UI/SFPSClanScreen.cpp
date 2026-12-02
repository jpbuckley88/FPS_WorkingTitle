#include "SFPSClanScreen.h"
#include "FPSMenuStyle.h"
#include "Backend/FPSBackendSubsystem.h"
#include "Clan/FPSClan.h"
#include "Economy/FPSEconomy.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFPSClanScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	// The members may have changed since the main menu asked.
	if (UFPSBackendSubsystem* Backend = GetBackend())
	{
		Backend->RefreshMe();
	}

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SBox).WidthOverride(460.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
				[
					FPSMenuStyle::Title(INVTEXT("CLAN"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(Body, SBox)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
				[
					// Why the back end said no.
					SNew(STextBlock)
					.Font(FPSMenuStyle::Font(11))
					.ColorAndOpacity(FPSMenuStyle::BadColour)
					.AutoWrapText(true)
					.Text_Lambda([this]()
					{
						const UFPSBackendSubsystem* Backend = GetBackend();
						return Backend ? Backend->GetMessage() : FText::GetEmpty();
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(FPSMenuStyle::Font(11))
					.ColorAndOpacity(FPSMenuStyle::MutedColour)
					.AutoWrapText(true)
					.Text(INVTEXT("In a match, clan mates are kept on the same side and in the same squad where there is room, and wear the clan's tag."))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 18.f, 0.f, 0.f)
				[
					FPSMenuStyle::Button(INVTEXT("Back"), FOnClicked::CreateLambda([Ctx]()
					{
						if (Ctx.Menu.IsValid())
						{
							Ctx.Menu->PopOverlay();
						}
						return FReply::Handled();
					}))
				]
			])
	];

	Body->SetContent(MakeBody());
}

void SFPSClanScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	const UFPSBackendSubsystem* Backend = GetBackend();
	const int32 Revision = Backend ? Backend->GetRevision() : INDEX_NONE;
	if (Revision != BuiltRevision)
	{
		Body->SetContent(MakeBody());
	}
}

UFPSBackendSubsystem* SFPSClanScreen::GetBackend() const
{
	return Context.Menu.IsValid() ? Context.Menu->GetBackend() : nullptr;
}

bool SFPSClanScreen::IsReady() const
{
	const UFPSBackendSubsystem* Backend = GetBackend();
	return Backend && Backend->IsOnline() && !Backend->IsBusy();
}

bool SFPSClanScreen::CanFound() const
{
	const UFPSBackendSubsystem* Backend = GetBackend();
	return IsReady() && FFPSClanRules::CanFound(DraftName, DraftTag)
		&& FFPSEconomy::CanAfford(FFPSEconomy::ClampBalance(Backend->GetMe().Marks), FFPSEconomy::ClampBalance(Backend->GetMe().ClanFoundingPrice));
}

bool SFPSClanScreen::CanJoin() const
{
	return IsReady() && !FFPSClanRules::CleanInviteCode(DraftCode).IsEmpty();
}

TSharedRef<SWidget> SFPSClanScreen::MakeBody()
{
	const UFPSBackendSubsystem* Backend = GetBackend();
	BuiltRevision = Backend ? Backend->GetRevision() : INDEX_NONE;

	if (!Backend || !Backend->IsOnline())
	{
		return FPSMenuStyle::Text(Backend && Backend->GetStatus() == EFPSBackendStatus::Connecting
			? INVTEXT("Connecting...")
			: INVTEXT("Clans are kept online, and the game is not connected."), FPSMenuStyle::MutedColour);
	}
	return Backend->GetMe().Clan.IsSet() ? MakeMemberView() : MakeJoinView();
}

TSharedRef<SWidget> SFPSClanScreen::MakeMemberView()
{
	const FFPSBackendMe& Me = GetBackend()->GetMe();
	const FFPSBackendClan& Clan = Me.Clan;
	const TAttribute<bool> bReady = TAttribute<bool>::CreateSP(this, &SFPSClanScreen::IsReady);

	const TSharedRef<SVerticalBox> View = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Font(FPSMenuStyle::Font(20, true))
			.ColorAndOpacity(FPSMenuStyle::TextColour)
			.Text(FText::FromString(FFPSClanRules::FormatClan(Clan.Tag, Clan.Name)))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 6.f)
		[
			FPSMenuStyle::Heading(FText::Format(INVTEXT("MEMBERS ({0})"), FText::AsNumber(Clan.Members.Num())))
		];

	for (const FFPSBackendClanMember& Member : Clan.Members)
	{
		const int64 MemberId = Member.AccountId;
		const bool bMe = MemberId == Me.AccountId;
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				FPSMenuStyle::Text(FText::FromString(Member.Name), bMe ? FPSMenuStyle::GoodColour : FPSMenuStyle::TextColour)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
			[
				FPSMenuStyle::Text(Member.IsFounder() ? INVTEXT("Founder") : FText::GetEmpty(), FPSMenuStyle::ClanColour, 11)
			];
		if (Clan.IsFounder() && !bMe)
		{
			Row->AddSlot().AutoWidth()
			[
				FPSMenuStyle::Button(INVTEXT("Remove"), FOnClicked::CreateLambda([this, MemberId]()
				{
					if (UFPSBackendSubsystem* Backend = GetBackend())
					{
						Backend->KickClanMember(MemberId);
					}
					return FReply::Handled();
				}), bReady)
			];
		}
		View->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SBox).MinDesiredHeight(30.f)
			[
				Row
			]
		];
	}

	if (Clan.IsFounder())
	{
		const FString Code = Clan.InviteCode;
		View->AddSlot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f)
		[
			FPSMenuStyle::Heading(INVTEXT("INVITE CODE"))
		];
		View->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SEditableTextBox)
			.IsReadOnly(true)
			.Font(FPSMenuStyle::Font(14))
			.Text(FText::FromString(Code))
		];
		View->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FPSMenuStyle::Text(INVTEXT("Anyone with this code can join. A new code stops the old one working."), FPSMenuStyle::MutedColour, 11)
		];
		View->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(42.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)
				[
					FPSMenuStyle::Button(INVTEXT("Copy code"), FOnClicked::CreateLambda([Code]()
					{
						FPlatformApplicationMisc::ClipboardCopy(*Code);
						return FReply::Handled();
					}))
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					FPSMenuStyle::Button(INVTEXT("New code"), FOnClicked::CreateLambda([this]()
					{
						if (UFPSBackendSubsystem* Backend = GetBackend())
						{
							Backend->RenewInviteCode();
						}
						return FReply::Handled();
					}), bReady)
				]
			]
		];
	}

	View->AddSlot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
	[
		SNew(SBox).HeightOverride(42.f)
		[
			FPSMenuStyle::Button(INVTEXT("Leave clan"), FOnClicked::CreateLambda([this]()
			{
				if (UFPSBackendSubsystem* Backend = GetBackend())
				{
					Backend->LeaveClan();
				}
				return FReply::Handled();
			}), bReady)
		]
	];
	View->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
	[
		FPSMenuStyle::Text(Clan.IsFounder()
			? INVTEXT("If you leave, the clan passes to its longest-standing member, or ends if you are the last. What you paid to found it is not refunded.")
			: INVTEXT("You will need an invite code to come back."), FPSMenuStyle::MutedColour, 11)
	];
	return View;
}

TSharedRef<SWidget> SFPSClanScreen::MakeJoinView()
{
	const FFPSBackendMe& Me = GetBackend()->GetMe();
	const int32 Price = FFPSEconomy::ClampBalance(Me.ClanFoundingPrice);
	const int32 Balance = FFPSEconomy::ClampBalance(Me.Marks);

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FPSMenuStyle::Heading(INVTEXT("JOIN A CLAN"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SEditableTextBox)
			.HintText(INVTEXT("Invite code"))
			.Font(FPSMenuStyle::Font(12))
			.Text(FText::FromString(DraftCode))
			.OnTextChanged_Lambda([this](const FText& Text) { DraftCode = Text.ToString(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(42.f)
			[
				FPSMenuStyle::Button(INVTEXT("Join"), FOnClicked::CreateLambda([this]()
				{
					if (UFPSBackendSubsystem* Backend = GetBackend())
					{
						Backend->JoinClan(FFPSClanRules::CleanInviteCode(DraftCode));
					}
					return FReply::Handled();
				}), TAttribute<bool>::CreateSP(this, &SFPSClanScreen::CanJoin))
			]
		]

		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
		[
			FPSMenuStyle::Heading(INVTEXT("FOUND A CLAN"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)
			[
				SNew(SEditableTextBox)
				.HintText(INVTEXT("Clan name"))
				.Font(FPSMenuStyle::Font(12))
				.Text(FText::FromString(DraftName))
				.OnTextChanged_Lambda([this](const FText& Text) { DraftName = Text.ToString(); })
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(110.f)
				[
					SNew(SEditableTextBox)
					.HintText(INVTEXT("Tag"))
					.Font(FPSMenuStyle::Font(12))
					.Text(FText::FromString(DraftTag))
					.OnTextChanged_Lambda([this](const FText& Text) { DraftTag = Text.ToString(); })
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			FPSMenuStyle::Text(FText::Format(INVTEXT("Name: {0} to {1} letters, digits and spaces. Tag: {2} to {3} letters and digits."),
				FText::AsNumber(FFPSClanRules::MinNameLength), FText::AsNumber(FFPSClanRules::MaxNameLength),
				FText::AsNumber(FFPSClanRules::MinTagLength), FText::AsNumber(FFPSClanRules::MaxTagLength)), FPSMenuStyle::MutedColour, 11)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			// Red while the player cannot pay, by the rule that greys the button.
			SNew(STextBlock)
			.Font(FPSMenuStyle::Font(11))
			.AutoWrapText(true)
			.Text(FText::Format(INVTEXT("Founding costs {0} and is not refunded if you leave. You have {1}. Joining is free."),
				FFPSEconomy::FormatAmount(Price), FFPSEconomy::FormatAmount(Balance)))
			.ColorAndOpacity(FFPSEconomy::CanAfford(Balance, Price) ? FPSMenuStyle::MutedColour : FPSMenuStyle::BadColour)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(42.f)
			[
				FPSMenuStyle::Button(INVTEXT("Found"), FOnClicked::CreateLambda([this]()
				{
					if (UFPSBackendSubsystem* Backend = GetBackend())
					{
						Backend->FoundClan(DraftName, DraftTag);
					}
					return FReply::Handled();
				}), TAttribute<bool>::CreateSP(this, &SFPSClanScreen::CanFound))
			]
		];
}
