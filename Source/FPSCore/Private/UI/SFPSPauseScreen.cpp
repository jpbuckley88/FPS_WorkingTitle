#include "SFPSPauseScreen.h"
#include "FPSMenuStyle.h"
#include "SFPSFittingPicker.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FOnClicked OpenOverlay(const FFPSMenuContext& Ctx, EFPSMenuScreen Screen)
	{
		return FOnClicked::CreateLambda([Ctx, Screen]()
		{
			if (Ctx.Menu.IsValid())
			{
				Ctx.Menu->PushOverlay(Screen);
			}
			return FReply::Handled();
		});
	}

	FOnClicked CloseOverlay(const FFPSMenuContext& Ctx)
	{
		return FOnClicked::CreateLambda([Ctx]()
		{
			if (Ctx.Menu.IsValid())
			{
				Ctx.Menu->PopOverlay();
			}
			return FReply::Handled();
		});
	}
}

void SFPSPauseScreen::Construct(const FArguments& InArgs)
{
	const FFPSMenuContext Ctx = InArgs._Context;

	// Faction, loadout and squads only mean something inside a match.
	const TAttribute<bool> bInMatch = TAttribute<bool>::CreateLambda([Ctx]()
	{
		const AFPSGameState* GameState = Ctx.GetGameState();
		return GameState && Ctx.GetPlayerState() && !GameState->HasMatchEnded();
	});
	const TAttribute<bool> bOnTeam = TAttribute<bool>::CreateLambda([Ctx, bInMatch]()
	{
		const AFPSPlayerState* Player = Ctx.GetPlayerState();
		return bInMatch.Get() && Player && Player->GetTeamId() != AFPSPlayerState::NoTeam;
	});

	const TSharedRef<SVerticalBox> Buttons = SNew(SVerticalBox);
	auto AddButton = [&Buttons](const FText& Label, const FOnClicked& OnClicked, const TAttribute<bool>& bEnabled = true)
	{
		Buttons->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SBox).HeightOverride(42.f)
			[
				FPSMenuStyle::Button(Label, OnClicked, bEnabled)
			]
		];
	};

	AddButton(INVTEXT("Resume"), CloseOverlay(Ctx));
	AddButton(INVTEXT("Change faction"), OpenOverlay(Ctx, EFPSMenuScreen::FactionSelect), bOnTeam);
	AddButton(INVTEXT("Change loadout"), OpenOverlay(Ctx, EFPSMenuScreen::Loadout), bOnTeam);
	AddButton(INVTEXT("Squads"), OpenOverlay(Ctx, EFPSMenuScreen::Squads), bOnTeam);
	AddButton(INVTEXT("Leave match"), FOnClicked::CreateLambda([Ctx]()
	{
		if (Ctx.Menu.IsValid())
		{
			Ctx.Menu->LeaveMatch();
		}
		return FReply::Handled();
	}));
	AddButton(INVTEXT("Quit game"), FOnClicked::CreateLambda([Ctx]()
	{
		if (Ctx.Menu.IsValid())
		{
			Ctx.Menu->Quit();
		}
		return FReply::Handled();
	}));

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SBox).WidthOverride(320.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 20.f)
				[
					FPSMenuStyle::Title(INVTEXT("MENU"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					Buttons
				]
			])
	];
}

void SFPSLoadoutScreen::Construct(const FArguments& InArgs)
{
	const FFPSMenuContext Ctx = InArgs._Context;

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SBox).WidthOverride(420.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
				[
					FPSMenuStyle::Title(INVTEXT("LOADOUT"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SFPSFittingPicker).Context(Ctx)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
				[
					FPSMenuStyle::Text(INVTEXT("Takes effect the next time you deploy."), FPSMenuStyle::MutedColour, 11)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 16.f, 0.f, 0.f)
				[
					FPSMenuStyle::Button(INVTEXT("Back"), CloseOverlay(Ctx))
				]
			])
	];
}
