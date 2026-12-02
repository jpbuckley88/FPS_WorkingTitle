#include "SFPSSquadScreen.h"
#include "FPSMenuStyle.h"
#include "Command/FPSTeamRoster.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Player/FPSPlayerController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const AFPSPlayerState* FindSquadMember(const AFPSGameState& GameState, int32 PlayerId)
	{
		for (const APlayerState* Player : GameState.PlayerArray)
		{
			if (Player && Player->GetPlayerId() == PlayerId)
			{
				return Cast<AFPSPlayerState>(Player);
			}
		}
		return nullptr;
	}

	/** With the clan tag, if the player has one. */
	FString FindPlayerName(const AFPSGameState& GameState, int32 PlayerId)
	{
		// The roster can arrive before the player state it names.
		const AFPSPlayerState* Player = FindSquadMember(GameState, PlayerId);
		return Player ? Player->GetTaggedName() : FString(TEXT("..."));
	}
}

void SFPSSquadScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 16.f)
			[
				FPSMenuStyle::Title(INVTEXT("SQUADS"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SAssignNew(Platoons, SVerticalBox)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 12.f, 0.f, 0.f)
			[
				FPSMenuStyle::Button(INVTEXT("Back"), FOnClicked::CreateLambda([Ctx]()
				{
					if (Ctx.Menu.IsValid())
					{
						Ctx.Menu->PopOverlay();
					}
					return FReply::Handled();
				}))
			])
	];

	Rebuild();
}

void SFPSSquadScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	uint32 Key = 0;
	const AFPSGameState* GameState = Context.GetGameState();
	const AFPSTeamState* Team = Context.GetTeam();
	if (GameState && Team)
	{
		const FFPSTeamRoster& Roster = Team->GetRoster();
		const AFPSPlayerState* Me = Context.GetPlayerState();
		Key = HashCombine(GetTypeHash(Team), GetTypeHash(Roster.CompanyLeaderId));
		Key = HashCombine(Key, GetTypeHash(Me ? Me->GetClan().ClanId : 0));
		for (const int32 LeaderId : Roster.PlatoonLeaderIds)
		{
			Key = HashCombine(Key, GetTypeHash(LeaderId));
		}
		for (const FFPSSquadRoster& Squad : Roster.Squads)
		{
			Key = HashCombine(Key, GetTypeHash(Squad.LeaderId));
			for (const int32 MemberId : Squad.Members)
			{
				Key = HashCombine(Key, HashCombine(GetTypeHash(MemberId), GetTypeHash(FindPlayerName(*GameState, MemberId))));
			}
			// Keeps an empty squad from hashing like no squad.
			Key = HashCombine(Key, 0x5ad);
		}
	}
	if (Key != RosterKey)
	{
		RosterKey = Key;
		Rebuild();
	}
}

void SFPSSquadScreen::Rebuild()
{
	Platoons->ClearChildren();

	const AFPSTeamState* Team = Context.GetTeam();
	if (!Team)
	{
		return;
	}

	const FFPSTeamRoster& Roster = Team->GetRoster();
	const FFPSCommandStructure& Structure = Roster.Structure;
	for (int32 Platoon = 0; Platoon < Structure.GetNumPlatoons(); ++Platoon)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 Index = 0; Index < Structure.SquadsPerPlatoon; ++Index)
		{
			const int32 SquadIndex = Platoon * Structure.SquadsPerPlatoon + Index;
			if (Roster.Squads.IsValidIndex(SquadIndex))
			{
				Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
				[
					MakeSquad(Roster, SquadIndex)
				];
			}
		}

		Platoons->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			FPSMenuStyle::Heading(FText::Format(INVTEXT("PLATOON {0}"), FText::AsNumber(Platoon + 1)))
		];
		Platoons->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
		[
			Row
		];
	}
}

TSharedRef<SWidget> SFPSSquadScreen::MakeSquad(const FFPSTeamRoster& Roster, int32 SquadIndex)
{
	const FFPSMenuContext Ctx = Context;
	const AFPSGameState* GameState = Context.GetGameState();
	const AFPSPlayerState* Me = Context.GetPlayerState();
	const FFPSSquadRoster& Squad = Roster.Squads[SquadIndex];
	const int32 SquadSize = Roster.Structure.SquadSize;
	// From the roster, not the player state: the two replicate separately and this list is the roster.
	const bool bMine = Me && Squad.Members.Contains(Me->GetPlayerId());

	const TSharedRef<SVerticalBox> Members = SNew(SVerticalBox);
	for (const int32 MemberId : Squad.Members)
	{
		// Highest post first; a player can hold several.
		FString Posts;
		if (Roster.HoldsPost(MemberId, EFPSCommandTier::Company))
		{
			Posts += TEXT("[Co] ");
		}
		if (Roster.HoldsPost(MemberId, EFPSCommandTier::Platoon))
		{
			Posts += TEXT("[Plt] ");
		}
		if (Roster.HoldsPost(MemberId, EFPSCommandTier::Squad))
		{
			Posts += TEXT("[Sq] ");
		}

		const bool bMe = Me && Me->GetPlayerId() == MemberId;
		const bool bClanMate = Me && GameState && Me->IsClanMateOf(FindSquadMember(*GameState, MemberId));
		Members->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			FPSMenuStyle::Text(FText::FromString(Posts + (GameState ? FindPlayerName(*GameState, MemberId) : FString())),
				bMe ? FPSMenuStyle::GoodColour : bClanMate ? FPSMenuStyle::ClanColour : FPSMenuStyle::TextColour, 11)
		];
	}

	return SNew(SBox)
		.WidthOverride(230.f)
		[
			SNew(SBorder)
			.BorderImage(FPSMenuStyle::Brush())
			.BorderBackgroundColor(FPSMenuStyle::CardColour)
			.Padding(12.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock)
						.Text(FText::Format(INVTEXT("Squad {0}"), FText::AsNumber(SquadIndex + 1)))
						.Font(FPSMenuStyle::Font(14, true))
						.ColorAndOpacity(FPSMenuStyle::TextColour)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FPSMenuStyle::Text(FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Squad.Members.Num()), FText::AsNumber(SquadSize)),
							FPSMenuStyle::MutedColour, 11)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
				[
					// Room for a full squad, so the columns line up.
					SNew(SBox).MinDesiredHeight(20.f * SquadSize)
					[
						Members
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					FPSMenuStyle::Button(bMine ? INVTEXT("Your squad") : INVTEXT("Join"),
						FOnClicked::CreateLambda([Ctx, SquadIndex]()
						{
							if (AFPSPlayerController* Controller = Ctx.GetController())
							{
								Controller->ServerRequestSquad(SquadIndex);
							}
							return FReply::Handled();
						}),
						!bMine && Squad.Members.Num() < SquadSize)
				]
			]
		];
}
