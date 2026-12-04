#include "SFPSDeployScreen.h"
#include "FPSMenuStyle.h"
#include "SFPSFittingPicker.h"
#include "SFPSFittingPreview.h"
#include "Game/FPSGameState.h"
#include "Game/FPSMatchRules.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSSpawnLibrary.h"
#include "Game/FPSTeamState.h"
#include "Player/FPSPlayerController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFPSDeployScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SBox).WidthOverride(1060.f)
			[
				SNew(SVerticalBox)

				// Who you are fighting for, and with whom.
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock)
						.Font(FPSMenuStyle::Font(26, true))
						.Text_Lambda([Ctx]()
						{
							const AFPSTeamState* Team = Ctx.GetTeam();
							return Team ? Team->GetDisplayName() : FText::GetEmpty();
						})
						.ColorAndOpacity_Lambda([Ctx]()
						{
							const AFPSTeamState* Team = Ctx.GetTeam();
							return FSlateColor(Team ? Team->GetColour() : FPSMenuStyle::TextColour);
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([Ctx]()
						{
							const AFPSTeamState* Team = Ctx.GetTeam();
							const AFPSPlayerState* Player = Ctx.GetPlayerState();
							if (!Team || !Player)
							{
								return FText::GetEmpty();
							}
							const FText RoleText = Team->GetRole() == EFPSTeamRole::Attacker ? INVTEXT("Attacking  |  ")
								: Team->GetRole() == EFPSTeamRole::Defender ? INVTEXT("Defending  |  ") : FText::GetEmpty();
							return FText::Format(INVTEXT("{0}Squad {1}, Platoon {2}  |  Reserves {3}"), RoleText,
								FText::AsNumber(Player->GetSquadIndex() + 1),
								FText::AsNumber(Team->GetRoster().Structure.GetPlatoonOfSquad(FMath::Max(0, Player->GetSquadIndex())) + 1),
								FText::AsNumber(Team->GetReserves()));
						}), FPSMenuStyle::MutedColour)
					]
				]

				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)

					// The soldier in the fitting they will deploy in.
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 24.f, 0.f)
					[
						SNew(SFPSFittingPreview).Context(Context).Width(220.f)
						.Fitting(TAttribute<FFPSFitting>::CreateLambda([Ctx]()
						{
							const AFPSPlayerState* Player = Ctx.GetPlayerState();
							return Player ? Player->GetActiveFitting() : FFPSFitting();
						}))
					]

					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 12.f, 0.f)
					[
						SNew(SFPSFittingPicker).Context(Context)
					]

					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							FPSMenuStyle::Heading(INVTEXT("SPAWN POINT"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SAssignNew(SpawnList, SVerticalBox)
						]
					]
				]

				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						FPSMenuStyle::Text(TAttribute<FText>::CreateSP(this, &SFPSDeployScreen::GetStatusText), FPSMenuStyle::TextColour, 14)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
					[
						FPSMenuStyle::Button(INVTEXT("Squads"), FOnClicked::CreateLambda([Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->PushOverlay(EFPSMenuScreen::Squads);
							}
							return FReply::Handled();
						}))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
					[
						FPSMenuStyle::Button(INVTEXT("Menu"), FOnClicked::CreateLambda([Ctx]()
						{
							if (Ctx.Menu.IsValid())
							{
								Ctx.Menu->PushOverlay(EFPSMenuScreen::Pause);
							}
							return FReply::Handled();
						}))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(220.f).HeightOverride(48.f)
						[
							FPSMenuStyle::Button(INVTEXT("DEPLOY"), FOnClicked::CreateSP(this, &SFPSDeployScreen::Deploy),
								TAttribute<bool>::CreateSP(this, &SFPSDeployScreen::CanDeploy), true)
						]
					]
				]
			])
	];

	RebuildSpawns();
}

void SFPSDeployScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	// Rally points and beacons come and go while the player is choosing.
	TArray<AActor*> Eligible;
	const AFPSPlayerController* Controller = Context.GetController();
	FFPSSpawnLibrary::GetEligibleSpawns(Controller ? Controller->GetWorld() : nullptr, Context.GetPlayerState(), Eligible);

	bool bChanged = Eligible.Num() != Spawns.Num();
	for (int32 Index = 0; !bChanged && Index < Eligible.Num(); ++Index)
	{
		bChanged = Spawns[Index].Get() != Eligible[Index];
	}
	if (bChanged)
	{
		Spawns.Reset();
		for (AActor* Spawn : Eligible)
		{
			Spawns.Add(Spawn);
		}
		if (!Eligible.Contains(SelectedSpawn.Get()))
		{
			SelectedSpawn.Reset();
		}
		RebuildSpawns();
	}
}

void SFPSDeployScreen::RebuildSpawns()
{
	SpawnList->ClearChildren();

	auto AddSpawn = [this](AActor* SpawnPoint)
	{
		const TWeakObjectPtr<AActor> WeakSpawn(SpawnPoint);
		SpawnList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FPSMenuStyle::Button(FFPSSpawnLibrary::DescribeSpawn(SpawnPoint),
				// The buttons are children of this widget, so they cannot outlive it.
				FOnClicked::CreateLambda([this, WeakSpawn]()
				{
					SelectedSpawn = WeakSpawn;
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, WeakSpawn]() { return SelectedSpawn.Get() == WeakSpawn.Get(); }))
		];
	};

	AddSpawn(nullptr);
	for (const TWeakObjectPtr<AActor>& Spawn : Spawns)
	{
		if (Spawn.IsValid())
		{
			AddSpawn(Spawn.Get());
		}
	}
}

bool SFPSDeployScreen::CanDeploy() const
{
	const AFPSGameState* GameState = Context.GetGameState();
	const AFPSPlayerState* Player = Context.GetPlayerState();
	const AFPSPlayerController* Controller = Context.GetController();
	return GameState && Player && Controller
		&& FFPSSpawnRules::CanDeployNow(GameState->IsMatchInProgress(), Player->GetTeamId() != AFPSPlayerState::NoTeam,
			Controller->GetPawn() != nullptr, Context.GetServerTime(), Player->GetNextDeployServerTime());
}

FReply SFPSDeployScreen::Deploy()
{
	if (AFPSPlayerController* Controller = Context.GetController())
	{
		Controller->ServerRequestDeploy(SelectedSpawn.Get());
	}
	return FReply::Handled();
}

FText SFPSDeployScreen::GetStatusText() const
{
	const AFPSGameState* GameState = Context.GetGameState();
	const AFPSPlayerState* Player = Context.GetPlayerState();
	if (!GameState || !Player)
	{
		return FText::GetEmpty();
	}
	if (!GameState->IsMatchInProgress())
	{
		return INVTEXT("Waiting for the match to start");
	}
	const float Wait = Player->GetNextDeployServerTime() - Context.GetServerTime();
	return Wait > 0.f
		? FText::Format(INVTEXT("Redeploying in {0}"), FText::AsNumber(FMath::CeilToInt(Wait)))
		: INVTEXT("Ready to deploy");
}
