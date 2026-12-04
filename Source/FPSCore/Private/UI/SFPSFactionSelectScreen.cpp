#include "SFPSFactionSelectScreen.h"
#include "FPSMenuStyle.h"
#include "Game/FPSFactionDef.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Player/FPSPlayerController.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFPSFactionSelectScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				FPSMenuStyle::Title(INVTEXT("CHOOSE YOUR FACTION"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 20.f)
			[
				SAssignNew(Cards, SHorizontalBox)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([this, Ctx]()
				{
					const AFPSPlayerController* Controller = Ctx.GetController();
					const float Wait = GetSwitchWait();
					if (Wait > 0.f)
					{
						return FText::Format(INVTEXT("You can change faction again in {0} s."), FText::AsNumber(FMath::CeilToInt(Wait)));
					}
					return Controller && Controller->GetPawn()
						? INVTEXT("Changing faction while deployed counts as a death.")
						: FText::GetEmpty();
				}), FPSMenuStyle::MutedColour)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f)
				[
					SNew(SBox)
					.Visibility_Lambda([Ctx]()
					{
						const AFPSPlayerState* Player = Ctx.GetPlayerState();
						return Player && Player->GetTeamId() == AFPSPlayerState::NoTeam ? EVisibility::Visible : EVisibility::Collapsed;
					})
					[
						FPSMenuStyle::Button(INVTEXT("Auto-assign"),
							FOnClicked::CreateSP(this, &SFPSFactionSelectScreen::Join, AFPSPlayerState::NoTeam),
							TAttribute<bool>::CreateLambda([Ctx]()
							{
								const AFPSGameState* GameState = Ctx.GetGameState();
								return GameState && GameState->PickAutoTeam(Ctx.GetPlayerState()) != AFPSPlayerState::NoTeam;
							}))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f)
				[
					SNew(SBox)
					.Visibility_Lambda([Ctx]()
					{
						return Ctx.Menu.IsValid() && Ctx.Menu->HasOverlay() ? EVisibility::Visible : EVisibility::Collapsed;
					})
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
				]
			])
	];

	RebuildCards();
}

void SFPSFactionSelectScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	uint32 Key = 0;
	if (const AFPSGameState* GameState = Context.GetGameState())
	{
		for (const AFPSTeamState* Team : GameState->GetTeams())
		{
			Key = HashCombine(Key, HashCombine(GetTypeHash(Team), GetTypeHash(Team ? Team->GetFaction() : nullptr)));
		}
	}
	if (Key != CardsKey)
	{
		CardsKey = Key;
		RebuildCards();
	}
}

void SFPSFactionSelectScreen::RebuildCards()
{
	Cards->ClearChildren();
	if (const AFPSGameState* GameState = Context.GetGameState())
	{
		for (AFPSTeamState* Team : GameState->GetTeams())
		{
			if (Team)
			{
				Cards->AddSlot().AutoWidth().Padding(10.f, 0.f)
				[
					MakeCard(Team)
				];
			}
		}
	}
}

TSharedRef<SWidget> SFPSFactionSelectScreen::MakeCard(AFPSTeamState* Team)
{
	const FFPSMenuContext Ctx = Context;
	const TWeakObjectPtr<AFPSTeamState> WeakTeam(Team);
	const uint8 TeamId = Team->GetTeamId();
	const UFPSFactionDef* Faction = Team->GetFaction();

	FText RoleText;
	switch (Team->GetRole())
	{
	case EFPSTeamRole::Attacker: RoleText = INVTEXT("ATTACKING"); break;
	case EFPSTeamRole::Defender: RoleText = INVTEXT("DEFENDING"); break;
	default: break;
	}

	return SNew(SBox)
		.WidthOverride(320.f)
		[
			SNew(SBorder)
			.BorderImage(FPSMenuStyle::Brush())
			.BorderBackgroundColor(FPSMenuStyle::CardColour)
			.Padding(0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(8.f)
					[
						SNew(SImage).Image(FPSMenuStyle::Brush()).ColorAndOpacity(Team->GetColour())
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 16.f, 18.f, 0.f)
				[
					SNew(STextBlock).Text(Team->GetDisplayName()).Font(FPSMenuStyle::Font(20, true)).ColorAndOpacity(FPSMenuStyle::TextColour)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 4.f, 18.f, 0.f)
				[
					FPSMenuStyle::Heading(RoleText)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 12.f, 18.f, 0.f)
				[
					SNew(SBox).MinDesiredHeight(70.f)
					[
						SNew(STextBlock)
						.Text(Faction ? Faction->Description : FText::GetEmpty())
						.Font(FPSMenuStyle::Font(11))
						.ColorAndOpacity(FPSMenuStyle::MutedColour)
						.AutoWrapText(true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 12.f, 18.f, 0.f)
				[
					FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([WeakTeam]()
					{
						const AFPSTeamState* Current = WeakTeam.Get();
						return Current
							? FText::Format(INVTEXT("{0} / {1} players"), FText::AsNumber(Current->GetNumPlayers()),
								FText::AsNumber(Current->GetRoster().Structure.GetTeamCapacity()))
							: FText::GetEmpty();
					}))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 4.f, 18.f, 0.f)
				[
					// Auto-assign sends the player to the side their clan is on, when balance allows.
					FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([Ctx, TeamId]()
					{
						const AFPSGameState* GameState = Ctx.GetGameState();
						const int32 ClanMates = GameState ? GameState->CountClanMates(Ctx.GetPlayerState(), TeamId) : 0;
						return ClanMates > 0
							? FText::Format(INVTEXT("{0} of your clan"), FText::AsNumber(ClanMates))
							: FText::GetEmpty();
					}), FPSMenuStyle::ClanColour, 11)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(18.f, 14.f, 18.f, 18.f)
				[
					FPSMenuStyle::Button(
						TAttribute<FText>::CreateLambda([Ctx, TeamId]()
						{
							const AFPSPlayerState* Player = Ctx.GetPlayerState();
							return Player && Player->GetTeamId() == TeamId ? INVTEXT("Your side") : INVTEXT("Join");
						}),
						FOnClicked::CreateSP(this, &SFPSFactionSelectScreen::Join, TeamId),
						TAttribute<bool>::CreateSP(this, &SFPSFactionSelectScreen::CanJoin, TeamId))
				]
			]
		];
}

float SFPSFactionSelectScreen::GetSwitchWait() const
{
	const AFPSPlayerState* Player = Context.GetPlayerState();
	if (!Player || Player->GetTeamId() == AFPSPlayerState::NoTeam)
	{
		return 0.f;
	}
	return FMath::Max(0.f, Player->GetNextTeamSwitchServerTime() - Context.GetServerTime());
}

bool SFPSFactionSelectScreen::CanJoin(uint8 TeamId) const
{
	const AFPSGameState* GameState = Context.GetGameState();
	return GameState && GameState->CanPlayerJoinTeam(Context.GetPlayerState(), TeamId) && GetSwitchWait() <= 0.f;
}

FReply SFPSFactionSelectScreen::Join(uint8 TeamId)
{
	if (AFPSPlayerController* Controller = Context.GetController())
	{
		Controller->ServerRequestTeam(TeamId);
	}
	// Changing faction from the pause menu: back to the game, which moves on to the deploy screen.
	if (Context.Menu.IsValid())
	{
		Context.Menu->ClearOverlays();
	}
	return FReply::Handled();
}
